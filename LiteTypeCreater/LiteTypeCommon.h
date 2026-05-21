/**
 * @file LiteTypeCommon.h
 * @brief LiteType 公共宏定义与常量
 * @author Gemsea
 * @date 2026-05-20
 */

#pragma once

#define MAX_CHAR_CODE		0xFFFF  // 最大字符编码值
#define MAX_SLIDER_RANGE	256     // 滑动条最大范围

#define CODE_ST_IDX			0x0F  // 字符状态掩码：输入文件索引
#define CODE_ST_BMP			0x10  // 字符状态标志：使用BMP文件
#define CODE_ST_ON   		0x80  // 字符状态标志：字符已启用

#define WM_MY_UPDATEINFO	(WM_USER+101)  // 自定义消息：更新构建进度信息
