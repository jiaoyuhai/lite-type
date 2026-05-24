# ==============================================================================
# LiteType - 跨平台字体引擎项目
#
# 项目结构：
#   LiteType/          - 核心 C 引擎（静态库）
#   LiteTypeGeneric/   - C++ 封装层（静态库）
#   LiteTypeCreater/   - MFC GUI 工具（可执行文件，仅 Windows）
#
# 构建方式：
#   cmake -B build
#   cmake --build build
# ==============================================================================

cmake_minimum_required(VERSION 3.16)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# ---- 项目定义 ----
project(LiteType
    VERSION     1.0.1
    DESCRIPTION "Lightweight font engine for bitmap and vector font processing"
    LANGUAGES   C CXX
)

# ---- C++ 标准 ----
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ---- MSVC 运行时库设置 ----
# 使用静态 CRT（/MT for Release, /MTd for Debug），与 .sln 项目保持一致
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---- 构建输出目录 ----
# 目标文件输出到 build 目录下的对应子目录
# VS 多配置生成器按 Configuration/Platform 分目录，单配置生成器按 Configuration 分目录
if(CMAKE_GENERATOR MATCHES "Visual Studio")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/$(Platform)")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/$(Platform)")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/$(Platform)")
else()
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    endif()
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
endif()

# ---- 第三方依赖 ----
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(FetchFreetype)

# ---- 子项目 ----
add_subdirectory(LiteType)
add_subdirectory(LiteTypeGeneric)
add_subdirectory(LiteTypeCreater)

# ---- 测试（可选） ----
# 仅在构建测试时添加测试子目录
option(LITETYPE_BUILD_TESTS "Build LiteType test targets" OFF)
if(LITETYPE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(LiteType/tests)
endif()

option(LITETYPE_BUILD_SAMPLES "Build LiteType sample targets" OFF)
if(LITETYPE_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()
