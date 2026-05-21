#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include <windows.h>
#include "LiteType.h"
#include "LiteType_Def.h"
#include "LiteVecFile.h"
#include "test_utils.h"

static const char* TEST_SUITE_NAME = "GVF Pipeline Tests";

static LTHANDLE g_library = NULL;

#define TEST_ASSERT_GV TEST_ASSERT

/**
 * @brief 释放测试中申请的轮廓对象，并将指针清空
 * @param outline 轮廓指针地址
 */
static void destroyOutline(LT_Outline* outline) {
    if (outline && *outline) {
        LiteType_Outline_Done(g_library, *outline);
        *outline = NULL;
    }
}

/**
 * @brief 将轮廓归一化为 GVF 参考高度下的字节表示
 * @param outline 源轮廓
 * @param buf 输出缓冲区
 * @param bufSize 缓冲区大小
 * @return 写入字节数，失败返回 0
 */
static LT_UINT32 normalizeOutlineToGVFBytes(LT_Outline outline, LT_BYTE* buf, LT_UINT32 bufSize) {
    LVF_Outline normalized = NULL;
    LVF_MetricRec metric;
    LT_UINT32 needSize;
    LT_UINT32 written;

    if (!outline || !buf || outline->fontheight <= 0) {
        return 0;
    }

    normalized = LiteVec_Outline_New(g_library, outline->n_contours, outline->n_points);
    if (!normalized) {
        return 0;
    }

    if (LiteVec_Outline_NewByLT(g_library, outline, outline->fontheight, normalized, &metric) != 0) {
        LiteVec_Outline_Done(g_library, normalized);
        return 0;
    }

    needSize = LiteVec_Outline_GetSizeEx(normalized->n_contours, normalized->n_points);
    if (bufSize < needSize) {
        LiteVec_Outline_Done(g_library, normalized);
        return 0;
    }

    written = LVF_Outline_Serialize(normalized, buf);
    LiteVec_Outline_Done(g_library, normalized);
    return written;
}

