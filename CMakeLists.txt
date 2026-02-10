# ==============================================================================
# wekey-skf - TrustAsia SKF Device Management Tool
# ==============================================================================
cmake_minimum_required(VERSION 3.20)

project(wekey-skf
    VERSION 1.0.0
    DESCRIPTION "TrustAsia SKF Device Management Tool"
    LANGUAGES CXX
)

# ==============================================================================
# C++ 标准设置
# ==============================================================================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ==============================================================================
# Qt 自动化设置
# ==============================================================================
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ==============================================================================
# 构建选项
# ==============================================================================
option(ENABLE_ASAN "Enable AddressSanitizer for memory error detection" OFF)
option(ENABLE_TESTING "Enable testing" ON)

# ==============================================================================
# AddressSanitizer 配置
# ==============================================================================
if(ENABLE_ASAN)
    message(STATUS "AddressSanitizer enabled")
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address)
endif()

# ==============================================================================
# 编译器警告设置
# ==============================================================================
if(MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# ==============================================================================
# Qt 依赖查找
# ==============================================================================
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Widgets
    Network
    HttpServer
)

if(ENABLE_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
endif()

message(STATUS "Qt6 version: ${Qt6_VERSION}")

# ==============================================================================
# 全局包含目录
# ==============================================================================
include_directories(${CMAKE_SOURCE_DIR}/src)

# ==============================================================================
# 子目录
# ==============================================================================
add_subdirectory(src)

if(ENABLE_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

# ==============================================================================
# 安装配置
# ==============================================================================
# 注意: 只有当 wekey-skf 目标存在时才配置安装
# TODO: M1.6 完成后启用
# install(TARGETS wekey-skf
#     RUNTIME DESTINATION bin
#     LIBRARY DESTINATION lib
#     ARCHIVE DESTINATION lib
# )

# ==============================================================================
# 打印配置摘要
# ==============================================================================
message(STATUS "")
message(STATUS "=== wekey-skf Configuration Summary ===")
message(STATUS "  Version:        ${PROJECT_VERSION}")
message(STATUS "  Build type:     ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard:   ${CMAKE_CXX_STANDARD}")
message(STATUS "  Qt version:     ${Qt6_VERSION}")
message(STATUS "  ASAN:           ${ENABLE_ASAN}")
message(STATUS "  Testing:        ${ENABLE_TESTING}")
message(STATUS "========================================")
message(STATUS "")
