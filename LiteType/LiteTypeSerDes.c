/**
 * @brief 序列化/反序列化原语实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现显式字节序序列化/反序列化原语函数。
 *          所有文件格式统一使用小端序（Little Endian），
 *          通过显式字节操作避免依赖编译器内存对齐。
 */

#include "LiteTypeSerDes.h"

LT_BOOL liteTypeHostIsLittleEndian = LT_FALSE;

void LiteTypeSerDes_Init(void)
{
    union {
        LT_UINT32 i;
        LT_BYTE c[4];
    } endian_test = {0x01020304};
    liteTypeHostIsLittleEndian = (endian_test.c[0] == 0x04) ? LT_TRUE : LT_FALSE;
}