static void buildTempPath(const char* ext, char* outPath, size_t outPathLen) {
    TEST_ASSERT(testBuildTempPath("gvf_pipeline", ext, outPath, outPathLen) == 0);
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

    fieldPos = (long)LVF_FILEHEADER_SERIALIZED_SIZE + 28L + (long)sectionIndex * 4L;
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

static LT_Outline createLTOutline(LT_UINT16 n_contours, LT_UINT16 n_points, int seed) {
    LT_Outline outline = LiteType_Outline_New(g_library, n_contours, n_points);
    if (!outline) return NULL;

    outline->width = 20 << 6;
    outline->height = 18 << 6;
    outline->xoffset = -2 << 6;
    outline->yoffset = 3 << 6;
    outline->advance = 21 << 6;
    outline->fontheight = LVF_REF_HEIGHT << 6;

    uint32_t rng = (uint32_t)seed;
    for (int i = 0; i < n_points; i++) {
        rng = rng * 1103515245 + 12345;
        outline->points[i].x = (LT_INT16)((rng % 256) - 128) << 6;
        rng = rng * 1103515245 + 12345;
        outline->points[i].y = (LT_INT16)((rng % 256) - 128) << 6;
        outline->tags[i] = (LT_BYTE)(rng % 4);
    }

    int points_per_contour = n_points / n_contours;
    int extra_points = n_points % n_contours;
    int pos = 0;
    for (int i = 0; i < n_contours; i++) {
        pos += points_per_contour;
        if (i < extra_points) pos++;
        outline->contours[i] = (LT_INT16)(pos - 1);
    }

    return outline;
}

static LT_Outline createExtremeOutline(int seed) {
    LT_Outline outline = LiteType_Outline_New(g_library, 1, 4);
    if (!outline) return NULL;

    outline->width = 20 << 6;
    outline->height = 18 << 6;
    outline->xoffset = -2 << 6;
    outline->yoffset = 3 << 6;
    outline->advance = 21 << 6;
    outline->fontheight = LVF_REF_HEIGHT << 6;
    outline->contours[0] = 3;

    outline->points[0].x = INT16_MIN;
    outline->points[0].y = INT16_MIN;
    outline->tags[0] = 1;
    outline->points[1].x = INT16_MAX;
    outline->points[1].y = INT16_MIN;
    outline->tags[1] = 1;
    outline->points[2].x = INT16_MAX;
    outline->points[2].y = INT16_MAX;
    outline->tags[2] = 1;
    outline->points[3].x = INT16_MIN;
    outline->points[3].y = INT16_MAX;
    outline->tags[3] = 1;

    return outline;
}

static int writeGlyphFile(const char* path, LT_UINT16 code, LT_Outline outline) {
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    int ret = -1;

    if (!creator) return -1;

    data.format = LT_FORMAT_OUTLINE;
    data.data = outline;
    data.length = 0;

    if (LiteType_Creator_SaveChar(creator, code, &data) == 0) {
        ret = LiteType_Creator_Flush(creator);
    }

    LiteType_Creator_Done(creator);
    return ret;
}

static int writeMultiGlyphFile(const char* path, LT_UINT16* codes, LT_Outline* outlines, int count) {
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    int ret = -1;

    if (!creator) return -1;

    data.format = LT_FORMAT_OUTLINE;
    data.length = 0;

    for (int i = 0; i < count; i++) {
        data.data = outlines[i];
        if (LiteType_Creator_SaveChar(creator, codes[i], &data) != 0) {
            LiteType_Creator_Done(creator);
            return -1;
        }
    }

    ret = LiteType_Creator_Flush(creator);
    LiteType_Creator_Done(creator);
    return ret;
}

static int writeRepeatedGlyphFile(const char* path, LT_UINT16 startCode, LT_UINT16 count, LT_Outline outline) {
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    LT_UINT16 i;
    int ret = -1;

    if (!creator) return -1;

    data.format = LT_FORMAT_OUTLINE;
    data.data = outline;
    data.length = 0;

    for (i = 0; i < count; i++) {
        if (LiteType_Creator_SaveChar(creator, (LT_UINT16)(startCode + i), &data) != 0) {
            LiteType_Creator_Done(creator);
            return -1;
        }
    }

    ret = LiteType_Creator_Flush(creator);
    LiteType_Creator_Done(creator);
    return ret;
}

static int loadGlyphOutline(const char* path, LT_UINT16 code, LT_INT16 size, LT_Outline* outOutline) {
    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    LTHANDLE layout;
    LT_DataRec data;
    int ret = -1;

    if (!loader) return -1;

    LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
    layout = LiteType_Layout_New(loader, size, 8, 1, 0);
    if (!layout) {
        LiteType_Loader_Done(loader);
        return -1;
    }

    LT_MEMSET(&data, 0, sizeof(data));
    ret = LiteType_Decoder_Decode(((LT_Layout)layout)->ltDecoder, code, &data);
    if (ret == 0 && data.format == LT_FORMAT_OUTLINE && data.data) {
        *outOutline = LiteType_Outline_Clone(g_library, (LT_Outline)data.data);
        if (!*outOutline) {
            ret = -1;
        }
    } else {
        ret = -1;
    }

    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    return ret;
}

static int compareOutlines(LT_Outline expected, LT_Outline actual, int isExtreme) {
    if (!expected || !actual) { printf("DBG: null outline\n"); return 0; }
    if (expected->n_contours != actual->n_contours) { printf("DBG: n_contours %d != %d\n", expected->n_contours, actual->n_contours); return 0; }
    if (expected->n_points != actual->n_points) { printf("DBG: n_points %d != %d\n", expected->n_points, actual->n_points); return 0; }
    if (expected->width != actual->width) { printf("DBG: width %d != %d\n", expected->width, actual->width); return 0; }
    if (expected->height != actual->height) { printf("DBG: height %d != %d\n", expected->height, actual->height); return 0; }
    if (expected->xoffset != actual->xoffset) { printf("DBG: xoffset %d != %d\n", expected->xoffset, actual->xoffset); return 0; }
    if (expected->yoffset != actual->yoffset) { printf("DBG: yoffset %d != %d\n", expected->yoffset, actual->yoffset); return 0; }
    if (expected->advance != actual->advance) { printf("DBG: advance %d != %d\n", expected->advance, actual->advance); return 0; }
    if (expected->fontheight != actual->fontheight) { printf("DBG: fontheight %d != %d\n", expected->fontheight, actual->fontheight); return 0; }

    for (int i = 0; i < expected->n_contours; i++) {
        if (expected->contours[i] != actual->contours[i]) { printf("DBG: contours[%d] %d != %d\n", i, expected->contours[i], actual->contours[i]); return 0; }
    }

    for (int i = 0; i < expected->n_points; i++) {
        if (expected->tags[i] != actual->tags[i]) { printf("DBG: tags[%d] %d != %d\n", i, expected->tags[i], actual->tags[i]); return 0; }
        
        if (isExtreme) continue;

        int dx = abs(expected->points[i].x - actual->points[i].x);
        int dy = abs(expected->points[i].y - actual->points[i].y);
        if (dx > 64 || dy > 64) { printf("DBG: point[%d] expected(%d,%d) actual(%d,%d) diff(%d,%d)\n", i, expected->points[i].x, expected->points[i].y, actual->points[i].x, actual->points[i].y, dx, dy); return 0; }
    }

    return 1;
}

/**
 * @brief 获取相邻 Unicode 区段的交界码点
 * @param lastCode 当前区段最后一个码点
 * @param nextCode 下一区段第一个码点
 */
static void getAdjacentSectionBoundaryCodes(LT_UINT16* lastCode, LT_UINT16* nextCode) {
    LT_UINT16 sectionMin = 0;
    LT_UINT16 sectionMax = 0;
    LT_UINT16 nextSectionMin = 0;
    LT_UINT16 nextSectionMax = 0;

    TEST_ASSERT_GV(lastCode != NULL);
    TEST_ASSERT_GV(nextCode != NULL);
    if (!lastCode || !nextCode) {
        return;
    }

    UnicodeSection_GetSectionInfo(0, &sectionMin, &sectionMax);
    UnicodeSection_GetSectionInfo(1, &nextSectionMin, &nextSectionMax);
    (void)sectionMin;
    (void)nextSectionMax;

    TEST_ASSERT_GV((LT_UINT16)(sectionMax + 1) == nextSectionMin);
    *lastCode = sectionMax;
    *nextCode = nextSectionMin;
}

/**
 * @brief 校验按目标字号缩放后的轮廓语义
 * @param source 源轮廓
 * @param actual 解码后的轮廓
 * @param decodeHeight 目标字号（像素）
 * @return 1 一致，0 不一致
 */
static int compareScaledOutline(LT_Outline source, LT_Outline actual, LT_INT16 decodeHeight) {
    LT_BYTE normalizedSource[2048];
    LT_BYTE normalizedActual[2048];
    LT_UINT32 normalizedSourceSize;
    LT_UINT32 normalizedActualSize;
    LT_INT32 sourceFontPixels;
    LT_INT32 expectedWidth;
    LT_INT32 expectedHeight;
    LT_INT32 expectedXOffset;
    LT_INT32 expectedYOffset;
    LT_INT32 expectedAdvance;
    int i;

    if (!source || !actual || decodeHeight <= 0) {
        return 0;
    }

    if (source->n_contours != actual->n_contours || source->n_points != actual->n_points) {
        return 0;
    }

    for (i = 0; i < source->n_contours; i++) {
        if (source->contours[i] != actual->contours[i]) {
            return 0;
        }
    }

    for (i = 0; i < source->n_points; i++) {
        if (source->tags[i] != actual->tags[i]) {
            return 0;
        }
    }

    normalizedSourceSize = normalizeOutlineToGVFBytes(source, normalizedSource, sizeof(normalizedSource));
    normalizedActualSize = normalizeOutlineToGVFBytes(actual, normalizedActual, sizeof(normalizedActual));
    if (normalizedSourceSize == 0 || normalizedActualSize == 0) {
        return 0;
    }

    if (normalizedSourceSize != normalizedActualSize) {
        return 0;
    }

    if (memcmp(normalizedSource, normalizedActual, normalizedSourceSize) != 0) {
        return 0;
    }

    sourceFontPixels = source->fontheight >> 6;
    if (sourceFontPixels <= 0) {
        return 0;
    }

    expectedWidth = ((LT_INT32)source->width * decodeHeight) / sourceFontPixels;
    expectedHeight = ((LT_INT32)source->height * decodeHeight) / sourceFontPixels;
    expectedXOffset = ((LT_INT32)source->xoffset * decodeHeight) / sourceFontPixels;
    expectedYOffset = ((LT_INT32)source->yoffset * decodeHeight) / sourceFontPixels;
    expectedAdvance = ((LT_INT32)source->advance * decodeHeight) / sourceFontPixels;

    if (abs((int)(actual->width - expectedWidth)) > 64) return 0;
    if (abs((int)(actual->height - expectedHeight)) > 64) return 0;
    if (abs((int)(actual->xoffset - expectedXOffset)) > 64) return 0;
    if (abs((int)(actual->yoffset - expectedYOffset)) > 64) return 0;
    if (abs((int)(actual->advance - expectedAdvance)) > 64) return 0;
    if (actual->fontheight != (decodeHeight << 6)) return 0;

    return 1;
}

/**
 * @brief 校验多字号解码后的用户可见行为
 * @param source 源轮廓
 * @param actual 解码轮廓
 * @param decodeHeight 目标字号
 * @return 1 一致，0 不一致
 */
static int compareScaledMetricsAndStructure(LT_Outline source, LT_Outline actual, LT_INT16 decodeHeight) {
    LVF_Outline normalized = NULL;
    LVF_MetricRec normalizedMetric;
    LT_INT16 expectedFontHeight;
    LT_INT32 expectedWidth;
    LT_INT32 expectedHeight;
    LT_INT32 expectedXOffset;
    LT_INT32 expectedYOffset;
    LT_INT32 expectedAdvance;
    int i;

    if (!source || !actual || decodeHeight <= 0) {
        return 0;
    }

    if (source->n_contours != actual->n_contours || source->n_points != actual->n_points) {
        return 0;
    }

    for (i = 0; i < source->n_contours; i++) {
        if (source->contours[i] != actual->contours[i]) {
            return 0;
        }
    }

    for (i = 0; i < source->n_points; i++) {
        if (source->tags[i] != actual->tags[i]) {
            return 0;
        }
    }

    normalized = LiteVec_Outline_New(g_library, source->n_contours, source->n_points);
    if (!normalized) {
        return 0;
    }

    if (LiteVec_Outline_NewByLT(g_library, source, source->fontheight, normalized, &normalizedMetric) != 0) {
        LiteVec_Outline_Done(g_library, normalized);
        return 0;
    }

    expectedWidth = ((LT_INT32)normalizedMetric.width * decodeHeight) << 6;
    expectedWidth /= LVF_REF_HEIGHT;
    expectedHeight = ((LT_INT32)normalizedMetric.height * decodeHeight) << 6;
    expectedHeight /= LVF_REF_HEIGHT;
    expectedXOffset = ((LT_INT32)normalizedMetric.xoffset * decodeHeight) << 6;
    expectedXOffset /= LVF_REF_HEIGHT;
    expectedYOffset = ((LT_INT32)normalizedMetric.yoffset * decodeHeight) << 6;
    expectedYOffset /= LVF_REF_HEIGHT;
    expectedAdvance = ((LT_INT32)normalizedMetric.advance * decodeHeight) << 6;
    expectedAdvance /= LVF_REF_HEIGHT;
    expectedFontHeight = (LT_INT16)(decodeHeight << 6);

    if (abs((int)(actual->width - expectedWidth)) > 64) { LiteVec_Outline_Done(g_library, normalized); return 0; }
    if (abs((int)(actual->height - expectedHeight)) > 64) { LiteVec_Outline_Done(g_library, normalized); return 0; }
    if (abs((int)(actual->xoffset - expectedXOffset)) > 64) { LiteVec_Outline_Done(g_library, normalized); return 0; }
    if (abs((int)(actual->yoffset - expectedYOffset)) > 64) { LiteVec_Outline_Done(g_library, normalized); return 0; }
    if (abs((int)(actual->advance - expectedAdvance)) > 64) { LiteVec_Outline_Done(g_library, normalized); return 0; }
    if (actual->fontheight != expectedFontHeight) { LiteVec_Outline_Done(g_library, normalized); return 0; }

    LiteVec_Outline_Done(g_library, normalized);
    return 1;
}

void test_gvf_normal_single_contour(void) {
    printf("\n[TEST] GVF single contour roundtrip\n");
    LT_Outline srcOutline = createLTOutline(1, 4, 0x1234);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'A', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'A', srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(compareOutlines(srcOutline, decodedOutline, 0) == 1);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_normal_multi_contour(void) {
    printf("\n[TEST] GVF multi contour roundtrip\n");
    LT_Outline srcOutline = createLTOutline(3, 12, 0x5678);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'B', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'B', srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(compareOutlines(srcOutline, decodedOutline, 0) == 1);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_normal_multi_glyph_no_contamination(void) {
    printf("\n[TEST] GVF multi-glyph no contamination\n");
    LT_Outline outline1 = createLTOutline(1, 4, 0x1111);
    LT_Outline outline2 = createLTOutline(2, 8, 0x2222);
    LT_Outline outline3 = createLTOutline(1, 6, 0x3333);
    LT_Outline decoded1 = NULL;
    LT_Outline decoded2 = NULL;
    LT_Outline decoded3 = NULL;
    char path[MAX_PATH];
    LT_UINT16 codes[3] = {(LT_UINT16)L'X', (LT_UINT16)L'Y', (LT_UINT16)L'Z'};
    LT_Outline outlines[3];

    outlines[0] = outline1;
    outlines[1] = outline2;
    outlines[2] = outline3;
    outline2->fontheight = outline1->fontheight;
    outline3->fontheight = outline1->fontheight;

    TEST_ASSERT_GV(outline1 != NULL && outline2 != NULL && outline3 != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeMultiGlyphFile(path, codes, outlines, 3) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, codes[0], outline1->fontheight >> 6, &decoded1) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, codes[1], outline1->fontheight >> 6, &decoded2) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, codes[2], outline1->fontheight >> 6, &decoded3) == 0);
    TEST_ASSERT_GV(compareOutlines(outline1, decoded1, 0) == 1);
    TEST_ASSERT_GV(compareOutlines(outline2, decoded2, 0) == 1);
    TEST_ASSERT_GV(compareOutlines(outline3, decoded3, 0) == 1);

    DeleteFileA(path);
    destroyOutline(&decoded1);
    destroyOutline(&decoded2);
    destroyOutline(&decoded3);
    LiteType_Outline_Done(g_library, outline1);
    LiteType_Outline_Done(g_library, outline2);
    LiteType_Outline_Done(g_library, outline3);
}

