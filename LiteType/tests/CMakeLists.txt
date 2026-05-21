# ==============================================================================
# LiteType/tests/CMakeLists.txt - 核心引擎测试
#
# 为 LiteType/tests/ 目录下的每个测试源文件创建独立可执行目标。
# 通过主项目的 LITETYPE_BUILD_TESTS 选项控制是否构建测试。
# ==============================================================================

# ---- 自动收集测试源文件 ----
# 查找目录下所有 .c/.cpp 测试文件
file(GLOB LITETYPE_TEST_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

# 排除 stubs.c（桩函数与静态库真实实现冲突）
# 排除 test_utils.c（共享工具源文件，不是独立测试）
list(FILTER LITETYPE_TEST_SOURCES EXCLUDE REGEX
    "/(stubs\\.c|test_utils\\.c)$"
)

# 共享工具源文件路径
set(TEST_UTILS_SRC "${CMAKE_CURRENT_SOURCE_DIR}/test_utils.c")

# ---- 为每个测试文件创建独立可执行目标 ----
foreach(TEST_SOURCE ${LITETYPE_TEST_SOURCES})
    # 获取文件名（不含扩展名）作为目标名称
    get_filename_component(TEST_NAME ${TEST_SOURCE} NAME_WE)

    # 需要链接 test_utils.c 的测试目标
    set(TEST_SOURCES ${TEST_SOURCE})
    if(TEST_NAME MATCHES "^(test_lbf_codec|test_lbf_pipeline|test_lbf_roundtrip_integrity|test_lvf_codec|test_lvf_pipeline|test_perf_smoke)$")
        list(APPEND TEST_SOURCES ${TEST_UTILS_SRC})
    endif()

    # 创建测试可执行文件
    add_executable(${TEST_NAME} ${TEST_SOURCES})

    # 添加包含目录
    target_include_directories(${TEST_NAME}
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${CMAKE_SOURCE_DIR}/LiteType
    )

    # 链接 LiteType 核心引擎库
    target_link_libraries(${TEST_NAME}
        PRIVATE
            LiteType
    )

    # 编译选项：MSVC 需使用 /utf-8 以正确解析头文件中的 UTF-8 中文注释
    if(MSVC)
        target_compile_options(${TEST_NAME}
            PRIVATE
                /utf-8
        )
    endif()

    # 注册测试
    add_test(
        NAME    ${TEST_NAME}
        COMMAND ${TEST_NAME}
    )

    # 设置测试属性
    set_target_properties(${TEST_NAME}
        PROPERTIES
            FOLDER "LiteType/Tests"
    )

    # 输出测试目标信息
    message(STATUS "LiteType test registered: ${TEST_NAME}")
endforeach()

# 如果没有找到任何测试源文件，给出提示
if(NOT LITETYPE_TEST_SOURCES)
    message(STATUS "No test source files found in ${CMAKE_CURRENT_SOURCE_DIR}")
endif()
