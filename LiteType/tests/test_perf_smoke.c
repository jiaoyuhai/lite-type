/**
 * @file test_perf_smoke.c
 * @brief LiteType 关键路径性能 smoke test
 * @author Gemsea
 * @date 2026-05-18
 * @details
 *  本文件为 GBF/GVF 提供本地 Win32 Debug 构建下的性能烟雾测试。
 *  重点关注三条用户可感知链路：
 *  1. 编码：批量写入字形并 Flush 成文件
 *  2. 加载：打开字体文件并完成解码器探测/头部初始化
 *  3. 解码：按固定工作量读取多个字形
 *
 *  为降低瞬时抖动导致的误报，本测试使用：
 *  - QueryPerformanceCounter 高精度计时
 *  - 1 轮预热 + 5 轮采样
 *  - 以中位数作为阈值比较值
 *  - 输出 min / median / max 便于定位回归
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "LiteType.h"
#include "LiteType_Def.h"
#include "test_utils.h"

#define PERF_WARMUP_ROUNDS 1
#define PERF_MEASURE_ROUNDS 5
#define PERF_MAX_DECODE_CODES 128

typedef enum {
    PERF_FORMAT_LBF = 0,
    PERF_FORMAT_GVF = 1
} PerfFormat;

typedef struct {
    double values[PERF_MEASURE_ROUNDS];
    double min_ms;
    double median_ms;
    double max_ms;
} PerfStats;

typedef struct {
    const char* format_name;
    const char* sample_name;
    PerfFormat format;
    LT_UINT16 start_code;
    LT_UINT16 glyph_count;
    LT_INT16 font_height;
    int load_loops;
    int decode_passes;
    int decode_sample_count;
    double encode_threshold_ms;
    double load_threshold_ms;
    double decode_threshold_ms;
    LT_BOOL compress;
    LT_UINT16 bitmap_width;
    LT_UINT16 bitmap_height;
    LT_UINT16 bitcount;
    LT_UINT16 outline_contours;
    LT_UINT16 outline_points;
} PerfCaseConfig;

typedef struct {
    LT_UINT16* codes;
    LT_Bitmap* bitmaps;
    LT_Outline* outlines;
    LT_UINT16 decode_codes[PERF_MAX_DECODE_CODES];
    int decode_code_count;
    char baseline_path[MAX_PATH];
    LT_UINT32 baseline_file_size;
} PerfCaseData;

static const PerfCaseConfig g_perfCases[] = {
    { "LBF", "small", PERF_FORMAT_LBF, 0x0041, 32, 24, 12, 6, 16, 40.0, 12.0, 250.0, LT_TRUE, 18, 20, 8, 0, 0 },
    { "LBF", "large", PERF_FORMAT_LBF, 0x4E00, 512, 48, 6, 2, 0, 500.0, 18.0, 80.0, LT_TRUE, 44, 48, 8, 0, 0 },
    { "GVF", "small", PERF_FORMAT_GVF, 0x0061, 32, 60, 12, 6, 16, 40.0, 12.0, 250.0, LT_FALSE, 0, 0, 0, 2, 18 },
    { "GVF", "large", PERF_FORMAT_GVF, 0x5000, 1024, 96, 6, 2, 48, 500.0, 20.0, 90.0, LT_FALSE, 0, 0, 0, 6, 48 }
};

static LTHANDLE g_library = NULL;
static LARGE_INTEGER g_perf_frequency = { 0 };

/**
 * @brief 初始化高精度计时器频率
 */
static void perfInitCounter(void)
{
    if (g_perf_frequency.QuadPart == 0)
    {
        QueryPerformanceFrequency(&g_perf_frequency);
    }
}

/**
 * @brief 读取当前高精度时间，单位为毫秒
 * @return 当前毫秒值
 */
static double perfNowMs(void)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart * 1000.0 / (double)g_perf_frequency.QuadPart;
}

/**
 * @brief qsort 比较函数
 * @param lhs 左值
 * @param rhs 右值
 * @return 比较结果
 */
static int compareDoubleAscending(const void* lhs, const void* rhs)
{
    double a = *(const double*)lhs;
    double b = *(const double*)rhs;
    if (a < b)
    {
        return -1;
    }
    if (a > b)
    {
        return 1;
    }
    return 0;
}

/**
 * @brief 根据采样值计算 min / median / max
 * @param stats 输出统计结构
 */
