/**
 * @brief Unicode 区段管理头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义 Unicode 区段（Section）的数据结构和查询接口。
 *          Unicode 区段用于将 0x0000-0xFFFF 的字符空间划分为 146 个区段，
 *          每个区段包含连续的字符范围，用于优化字体文件的索引和存储。
 */

#ifndef UNICODESECTION_H_
#define UNICODESECTION_H_
#include "LiteType.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UNICODE_SECTION_NUM     146  // Unicode 区段总数

/**
 * @brief 获取指定字符所在的区段索引
 * @param nCode Unicode 字符码点
 * @return 区段索引值（0-145），若未找到返回 0xFFFF
 */
extern LT_UINT16 UnicodeSection_GetIndex(LT_UINT16 nCode);

/**
 * @brief 获取指定区段包含的字符数量
 * @param index 区段索引
 * @return 该区段包含的字符数量
 */
extern LT_UINT16 UnicodeSection_GetSectionNum(LT_UINT16 index);

/**
 * @brief 获取指定区段的最小和最大字符码点
 * @param index 区段索引
 * @param pMinCode 输出参数，返回区段最小字符码点
 * @param pMaxCode 输出参数，返回区段最大字符码点
 */
extern void     UnicodeSection_GetSectionInfo(LT_UINT16 index, LT_UINT16 *pMinCode, LT_UINT16 *pMaxCode);

#ifdef __cplusplus
}
#endif 
#endif // UNICODESECTION_H_

