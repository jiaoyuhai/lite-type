#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include <windows.h>
#include "LiteType.h"
#include "LiteBitFile.h"
#include "test_utils.h"

static const char* TEST_SUITE_NAME = "GBF Pipeline Tests";

static LTHANDLE g_library = NULL;

#define TEST_ASSERT_GB TEST_ASSERT

/**
 * @brief 释放测试中申请的位图对象，并将指针清空
 * @param bitmap 位图指针地址
 */
static void destroyBitmap(LT_Bitmap* bitmap) {
    if (bitmap && *bitmap) {
        LiteType_Bitmap_Done(g_library, *bitmap);
        *bitmap = NULL;
    }
}

static void buildTempPath(const char* ext, char* outPath, size_t outPathLen) {
    TEST_ASSERT(testBuildTempPath("gbf_pipeline", ext, outPath, outPathLen) == 0);
}

static int corruptSectionOffset(const char* path, LT_UINT16 code, LT_UINT32 secOff)
{
    FILE* fp = fopen(path, "r+b");
    LT_BYTE buf[4];
    LT_UINT16 sectionIndex = UnicodeSection_GetIndex(code);
    long fieldPos;

    if (!fp)
    {
        return -1;
    }

    fieldPos = (long)LBF_FILEHEADER_SERIALIZED_SIZE + 28L + (long)sectionIndex * 4L;
    if (fseek(fp, fieldPos, SEEK_SET) != 0)
    {
        fclose(fp);
        return -1;
    }

    LiteTypeSerDes_WriteU32(buf, secOff);
    if (fwrite(buf, 1, sizeof(buf), fp) != sizeof(buf))
    {
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}

static LT_Bitmap createTestBitmapInternal(LT_UINT16 width, LT_UINT16 height, LT_UINT16 bitcount, int seed) {
    LT_Bitmap bitmap = LiteType_Bitmap_New(g_library, width, height, bitcount, NULL);
    if (!bitmap) return NULL;

    bitmap->xoffset = -2;
    bitmap->yoffset = 3;
    bitmap->advance = (LT_INT16)(width + 2);
    bitmap->fontheight = (LT_INT16)height;

    uint32_t rng = (uint32_t)seed;
    if (bitcount == 8) {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                rng = rng * 1103515245 + 12345;
                bitmap->buffer[y * bitmap->pitch + x] = (LT_BYTE)(rng & 0xFF);
            }
        }
    } else {
        memset(bitmap->buffer, 0, (size_t)bitmap->pitch * height);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                rng = rng * 1103515245 + 12345;
                if (rng & 1) {
                    bitmap->buffer[y * bitmap->pitch + (x >> 3)] |= (LT_BYTE)(0x80 >> (x & 7));
                }
            }
        }
    }
    return bitmap;
}

static int writeGlyphFile(const char* path, LT_UINT16 code, LT_Bitmap bitmap, LT_BOOL compress) {
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    int ret = -1;

    if (!creator) {
        return -1;
    }

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, (LT_UINT32)bitmap->bitcount);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, (LT_UINT32)compress);

    data.format = LT_FORMAT_BITMAP;
    data.data = bitmap;
    data.length = LiteType_CalcBitmapBufferSize(bitmap->width, bitmap->height, bitmap->bitcount);

    int saveRet = LiteType_Creator_SaveChar(creator, code, &data);
    if (saveRet == 0) {
        ret = LiteType_Creator_Flush(creator);
    }

    LiteType_Creator_Done(creator);
    return ret;
}

static int writeMultiGlyphFile(const char* path, LT_UINT16* codes, LT_Bitmap* bitmaps, int count, LT_BOOL compress) {
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    int ret = -1;

    if (!creator) return -1;

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, (LT_UINT32)bitmaps[0]->bitcount);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, (LT_UINT32)compress);

    data.format = LT_FORMAT_BITMAP;
    for (int i = 0; i < count; i++) {
        data.data = bitmaps[i];
        data.length = LiteType_CalcBitmapBufferSize(bitmaps[i]->width, bitmaps[i]->height, bitmaps[i]->bitcount);
        if (LiteType_Creator_SaveChar(creator, codes[i], &data) != 0) {
            LiteType_Creator_Done(creator);
            return -1;
        }
    }

    ret = LiteType_Creator_Flush(creator);
    LiteType_Creator_Done(creator);
    return ret;
}