static void perfFinalizeStats(PerfStats* stats)
{
    double sorted[PERF_MEASURE_ROUNDS];
    int i;

    stats->min_ms = stats->values[0];
    stats->max_ms = stats->values[0];

    for (i = 0; i < PERF_MEASURE_ROUNDS; ++i)
    {
        sorted[i] = stats->values[i];
        if (stats->values[i] < stats->min_ms)
        {
            stats->min_ms = stats->values[i];
        }
        if (stats->values[i] > stats->max_ms)
        {
            stats->max_ms = stats->values[i];
        }
    }

    qsort(sorted, PERF_MEASURE_ROUNDS, sizeof(sorted[0]), compareDoubleAscending);
    stats->median_ms = sorted[PERF_MEASURE_ROUNDS / 2];
}

/**
 * @brief 获取文件大小
 * @param path 文件路径
 * @return 文件大小，失败返回 0
 */
static LT_UINT32 getFileSizeBytes(const char* path)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    ULARGE_INTEGER size;

    if (!path || !GetFileAttributesExA(path, GetFileExInfoStandard, &data))
    {
        return 0;
    }

    size.LowPart = data.nFileSizeLow;
    size.HighPart = data.nFileSizeHigh;
    return (LT_UINT32)size.QuadPart;
}

/**
 * @brief 构造性能测试临时路径
 * @param prefix 文件前缀
 * @param ext 扩展名
 * @param outPath 输出路径
 * @param outPathLen 缓冲区长度
 */
static void buildPerfTempPath(const char* prefix, const char* ext, char* outPath, size_t outPathLen)
{
    TEST_ASSERT(testBuildTempPath(prefix, ext, outPath, outPathLen) == 0);
}

/**
 * @brief 生成确定性的 8bit 位图字形
 * @param width 宽度
 * @param height 高度
 * @param fontHeight 字高
 * @param seed 随机种子
 * @return 新建位图，失败返回 NULL
 */
static LT_Bitmap createPerfBitmapGlyph(LT_UINT16 width, LT_UINT16 height, LT_INT16 fontHeight, LT_UINT32 seed)
{
    LT_Bitmap bitmap = LiteType_Bitmap_New(g_library, width, height, 8, NULL);
    LT_UINT32 rng = seed;
    int x;
    int y;

    if (!bitmap)
    {
        return NULL;
    }

    bitmap->xoffset = (LT_INT16)(-2 + (seed % 3));
    bitmap->yoffset = (LT_INT16)(2 - (seed % 2));
    bitmap->advance = (LT_INT16)(width + 2 + (seed % 3));
    bitmap->fontheight = fontHeight;

    for (y = 0; y < height; ++y)
    {
        for (x = 0; x < width; ++x)
        {
            LT_BYTE value;
            rng = rng * 1103515245u + 12345u;
            value = (LT_BYTE)(((x / 3) * 19 + (y / 2) * 23 + (rng >> 11) + seed) & 0xFF);
            if (((x + y + (int)seed) % 7) < 3)
            {
                value = (LT_BYTE)((value / 5) * 5);
            }
            bitmap->buffer[y * bitmap->pitch + x] = value;
        }
    }

    return bitmap;
}

/**
 * @brief 生成确定性的轮廓字形
 * @param contourCount 轮廓数
 * @param pointCount 点数
 * @param fontHeight 字高
 * @param seed 随机种子
 * @return 新建轮廓，失败返回 NULL
 */