void test_gvf_large_font_24000_glyphs(void) {
    printf("\n[TEST] GVF large font: 24000 glyphs\n");
    LT_Outline srcOutline = createLTOutline(1, 4, 0xB2B2);
    LT_Outline decodedOutline = NULL;
    LiteVecFileHEADER fileHeader;
    LiteVecINFOHEADER infoHeader;
    LT_BYTE headerBuf[LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE];
    LT_UINT16 startCode = 0x0020;
    LT_UINT16 glyphCount = 24000;
    char path[MAX_PATH];
    FILE* fp;

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeRepeatedGlyphFile(path, startCode, glyphCount, srcOutline) == 0);

    fp = fopen(path, "rb");
    TEST_ASSERT_GV(fp != NULL);
    if (fp) {
        TEST_ASSERT_GV(fread(headerBuf, 1, sizeof(headerBuf), fp) == sizeof(headerBuf));
        fclose(fp);
        LVF_FileHeader_Deserialize(&fileHeader, headerBuf);
        LVF_InfoHeader_Deserialize(&infoHeader, headerBuf + LVF_FILEHEADER_SERIALIZED_SIZE);
        TEST_ASSERT_GV(fileHeader.lvfVersion == LVF_FILE_VERSION);
        TEST_ASSERT_GV(infoHeader.ltiCount == glyphCount);
        TEST_ASSERT_GV(infoHeader.ltiOffLiteBits > 0xFFFFu);
    }

    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)(startCode + glyphCount - 1), srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(compareOutlines(srcOutline, decodedOutline, 0) == 1);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_normal_repeat_stability(void) {
    printf("\n[TEST] GVF repeat encode-decode stability\n");
    LT_Outline srcOutline = createLTOutline(2, 8, 0xABCD);
    LT_Outline decoded1 = NULL, decoded2 = NULL, decoded3 = NULL;
    char path1[MAX_PATH], path2[MAX_PATH], path3[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path1, sizeof(path1));
    buildTempPath("lvf", path2, sizeof(path2));
    buildTempPath("lvf", path3, sizeof(path3));

    TEST_ASSERT_GV(writeGlyphFile(path1, (LT_UINT16)L'C', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path1, (LT_UINT16)L'C', srcOutline->fontheight >> 6, &decoded1) == 0);

    TEST_ASSERT_GV(writeGlyphFile(path2, (LT_UINT16)L'C', decoded1) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path2, (LT_UINT16)L'C', srcOutline->fontheight >> 6, &decoded2) == 0);

    TEST_ASSERT_GV(writeGlyphFile(path3, (LT_UINT16)L'C', decoded2) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path3, (LT_UINT16)L'C', srcOutline->fontheight >> 6, &decoded3) == 0);

    TEST_ASSERT_GV(compareOutlines(srcOutline, decoded3, 0) == 1);

    DeleteFileA(path1);
    DeleteFileA(path2);
    DeleteFileA(path3);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_empty_contours(void) {
    printf("\n[TEST] GVF boundary: empty outline (n_contours=0)\n");
    LT_Outline srcOutline = LiteType_Outline_New(g_library, 0, 0);
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    srcOutline->fontheight = LVF_REF_HEIGHT << 6;
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'D', srcOutline) == 0);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GV(loader != NULL);
    LiteType_Loader_Done(loader);

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_empty_points(void) {
    printf("\n[TEST] GVF boundary: empty outline (n_points=0)\n");
    LT_Outline srcOutline = LiteType_Outline_New(g_library, 1, 0);
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    srcOutline->fontheight = LVF_REF_HEIGHT << 6;
    srcOutline->contours[0] = 0;
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'E', srcOutline) == 0);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GV(loader != NULL);
    LiteType_Loader_Done(loader);

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_max_contours(void) {
    printf("\n[TEST] GVF boundary: max contours (63)\n");
    LT_Outline srcOutline = createLTOutline(63, 128, 0xEEEE);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'F', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'F', srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(compareOutlines(srcOutline, decodedOutline, 1) == 1);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_max_points(void) {
    printf("\n[TEST] GVF boundary: max points (511)\n");
    LT_Outline srcOutline = LiteType_Outline_New(g_library, 1, 511);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    srcOutline->width = 20 << 6;
    srcOutline->height = 18 << 6;
    srcOutline->xoffset = -2 << 6;
    srcOutline->yoffset = 3 << 6;
    srcOutline->advance = 21 << 6;
    srcOutline->fontheight = LVF_REF_HEIGHT << 6;
    srcOutline->contours[0] = 510;

    uint32_t rng = 0xFFFF;
    for (int i = 0; i < 511; i++) {
        rng = rng * 1103515245 + 12345;
        srcOutline->points[i].x = (LT_INT16)((rng % 256) - 128) << 6;
        rng = rng * 1103515245 + 12345;
        srcOutline->points[i].y = (LT_INT16)((rng % 256) - 128) << 6;
        srcOutline->tags[i] = (LT_BYTE)(rng % 4);
    }

    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'G', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'G', srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(decodedOutline->n_points == 511);
    TEST_ASSERT_GV(decodedOutline->n_contours == 1);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_extreme_coordinates(void) {
    printf("\n[TEST] GVF boundary: extreme coordinates (INT16_MIN/MAX)\n");
    LT_Outline srcOutline = createExtremeOutline(0x1234);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'H', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'H', srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(decodedOutline->n_points == 4);
    TEST_ASSERT_GV(decodedOutline->n_contours == 1);
    TEST_ASSERT_GV(decodedOutline->contours[0] == 3);
    TEST_ASSERT_GV(decodedOutline->fontheight == srcOutline->fontheight);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_single_point(void) {
    printf("\n[TEST] GVF boundary: single point outline\n");
    LT_Outline srcOutline = LiteType_Outline_New(g_library, 1, 1);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];

    TEST_ASSERT_GV(srcOutline != NULL);
    srcOutline->width = 20 << 6;
    srcOutline->height = 18 << 6;
    srcOutline->xoffset = -2 << 6;
    srcOutline->yoffset = 3 << 6;
    srcOutline->advance = 21 << 6;
    srcOutline->fontheight = LVF_REF_HEIGHT << 6;
    srcOutline->contours[0] = 0;
    srcOutline->points[0].x = 100 << 6;
    srcOutline->points[0].y = 100 << 6;
    srcOutline->tags[0] = 1;

    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'I', srcOutline) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'I', srcOutline->fontheight >> 6, &decodedOutline) == 0);
    TEST_ASSERT_GV(compareOutlines(srcOutline, decodedOutline, 0) == 1);

    DeleteFileA(path);
    destroyOutline(&decodedOutline);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_boundary_unicode_section_boundary(void) {
    printf("\n[TEST] GVF boundary: Unicode section boundary glyphs\n");
    LT_Outline outline1 = createLTOutline(1, 4, 0x4444);
    LT_Outline outline2 = createLTOutline(2, 6, 0x5555);
    LT_Outline decoded1 = NULL, decoded2 = NULL;
    char path[MAX_PATH];
    LT_UINT16 boundaryLast = 0;
    LT_UINT16 boundaryNext = 0;
    LT_UINT16 codes[2];
    LT_Outline outlines[2];

    getAdjacentSectionBoundaryCodes(&boundaryLast, &boundaryNext);
    codes[0] = boundaryLast;
    codes[1] = boundaryNext;
    outlines[0] = outline1;
    outlines[1] = outline2;
    outline2->fontheight = outline1->fontheight;

    TEST_ASSERT_GV(outline1 != NULL && outline2 != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeMultiGlyphFile(path, codes, outlines, 2) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, codes[0], outline1->fontheight >> 6, &decoded1) == 0);
    TEST_ASSERT_GV(loadGlyphOutline(path, codes[1], outline1->fontheight >> 6, &decoded2) == 0);
    TEST_ASSERT_GV(compareOutlines(outline1, decoded1, 0) == 1);
    TEST_ASSERT_GV(compareOutlines(outline2, decoded2, 0) == 1);

    DeleteFileA(path);
    destroyOutline(&decoded1);
    destroyOutline(&decoded2);
    LiteType_Outline_Done(g_library, outline1);
    LiteType_Outline_Done(g_library, outline2);
}