static int writeRepeatedGlyphFile(const char* path, LT_UINT16 startCode, LT_UINT16 count, LT_Bitmap bitmap, LT_BOOL compress)
{
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    LT_UINT16 i;
    int ret = -1;

    if (!creator)
    {
        return -1;
    }

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, (LT_UINT32)bitmap->bitcount);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, (LT_UINT32)compress);

    data.format = LT_FORMAT_BITMAP;
    data.data = bitmap;
    data.length = LiteType_CalcBitmapBufferSize(bitmap->width, bitmap->height, bitmap->bitcount);

    for (i = 0; i < count; i++)
    {
        if (LiteType_Creator_SaveChar(creator, (LT_UINT16)(startCode + i), &data) != 0)
        {
            LiteType_Creator_Done(creator);
            return -1;
        }
    }

    ret = LiteType_Creator_Flush(creator);
    LiteType_Creator_Done(creator);
    return ret;
}

static int loadGlyphBitmap(const char* path, LT_UINT16 code, LT_INT16 size, LT_INT16 bitcount, LT_Bitmap* outBitmap) {
    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    LTHANDLE layout;
    LT_Bitmap temp = NULL;

    if (!loader) return -1;

    LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
    layout = LiteType_Layout_New(loader, size, bitcount, 0, 0);
    if (!layout) {
        LiteType_Loader_Done(loader);
        return -1;
    }

    int ret = LiteType_Layout_LoadChar(layout, code, &temp);
    if (ret == 0 && temp) {
        LT_UINT32 bufSize = (LT_UINT32)temp->pitch * temp->height;
        *outBitmap = LiteType_Bitmap_New(g_library, temp->width, temp->height, temp->bitcount, NULL);
        if (*outBitmap) {
            memcpy((*outBitmap)->buffer, temp->buffer, bufSize);
            (*outBitmap)->xoffset = temp->xoffset;
            (*outBitmap)->yoffset = temp->yoffset;
            (*outBitmap)->advance = temp->advance;
            (*outBitmap)->fontheight = temp->fontheight;
        } else {
            ret = -1;
        }
    }

    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    return ret;
}

static int compareBitmaps(LT_Bitmap expected, LT_Bitmap actual) {
    if (!expected || !actual) return 0;
    if (expected->width != actual->width) return 0;
    if (expected->height != actual->height) return 0;
    if (expected->pitch != actual->pitch) return 0;
    if (expected->bitcount != actual->bitcount) return 0;
    if (expected->xoffset != actual->xoffset) return 0;
    if (expected->yoffset != actual->yoffset) return 0;
    if (expected->advance != actual->advance) return 0;
    if (expected->fontheight != actual->fontheight) return 0;

    size_t bufSize = (size_t)expected->pitch * expected->height;
    return memcmp(expected->buffer, actual->buffer, bufSize) == 0;
}

/**
 * @brief 获取一对相邻 Unicode 区段的边界码点
 * @param lastCode 当前区段最后一个码点
 * @param nextCode 下一区段第一个码点
 */
static void getAdjacentSectionBoundaryCodes(LT_UINT16* lastCode, LT_UINT16* nextCode) {
    LT_UINT16 sectionMin = 0;
    LT_UINT16 sectionMax = 0;
    LT_UINT16 nextSectionMin = 0;
    LT_UINT16 nextSectionMax = 0;

    TEST_ASSERT_GB(lastCode != NULL);
    TEST_ASSERT_GB(nextCode != NULL);
    if (!lastCode || !nextCode) {
        return;
    }

    UnicodeSection_GetSectionInfo(0, &sectionMin, &sectionMax);
    UnicodeSection_GetSectionInfo(1, &nextSectionMin, &nextSectionMax);
    (void)sectionMin;
    (void)nextSectionMax;

    TEST_ASSERT_GB((LT_UINT16)(sectionMax + 1) == nextSectionMin);
    *lastCode = sectionMax;
    *nextCode = nextSectionMin;
}

