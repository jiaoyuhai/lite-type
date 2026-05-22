# ==============================================================================
# LiteTypeCreater/CMakeLists.txt - MFC GUI 可执行文件
#
# 基于 MFC 的图形用户界面工具，用于字体创建和管理。
# 仅支持 Windows 平台编译。
# ==============================================================================

# ---- 源文件清单 ----
set(LITETYPECREATER_SOURCES
    LiteTypeCreater.cpp
    LiteTypeCreaterDlg.cpp
    LiteTypeBuild.cpp
    CDib.cpp
    CListCtrlEx.cpp
    dibapi.cpp
    stdafx.cpp
)

# 获取所有 .h 头文件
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

    # ---- MFC 静态链接配置 ----
    if(MSVC)
        target_compile_definitions(LiteTypeCreator
            PRIVATE
                UNICODE
                _UNICODE
                _CRT_SECURE_NO_WARNINGS
        )

        target_compile_options(LiteTypeCreator
            PRIVATE
                /utf-8
        )

        # 通过 VS 全局属性设置 UseOfMfc=Static
        # 这等效于 .vcxproj 中的 <UseOfMfc>Static</UseOfMfc>
        # VS 生成器会自动处理 MFC 的包含路径、库路径和预处理器定义
        set_target_properties(LiteTypeCreator PROPERTIES
            VS_GLOBAL_UseOfMfc "Static"
        )

        target_link_options(LiteTypeCreator
            PRIVATE
                /SUBSYSTEM:WINDOWS
                /ENTRY:wWinMainCRTStartup
        )

        target_link_libraries(LiteTypeCreator
            PRIVATE
                comctl32
                comdlg32
                gdi32
                user32
                shell32
                ole32
                oleaut32
                uuid
        )
    else()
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
    add_custom_target(LiteTypeCreator-placeholder
        COMMENT "LiteTypeCreator is only supported on Windows (requires MFC). Skipping..."
    )

    message(STATUS
        "LiteTypeCreator: Skipped (requires MFC, only available on Windows)"
    )
endif()