static LT_Outline createPerfOutlineGlyph(LT_UINT16 contourCount, LT_UINT16 pointCount, LT_INT16 fontHeight, LT_UINT32 seed)
{
    LT_Outline outline = LiteType_Outline_New(g_library, contourCount, pointCount);
    LT_UINT32 rng = seed;
    int pointsPerContour;
    int extraPoints;
    int pointIndex = 0;
    int contourIndex;
    int i;

    if (!outline)
    {
        return NULL;
    }

    outline->width = (LT_INT16)((fontHeight / 2 + (seed % 17)) << 6);
    outline->height = (LT_INT16)((fontHeight - 4 + (seed % 11)) << 6);
    outline->xoffset = (LT_INT16)((-2 + (seed % 5)) << 6);
    outline->yoffset = (LT_INT16)((2 - (seed % 4)) << 6);
    outline->advance = (LT_INT16)((fontHeight / 2 + 6 + (seed % 13)) << 6);
    outline->fontheight = (LT_INT16)(fontHeight << 6);

    for (i = 0; i < pointCount; ++i)
    {
        LT_INT16 x;
        LT_INT16 y;
        rng = rng * 1103515245u + 12345u;
        x = (LT_INT16)((LT_INT16)((rng % 256u) - 128) << 6);
        rng = rng * 1103515245u + 12345u;
        y = (LT_INT16)((LT_INT16)((rng % 256u) - 128) << 6);
        outline->points[i].x = x;
        outline->points[i].y = y;
        outline->tags[i] = (LT_BYTE)(((i + seed) % 5u) == 0 ? 0 : 1);
    }

    pointsPerContour = pointCount / contourCount;
    extraPoints = pointCount % contourCount;
    for (contourIndex = 0; contourIndex < contourCount; ++contourIndex)
    {
        int span = pointsPerContour + (contourIndex < extraPoints ? 1 : 0);
        pointIndex += span;
        outline->contours[contourIndex] = (LT_INT16)(pointIndex - 1);
    }

    return outline;
}

/**
 * @brief 构造解码码点采样列表
 * @param cfg 当前测试用例配置
 * @param data 用例数据
 */
static void buildDecodeCodeList(const PerfCaseConfig* cfg, PerfCaseData* data)
{
    int requested = cfg->decode_sample_count;
    int i;

    if (requested > cfg->glyph_count)
    {
        requested = cfg->glyph_count;
    }
    if (requested > PERF_MAX_DECODE_CODES)
    {
        requested = PERF_MAX_DECODE_CODES;
    }

    data->decode_code_count = requested;
    for (i = 0; i < requested; ++i)
    {
        int glyphIndex;
        if (requested == 1)
        {
            glyphIndex = cfg->glyph_count / 2;
        }
        else
        {
            glyphIndex = (i * (cfg->glyph_count - 1)) / (requested - 1);
        }
        data->decode_codes[i] = data->codes[glyphIndex];
    }
}

/**
 * @brief 预生成某个性能用例所需的全部字形样本
 * @param cfg 用例配置
 * @param data 输出数据
 * @return 0 成功，-1 失败
 */
static int preparePerfCaseData(const PerfCaseConfig* cfg, PerfCaseData* data)
{
    LT_UINT16 i;

    memset(data, 0, sizeof(*data));
    data->codes = (LT_UINT16*)calloc((size_t)cfg->glyph_count, sizeof(LT_UINT16));
    if (!data->codes)
    {
        return -1;
    }

    if (cfg->format == PERF_FORMAT_LBF)
    {
        data->bitmaps = (LT_Bitmap*)calloc((size_t)cfg->glyph_count, sizeof(LT_Bitmap));
        if (!data->bitmaps)
        {
            return -1;
        }
    }
    else
    {
        data->outlines = (LT_Outline*)calloc((size_t)cfg->glyph_count, sizeof(LT_Outline));
        if (!data->outlines)
        {
            return -1;
        }
    }

    for (i = 0; i < cfg->glyph_count; ++i)
    {
        data->codes[i] = (LT_UINT16)(cfg->start_code + i);
        if (cfg->format == PERF_FORMAT_LBF)
        {
            LT_UINT16 width = (LT_UINT16)(cfg->bitmap_width + (i % 5));
            LT_UINT16 height = (LT_UINT16)(cfg->bitmap_height + (i % 4));
            data->bitmaps[i] = createPerfBitmapGlyph(width, height, cfg->font_height, (LT_UINT32)(0x314159u + i * 17u));
            if (!data->bitmaps[i])
            {
                return -1;
            }
        }
        else
        {
            LT_UINT16 contours = (LT_UINT16)(cfg->outline_contours + (i % 3));
            LT_UINT16 points = (LT_UINT16)(cfg->outline_points + (i % 5) * 4);
            if (points < contours * 2)
            {
                points = (LT_UINT16)(contours * 2);
            }
            data->outlines[i] = createPerfOutlineGlyph(contours, points, cfg->font_height, (LT_UINT32)(0x271828u + i * 29u));
            if (!data->outlines[i])
            {
                return -1;
            }
        }
    }

    buildDecodeCodeList(cfg, data);
    return 0;
}

/**
 * @brief 释放预生成的样本数据
 * @param cfg 用例配置
 * @param data 用例数据
 */