void test_gbf_normal_8bit_uncompressed(void) {
    printf("\n[TEST] GBF 8bit uncompressed roundtrip\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(16, 20, 8, 0x1234);
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'A', srcBitmap, LT_FALSE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, (LT_UINT16)L'A', srcBitmap->fontheight, 8, &decodedBitmap) == 0);
    TEST_ASSERT_GB(compareBitmaps(srcBitmap, decodedBitmap) == 1);

    DeleteFileA(path);
    destroyBitmap(&decodedBitmap);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_normal_8bit_compressed(void) {
    printf("\n[TEST] GBF 8bit compressed roundtrip\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(24, 28, 8, 0x5678);
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'B', srcBitmap, LT_TRUE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, (LT_UINT16)L'B', srcBitmap->fontheight, 8, &decodedBitmap) == 0);
    TEST_ASSERT_GB(compareBitmaps(srcBitmap, decodedBitmap) == 1);

    DeleteFileA(path);
    destroyBitmap(&decodedBitmap);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_normal_1bit_uncompressed(void) {
    printf("\n[TEST] GBF 1bit uncompressed roundtrip\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(12, 14, 1, 0xABCD);
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'C', srcBitmap, LT_FALSE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, (LT_UINT16)L'C', srcBitmap->fontheight, 1, &decodedBitmap) == 0);
    TEST_ASSERT_GB(compareBitmaps(srcBitmap, decodedBitmap) == 1);

    DeleteFileA(path);
    destroyBitmap(&decodedBitmap);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_normal_1bit_compressed(void) {
    printf("\n[TEST] GBF 1bit compressed roundtrip\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(18, 22, 1, 0xEF12);
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'D', srcBitmap, LT_TRUE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, (LT_UINT16)L'D', srcBitmap->fontheight, 1, &decodedBitmap) == 0);
    TEST_ASSERT_GB(compareBitmaps(srcBitmap, decodedBitmap) == 1);

    DeleteFileA(path);
    destroyBitmap(&decodedBitmap);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_normal_multi_glyph_no_contamination(void) {
    printf("\n[TEST] GBF multi-glyph no contamination\n");
    LT_Bitmap bitmap1 = createTestBitmapInternal(10, 12, 8, 0x1111);
    LT_Bitmap bitmap2 = createTestBitmapInternal(14, 12, 8, 0x2222);
    LT_Bitmap decoded1 = NULL, decoded2 = NULL;
    char path[MAX_PATH];
    LT_UINT16 codes[2] = {(LT_UINT16)L'X', (LT_UINT16)L'Y'};
    LT_Bitmap bitmaps[2];

    bitmaps[0] = bitmap1;
    bitmaps[1] = bitmap2;

    TEST_ASSERT_GB(bitmap1 != NULL && bitmap2 != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeMultiGlyphFile(path, codes, bitmaps, 2, LT_FALSE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[0], bitmap1->fontheight, 8, &decoded1) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[1], bitmap1->fontheight, 8, &decoded2) == 0);
    TEST_ASSERT_GB(compareBitmaps(bitmap1, decoded1) == 1);
    TEST_ASSERT_GB(compareBitmaps(bitmap2, decoded2) == 1);

    DeleteFileA(path);
    destroyBitmap(&decoded1);
    destroyBitmap(&decoded2);
    LiteType_Bitmap_Done(g_library, bitmap1);
    LiteType_Bitmap_Done(g_library, bitmap2);
}