void test_gvf_abnormal_truncated_header(void) {
    printf("\n[TEST] GVF abnormal: truncated header\n");
    LT_Outline srcOutline = createLTOutline(1, 4, 0x6666);
    char path[MAX_PATH];
    FILE* fp;
    long fileSize;

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'J', srcOutline) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GV(fp != NULL);
    fseek(fp, 0, SEEK_END);
    fileSize = ftell(fp);
    if (fileSize > 100) {
        _chsize(_fileno(fp), 100);
    }
    fclose(fp);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    if (loader != NULL) {
        LT_DataRec data;
        LT_MEMSET(&data, 0, sizeof(data));
        LTHANDLE layout = LiteType_Layout_New(loader, 60, 8, 1, 0);
        if (layout) {
            int r = LiteType_Decoder_Decode(((LT_Layout)layout)->ltDecoder, (LT_UINT16)L'J', &data);
            TEST_ASSERT_GV(r != 0);
            LiteType_Layout_Done(layout);
        }
        LiteType_Loader_Done(loader);
    }

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_abnormal_invalid_tag(void) {
    printf("\n[TEST] GVF abnormal: invalid tag\n");
    LT_Outline srcOutline = createLTOutline(1, 4, 0x7777);
    char path[MAX_PATH];
    FILE* fp;

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'K', srcOutline) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GV(fp != NULL);
    fwrite("XXXX", 1, 4, fp);
    fclose(fp);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    TEST_ASSERT_GV(loader == NULL);

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_abnormal_invalid_version(void) {
    printf("\n[TEST] GVF abnormal: invalid version\n");
    LT_Outline srcOutline = createLTOutline(1, 4, 0x8888);
    char path[MAX_PATH];
    FILE* fp;

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'L', srcOutline) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GV(fp != NULL);
    fseek(fp, 3, SEEK_SET);
    fputc(99, fp);
    fclose(fp);

    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    if (loader != NULL) {
        LT_DataRec data;
        LT_MEMSET(&data, 0, sizeof(data));
        LTHANDLE layout = LiteType_Layout_New(loader, 60, 8, 1, 0);
        if (layout) {
            int r = LiteType_Decoder_Decode(((LT_Layout)layout)->ltDecoder, (LT_UINT16)L'L', &data);
            TEST_ASSERT_GV(r != 0);
            LiteType_Layout_Done(layout);
        }
        LiteType_Loader_Done(loader);
    }

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_abnormal_truncated_data(void)
{
    printf("\n[TEST] GVF abnormal: truncated data section\n");
    LT_Outline srcOutline = createLTOutline(4, 16, 0x9999);
    char path[MAX_PATH];
    FILE* fp;
    long fileSize;

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'M', srcOutline) == 0);

    fp = fopen(path, "r+b");
    TEST_ASSERT_GV(fp != NULL);
    fseek(fp, 0, SEEK_END);
    fileSize = ftell(fp);
    if (fileSize > 200)
    {
        _chsize(_fileno(fp), 200);
    }
    fclose(fp);

    LT_Outline decodedOutline = NULL;
    int ret = loadGlyphOutline(path, (LT_UINT16)L'M', srcOutline->fontheight >> 6, &decodedOutline);
    TEST_ASSERT_GV(ret != 0 || decodedOutline == NULL);

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

