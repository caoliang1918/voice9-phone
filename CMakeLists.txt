cmake_minimum_required(VERSION 3.22)

# macOS 最低支持版本（与 Info.plist.in 的 LSMinimumSystemVersion 保持一致）。
# 必须显式指定：未指定时 CMake 默认取构建机系统版本，在 macOS 27 等新系统上
# 打包会产出 minos 27.0 的二进制，在 macOS 15 上启动即报
# “应用程序的这个版本不能与此版本的 macOS 配合使用”。
# 放在 project() 之前，确保首次编译器探测即带上 -mmacosx-version-min。
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum macOS deployment version" FORCE)
endif()

project(Voice9Phone VERSION 1.0.0 LANGUAGES CXX C)

if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# ─── Qt6 ───────────────────────────────────────────────────────────────────────
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Quick
    QuickControls2
    Multimedia
    Network
)

# ─── PJSIP (pjsua2) ───────────────────────────────────────────────────────────
# PJSIP 需要从源码编译后安装到 PJSIP_ROOT 指定的路径
# macOS 默认路径: /usr/local
# Windows 默认路径: C:/pjsip
if(NOT DEFINED PJSIP_ROOT)
    if(APPLE)
        set(PJSIP_ROOT "/usr/local")
    elseif(WIN32)
        set(PJSIP_ROOT "C:/pjsip")
    endif()
endif()

message(STATUS "PJSIP root: ${PJSIP_ROOT}")

# PJSIP 库和头文件
set(PJSIP_INCLUDE_DIR "${PJSIP_ROOT}/include")
set(PJSIP_LIB_DIR     "${PJSIP_ROOT}/lib")