void test_gbf_large_font_24000_glyphs(void) {
    printf("\n[TEST] GBF large font: 24000 glyphs\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(1, 1, 8, 0xB1B1);
    LT_Bitmap decodedBitmap = NULL;
    LiteBitFileHEADER fileHeader;
    LITEBITINFOHEADER infoHeader;
    LT_BYTE headerBuf[LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE];
    LT_UINT16 startCode = 0x0020;
    LT_UINT16 glyphCount = 24000;
    char path[MAX_PATH];
    FILE* fp;

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeRepeatedGlyphFile(path, startCode, glyphCount, srcBitmap, LT_FALSE) == 0);

    fp = fopen(path, "rb");
    TEST_ASSERT_GB(fp != NULL);
    if (fp)
    {
        TEST_ASSERT_GB(fread(headerBuf, 1, sizeof(headerBuf), fp) == sizeof(headerBuf));
        fclose(fp);
        LBF_FileHeader_Deserialize(&fileHeader, headerBuf);
        LBF_InfoHeader_Deserialize(&infoHeader, headerBuf + LBF_FILEHEADER_SERIALIZED_SIZE);
        TEST_ASSERT_GB(fileHeader.lbfVersion == LBF_FILE_VERSION);
        TEST_ASSERT_GB(infoHeader.ltiCount == glyphCount);
        TEST_ASSERT_GB(infoHeader.ltiOffLiteBits > 0xFFFFu);
    }

    TEST_ASSERT_GB(loadGlyphBitmap(path, (LT_UINT16)(startCode + glyphCount - 1), srcBitmap->fontheight, 8, &decodedBitmap) == 0);
    TEST_ASSERT_GB(compareBitmaps(srcBitmap, decodedBitmap) == 1);

    DeleteFileA(path);
    destroyBitmap(&decodedBitmap);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_boundary_empty_bitmap_rows(void) {
    printf("\n[TEST] GBF boundary: minimal bitmap (rows=1)\n");
    LT_Bitmap srcBitmap = LiteType_Bitmap_New(g_library, 3, 1, 8, NULL);
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'E', srcBitmap, LT_FALSE) == 0);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GB(loader != NULL);
    LiteType_Loader_Done(loader);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_boundary_empty_bitmap_width(void) {
    printf("\n[TEST] GBF boundary: empty bitmap (width=0)\n");
    LT_Bitmap srcBitmap = LiteType_Bitmap_New(g_library, 0, 10, 8, NULL);
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'F', srcBitmap, LT_FALSE) == 0);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GB(loader != NULL);
    LiteType_Loader_Done(loader);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_boundary_1bit_non_aligned_width(void) {
    printf("\n[TEST] GBF boundary: 1bit non-aligned width (13 pixels)\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(13, 7, 1, 0x3333);
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GB(srcBitmap != NULL);
    TEST_ASSERT_GB(srcBitmap->pitch == 2);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'G', srcBitmap, LT_FALSE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, (LT_UINT16)L'G', srcBitmap->fontheight, 1, &decodedBitmap) == 0);
    TEST_ASSERT_GB(compareBitmaps(srcBitmap, decodedBitmap) == 1);

    DeleteFileA(path);
    destroyBitmap(&decodedBitmap);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_boundary_unicode_section_boundary(void) {
    printf("\n[TEST] GBF boundary: Unicode section boundary glyphs\n");
    LT_Bitmap bitmap1 = createTestBitmapInternal(10, 10, 8, 0x4444);
    LT_Bitmap bitmap2 = createTestBitmapInternal(10, 10, 8, 0x5555);
    LT_Bitmap decoded1 = NULL, decoded2 = NULL;
    char path[MAX_PATH];
    LT_UINT16 boundaryLast = 0;
    LT_UINT16 boundaryNext = 0;
    LT_UINT16 codes[2];
    LT_Bitmap bitmaps[2];

    getAdjacentSectionBoundaryCodes(&boundaryLast, &boundaryNext);
    codes[0] = boundaryLast;
    codes[1] = boundaryNext;

    bitmaps[0] = bitmap1;
    bitmaps[1] = bitmap2;

    TEST_ASSERT_GB(bitmap1 != NULL && bitmap2 != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeMultiGlyphFile(path, codes, bitmaps, 2, LT_FALSE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[0], bitmap1->fontheight, 8, &decoded1) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[1], bitmap1->fontheight, 8, &decoded2) == 0);
    TEST_ASSERT_GB(compareBitmaps(bitmap1, decoded1) == 1);
    TEST_ASSERT_GB(compareBitmaps(bitmap2, decoded2) == 1);

    DeleteFileA(path);
    destroyBitmap(&decoded1);
    destroyBitmap(&decoded2);
    LiteType_Bitmap_Done(g_library, bitmap1);
    LiteType_Bitmap_Done(g_library, bitmap2);
}