void test_gvf_abnormal_section_offset_out_of_range(void)
{
    printf("\n[TEST] GVF abnormal: section offset out of range\n");
    LT_Outline srcOutline = createLTOutline(2, 8, 0xA1A1);
    LT_Outline decodedOutline = NULL;
    char path[MAX_PATH];
    int ret;

    TEST_ASSERT_GV(srcOutline != NULL);
    buildTempPath("lvf", path, sizeof(path));

    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'N', srcOutline) == 0);
    TEST_ASSERT_GV(corruptSectionOffset(path, (LT_UINT16)L'N', 0x7FFFFFF0u) == 0);

    ret = loadGlyphOutline(path, (LT_UINT16)L'N', srcOutline->fontheight >> 6, &decodedOutline);
    TEST_ASSERT_GV(ret != 0 || decodedOutline == NULL);

    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline);
}

static LT_Outline createLTOutlineWithHeight(LT_UINT16 n_contours, LT_UINT16 n_points, int seed, LT_INT16 fontHeight)
{
    LT_Outline outline = createLTOutline(n_contours, n_points, seed);
    if (outline)
    {
        outline->fontheight = fontHeight << 6;
    }
    return outline;
}

void test_gvf_multiple_encode_heights(void)
{
    printf("\n[TEST] GVF multiple encode heights: 24,48,60,72,96,120\n");
    LT_INT16 heights[] = {24, 48, 60, 72, 96, 120};
    int numHeights = sizeof(heights) / sizeof(heights[0]);
    
    for (int h = 0; h < numHeights; h++)
    {
        LT_INT16 encodeHeight = heights[h];
        LT_Outline srcOutline = createLTOutlineWithHeight(2, 8, 0xAABB + h, encodeHeight);
        LT_Outline decodedOutline = NULL;
        char path[MAX_PATH];
        
        printf("  Testing encode height: %d\n", encodeHeight);
        TEST_ASSERT_GV(srcOutline != NULL);
        buildTempPath("lvf", path, sizeof(path));
        
        TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)(L'A' + h), srcOutline) == 0);
        TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)(L'A' + h), LVF_REF_HEIGHT, &decodedOutline) == 0);
        TEST_ASSERT_GV(decodedOutline != NULL);
        TEST_ASSERT_GV(compareScaledOutline(srcOutline, decodedOutline, LVF_REF_HEIGHT) == 1);
        
        DeleteFileA(path);
        destroyOutline(&decodedOutline);
        LiteType_Outline_Done(g_library, srcOutline);
    }
}

