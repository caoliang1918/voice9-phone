cmake_minimum_required(VERSION 3.22)
project(Voice9LicenseTool VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt6
find_package(Qt6 REQUIRED COMPONENTS Core)

# 授权生成工具
add_executable(license_tool
    license_tool.cpp
)

target_link_libraries(license_tool PRIVATE
    Qt6::Core
)

# macOS Bundle 设置
if(APPLE)
    set_target_properties(license_tool PROPERTIES
        MACOSX_BUNDLE FALSE
    )
endif()

# 安装
install(TARGETS license_tool
    RUNTIME DESTINATION bin
)
