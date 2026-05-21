/**
 * @brief VarInt 变长整数编解码头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现无符号整数的 VarInt（Variable-length Integer）编解码。
 *          VarInt 使用每个字节的最高位作为继续标志，低 7 位存储数据，
 *          支持将 32 位无符号整数编码为 1-5 字节的变长格式，节省存储空间。
 */

#ifndef LITETYPEVARINT_H_
#define LITETYPEVARINT_H_
#include "LiteTypeSerDes.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VARINT_CONTINUE_MASK  0x80
#define VARINT_DATA_MASK      0x7F
#define VARINT_DATA_BITS      7
#define VARINT_MAX_BYTES      5

/**
 * @brief 计算 VarInt 编码后的字节大小
 * @param val 待编码的无符号整数
 * @return 编码后所需的字节数（1-5）
 */
LiteTypeInline LT_UINT32 LiteTypeVarInt_EncodedSize(LT_UINT32 val)
{
    if (val < 0x80)         return 1;
    if (val < 0x4000)       return 2;
    if (val < 0x200000)     return 3;
    if (val < 0x10000000)   return 4;
    return 5;
}

/**
 * @brief 将无符号整数编码为 VarInt 格式写入缓冲区
 * @param buf 目标缓冲区指针
 * @param val 待编码的无符号整数
 * @return 写入完成后的缓冲区指针（指向最后一个写入字节的下一个位置）
 */
LiteTypeInline LT_BYTE* LiteTypeVarInt_Write(LT_BYTE *buf, LT_UINT32 val)
{
    while (val >= VARINT_CONTINUE_MASK)
    {
        *buf = (LT_BYTE)((val & VARINT_DATA_MASK) | VARINT_CONTINUE_MASK);
        buf++;
        val >>= VARINT_DATA_BITS;
    }
    *buf = (LT_BYTE)(val & VARINT_DATA_MASK);
    return buf + 1;
}

/**
 * @brief 从缓冲区读取 VarInt 编码的无符号整数
 * @param buf 源缓冲区指针
 * @param val 输出参数，存储解码后的无符号整数
 * @return 读取完成后的缓冲区指针（指向最后一个读取字节的下一个位置）
 */
LiteTypeInline const LT_BYTE* LiteTypeVarInt_Read(const LT_BYTE *buf, LT_UINT32 *val)
{
    LT_UINT32 result = 0;
    LT_UINT32 shift  = 0;
    LT_BYTE b;
    int nIter = 0;

    do {
        b = *buf;
        buf++;
        result |= ((LT_UINT32)(b & VARINT_DATA_MASK)) << shift;
        shift  += VARINT_DATA_BITS;
        nIter++;
        if (nIter >= VARINT_MAX_BYTES)
        {
            break;
        }
    } while (b & VARINT_CONTINUE_MASK);

    *val = result;
    return buf;
}

/**
 * @brief 带边界检查的 VarInt 读取
 * @param buf 源缓冲区指针
 * @param end 缓冲区结束指针（边界）
 * @param val 输出参数，存储解码后的无符号整数
 * @return 读取成功返回缓冲区指针，越界返回 0
 */
LiteTypeInline const LT_BYTE* LiteTypeVarInt_ReadSafe(const LT_BYTE *buf, const LT_BYTE *end, LT_UINT32 *val)
{
    LT_UINT32 result = 0;
    LT_UINT32 shift  = 0;
    LT_BYTE b;
    int nIter = 0;

    do {
        if (buf >= end) return 0;
        b = *buf;
        buf++;
        result |= ((LT_UINT32)(b & VARINT_DATA_MASK)) << shift;
        shift  += VARINT_DATA_BITS;
        nIter++;
        if (nIter >= VARINT_MAX_BYTES)
        {
            break;
        }
    } while (b & VARINT_CONTINUE_MASK);

    *val = result;
    return buf;
}

#ifdef __cplusplus
}
#endif
#endif