void test_gvf_multiple_decode_heights(void)
{
    printf("\n[TEST] GVF multiple decode heights: 12,24,48,60,72,96,120\n");
    LT_Outline srcOutline60 = createLTOutline(2, 8, 0xCCDD);
    char path[MAX_PATH];
    
    TEST_ASSERT_GV(srcOutline60 != NULL);
    buildTempPath("lvf", path, sizeof(path));
    TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)L'X', srcOutline60) == 0);
    
    LT_INT16 decodeHeights[] = {12, 24, 48, 60, 72, 96, 120};
    int numDecodeHeights = sizeof(decodeHeights) / sizeof(decodeHeights[0]);
    
    for (int h = 0; h < numDecodeHeights; h++)
    {
        LT_INT16 decodeHeight = decodeHeights[h];
        LT_Outline decodedOutline = NULL;
        
        printf("  Testing decode height: %d\n", decodeHeight);
        TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)L'X', decodeHeight, &decodedOutline) == 0);
        TEST_ASSERT_GV(decodedOutline != NULL);
        TEST_ASSERT_GV(compareScaledMetricsAndStructure(srcOutline60, decodedOutline, decodeHeight) == 1);
        
        destroyOutline(&decodedOutline);
    }
    
    DeleteFileA(path);
    LiteType_Outline_Done(g_library, srcOutline60);
}