void test_gbf_boundary_1bit_compressed_multi_glyph_unicode_sections(void) {
    printf("\n[TEST] GBF boundary: 1bit compressed multi-glyph across Unicode sections\n");
    LT_Bitmap bitmap1 = createTestBitmapInternal(13, 15, 1, 0x5151);
    LT_Bitmap bitmap2 = createTestBitmapInternal(17, 15, 1, 0x5252);
    LT_Bitmap bitmap3 = createTestBitmapInternal(9, 15, 1, 0x5353);
    LT_Bitmap decoded1 = NULL;
    LT_Bitmap decoded2 = NULL;
    LT_Bitmap decoded3 = NULL;
    LT_UINT16 boundaryLast = 0;
    LT_UINT16 boundaryNext = 0;
    LT_UINT16 codes[3];
    LT_Bitmap bitmaps[3];
    char path[MAX_PATH];

    TEST_ASSERT_GB(bitmap1 != NULL && bitmap2 != NULL && bitmap3 != NULL);
    TEST_ASSERT_GB(bitmap1->pitch == 2);
    TEST_ASSERT_GB(bitmap2->pitch == 3);
    TEST_ASSERT_GB(bitmap3->pitch == 2);

    getAdjacentSectionBoundaryCodes(&boundaryLast, &boundaryNext);
    codes[0] = boundaryLast;
    codes[1] = boundaryNext;
    codes[2] = (LT_UINT16)(boundaryNext + 1);
    bitmaps[0] = bitmap1;
    bitmaps[1] = bitmap2;
    bitmaps[2] = bitmap3;

    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeMultiGlyphFile(path, codes, bitmaps, 3, LT_TRUE) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[0], bitmap1->fontheight, 1, &decoded1) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[1], bitmap2->fontheight, 1, &decoded2) == 0);
    TEST_ASSERT_GB(loadGlyphBitmap(path, codes[2], bitmap3->fontheight, 1, &decoded3) == 0);
    TEST_ASSERT_GB(compareBitmaps(bitmap1, decoded1) == 1);
    TEST_ASSERT_GB(compareBitmaps(bitmap2, decoded2) == 1);
    TEST_ASSERT_GB(compareBitmaps(bitmap3, decoded3) == 1);

    DeleteFileA(path);
    destroyBitmap(&decoded1);
    destroyBitmap(&decoded2);
    destroyBitmap(&decoded3);
    LiteType_Bitmap_Done(g_library, bitmap1);
    LiteType_Bitmap_Done(g_library, bitmap2);
    LiteType_Bitmap_Done(g_library, bitmap3);
}

