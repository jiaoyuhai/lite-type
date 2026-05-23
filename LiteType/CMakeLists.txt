# ==============================================================================
# LiteType/CMakeLists.txt - 核心 C 引擎静态库
#
# 提供以下核心功能模块：
#   - 位图字体格式（LBF）编码/解码（LiteBitFile*）
#   - 向量字体格式（LVF）编码/解码（LiteVecFile*）
#   - 组合字体格式（LCF）编码/解码（LiteCombineFile*）
#   - 字体加载、布局、创建、光栅化引擎
#   - 多平台系统抽象层
# ==============================================================================

# ---- 功能选项 ----
option(LITETYPE_ENABLE_LBF       "Enable LBF bitmap font format"    ON)
option(LITETYPE_ENABLE_LVF       "Enable LVF vector font format"    ON)
option(LITETYPE_ENABLE_LCF       "Enable LCF combined font format"  ON)
option(LITETYPE_ENABLE_ENCODER   "Enable encoder (Creator API)"     OFF)
option(LITETYPE_ENABLE_STREAMIO  "Enable file stream I/O"           ON)
option(LITETYPE_ENABLE_ITALIC    "Enable italic style support"       ON)
option(LITETYPE_ENABLE_BOLD      "Enable bold style support"         ON)
option(LITETYPE_ENABLE_DIAG      "Enable diagnostic logging"         ON)

# ---- 核心源文件（始终编译） ----
set(LITETYPE_SOURCES
    LiteType.c
    LiteTypeConfig.h
    LiteBitCodec.c
    LiteTypeLoader.c
    LiteTypeLayout.c
    LiteTypeRaster.c
    LiteTypeRaster.h
    LiteTypeSystem.c
    LiteTypeSystem.h
    LiteVecCommon.c
    UnicodeSection.c
    UnicodeSection.h
    LiteTypeSerDes.c
    LiteTypeSerDes.h
    LiteTypeVarInt.h
)

# ---- LBF 位图格式 ----
if(LITETYPE_ENABLE_LBF)
    list(APPEND LITETYPE_SOURCES
        LiteBitFile.c
        LiteBitFile.h
        LiteBitFileDecoder.c
    )
    if(LITETYPE_ENABLE_ENCODER)
        list(APPEND LITETYPE_SOURCES LiteBitFileEncoder.c)
    endif()
endif()

# ---- LVF 向量格式 ----
if(LITETYPE_ENABLE_LVF)
    list(APPEND LITETYPE_SOURCES
        LiteVecFile.c
        LiteVecFile.h
        LiteVecFileDecoder.c
    )
    if(LITETYPE_ENABLE_ENCODER)
        list(APPEND LITETYPE_SOURCES LiteVecFileEncoder.c)
    endif()
endif()

# ---- LCF 组合格式 ----
if(LITETYPE_ENABLE_LCF)
    list(APPEND LITETYPE_SOURCES
        LiteCombineFile.c
        LiteCombineFile.h
        LiteCombineFileDecoder.c
    )
    if(LITETYPE_ENABLE_ENCODER)
        list(APPEND LITETYPE_SOURCES LiteCombineFileEncoder.c)
    endif()
endif()

# ---- 编码器（Creator API） ----
if(LITETYPE_ENABLE_ENCODER)
    list(APPEND LITETYPE_SOURCES LiteTypeCreator.c)
endif()

# ---- 平台适配层 ----
if(WIN32)
    list(APPEND LITETYPE_SOURCES port/LiteTypeSystemWin32.c)
else()
    list(APPEND LITETYPE_SOURCES port/LiteTypeSystemRTT.c)
endif()

# ---- 定义静态库目标 ----
add_library(LiteType STATIC ${LITETYPE_SOURCES})

# ---- 包含目录 ----
target_include_directories(LiteType
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include/LiteType>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/port
)

# ---- 编译选项 ----
if(MSVC)
    target_compile_options(LiteType
        PRIVATE
            /W3 /utf-8
    )
else()
    target_compile_options(LiteType
        PRIVATE
            -Wall -Wextra
    )
endif()

# ---- 构建系统接管配置 ----
set(LITETYPE_DEFS LITETYPE_CONFIGURED)

if(LITETYPE_ENABLE_LBF)
    list(APPEND LITETYPE_DEFS ENABLE_LITEBITFILE)
endif()
if(LITETYPE_ENABLE_LVF)
    list(APPEND LITETYPE_DEFS ENABLE_LITEVECTORFILE)
endif()
if(LITETYPE_ENABLE_LCF)
    list(APPEND LITETYPE_DEFS ENABLE_LITECOMBINEFILE)
endif()
if(LITETYPE_ENABLE_ENCODER)
    list(APPEND LITETYPE_DEFS ENABLE_ENCODER)
endif()
if(LITETYPE_ENABLE_STREAMIO)
    list(APPEND LITETYPE_DEFS ENABLE_STREAMIO)
endif()
if(LITETYPE_ENABLE_ITALIC)
    list(APPEND LITETYPE_DEFS ENABLE_ITALIC)
endif()
if(LITETYPE_ENABLE_BOLD)
    list(APPEND LITETYPE_DEFS ENABLE_BOLD)
endif()
if(LITETYPE_ENABLE_DIAG)
    list(APPEND LITETYPE_DEFS LT_DIAG)
endif()

target_compile_definitions(LiteType PRIVATE ${LITETYPE_DEFS})

# ---- 平台相关配置 ----
if(WIN32)
    target_compile_definitions(LiteType
        PRIVATE
            WIN32
            _CRT_SECURE_NO_WARNINGS
            UNICODE
            _UNICODE
    )
endif()

# ---- 目标别名 ----
add_library(LiteType::LiteType ALIAS LiteType)
