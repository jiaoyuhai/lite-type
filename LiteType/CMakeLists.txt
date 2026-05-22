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

# ---- 源文件清单 ----
# 核心引擎 API
set(LITETYPE_SOURCES
    LiteType.c
    LiteType_Def.h
    # LBF 位图格式
    LiteBitFile.c
    LiteBitFileEncoder.c
    LiteBitFileDecoder.c
    # LVF 向量格式
    LiteVecFile.c
    LiteVecFileEncoder.c
    LiteVecFileDecoder.c
    # LCF 组合格式
    LiteCombineFile.c
    LiteCombineFileEncoder.c
    LiteCombineFileDecoder.c
    # 核心功能模块
    LiteBitCodec.c
    LiteTypeLoader.c
    LiteTypeLayout.c
    LiteTypeCreator.c
    LiteTypeRaster.c
    LiteTypeRaster.h
    # 平台抽象层
    LiteTypeSystem.c
    LiteTypeSystem.h
    LiteTypeSystemWin32.c
    #LiteTypeSystemRTT.c
    # 公共工具
    LiteVecCommon.c
    UnicodeSection.c
    UnicodeSection.h
    LiteTypeSerDes.c
    LiteTypeSerDes.h
    LiteTypeVarInt.h
)

# ---- 定义静态库目标 ----
add_library(LiteType STATIC ${LITETYPE_SOURCES})

# ---- 包含目录 ----
target_include_directories(LiteType
    PUBLIC
        # 暴露当前目录以便外部包含 LiteType.h 等头文件
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include/LiteType>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# ---- 链接依赖 ----
target_link_libraries(LiteType
    PUBLIC
        freetype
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

# ---- 平台相关配置 ----
if(WIN32)
    # Windows 平台：定义 WIN32 宏
    target_compile_definitions(LiteType
        PRIVATE
            WIN32
            _CRT_SECURE_NO_WARNINGS
            UNICODE
            _UNICODE
    )
endif()

# ---- 目标别名 ----
# 方便其他项目通过名称引用
add_library(LiteType::LiteType ALIAS LiteType)