void test_gbf_abnormal_truncated_header(void) {
    printf("\n[TEST] GBF abnormal: truncated header\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(10, 10, 8, 0x6666);
    char path[MAX_PATH];
    FILE* fp;
    long fileSize;

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'H', srcBitmap, LT_FALSE) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GB(fp != NULL);
    fseek(fp, 0, SEEK_END);
    fileSize = ftell(fp);
    if (fileSize > 100) {
        _chsize(_fileno(fp), 100);
    }
    fclose(fp);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GB(loader == NULL);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_abnormal_invalid_tag(void) {
    printf("\n[TEST] GBF abnormal: invalid tag\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(10, 10, 8, 0x7777);
    char path[MAX_PATH];
    FILE* fp;

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'I', srcBitmap, LT_FALSE) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GB(fp != NULL);
    fwrite("XXXX", 1, 4, fp);
    fclose(fp);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GB(loader == NULL);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_abnormal_invalid_version(void) {
    printf("\n[TEST] GBF abnormal: invalid version\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(10, 10, 8, 0x8888);
    char path[MAX_PATH];
    FILE* fp;

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'J', srcBitmap, LT_FALSE) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GB(fp != NULL);
    fseek(fp, 3, SEEK_SET);
    fputc(99, fp);
    fclose(fp);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GB(loader == NULL);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_abnormal_truncated_data(void) {
    printf("\n[TEST] GBF abnormal: truncated data section\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(32, 32, 8, 0x9999);
    char path[MAX_PATH];
    FILE* fp;
    long fileSize;

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'K', srcBitmap, LT_FALSE) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GB(fp != NULL);
    fseek(fp, 0, SEEK_END);
    fileSize = ftell(fp);
    if (fileSize > 700) {
        _chsize(_fileno(fp), 700);
    }
    fclose(fp);

    LT_Bitmap decodedBitmap = NULL;
    int ret = loadGlyphBitmap(path, (LT_UINT16)L'K', srcBitmap->fontheight, 8, &decodedBitmap);
    TEST_ASSERT_GB(ret != 0 || decodedBitmap == NULL);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

void test_gbf_abnormal_section_offset_out_of_range(void) {
    printf("\n[TEST] GBF abnormal: section offset out of range\n");
    LT_Bitmap srcBitmap = createTestBitmapInternal(16, 16, 8, 0xA2A2);
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];
    int ret;

    TEST_ASSERT_GB(srcBitmap != NULL);
    buildTempPath("lbf", path, sizeof(path));

    TEST_ASSERT_GB(writeGlyphFile(path, (LT_UINT16)L'L', srcBitmap, LT_FALSE) == 0);
    TEST_ASSERT_GB(corruptSectionOffset(path, (LT_UINT16)L'L', 0x7FFFFFF0u) == 0);

    ret = loadGlyphBitmap(path, (LT_UINT16)L'L', srcBitmap->fontheight, 8, &decodedBitmap);
    TEST_ASSERT_GB(ret != 0 || decodedBitmap == NULL);

    DeleteFileA(path);
    LiteType_Bitmap_Done(g_library, srcBitmap);
}

int main(void) {
    TestTimer timer;

    testResetCounts();
    testTimerStart(&timer);
    printf("=== %s ===\n", TEST_SUITE_NAME);
    g_library = LiteType_Init();
    TEST_ASSERT_GB(g_library != NULL);

    test_gbf_normal_8bit_uncompressed();
    test_gbf_normal_8bit_compressed();
    test_gbf_normal_1bit_uncompressed();
    test_gbf_normal_1bit_compressed();
    test_gbf_normal_multi_glyph_no_contamination();
    test_gbf_large_font_24000_glyphs();

    test_gbf_boundary_empty_bitmap_rows();
    test_gbf_boundary_empty_bitmap_width();
    test_gbf_boundary_1bit_non_aligned_width();
    test_gbf_boundary_unicode_section_boundary();
    test_gbf_boundary_1bit_compressed_multi_glyph_unicode_sections();

    test_gbf_abnormal_truncated_header();
    test_gbf_abnormal_invalid_tag();
    test_gbf_abnormal_invalid_version();
    test_gbf_abnormal_truncated_data();
    test_gbf_abnormal_section_offset_out_of_range();

    printTestSummaryTimed(TEST_SUITE_NAME, &timer);
    LiteType_Done(g_library);
    return g_nFailed > 0 ? 1 : 0;
}
