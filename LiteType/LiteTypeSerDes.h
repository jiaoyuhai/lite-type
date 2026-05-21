/**
 * @brief 序列化/反序列化原语头文件
 * @author LiteType Team
 * @date 2024-01-01
 * @details 定义显式字节序序列化/反序列化原语函数和内联宏。
 *          所有文件格式统一使用小端序（Little Endian），
 *          通过显式字节操作避免依赖编译器内存对齐。
 *          提供 LT_UINT8/16/32 的读写操作，以及跨编译器内联宏。
 */

#ifndef LITETYPESERDES_H_
#define LITETYPESERDES_H_
#include "LiteType.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_MSC_VER)
  #define LiteTypeInline static __forceinline
#elif defined(__ARMCC_VERSION)
  #define LiteTypeInline static __inline
#elif defined(__GNUC__) || defined(__clang__)
  #define LiteTypeInline static __inline __attribute__((always_inline))
#else
  #define LiteTypeInline static
#endif

extern LT_BOOL liteTypeHostIsLittleEndian;
extern void LiteTypeSerDes_Init(void);

/**
 * @brief 16位无符号整数字节序交换
 * @param val 待交换的16位值
 * @return 交换高低字节后的16位值
 */
LiteTypeInline LT_UINT16 LiteTypeSerDes_SwapU16(LT_UINT16 val)
{
    return (LT_UINT16)((val >> 8) | (val << 8));
}

/**
 * @brief 32位无符号整数字节序交换
 * @param val 待交换的32位值
 * @return 交换字节序后的32位值
 */
LiteTypeInline LT_UINT32 LiteTypeSerDes_SwapU32(LT_UINT32 val)
{
    return ((val >> 24) & 0x000000FF)
        | ((val >> 8) & 0x0000FF00)
        | ((val << 8) & 0x00FF0000)
        | ((val << 24) & 0xFF000000);
}

/**
 * @brief 写入8位无符号整数（单字节）
 * @param buf 目标缓冲区指针
 * @param val 待写入的8位值
 */
LiteTypeInline void LiteTypeSerDes_WriteU8(LT_BYTE *buf, LT_BYTE val)
{
    buf[0] = val;
}

/**
 * @brief 写入16位无符号整数（小端序）
 * @param buf 目标缓冲区指针
 * @param val 待写入的16位值
 */
LiteTypeInline void LiteTypeSerDes_WriteU16(LT_BYTE *buf, LT_UINT16 val)
{
    if (liteTypeHostIsLittleEndian) {
        buf[0] = (LT_BYTE)(val);
        buf[1] = (LT_BYTE)(val >> 8);
    } else {
        buf[0] = (LT_BYTE)(val >> 8);
        buf[1] = (LT_BYTE)(val);
    }
}

/**
 * @brief 写入32位无符号整数（小端序）
 * @param buf 目标缓冲区指针
 * @param val 待写入的32位值
 */
LiteTypeInline void LiteTypeSerDes_WriteU32(LT_BYTE *buf, LT_UINT32 val)
{
    if (liteTypeHostIsLittleEndian) {
        buf[0] = (LT_BYTE)(val);
        buf[1] = (LT_BYTE)(val >> 8);
        buf[2] = (LT_BYTE)(val >> 16);
        buf[3] = (LT_BYTE)(val >> 24);
    } else {
        buf[0] = (LT_BYTE)(val >> 24);
        buf[1] = (LT_BYTE)(val >> 16);
        buf[2] = (LT_BYTE)(val >> 8);
        buf[3] = (LT_BYTE)(val);
    }
}

/**
 * @brief 写入16位有符号整数（小端序）
 * @param buf 目标缓冲区指针
 * @param val 待写入的16位有符号值
 */
LiteTypeInline void LiteTypeSerDes_WriteI16(LT_BYTE *buf, LT_INT16 val)
{
    LiteTypeSerDes_WriteU16(buf, (LT_UINT16)val);
}

/**
 * @brief 写入32位有符号整数（小端序）
 * @param buf 目标缓冲区指针
 * @param val 待写入的32位有符号值
 */
LiteTypeInline void LiteTypeSerDes_WriteI32(LT_BYTE *buf, LT_INT32 val)
{
    LiteTypeSerDes_WriteU32(buf, (LT_UINT32)val);
}

/**
 * @brief 读取8位无符号整数（单字节）
 * @param buf 源缓冲区指针
 * @return 读取的8位值
 */
LiteTypeInline LT_BYTE LiteTypeSerDes_ReadU8(const LT_BYTE *buf)
{
    return buf[0];
}

/**
 * @brief 读取16位无符号整数（小端序）
 * @param buf 源缓冲区指针
 * @return 读取的16位值
 */
LiteTypeInline LT_UINT16 LiteTypeSerDes_ReadU16(const LT_BYTE *buf)
{
    LT_UINT16 result;
    if (liteTypeHostIsLittleEndian) {
        result = (LT_UINT16)buf[0] | ((LT_UINT16)buf[1] << 8);
    } else {
        result = ((LT_UINT16)buf[0] << 8) | (LT_UINT16)buf[1];
    }
    return result;
}

/**
 * @brief 读取32位无符号整数（小端序）
 * @param buf 源缓冲区指针
 * @return 读取的32位值
 */
LiteTypeInline LT_UINT32 LiteTypeSerDes_ReadU32(const LT_BYTE *buf)
{
    LT_UINT32 result;
    if (liteTypeHostIsLittleEndian) {
        result = (LT_UINT32)buf[0]
            | ((LT_UINT32)buf[1] << 8)
            | ((LT_UINT32)buf[2] << 16)
            | ((LT_UINT32)buf[3] << 24);
    } else {
        result = ((LT_UINT32)buf[0] << 24)
            | ((LT_UINT32)buf[1] << 16)
            | ((LT_UINT32)buf[2] << 8)
            | (LT_UINT32)buf[3];
    }
    return result;
}

/**
 * @brief 读取16位有符号整数（小端序）
 * @param buf 源缓冲区指针
 * @return 读取的16位有符号值
 */
LiteTypeInline LT_INT16 LiteTypeSerDes_ReadI16(const LT_BYTE *buf)
{
    return (LT_INT16)LiteTypeSerDes_ReadU16(buf);
}

/**
 * @brief 读取32位有符号整数（小端序）
 * @param buf 源缓冲区指针
 * @return 读取的32位有符号值
 */
LiteTypeInline LT_INT32 LiteTypeSerDes_ReadI32(const LT_BYTE *buf)
{
    return (LT_INT32)LiteTypeSerDes_ReadU32(buf);
}

#ifdef __cplusplus
}
#endif
#endif // LITETYPESERDES_H_
