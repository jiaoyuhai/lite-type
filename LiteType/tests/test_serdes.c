#include <stdio.h>
#include "LiteTypeSerDes.h"
#include "LiteTypeVarInt.h"

static int g_nPassed = 0;
static int g_nFailed = 0;

#define TEST_ASSERT(cond) do { \
    if (cond) { g_nPassed++; } \
    else { printf("FAIL at %s:L%d: %s\n", __FILE__, __LINE__, #cond); g_nFailed++; } \
} while(0)

static void test_serdes_u8(void)
{
    LT_BYTE buf[1];
    LiteTypeSerDes_WriteU8(buf, 0);
    TEST_ASSERT(LiteTypeSerDes_ReadU8(buf) == 0);

    LiteTypeSerDes_WriteU8(buf, 0xFF);
    TEST_ASSERT(LiteTypeSerDes_ReadU8(buf) == 0xFF);

    LiteTypeSerDes_WriteU8(buf, 0x55);
    TEST_ASSERT(LiteTypeSerDes_ReadU8(buf) == 0x55);
}

static void test_serdes_u16(void)
{
    LT_BYTE buf[2];
    LT_UINT16 vals[] = { 0, 1, 0xFF, 0x100, 0xFFFF, 0x8000, 0x7FFF, 0x1234 };
    int i;
    for (i = 0; i < sizeof(vals)/sizeof(vals[0]); i++)
    {
        LiteTypeSerDes_WriteU16(buf, vals[i]);
        TEST_ASSERT(LiteTypeSerDes_ReadU16(buf) == vals[i]);
    }
    // 字节序验证
    LiteTypeSerDes_WriteU16(buf, 0x1234);
    TEST_ASSERT(buf[0] == 0x34 && buf[1] == 0x12);
}

static void test_serdes_u32(void)
{
    LT_BYTE buf[4];
    LT_UINT32 vals[] = { 0, 1, 0xFF, 0xFFFF, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, 0x12345678 };
    int i;
    for (i = 0; i < sizeof(vals)/sizeof(vals[0]); i++)
    {
        LiteTypeSerDes_WriteU32(buf, vals[i]);
        TEST_ASSERT(LiteTypeSerDes_ReadU32(buf) == vals[i]);
    }
    // 字节序验证
    LiteTypeSerDes_WriteU32(buf, 0x12345678);
    TEST_ASSERT(buf[0] == 0x78 && buf[1] == 0x56 && buf[2] == 0x34 && buf[3] == 0x12);
}

static void test_serdes_i16(void)
{
    LT_BYTE buf[2];
    LT_INT16 vals[] = { 0, 1, -1, 32767, -32768, 0x1234 };
    int i;
    for (i = 0; i < sizeof(vals)/sizeof(vals[0]); i++)
    {
        LiteTypeSerDes_WriteI16(buf, vals[i]);
        TEST_ASSERT(LiteTypeSerDes_ReadI16(buf) == vals[i]);
    }
}

static void test_serdes_i32(void)
{
    LT_BYTE buf[4];
    LT_INT32 vals[] = { 0, 1, -1, 0x7FFFFFFF, 0x80000000, 0x12345678 };
    int i;
    for (i = 0; i < sizeof(vals)/sizeof(vals[0]); i++)
    {
        LiteTypeSerDes_WriteI32(buf, vals[i]);
        TEST_ASSERT(LiteTypeSerDes_ReadI32(buf) == vals[i]);
    }
}

static void test_varint_roundtrip(void)
{
    LT_BYTE buf[5];
    LT_UINT32 vals[] = { 0, 1, 127, 128, 16383, 16384, 2097151, 2097152, 268435455, 0xFFFFFFFF };
    int i;
    for (i = 0; i < sizeof(vals)/sizeof(vals[0]); i++)
    {
        LT_BYTE *end = LiteTypeVarInt_Write(buf, vals[i]);
        LT_UINT32 result;
        const LT_BYTE *readEnd = LiteTypeVarInt_Read(buf, &result);
        TEST_ASSERT(result == vals[i]);
        TEST_ASSERT((LT_UINT32)(end - buf) == (LT_UINT32)(readEnd - buf));
    }
}

static void test_varint_size(void)
{
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(0) == 1);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(127) == 1);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(128) == 2);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(16383) == 2);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(16384) == 3);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(2097151) == 3);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(2097152) == 4);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(0x0FFFFFFF) == 4);
    TEST_ASSERT(LiteTypeVarInt_EncodedSize(0xFFFFFFFF) == 5);
}

static void test_varint_readsafe(void)
{
    LT_BYTE buf[8];
    LT_UINT32 val;
    const LT_BYTE *p;

    // normal read
    LiteTypeVarInt_Write(buf, 127);
    p = LiteTypeVarInt_ReadSafe(buf, buf + 8, &val);
    TEST_ASSERT(p != 0);
    TEST_ASSERT(val == 127);
    TEST_ASSERT(p == buf + 1);

    // multi-byte read
    LiteTypeVarInt_Write(buf, 16384);
    p = LiteTypeVarInt_ReadSafe(buf, buf + 8, &val);
    TEST_ASSERT(p != 0);
    TEST_ASSERT(val == 16384);

    // truncated data: 只有延续标志，没有后续数据
    buf[0] = 0x80;
    buf[1] = 0x80;
    p = LiteTypeVarInt_ReadSafe(buf, buf + 1, &val);
    TEST_ASSERT(p == 0);

    // truncated data: 空缓冲区
    p = LiteTypeVarInt_ReadSafe(buf, buf, &val);
    TEST_ASSERT(p == 0);

    // maximum value
    LiteTypeVarInt_Write(buf, 0x0FFFFFFF);
    p = LiteTypeVarInt_ReadSafe(buf, buf + 8, &val);
    TEST_ASSERT(p != 0);
    TEST_ASSERT(val == 0x0FFFFFFF);
}

int main(void)
{
    LiteTypeSerDes_Init();
    printf("=== LT_SerDes + LT_VarInt Unit Tests ===\n\n");

    test_serdes_u8();
    test_serdes_u16();
    test_serdes_u32();
    test_serdes_i16();
    test_serdes_i32();
    test_varint_roundtrip();
    test_varint_size();
    test_varint_readsafe();

    printf("\nResult: %d passed, %d failed\n", g_nPassed, g_nFailed);
    return g_nFailed > 0 ? 1 : 0;
}