void test_gvf_roundtrip_mixed_heights(void)
{
    printf("\n[TEST] GVF roundtrip mixed encode/decode heights\n");
    LT_INT16 encodeHeights[] = {24, 72, 120};
    LT_INT16 decodeHeights[] = {48, 60, 96};
    int numPairs = 3;
    
    for (int i = 0; i < numPairs; i++)
    {
        LT_INT16 encodeH = encodeHeights[i];
        LT_INT16 decodeH = decodeHeights[i];
        LT_Outline srcOutline = createLTOutlineWithHeight(3, 12, 0xEEFF + i, encodeH);
        LT_Outline decodedOutline = NULL;
        char path[MAX_PATH];
        
        printf("  Testing encode=%d -> decode=%d\n", encodeH, decodeH);
        TEST_ASSERT_GV(srcOutline != NULL);
        buildTempPath("lvf", path, sizeof(path));
        
        TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)(L'0' + i), srcOutline) == 0);
        TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)(L'0' + i), decodeH, &decodedOutline) == 0);
        TEST_ASSERT_GV(decodedOutline != NULL);
        TEST_ASSERT_GV(compareScaledMetricsAndStructure(srcOutline, decodedOutline, decodeH) == 1);
        
        DeleteFileA(path);
        destroyOutline(&decodedOutline);
        LiteType_Outline_Done(g_library, srcOutline);
    }
}