static void freePerfCaseData(const PerfCaseConfig* cfg, PerfCaseData* data)
{
    LT_UINT16 i;

    if (!data)
    {
        return;
    }

    if (cfg->format == PERF_FORMAT_LBF && data->bitmaps)
    {
        for (i = 0; i < cfg->glyph_count; ++i)
        {
            if (data->bitmaps[i])
            {
                LiteType_Bitmap_Done(g_library, data->bitmaps[i]);
            }
        }
    }

    if (cfg->format == PERF_FORMAT_GVF && data->outlines)
    {
        for (i = 0; i < cfg->glyph_count; ++i)
        {
            if (data->outlines[i])
            {
                LiteType_Outline_Done(g_library, data->outlines[i]);
            }
        }
    }

    if (data->baseline_path[0] != '\0')
    {
        DeleteFileA(data->baseline_path);
    }

    free(data->codes);
    free(data->bitmaps);
    free(data->outlines);
    memset(data, 0, sizeof(*data));
}

/**
 * @brief 按当前配置写出整个字体文件
 * @param cfg 用例配置
 * @param data 样本数据
 * @param path 输出路径
 * @return 0 成功，-1 失败
 */
static int encodePerfFile(const PerfCaseConfig* cfg, const PerfCaseData* data, const char* path)
{
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec glyphData;
    LT_UINT16 i;
    int ret = -1;

    if (!creator)
    {
        return -1;
    }

    memset(&glyphData, 0, sizeof(glyphData));
    if (cfg->format == PERF_FORMAT_LBF)
    {
        LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, cfg->bitcount);
        LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, cfg->compress);
    }

    for (i = 0; i < cfg->glyph_count; ++i)
    {
        if (cfg->format == PERF_FORMAT_LBF)
        {
            glyphData.format = LT_FORMAT_BITMAP;
            glyphData.data = data->bitmaps[i];
            glyphData.length = LiteType_CalcBitmapBufferSize(
                data->bitmaps[i]->width,
                data->bitmaps[i]->height,
                data->bitmaps[i]->bitcount);
        }
        else
        {
            glyphData.format = LT_FORMAT_OUTLINE;
            glyphData.data = data->outlines[i];
            glyphData.length = 0;
        }

        if (LiteType_Creator_SaveChar(creator, data->codes[i], &glyphData) != 0)
        {
            LiteType_Creator_Done(creator);
            return -1;
        }
    }

    ret = LiteType_Creator_Flush(creator);
    LiteType_Creator_Done(creator);
    return ret;
}

/**
 * @brief 为加载/解码阶段准备基线文件
 * @param cfg 用例配置
 * @param data 用例数据
 * @return 0 成功，-1 失败
 */
static int prepareBaselineFile(const PerfCaseConfig* cfg, PerfCaseData* data)
{
    const char* ext = cfg->format == PERF_FORMAT_LBF ? "lbf" : "lvf";

    buildPerfTempPath("perf_smoke", ext, data->baseline_path, sizeof(data->baseline_path));
    if (encodePerfFile(cfg, data, data->baseline_path) != 0)
    {
        return -1;
    }

    data->baseline_file_size = getFileSizeBytes(data->baseline_path);
    return data->baseline_file_size > 0 ? 0 : -1;
}

/**
 * @brief 采集编码阶段耗时
 * @param cfg 用例配置
 * @param data 用例数据
 * @param stats 输出统计
 * @return 0 成功，-1 失败
 */
static int measureEncodeStage(const PerfCaseConfig* cfg, const PerfCaseData* data, PerfStats* stats)
{
    int round;
    const char* ext = cfg->format == PERF_FORMAT_LBF ? "lbf" : "lvf";

    for (round = 0; round < PERF_WARMUP_ROUNDS + PERF_MEASURE_ROUNDS; ++round)
    {
        char path[MAX_PATH];
        double startedMs;
        double elapsedMs;

        buildPerfTempPath("perf_encode", ext, path, sizeof(path));
        startedMs = perfNowMs();
        if (encodePerfFile(cfg, data, path) != 0)
        {
            DeleteFileA(path);
            return -1;
        }
        elapsedMs = perfNowMs() - startedMs;
        DeleteFileA(path);

        if (round >= PERF_WARMUP_ROUNDS)
        {
            stats->values[round - PERF_WARMUP_ROUNDS] = elapsedMs;
        }
    }

    perfFinalizeStats(stats);
    return 0;
}

