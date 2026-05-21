# ==============================================================================
# LiteTypeCreater/CMakeLists.txt - MFC GUI 可执行文件
#
# 基于 MFC 的图形用户界面工具，用于字体创建和管理。
# 仅支持 Windows 平台编译。
# ==============================================================================

# ---- 源文件清单 ----
set(LITETYPECREATER_SOURCES
    LiteTypeCreaterDlg.cpp
    LiteTypeBuild.cpp
)

# 获取所有 .h 头文件（资源文件和 SimpleJsonParser.h 等）
# 使用 GLOB 收集头文件以便 IDE 中显示
file(GLOB LITETYPECREATER_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)

# 获取资源文件
file(GLOB LITETYPECREATER_RESOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/*.rc"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.rc2"
)

# ---- Windows 平台构建 ----
if(WIN32)
    # 定义 LiteTypeCreator 可执行文件目标
    # 输出文件名统一为 LiteTypeCreator.exe
    add_executable(LiteTypeCreator
        WIN32
        ${LITETYPECREATER_SOURCES}
        ${LITETYPECREATER_HEADERS}
        ${LITETYPECREATER_RESOURCES}
    )

    # ---- 包含目录 ----
    target_include_directories(LiteTypeCreator
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    # ---- 链接依赖 ----
    target_link_libraries(LiteTypeCreator
        PRIVATE
            LiteTypeGeneric
            LiteType
            freetype
    )

    # ---- 检测 MFC 支持 ----
    # 尝试查找 MFC 库，如果未安装则给出提示
    if(MSVC)
        # Visual Studio MFC 通常位于标准路径
        # 使用 find_library 查找 MFC 库
        find_library(MFC_LIBRARY
            NAMES
                nafxcw            # 静态 MFC 库 (Release)
                nafxcwd           # 静态 MFC 库 (Debug)
            PATHS
                "${CMAKE_VS_WINDOWS_SDK_ROOT_DIR}/Lib"
                "${CMAKE_GENERATOR_INSTANCE}/VC/Tools/MSVC"
            PATH_SUFFIXES
                "lib/x64"
                "lib/x86"
        )

        if(NOT MFC_LIBRARY)
            message(WARNING
                "MFC library not found. "
                "Please ensure the 'Desktop development with C++' workload and "
                "'C++ MFC for latest v143 build tools (x86 & x64)' component "
                "are installed via Visual Studio Installer."
            )
        endif()

        # MFC 编译标志与链接（仅当 MFC 库找到时）
        if(MFC_LIBRARY)
            target_compile_definitions(LiteTypeCreator
                PRIVATE
                    _AFXDLL
                    _MBCS
                    _CRT_SECURE_NO_WARNINGS
            )

            target_link_options(LiteTypeCreator
                PRIVATE
                    /SUBSYSTEM:WINDOWS
            )

            target_link_libraries(LiteTypeCreator
                PRIVATE
                    ${MFC_LIBRARY}
                    comctl32
                    comdlg32
                    gdi32
                    user32
                    shell32
                    ole32
                    oleaut32
                    uuid
            )
        endif()
    else()
        # 非 MSVC 编译器无法编译 MFC 程序
        message(WARNING
            "LiteTypeCreator requires MSVC with MFC support. "
            "Current compiler: ${CMAKE_CXX_COMPILER_ID} does not support MFC. "
            "Target will be created but may not link successfully."
        )
    endif()

    # ---- 输出名称 ----
    set_target_properties(LiteTypeCreator
        PROPERTIES
            OUTPUT_NAME "LiteTypeCreator"
            RUNTIME_OUTPUT_NAME "LiteTypeCreator"
    )

else()
    # ---- 非 Windows 平台：创建空接口目标 ----
    # LiteTypeCreator 依赖 MFC，仅在 Windows 上可用
    # 创建空目标以便其他项目的 CMake 配置不中断
    add_executable(LiteTypeCreator ALIAS LiteTypeCreator)
    add_custom_target(LiteTypeCreator-placeholder
        COMMENT "LiteTypeCreator is only supported on Windows (requires MFC). Skipping..."
    )

    message(STATUS
        "LiteTypeCreator: Skipped (requires MFC, only available on Windows)"
    )
endif()
