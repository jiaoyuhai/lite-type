# ==============================================================================
# FetchFreetype.cmake -- 自动下载 FreeType 库
#
# 使用 FetchContent 从 Gitee 镜像仓库下载 FreeType 源码，
# 避免将第三方库源码直接包含在项目仓库中。
# ==============================================================================

include(FetchContent)

# 声明 FreeType 外部依赖
# GIT_TAG 使用 master，跟踪仓库最新版本
FetchContent_Declare(
    freetype
    GIT_REPOSITORY  https://gitee.com/mirrors/freetype2.git
    GIT_TAG         master
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
    # 仅需构建所需的子集，排除文档和测试
    SOURCE_SUBDIR   .
)

# 设置 FreeType 构建选项：关闭不需要的功能
# FT_WITH_ZLIB=OFF 表示使用内置 zlib，而非查找系统 zlib
set(FT_WITH_ZLIB      OFF CACHE BOOL "Use system zlib instead of internal" FORCE)
set(FT_WITH_BZIP2     OFF CACHE BOOL "Use bzip2"                          FORCE)
set(FT_WITH_PNG       OFF CACHE BOOL "Use png"                            FORCE)
set(FT_WITH_HARFBUZZ  OFF CACHE BOOL "Use harfbuzz"                       FORCE)

# 获取并构建 FreeType
FetchContent_MakeAvailable(freetype)

# 打印 FreeType 版本信息（用于构建日志）
if(freetype_POPULATED)
    message(STATUS "FreeType fetched successfully: ${freetype_SOURCE_DIR}")
endif()
