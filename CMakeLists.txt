cmake_minimum_required(VERSION 3.22)
project(Voice9Phone VERSION 1.0.0 LANGUAGES CXX C)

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
    set(ENV{PKG_CONFIG_PATH} "${PJSIP_LIB_DIR}/pkgconfig:$ENV{PKG_CONFIG_PATH}")
    pkg_check_modules(PJPROJECT IMPORTED_TARGET REQUIRED libpjproject)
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
        # pc 文件未列全 FFmpeg 组件，补齐视频编解码需要的库
        list(APPEND _pj_static_flags -L/opt/homebrew/lib -lavcodec -lavformat -lswresample)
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
endif()

# ─── 源文件 ────────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/app/Application.cpp
    src/sip/SipEndpoint.cpp
    src/sip/SipAccount.cpp
    src/sip/SipCall.cpp
    src/sip/CallManager.cpp
    src/media/AudioDeviceManager.cpp
    src/media/VideoDeviceManager.cpp
    src/media/MediaController.cpp
    src/config/AppConfig.cpp
    src/net/ApiServer.cpp
    src/utils/Logger.cpp
    src/utils/StorageManager.cpp
    src/ui/models/CallHistoryModel.cpp
    src/ui/models/ContactsModel.cpp
)

set(HEADERS
    src/app/Application.h
    src/sip/SipEndpoint.h
    src/sip/SipAccount.h
    src/sip/SipCall.h
    src/sip/CallManager.h
    src/media/AudioDeviceManager.h
    src/media/VideoDeviceManager.h
    src/media/MediaController.h
    src/config/AppConfig.h
    src/net/ApiServer.h
    src/utils/Logger.h
    src/utils/StorageManager.h
    src/ui/models/CallHistoryModel.h
    src/ui/models/ContactsModel.h
)

set(QML_FILES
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

# 应用 pkg-config --static 得到的完整链接参数（需在目标创建后）
if(_pj_static_flags)
    target_link_options(Voice9Phone PRIVATE "${_pj_static_flags}")
endif()

# ─── 头文件搜索路径 ────────────────────────────────────────────────────────────
target_include_directories(Voice9Phone PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PJSIP_INCLUDE_DIR}
)

# PJSIP 端序配置（认证预发开关需与 PJSIP 库编译时的 config_site.h 保持一致，
# 避免 sip_auth.h 中条件编译导致的结构体 ABI 不一致）
target_compile_definitions(Voice9Phone PRIVATE
    PJ_IS_LITTLE_ENDIAN=1
    PJ_IS_BIG_ENDIAN=0
    PJSIP_AUTH_HEADER_CACHING=1
    PJSIP_AUTH_AUTO_SEND_NEXT=1
)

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

# 优先使用 pkg-config 提供的完整链接参数（含第三方编解码库），否则回退到逐个链接核心库
if(PJPROJECT_FOUND)
    target_link_libraries(Voice9Phone PRIVATE PkgConfig::PJPROJECT)
    # bcg729 在 pkg-config 的 Libs.private 中，需要显式链接
    target_link_libraries(Voice9Phone PRIVATE bcg729)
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
    )
endif()

# ─── QML 模块 ──────────────────────────────────────────────────────────────────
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
        MACOSX_BUNDLE_BUNDLE_NAME "Voice9 Phone"
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_IDENTIFIER com.voice9.phone
    )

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
