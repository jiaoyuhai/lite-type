#include <stdio.h>
#include <string.h>
#include "LiteType.h"
#include "LiteBitFile.h"
#include "LiteTypeSystem.h"
#include "test_utils.h"

static void test_infohdr_roundtrip(void)
{
    LITEBITINFOHEADER hdr, hdr2;
    LT_BYTE buf[LBF_INFOHEADER_SERIALIZED_SIZE];
    LT_UINT32 size;
    int i;

    LT_MEMSET(&hdr, 0, sizeof(hdr));
    hdr.ltiSize = 0x12345678;
    hdr.ltiCount = 5000;
    hdr.ltiBitCount = 8;
    hdr.ltiCompression = 1;
    hdr.ltiMaxWidth = 64;
    hdr.ltiMaxHeight = 64;
    hdr.ltiOffSectionBlocks = 100;
    hdr.ltiReserved = 0;
    hdr.ltiOffLiteBits = 460;

    for (i = 0; i < UNICODE_SECTION_NUM; i++)
    {
        hdr.ltiSectionOff.ltSectionOff[i] = (LBF_Index)(0x123450 + i);
    }

    size = LBF_InfoHeader_Serialize(&hdr, buf);
    TEST_ASSERT(size == LBF_INFOHEADER_SERIALIZED_SIZE);

    size = LBF_InfoHeader_Deserialize(&hdr2, buf);
    TEST_ASSERT(size == LBF_INFOHEADER_SERIALIZED_SIZE);

    TEST_ASSERT(hdr2.ltiSize == 0x12345678);
    TEST_ASSERT(hdr2.ltiCount == 5000);
    TEST_ASSERT(hdr2.ltiBitCount == 8);
    TEST_ASSERT(hdr2.ltiCompression == 1);
    TEST_ASSERT(hdr2.ltiMaxWidth == 64);
    TEST_ASSERT(hdr2.ltiMaxHeight == 64);
    TEST_ASSERT(hdr2.ltiOffSectionBlocks == 100);
    TEST_ASSERT(hdr2.ltiReserved == 0);
    TEST_ASSERT(hdr2.ltiOffLiteBits == 460);

    for (i = 0; i < UNICODE_SECTION_NUM; i++)
    {
        TEST_ASSERT(hdr2.ltiSectionOff.ltSectionOff[i] == (LT_UINT32)(0x123450 + i));
    }
}

static void test_infohdr_boundary(void)
{
    LITEBITINFOHEADER hdr;
    LT_BYTE buf[LBF_INFOHEADER_SERIALIZED_SIZE];

    LT_MEMSET(&hdr, 0, sizeof(hdr));
    hdr.ltiCount = 0;
    hdr.ltiMaxWidth = -1;
    hdr.ltiMaxHeight = 0x7FFF;
    LBF_InfoHeader_Serialize(&hdr, buf);

    LT_MEMSET(&hdr, 0, sizeof(hdr));
    LBF_InfoHeader_Deserialize(&hdr, buf);

    TEST_ASSERT(hdr.ltiCount == 0);
    TEST_ASSERT(hdr.ltiMaxWidth == -1);
    TEST_ASSERT(hdr.ltiMaxHeight == 0x7FFF);
}

static void test_infohdr_size_matches_serialized_size(void)
{
    LITEBITINFOHEADER hdr;
    LT_BYTE buf[LBF_INFOHEADER_SERIALIZED_SIZE];

    LT_MEMSET(&hdr, 0, sizeof(hdr));
    hdr.ltiSize = LBF_INFOHEADER_SERIALIZED_SIZE;
    hdr.ltiMaxWidth = 13;
    hdr.ltiMaxHeight = 17;

    LBF_InfoHeader_Serialize(&hdr, buf);
    LT_MEMSET(&hdr, 0, sizeof(hdr));
    LBF_InfoHeader_Deserialize(&hdr, buf);

    TEST_ASSERT(hdr.ltiSize == LBF_INFOHEADER_SERIALIZED_SIZE);
}

static void test_filehdr_roundtrip(void)
{
    LiteBitFileHEADER hdr, hdr2;
    LT_BYTE buf[LBF_FILEHEADER_SERIALIZED_SIZE];
    LT_UINT32 size;

    LT_STRNCPY(hdr.lbfTag, "lbf", 3);
    hdr.lbfVersion = LBF_FILE_VERSION;
    size = LBF_FileHeader_Serialize(&hdr, buf);
    TEST_ASSERT(size == LBF_FILEHEADER_SERIALIZED_SIZE);
    TEST_ASSERT(size == 4);

    LBF_FileHeader_Deserialize(&hdr2, buf);
    TEST_ASSERT(hdr2.lbfTag[0] == 'l');
    TEST_ASSERT(hdr2.lbfTag[1] == 'b');
    TEST_ASSERT(hdr2.lbfTag[2] == 'f');
    TEST_ASSERT(hdr2.lbfVersion == LBF_FILE_VERSION);
    TEST_ASSERT(hdr2.lbfVersion == 1);
}

static void test_magic_bytes(void)
{
    TEST_ASSERT(LBF_FILEHEADER_SERIALIZED_SIZE == 4);
    TEST_ASSERT(LBF_INFOHEADER_SERIALIZED_SIZE == 612);
}

static void test_calc_pitch(void)
{
    TEST_ASSERT(LiteType_CalcPitch(0, 8) == 0);
    TEST_ASSERT(LiteType_CalcPitch(1, 8) == 1);
    TEST_ASSERT(LiteType_CalcPitch(13, 1) == 2);
    TEST_ASSERT(LiteType_CalcPitch(16, 1) == 2);
    TEST_ASSERT(LiteType_CalcPitch(17, 1) == 3);
}

int main(void)
{
    TestTimer timer;

    testResetCounts();
    testTimerStart(&timer);
    printf("=== GBF Codec Unit Tests ===\n\n");

    test_infohdr_roundtrip();
    test_infohdr_boundary();
    test_infohdr_size_matches_serialized_size();
    test_filehdr_roundtrip();
    test_magic_bytes();
    test_calc_pitch();

    printTestSummaryTimed("GBF Codec Unit Tests", &timer);
    return g_nFailed > 0 ? 1 : 0;
}