/**
 * @brief 采集加载阶段耗时
 * @param cfg 用例配置
 * @param data 用例数据
 * @param stats 输出统计
 * @return 0 成功，-1 失败
 */
static int measureLoadStage(const PerfCaseConfig* cfg, const PerfCaseData* data, PerfStats* stats)
{
    int round;

    for (round = 0; round < PERF_WARMUP_ROUNDS + PERF_MEASURE_ROUNDS; ++round)
    {
        double startedMs;
        double elapsedMs;
        int loopIndex;

        startedMs = perfNowMs();
        for (loopIndex = 0; loopIndex < cfg->load_loops; ++loopIndex)
        {
            LTHANDLE loader = LiteType_Loader_New(g_library, data->baseline_path);
            if (!loader)
            {
                return -1;
            }
            if (LiteType_Loader_GetCount(loader) != cfg->glyph_count)
            {
                printf(
                    "[PERF] detail case=%s/%s stage=load bad_count got=%u expected=%u\n",
                    cfg->format_name,
                    cfg->sample_name,
                    LiteType_Loader_GetCount(loader),
                    cfg->glyph_count);
                LiteType_Loader_Done(loader);
                return -1;
            }
            LiteType_Loader_Done(loader);
        }
        elapsedMs = perfNowMs() - startedMs;

        if (round >= PERF_WARMUP_ROUNDS)
        {
            stats->values[round - PERF_WARMUP_ROUNDS] = elapsedMs;
        }
    }

    perfFinalizeStats(stats);
    return 0;
}

/**
 * @brief 采集解码阶段耗时
 * @param cfg 用例配置
 * @param data 用例数据
 * @param stats 输出统计
 * @return 0 成功，-1 失败
 */
static int measureDecodeStage(const PerfCaseConfig* cfg, const PerfCaseData* data, PerfStats* stats)
{
    int round;

    for (round = 0; round < PERF_WARMUP_ROUNDS + PERF_MEASURE_ROUNDS; ++round)
    {
        double startedMs;
        double elapsedMs;
        int passIndex;
        int codeIndex;
        LTHANDLE loader;
        LT_DataRec decodedData;

        startedMs = perfNowMs();
        loader = LiteType_Loader_New(g_library, data->baseline_path);
        if (!loader)
        {
            return -1;
        }
        if (LiteType_Loader_GetCount(loader) != cfg->glyph_count)
        {
            LiteType_Loader_Done(loader);
            return -1;
        }

        LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
        LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, cfg->font_height);
        for (passIndex = 0; passIndex < cfg->decode_passes; ++passIndex)
        {
            for (codeIndex = 0; codeIndex < data->decode_code_count; ++codeIndex)
            {
                LT_MEMSET(&decodedData, 0, sizeof(decodedData));
                if (LiteType_Decoder_Decode(
                        ((LT_Loader)loader)->ltDecoder,
                        data->decode_codes[codeIndex],
                        &decodedData) != 0)
                {
                    LiteType_Loader_Done(loader);
                    return -1;
                }
                if (!decodedData.data)
                {
                    LiteType_Loader_Done(loader);
                    return -1;
                }
                if (cfg->format == PERF_FORMAT_LBF && decodedData.format != LT_FORMAT_BITMAP)
                {
                    LiteType_Loader_Done(loader);
                    return -1;
                }
                if (cfg->format == PERF_FORMAT_GVF && decodedData.format != LT_FORMAT_OUTLINE)
                {
                    LiteType_Loader_Done(loader);
                    return -1;
                }
            }
        }
        LiteType_Loader_Done(loader);
        elapsedMs = perfNowMs() - startedMs;

        if (round >= PERF_WARMUP_ROUNDS)
        {
            stats->values[round - PERF_WARMUP_ROUNDS] = elapsedMs;
        }
    }

    perfFinalizeStats(stats);
    return 0;
}

/**
 * @brief 输出单阶段统计摘要并做阈值断言
 * @param cfg 用例配置
 * @param stageName 阶段名称
 * @param stats 统计结果
 * @param thresholdMs 阈值
 * @param opCount 工作量计数
 */
