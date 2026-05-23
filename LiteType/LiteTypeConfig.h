/**
 * @brief LiteType 特性配置
 * @author Gemsea
 * @date 2024-01-01
 * @details 集中管理所有特性开关宏的定义。
 *
 *          使用方式：
 *          1. 独立编译（Visual Studio / 直接 gcc）：
 *             直接编辑本文件中的默认值
 *
 *          2. RT-Thread 构建：
 *             SConscript 定义 LITETYPE_CONFIGURED 宏，
 *             并通过 CPPDEFINES 传入各特性宏，本文件默认值被跳过
 *
 *          3. CMake 构建：
 *             CMake 通过 option() 控制各特性，通过
 *             target_compile_definitions 传入，本文件默认值被跳过
 */
#ifndef LITETYPE_CONFIG_H_
#define LITETYPE_CONFIG_H_

#ifdef LITETYPE_CONFIGURED

#else

#define ENABLE_STREAMIO
#define ENABLE_LITECOMBINEFILE
#define ENABLE_LITEBITFILE
#define ENABLE_LITEVECTORFILE
#define ENABLE_ITALIC
#define ENABLE_BOLD
#define LT_DIAG

#ifdef WIN32
#define ENABLE_ENCODER
#endif

#endif

#endif
