# ==============================================================================
# samples/CMakeLists.txt - LiteType 示例程序
#
# 为 samples/ 目录下的每个示例源文件创建独立可执行目标。
# 通过主项目的 LITETYPE_BUILD_SAMPLES 选项控制是否构建示例。
# ==============================================================================

file(GLOB LITETYPE_SAMPLE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
)

foreach(SAMPLE_SOURCE ${LITETYPE_SAMPLE_SOURCES})
    get_filename_component(SAMPLE_NAME ${SAMPLE_SOURCE} NAME_WE)

    add_executable(${SAMPLE_NAME} ${SAMPLE_SOURCE})

    target_include_directories(${SAMPLE_NAME}
        PRIVATE
            ${CMAKE_SOURCE_DIR}/LiteType
    )

    target_link_libraries(${SAMPLE_NAME}
        PRIVATE
            LiteType
    )

    if(WIN32)
        target_compile_definitions(${SAMPLE_NAME}
            PRIVATE
                WIN32
                _CRT_SECURE_NO_WARNINGS
        )
    endif()

    if(MSVC)
        target_compile_options(${SAMPLE_NAME}
            PRIVATE
                /utf-8
        )
    endif()

    set_target_properties(${SAMPLE_NAME}
        PROPERTIES
            FOLDER "LiteType/Samples"
    )

    message(STATUS "LiteType sample registered: ${SAMPLE_NAME}")
endforeach()

if(NOT LITETYPE_SAMPLE_SOURCES)
    message(STATUS "No sample source files found in ${CMAKE_CURRENT_SOURCE_DIR}")
endif()