# 通过 pkg-config 获取完整链接参数（静态库需含 Libs.private 中的传递依赖）
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    # 构建架构判断：优先看显式指定的目标架构（CMAKE_OSX_ARCHITECTURES），
    # 未指定时看宿主架构。Rosetta 下运行 x86_64 版 cmake 时宿主架构会被误判，
    # 所以 run.sh 在 arm64 机器上显式传入 CMAKE_OSX_ARCHITECTURES=arm64
    set(_is_arm64 FALSE)
    if(CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
        set(_is_arm64 TRUE)
    elseif(NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
        set(_is_arm64 TRUE)
    endif()
    # 使用 PKG_CONFIG_LIBDIR 替换 pkg-config 默认搜索路径，避免在 arm64 构建时
    # 误找到 /usr/local/lib/pkgconfig 下的 x86_64 .pc 文件（如 libsndfile 指向 x86_64 dylib）
    # 确保 PJSIP 的 pkgconfig 路径始终包含（PJSIP 可能安装在 homebrew 之外的路径）
    set(_pjsip_pkgconfig "${PJSIP_LIB_DIR}/pkgconfig")
    if("$ENV{PKG_CONFIG_LIBDIR}" STREQUAL "")
        # 直接运行 cmake（未经 run.sh）时，自动检测 homebrew 路径
        if(_is_arm64)
            if(IS_DIRECTORY "/opt/homebrew/lib/pkgconfig")
                set(_brew_pkgconfig "/opt/homebrew/lib/pkgconfig")
            else()
                set(_brew_pkgconfig "/usr/local/lib/pkgconfig")
            endif()
        else()
            if(IS_DIRECTORY "/usr/local/lib/pkgconfig")
                set(_brew_pkgconfig "/usr/local/lib/pkgconfig")
            else()
                set(_brew_pkgconfig "/opt/homebrew/lib/pkgconfig")
            endif()
        endif()
        set(ENV{PKG_CONFIG_LIBDIR} "${_brew_pkgconfig}:${_pjsip_pkgconfig}")
    else()
        # run.sh 已设置 PKG_CONFIG_LIBDIR，确保 PJSIP 路径包含在内
        if(NOT "$ENV{PKG_CONFIG_LIBDIR}" MATCHES "${_pjsip_pkgconfig}")
            set(ENV{PKG_CONFIG_LIBDIR} "$ENV{PKG_CONFIG_LIBDIR}:${_pjsip_pkgconfig}")
        endif()
    endif()
    set(ENV{PKG_CONFIG_PATH} "")
    pkg_check_modules(PJPROJECT IMPORTED_TARGET REQUIRED libpjproject)
    # libsndfile：用于将录音的麦克风/对方语音两路单声道临时文件合并为立体声 wav
    pkg_check_modules(SNDFILE IMPORTED_TARGET REQUIRED sndfile)
    # 静态链接需要 Libs.private 中的第三方编解码库和系统框架
    execute_process(
        COMMAND ${PKG_CONFIG_EXECUTABLE} --libs --static libpjproject
        OUTPUT_VARIABLE PJPROJECT_STATIC_LIBS
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _pkg_static_result
    )
    if(_pkg_static_result EQUAL 0)
        # 移除 pc 文件中无效的空前缀库路径 -L/lib
        string(REPLACE "-L/lib" "" PJPROJECT_STATIC_LIBS "${PJPROJECT_STATIC_LIBS}")
        # 将 "-framework XXX" 合并为 "-Wl,-framework,XXX"，避免参数列表拆分后失效
        string(REPLACE "-framework " "-Wl,-framework," PJPROJECT_STATIC_LIBS "${PJPROJECT_STATIC_LIBS}")
        separate_arguments(_pj_static_flags UNIX_COMMAND "${PJPROJECT_STATIC_LIBS}")
        # pc 文件未列全 FFmpeg 组件，补齐视频编解码需要的库。
        # 库路径按构建架构选择（arm64: /opt/homebrew；x86_64: /usr/local）
        if(_is_arm64)
            list(APPEND _pj_static_flags -L/opt/homebrew/lib -lavcodec -lavformat -lswresample)
        else()
            list(APPEND _pj_static_flags -L/usr/local/lib -lavcodec -lavformat -lswresample)
        endif()
    endif()
endif()

# 查找 pjsua2 库
find_library(PJSUA2_LIB   pjsua2  PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
find_library(PJSUA_LIB    pjsua   PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
find_library(PJSIP_LIB    pjsip   PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
find_library(PJMEDIA_LIB  pjmedia PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
find_library(PJNATH_LIB   pjnath  PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
find_library(PJLIB_UTIL_LIB pjlib-util PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
find_library(PJLIB_LIB    pj      PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)

# Windows 需要完整的 PJSIP 模块库（MSVC 静态库，由 build_pjsip_windows.bat
# 统一收集到 ${PJSIP_ROOT}/lib，库名不带架构后缀）
if(WIN32)
    find_library(PJSIP_UA_LIB          pjsip-ua         PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJSIP_SIMPLE_LIB      pjsip-simple     PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJMEDIA_CODEC_LIB     pjmedia-codec    PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJMEDIA_VIDEODEV_LIB  pjmedia-videodev PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJMEDIA_AUDIODEV_LIB  pjmedia-audiodev PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJSRTP_LIB            srtp             PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJRESAMPLE_LIB        resample         PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJGSM_LIB             gsmcodec         PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJILBC_LIB            ilbccodec        PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJG7221_LIB           g7221codec       PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJWEBRTC_LIB          webrtc           PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(PJYUV_LIB             yuv              PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)

    # 第三方编解码库（PJSIP 编译时启用外部 opus/bcg729 与 FFmpeg H.264）
    find_library(WIN_OPUS_LIB      NAMES opus libopus           PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(WIN_SPEEX_LIB     NAMES speex libspeex         PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(WIN_SPEEXDSP_LIB  NAMES speexdsp libspeexdsp   PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(WIN_BCG729_LIB    NAMES bcg729 libbcg729       PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(WIN_SSL_LIB       NAMES ssl libssl             PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_library(WIN_CRYPTO_LIB    NAMES crypto libcrypto       PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    # libsndfile（双声道录音合并）：当前构建脚本未自动下载，需手动安装——
    # 将 sndfile.lib 放到 PJSIP_LIB_DIR，sndfile.h 放到 PJSIP_LIB_DIR/../include
    # （即 PJSIP_ROOT/include，与其他手动放置的第三方库头文件同目录）
    find_library(WIN_SNDFILE_LIB    NAMES sndfile libsndfile-1   PATHS ${PJSIP_LIB_DIR} NO_DEFAULT_PATH)
    find_path(WIN_SNDFILE_INCLUDE_DIR NAMES sndfile.h            PATHS ${PJSIP_LIB_DIR}/../include NO_DEFAULT_PATH)
    # FFmpeg 库从 C:\ffmpeg\lib 查找（shared build 的 import .lib）
    if(NOT DEFINED FFMPEG_ROOT)
        set(FFMPEG_ROOT "C:/ffmpeg")
    endif()
    find_library(WIN_AVCODEC_LIB       avcodec    PATHS ${FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
    find_library(WIN_AVFORMAT_LIB      avformat   PATHS ${FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
    find_library(WIN_AVUTIL_LIB        avutil     PATHS ${FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
    find_library(WIN_SWSCALE_LIB       swscale    PATHS ${FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
    find_library(WIN_SWRESAMPLE_LIB    swresample PATHS ${FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
endif()

# macOS 需要链接系统框架
if(APPLE)
    find_library(FOUNDATION_FRAMEWORK Foundation)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation)
    find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox)
    find_library(COREAUDIO_FRAMEWORK CoreAudio)
    find_library(AUDIOUNIT_FRAMEWORK AudioUnit)
    find_library(COREVIDEO_FRAMEWORK CoreVideo)
    find_library(VIDEO_TOOLBOX_FRAMEWORK VideoToolbox)
    find_library(APPKIT_FRAMEWORK AppKit)
    find_library(METALKIT_FRAMEWORK MetalKit)
    find_library(METAL_FRAMEWORK Metal)
    find_library(QUARTZCORE_FRAMEWORK QuartzCore)
endif()

# ─── 源文件 ────────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/app/Application.cpp
    src/sip/SipEndpoint.cpp
    src/sip/SipAccount.cpp
    src/sip/SipCall.cpp
    src/sip/CallManager.cpp
    src/sip/AccountManager.cpp
    src/media/AudioDeviceManager.cpp
    src/media/VideoDeviceManager.cpp
    src/media/MediaController.cpp
    src/config/AppConfig.cpp
    src/net/ApiServer.cpp
    src/utils/Logger.cpp
    src/utils/StorageManager.cpp
    src/ui/TrayManager.cpp
    src/ui/models/CallHistoryModel.cpp
    src/ui/models/ContactsModel.cpp
)

# 视频窗口桥：macOS 用 AppKit/MetalKit 把 PJSIP 原生视频视图嵌入 Qt 窗口，其他平台为空实现
if(APPLE)
    list(APPEND SOURCES src/media/VideoWindowBridge_mac.mm)
else()
    list(APPEND SOURCES src/media/VideoWindowBridge_stub.cpp)
endif()

set(HEADERS
    src/app/Application.h
    src/sip/SipEndpoint.h
    src/sip/SipAccount.h
    src/sip/SipCall.h
    src/sip/CallManager.h
    src/sip/AccountManager.h
    src/media/AudioDeviceManager.h
    src/media/VideoDeviceManager.h
    src/media/VideoWindowBridge.h
    src/media/MediaController.h
    src/config/AppConfig.h
    src/net/ApiServer.h
    src/utils/Logger.h
    src/utils/StorageManager.h
    src/ui/TrayManager.h
    src/ui/models/CallHistoryModel.h
    src/ui/models/ContactsModel.h
)

set(QML_FILES
    src/ui/qml/Theme.qml
    src/ui/qml/App.qml
    src/ui/qml/DialerView.qml
    src/ui/qml/CallView.qml
    src/ui/qml/ContactsView.qml
    src/ui/qml/HistoryView.qml
    src/ui/qml/SettingsView.qml
    src/ui/qml/components/CallStatusBar.qml
    src/ui/qml/components/VideoPreview.qml
    src/ui/qml/components/NumberPad.qml
    src/ui/qml/components/NavButton.qml
    src/ui/qml/components/CallActionButton.qml
    src/ui/qml/components/IncomingCallPopup.qml
    src/ui/qml/components/AudioLevelBar.qml
)

set(RESOURCES
    resources/resources.qrc
)

# ─── 可执行文件 ────────────────────────────────────────────────────────────────
qt_add_executable(Voice9Phone
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

# Windows: GUI 子系统（不弹控制台窗口），需链接 Qt 提供的 WinMain 入口
if(WIN32)
    set_target_properties(Voice9Phone PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(Voice9Phone PRIVATE Qt6::EntryPointPrivate)
    # 图标嵌入：通过 configure_file 生成带绝对路径的 .rc 文件
    set(APP_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/AppIcon.ico")
    configure_file(resources/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)
    target_sources(Voice9Phone PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
endif()

# 应用 pkg-config --static 得到的完整链接参数（需在目标创建后）
if(_pj_static_flags)
    target_link_options(Voice9Phone PRIVATE "${_pj_static_flags}")
endif()

# ─── 头文件搜索路径 ────────────────────────────────────────────────────────────
target_include_directories(Voice9Phone PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PJSIP_INCLUDE_DIR}
)

# ─── 版本号（单一数据源）───────────────────────────────────────────────────────
# 版本号统一由本文件顶部 project(Voice9Phone VERSION x.y.z) 定义，
# 经 VOICE9_VERSION 宏传给 C++：main.cpp 应用版本（General 页面显示）、
# SipEndpoint.cpp 的 SIP User-Agent，以及 Info.plist 的 Bundle 版本。
# 升级版本只需修改顶部 project() 的 VERSION，无需改动任何其他文件。
target_compile_definitions(Voice9Phone PRIVATE
    VOICE9_VERSION="${PROJECT_VERSION}"
)

# PJSIP 端序配置（认证预发开关需与 PJSIP 库编译时的 config_site.h 保持一致，
# 避免 sip_auth.h 中条件编译导致的结构体 ABI 不一致）
target_compile_definitions(Voice9Phone PRIVATE
    PJ_IS_LITTLE_ENDIAN=1
    PJ_IS_BIG_ENDIAN=0
    PJSIP_AUTH_HEADER_CACHING=1
    PJSIP_AUTH_AUTO_SEND_NEXT=1
)

# bcg729 在 Windows 和 macOS 版 PJSIP 编译时均已启用
if(APPLE OR WIN32)
    if(WIN_BCG729_LIB)
        # Windows: 检查库文件是否存在
        target_compile_definitions(Voice9Phone PRIVATE
            VOICE9_HAS_BCG729=1
        )
    elseif(APPLE)
        # macOS: 通过 pkg-config 检查 PJSIP 是否包含 bcg729
        execute_process(
            COMMAND ${PKG_CONFIG_EXECUTABLE} --libs --static libpjproject
            OUTPUT_VARIABLE PJPROJECT_STATIC_LIBS
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _pkg_result
        )
        if(_pkg_result EQUAL 0 AND PJPROJECT_STATIC_LIBS MATCHES ".*bcg729.*")
            target_compile_definitions(Voice9Phone PRIVATE
                VOICE9_HAS_BCG729=1
            )
            find_library(BCG729_LIB NAMES bcg729 libbcg729 PATHS ${_brew_lib_hint})
            if(BCG729_LIB)
                target_link_libraries(Voice9Phone PRIVATE ${BCG729_LIB})
            endif()
        endif()
    endif()
endif()
# Opus 在 Windows 和 macOS 版均启用
if(APPLE OR WIN32)
    if(WIN_OPUS_LIB OR APPLE)
        target_compile_definitions(Voice9Phone PRIVATE
            VOICE9_HAS_OPUS=1
        )
    endif()
endif()

# ─── 链接库 ────────────────────────────────────────────────────────────────────
target_link_libraries(Voice9Phone PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
    Qt6::Network
)
# libsndfile：合并双声道录音（macOS/Linux 经 pkg-config 获取；Windows 另见下方 WIN_SNDFILE_LIB）
if(SNDFILE_FOUND)
    target_link_libraries(Voice9Phone PRIVATE PkgConfig::SNDFILE)
    target_compile_definitions(Voice9Phone PRIVATE VOICE9_HAS_SNDFILE=1)
endif()

# 优先使用 pkg-config 提供的完整链接参数（含第三方编解码库），否则回退到逐个链接核心库
if(PJPROJECT_FOUND)
    target_link_libraries(Voice9Phone PRIVATE PkgConfig::PJPROJECT)
    # 第三方编解码库查找路径按构建架构选择（_is_arm64 见上方判断）
    if(_is_arm64)
        set(_brew_lib_hint /opt/homebrew/lib)
    else()
        set(_brew_lib_hint /usr/local/lib)
    endif()
    # Opus 在 pkg-config 的 Libs.private 中，需要显式链接
    find_library(OPUS_LIB opus PATHS ${_brew_lib_hint})
    if(OPUS_LIB)
        target_link_libraries(Voice9Phone PRIVATE ${OPUS_LIB})
    endif()
    # FFmpeg 库（PJSIP 视频支持需要）
    find_library(AVCODEC_LIB avcodec PATHS /opt/homebrew/Cellar/ffmpeg/*/lib /opt/homebrew/lib)
    find_library(AVFORMAT_LIB avformat PATHS /opt/homebrew/Cellar/ffmpeg/*/lib /opt/homebrew/lib)
    find_library(SWSCALE_LIB swscale PATHS /opt/homebrew/Cellar/ffmpeg/*/lib /opt/homebrew/lib)
    find_library(AVUTIL_LIB avutil PATHS /opt/homebrew/Cellar/ffmpeg/*/lib /opt/homebrew/lib)
    find_library(AVDEVICE_LIB avdevice PATHS /opt/homebrew/Cellar/ffmpeg/*/lib /opt/homebrew/lib)
    if(AVCODEC_LIB)
        target_link_libraries(Voice9Phone PRIVATE ${AVCODEC_LIB})
    endif()
    if(AVFORMAT_LIB)
        target_link_libraries(Voice9Phone PRIVATE ${AVFORMAT_LIB})
    endif()
    if(SWSCALE_LIB)
        target_link_libraries(Voice9Phone PRIVATE ${SWSCALE_LIB})
    endif()
    if(AVUTIL_LIB)
        target_link_libraries(Voice9Phone PRIVATE ${AVUTIL_LIB})
    endif()
    if(AVDEVICE_LIB)
        target_link_libraries(Voice9Phone PRIVATE ${AVDEVICE_LIB})
    endif()
else()
    target_link_libraries(Voice9Phone PRIVATE
        ${PJSUA2_LIB}
        ${PJSUA_LIB}
        ${PJSIP_LIB}
        ${PJMEDIA_LIB}
        ${PJNATH_LIB}
        ${PJLIB_UTIL_LIB}
        ${PJLIB_LIB}
    )
    if(WIN32)
        # Windows 无 pkg-config，补齐全部 PJSIP 模块库、第三方编解码库与系统库
        set(_win_link_libs
            ${PJSIP_UA_LIB}
            ${PJSIP_SIMPLE_LIB}
            ${PJMEDIA_CODEC_LIB}
            ${PJMEDIA_VIDEODEV_LIB}
            ${PJMEDIA_AUDIODEV_LIB}
            ${PJSRTP_LIB}
            ${PJRESAMPLE_LIB}
            ${PJGSM_LIB}
            ${PJILBC_LIB}
            ${PJG7221_LIB}
            ${PJWEBRTC_LIB}
            ${PJYUV_LIB}
        )
        # 第三方编解码库（可选，未编译则跳过）
        foreach(_opt_lib WIN_OPUS_LIB WIN_SPEEX_LIB WIN_SPEEXDSP_LIB WIN_BCG729_LIB
                           WIN_SSL_LIB WIN_CRYPTO_LIB WIN_SNDFILE_LIB
                           WIN_AVCODEC_LIB WIN_AVFORMAT_LIB WIN_AVUTIL_LIB
                           WIN_SWSCALE_LIB WIN_SWRESAMPLE_LIB)
            if(${_opt_lib})
                list(APPEND _win_link_libs ${${_opt_lib}})
            endif()
        endforeach()
        if(WIN_SNDFILE_LIB AND WIN_SNDFILE_INCLUDE_DIR)
            target_compile_definitions(Voice9Phone PRIVATE VOICE9_HAS_SNDFILE=1)
            target_include_directories(Voice9Phone PRIVATE ${WIN_SNDFILE_INCLUDE_DIR})
        else()
            message(WARNING "libsndfile not found for Windows build (lib or header missing): "
                             "stereo call recording (mic + remote merge) will be disabled, "
                             "only remote audio is recorded. See CMakeLists.txt WIN_SNDFILE_LIB.")
        endif()
        # Windows 系统库（PJSIP 网络/音频/视频后端依赖）
        list(APPEND _win_link_libs ws2_32 winmm ole32 dsound uuid avrt dxguid strmiids)
        # PJSIP 静态库内嵌 DEFAULTLIB 指令引用 libssl/libcrypto，需添加搜索路径
        target_link_directories(Voice9Phone PRIVATE ${PJSIP_LIB_DIR})
        target_link_libraries(Voice9Phone PRIVATE ${_win_link_libs})
    endif()
endif()

if(APPLE)
    target_link_libraries(Voice9Phone PRIVATE
        ${FOUNDATION_FRAMEWORK}
        ${COREFOUNDATION_FRAMEWORK}
        ${AUDIOTOOLBOX_FRAMEWORK}
        ${COREAUDIO_FRAMEWORK}
        ${AUDIOUNIT_FRAMEWORK}
        ${COREVIDEO_FRAMEWORK}
        ${VIDEO_TOOLBOX_FRAMEWORK}
        ${APPKIT_FRAMEWORK}
        ${METALKIT_FRAMEWORK}
        ${METAL_FRAMEWORK}
        ${QUARTZCORE_FRAMEWORK}
    )
    # VideoWindowBridge_mac.mm 使用 ARC 管理 NSView/NSWindow 引用
    set_source_files_properties(src/media/VideoWindowBridge_mac.mm PROPERTIES
        COMPILE_OPTIONS "-fobjc-arc")
endif()

# ─── QML 模块 ──────────────────────────────────────────────────────────────────
# Theme.qml 为全局样式单例（pragma Singleton），需显式标记才会以单例注册
set_source_files_properties(src/ui/qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(Voice9Phone
    URI Voice9Phone
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES ${QML_FILES}
)

# ─── macOS Bundle ──────────────────────────────────────────────────────────────
if(APPLE)
    set_target_properties(Voice9Phone PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
        MACOSX_BUNDLE_ICON_FILE AppIcon.icns
        MACOSX_BUNDLE_BUNDLE_NAME "Voice9 Phone"
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_GUI_IDENTIFIER com.voice9.Voice9Phone
    )

    # 应用图标：拷贝到 bundle 的 Resources 目录（配合 MACOSX_BUNDLE_ICON_FILE）
    set_source_files_properties(resources/icons/AppIcon.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    target_sources(Voice9Phone PRIVATE resources/icons/AppIcon.icns)

    # 构建后自动签名（保持签名身份一致，避免 macOS 重复弹出权限请求）
    add_custom_command(TARGET Voice9Phone POST_BUILD
        COMMAND codesign --force --sign -
                --entitlements "${CMAKE_CURRENT_SOURCE_DIR}/Voice9Phone.entitlements"
                "$<TARGET_BUNDLE_DIR:Voice9Phone>"
        COMMENT "Signing Voice9Phone.app with entitlements..."
    )
endif()

# ─── 安装 ──────────────────────────────────────────────────────────────────────
install(TARGETS Voice9Phone
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
