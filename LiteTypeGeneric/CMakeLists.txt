# ==============================================================================
# LiteTypeGeneric/CMakeLists.txt - C++ 封装静态库
#
# 提供面向对象的 C++ 封装，封装了 LiteType 核心 C 引擎的功能，
# 并提供 FreeType 适配器用于桥接 FreeType 字体渲染。
# ==============================================================================

# ---- 源文件清单 ----
set(LITETYPEGENERIC_SOURCES
    LiteTypeFontEngine.cpp
    LiteTypeViewer.h
    LiteTypePreview.cpp
    FreeTypeFontEngine.cpp
    FreeTypeFontEngine.h
)

# LiteTypeViewFontEngine.cpp 为可选文件，仅在存在时添加
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/LiteTypeViewFontEngine.cpp")
    list(APPEND LITETYPEGENERIC_SOURCES LiteTypeViewFontEngine.cpp)
endif()

# ---- 定义静态库目标 ----
add_library(LiteTypeGeneric STATIC ${LITETYPEGENERIC_SOURCES})

# ---- 包含目录 ----
target_include_directories(LiteTypeGeneric
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include/LiteTypeGeneric>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        $<TARGET_PROPERTY:freetype,INTERFACE_INCLUDE_DIRECTORIES>
)

# FreeType 内部头文件 (ftbbox.h, ftoutln.h) 位于 freetype/include/freetype/ 目录
if(freetype_SOURCE_DIR)
    target_include_directories(LiteTypeGeneric
        PRIVATE
            ${freetype_SOURCE_DIR}/include/freetype
    )
endif()

# ---- 链接依赖 ----
target_link_libraries(LiteTypeGeneric
    PUBLIC
        LiteType
        freetype
)

# ---- 编译选项 ----
if(MSVC)
    target_compile_options(LiteTypeGeneric
        PRIVATE
            /W3 /utf-8
    )
else()
    target_compile_options(LiteTypeGeneric
        PRIVATE
            -Wall -Wextra
    )
endif()

# ---- 平台相关配置 ----
if(WIN32)
    target_compile_definitions(LiteTypeGeneric
        PRIVATE
            _CRT_SECURE_NO_WARNINGS
            UNICODE
            _UNICODE
    )
endif()

# ---- 目标别名 ----
add_library(LiteTypeGeneric::LiteTypeGeneric ALIAS LiteTypeGeneric)