static void printStageSummary(
    const PerfCaseConfig* cfg,
    const char* stageName,
    const PerfStats* stats,
    double thresholdMs,
    int opCount)
{
    const char* status = stats->median_ms <= thresholdMs ? "PASS" : "FAIL";
    printf(
        "[PERF] case=%s/%s stage=%s ops=%d threshold=%.2fms min=%.2fms median=%.2fms max=%.2fms status=%s\n",
        cfg->format_name,
        cfg->sample_name,
        stageName,
        opCount,
        thresholdMs,
        stats->min_ms,
        stats->median_ms,
        stats->max_ms,
        status);
    TEST_ASSERT(stats->median_ms <= thresholdMs);
}

/**
 * @brief 执行单个性能 smoke 用例
 * @param cfg 用例配置
 */
static void runPerfCase(const PerfCaseConfig* cfg)
{
    PerfCaseData data;
    PerfStats encodeStats;
    PerfStats loadStats;
    PerfStats decodeStats;

    memset(&data, 0, sizeof(data));
    memset(&encodeStats, 0, sizeof(encodeStats));
    memset(&loadStats, 0, sizeof(loadStats));
    memset(&decodeStats, 0, sizeof(decodeStats));

    printf(
        "\n[PERF] preparing case=%s/%s glyphs=%u fontHeight=%d\n",
        cfg->format_name,
        cfg->sample_name,
        cfg->glyph_count,
        cfg->font_height);

    TEST_ASSERT(preparePerfCaseData(cfg, &data) == 0);
    if (!g_nFailed)
    {
        TEST_ASSERT(prepareBaselineFile(cfg, &data) == 0);
    }

    if (!g_nFailed)
    {
        printf(
            "[PERF] ready case=%s/%s fileBytes=%u decodeCodes=%d decodePasses=%d loadLoops=%d\n",
            cfg->format_name,
            cfg->sample_name,
            data.baseline_file_size,
            data.decode_code_count,
            cfg->decode_passes,
            cfg->load_loops);
    }

    if (!g_nFailed)
    {
        printf("[PERF] running case=%s/%s stage=encode\n", cfg->format_name, cfg->sample_name);
        TEST_ASSERT(measureEncodeStage(cfg, &data, &encodeStats) == 0);
    }
    if (!g_nFailed)
    {
        printf("[PERF] running case=%s/%s stage=load\n", cfg->format_name, cfg->sample_name);
        TEST_ASSERT(measureLoadStage(cfg, &data, &loadStats) == 0);
    }
    if (!g_nFailed && data.decode_code_count > 0 && cfg->decode_passes > 0)
    {
        printf("[PERF] running case=%s/%s stage=decode\n", cfg->format_name, cfg->sample_name);
        TEST_ASSERT(measureDecodeStage(cfg, &data, &decodeStats) == 0);
    }
    else if (!g_nFailed)
    {
        printf(
            "[PERF] skip case=%s/%s stage=decode reason=no_decode_sample_configured\n",
            cfg->format_name,
            cfg->sample_name);
    }

    if (!g_nFailed)
    {
        printStageSummary(cfg, "encode", &encodeStats, cfg->encode_threshold_ms, 1);
        printStageSummary(cfg, "load", &loadStats, cfg->load_threshold_ms, cfg->load_loops);
        if (data.decode_code_count > 0 && cfg->decode_passes > 0)
        {
            printStageSummary(
                cfg,
                "decode",
                &decodeStats,
                cfg->decode_threshold_ms,
                data.decode_code_count * cfg->decode_passes);
        }
    }

    freePerfCaseData(cfg, &data);
}

/**
 * @brief 执行全部性能 smoke 用例
 * @return 进程退出码
 */
static int runPerfSmoke(void)
{
    size_t i;
    TestTimer timer;

    testResetCounts();
    testTimerStart(&timer);
    perfInitCounter();

    g_library = LiteType_Init();
    TEST_ASSERT(g_library != NULL);
    if (!g_library)
    {
        printTestSummaryTimed("Perf Smoke Tests", &timer);
        return 1;
    }

    for (i = 0; i < sizeof(g_perfCases) / sizeof(g_perfCases[0]); ++i)
    {
        int failedBeforeCase = g_nFailed;
        runPerfCase(&g_perfCases[i]);
        if (g_nFailed > failedBeforeCase)
        {
            break;
        }
    }

    LiteType_Done(g_library);
    g_library = NULL;
    printTestSummaryTimed("Perf Smoke Tests", &timer);
    return g_nFailed > 0 ? 1 : 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("=== Perf Smoke Tests ===\n");
    return runPerfSmoke();
}