void test_gvf_boundary_extreme_heights(void)
{
    printf("\n[TEST] GVF boundary extreme heights: 8,10,256,512\n");
    LT_INT16 extremeHeights[] = {8, 10, 256, 512};
    int numExtremes = sizeof(extremeHeights) / sizeof(extremeHeights[0]);
    
    for (int h = 0; h < numExtremes; h++)
    {
        LT_INT16 testHeight = extremeHeights[h];
        LT_Outline srcOutline = createLTOutlineWithHeight(2, 8, 0x1122 + h, LVF_REF_HEIGHT);
        LT_Outline decodedOutline = NULL;
        char path[MAX_PATH];
        
        printf("  Testing extreme height: %d\n", testHeight);
        TEST_ASSERT_GV(srcOutline != NULL);
        buildTempPath("lvf", path, sizeof(path));
        
        TEST_ASSERT_GV(writeGlyphFile(path, (LT_UINT16)(L'@' + h), srcOutline) == 0);
        TEST_ASSERT_GV(loadGlyphOutline(path, (LT_UINT16)(L'@' + h), testHeight, &decodedOutline) == 0);
        TEST_ASSERT_GV(decodedOutline != NULL);
        TEST_ASSERT_GV(compareScaledMetricsAndStructure(srcOutline, decodedOutline, testHeight) == 1);
        
        DeleteFileA(path);
        destroyOutline(&decodedOutline);
        LiteType_Outline_Done(g_library, srcOutline);
    }
}

int main(void)
{
    TestTimer timer;

    testResetCounts();
    testTimerStart(&timer);
    printf("=== %s ===\n", TEST_SUITE_NAME);
    g_library = LiteType_Init();
    TEST_ASSERT_GV(g_library != NULL);

    test_gvf_normal_single_contour();
    test_gvf_normal_multi_contour();
    test_gvf_normal_multi_glyph_no_contamination();
    test_gvf_large_font_24000_glyphs();
    test_gvf_normal_repeat_stability();

    test_gvf_boundary_empty_contours();
    test_gvf_boundary_empty_points();
    test_gvf_boundary_max_contours();
    test_gvf_boundary_max_points();
    test_gvf_boundary_extreme_coordinates();
    test_gvf_boundary_single_point();
    test_gvf_boundary_unicode_section_boundary();

    test_gvf_abnormal_truncated_header();
    test_gvf_abnormal_invalid_tag();
    test_gvf_abnormal_invalid_version();
    test_gvf_abnormal_truncated_data();
    test_gvf_abnormal_section_offset_out_of_range();
    
    test_gvf_multiple_encode_heights();
    test_gvf_multiple_decode_heights();
    test_gvf_roundtrip_mixed_heights();
    test_gvf_boundary_extreme_heights();

    printTestSummaryTimed(TEST_SUITE_NAME, &timer);
    LiteType_Done(g_library);
    return g_nFailed > 0 ? 1 : 0;
}
