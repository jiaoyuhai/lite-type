/**
 * @file test_utils.c
 * @brief LiteType 测试公共工具实现
 */

#include "test_utils.h"
#include <string.h>
#include <stdarg.h>
#include <windows.h>

int g_nPassed = 0;
int g_nFailed = 0;

/**
 * @brief 将测试阶段枚举转换为可读字符串
 * @param stage 测试阶段
 * @return 阶段名称
 */
const char* testStageName(TestStage stage) {
    switch (stage) {
        case TEST_STAGE_ENCODE: return "ENCODE";
        case TEST_STAGE_SERIALIZE: return "SERIALIZE";
        case TEST_STAGE_DESERIALIZE: return "DESERIALIZE";
        case TEST_STAGE_DECODE: return "DECODE";
        case TEST_STAGE_COMPARE: return "COMPARE";
        default: return "UNKNOWN";
    }
}

/**
 * @brief 重置全局断言计数，便于不同测试套件独立汇总
 */
void testResetCounts(void) {
    g_nPassed = 0;
    g_nFailed = 0;
}

/**
 * @brief 记录测试套件开始时间
 * @param timer 输出计时器
 */
void testTimerStart(TestTimer* timer) {
    if (timer) {
        timer->started_ms = (uint64_t)GetTickCount64();
    }
}

/**
 * @brief 计算测试套件已运行毫秒数
 * @param timer 计时器
 * @return 已运行毫秒数
 */
double testTimerElapsedMs(const TestTimer* timer) {
    if (!timer) {
        return 0.0;
    }
    return (double)((uint64_t)GetTickCount64() - timer->started_ms);
}

/**
 * @brief 构造位于系统临时目录下的测试文件路径
 * @param prefix 文件名前缀
 * @param ext 文件扩展名
 * @param outPath 输出缓冲区
 * @param outPathLen 输出缓冲区长度
 * @return 0 成功，-1 失败
 */
int testBuildTempPath(const char* prefix, const char* ext, char* outPath, size_t outPathLen) {
    static unsigned long s_tempCounter = 0;
    DWORD baseLen;
    const char* safePrefix = (prefix && prefix[0]) ? prefix : "greybit_test";
    const char* safeExt = (ext && ext[0]) ? ext : "tmp";

    if (!outPath || outPathLen == 0) {
        return -1;
    }

    baseLen = GetTempPathA((DWORD)outPathLen, outPath);
    if (baseLen == 0 || baseLen >= outPathLen) {
        return -1;
    }

    s_tempCounter++;
    if (_snprintf_s(
            outPath + baseLen,
            outPathLen - baseLen,
            _TRUNCATE,
            "%s_%lu_%lu.%s",
            safePrefix,
            (unsigned long)GetCurrentProcessId(),
            (unsigned long)(GetTickCount() + s_tempCounter),
            safeExt) < 0) {
        return -1;
    }

    return 0;
}

/**
 * @brief 一次性读取整个文件到内存
 * @param path 文件路径
 * @param outSize 输出文件大小
 * @return 新分配的缓冲区，失败返回 NULL
 */
uint8_t* testReadWholeFile(const char* path, size_t* outSize) {
    FILE* fp = NULL;
    uint8_t* buffer;
    long size;

    if (!path || !outSize) {
        return NULL;
    }

    if (fopen_s(&fp, path, "rb") != 0 || !fp) {
        return NULL;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }

    size = ftell(fp);
    if (size <= 0) {
        fclose(fp);
        return NULL;
    }

    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }

    buffer = (uint8_t*)malloc((size_t)size);
    if (!buffer) {
        fclose(fp);
        return NULL;
    }

    if (fread(buffer, 1, (size_t)size, fp) != (size_t)size) {
        free(buffer);
        fclose(fp);
        return NULL;
    }

    fclose(fp);
    *outSize = (size_t)size;
    return buffer;
}

/**
 * @brief 输出统一格式的断言失败信息
 * @param file 源文件
 * @param line 行号
 * @param msg 断言消息
 * @param type 断言类型
 * @param expected 期望字节
 * @param actual 实际字节
 * @param len 字节长度
 * @param data 附带数据
 * @param data_len 附带数据长度
 */
void testFail(const char* file, int line, const char* msg, const char* type,
              const uint8_t* expected, const uint8_t* actual, size_t len,
              const uint8_t* data, size_t data_len) {
    g_nFailed++;
    printf("\n[FAIL] %s:%d - %s\n", file, line, msg);
    printf("       Type: %s\n", type);
    
    if (expected && actual && len > 0) {
        printf("       Expected: ");
        for (size_t i = 0; i < len && i < 8; i++) {
            printf("%02X ", expected[i]);
        }
        if (len > 8) printf("...");
        printf("\n       Actual:   ");
        for (size_t i = 0; i < len && i < 8; i++) {
            printf("%02X ", actual[i]);
        }
        if (len > 8) printf("...");
        printf("\n");
    }
    
    if (data && data_len > 0) {
        printf("       Data dump:\n");
        printHexDump(data, data_len, 0);
    }
    printf("\n");
}

/**
 * @brief 以十六进制形式打印指定数据段
 * @param data 数据指针
 * @param len 数据长度
 * @param offset 起始偏移
 */
void printHexDump(const uint8_t* data, size_t len, size_t offset) {
    const size_t bytes_per_line = 16;
    size_t i = 0;
    
    while (i < len) {
        printf("         0x%08X: ", (unsigned int)(offset + i));
        
        for (size_t j = 0; j < bytes_per_line && i + j < len; j++) {
            printf("%02X ", data[i + j]);
        }
        
        for (size_t j = (len - i); j < bytes_per_line; j++) {
            printf("   ");
        }
        
        printf(" ");
        for (size_t j = 0; j < bytes_per_line && i + j < len; j++) {
            uint8_t c = data[i + j];
            printf("%c", (c >= 0x20 && c <= 0x7E) ? c : '.');
        }
        printf("\n");
        
        i += bytes_per_line;
    }
}

/**
 * @brief 输出首个字节差异或长度差异，便于快速定位回归点
 * @param expected 期望字节流
 * @param expected_len 期望长度
 * @param actual 实际字节流
 * @param actual_len 实际长度
 * @param test_name 测试名称
 * @param stage 测试阶段
 * @param file_offset 基准偏移
 * @return 1 一致，0 不一致
 */
int testCompareByteSequence(
    const uint8_t* expected,
    size_t expected_len,
    const uint8_t* actual,
    size_t actual_len,
    const char* test_name,
    TestStage stage,
    size_t file_offset) {
    size_t i;
    size_t min_len;

    if (!expected || !actual) {
        printf("\n[FAIL] %s - Stage: %s\n", test_name ? test_name : "byte_compare", testStageName(stage));
        printf("       Null buffer detected\n\n");
        return 0;
    }

    min_len = expected_len < actual_len ? expected_len : actual_len;
    for (i = 0; i < min_len; i++) {
        if (expected[i] != actual[i]) {
            size_t start = (i > 8) ? (i - 8) : 0;
            size_t end = (i + 8 < min_len) ? (i + 8) : min_len;

            printf("\n[FAIL] %s - Stage: %s\n", test_name ? test_name : "byte_compare", testStageName(stage));
            printf("       Offset: 0x%08X (byte %zu)\n", (unsigned int)(file_offset + i), file_offset + i);
            printf("       Expected: 0x%02X, Actual: 0x%02X\n", expected[i], actual[i]);
            printf("       Expected window:\n");
            printHexDump(expected + start, end - start, file_offset + start);
            printf("       Actual window:\n");
            printHexDump(actual + start, end - start, file_offset + start);
            printf("\n");
            return 0;
        }
    }

    if (expected_len != actual_len) {
        printf("\n[FAIL] %s - Stage: %s\n", test_name ? test_name : "byte_compare", testStageName(stage));
        printf("       Size mismatch: expected %zu bytes, actual %zu bytes\n", expected_len, actual_len);
        if (expected_len > 0) {
            printf("       Expected preview:\n");
            printHexDump(expected, expected_len < 32 ? expected_len : 32, file_offset);
        }
        if (actual_len > 0) {
            printf("       Actual preview:\n");
            printHexDump(actual, actual_len < 32 ? actual_len : 32, file_offset);
        }
        printf("\n");
        return 0;
    }

    return 1;
}

/**
 * @brief 比较两段字节流，并自动计入断言统计
 * @param expected 期望字节流
 * @param expected_len 期望长度
 * @param actual 实际字节流
 * @param actual_len 实际长度
 * @param test_name 测试名称
 * @param stage 测试阶段
 * @param file_offset 基准偏移
 * @return 1 一致，0 不一致
 */
int assertByteSequenceEqual(
    const uint8_t* expected,
    size_t expected_len,
    const uint8_t* actual,
    size_t actual_len,
    const char* test_name,
    TestStage stage,
    size_t file_offset) {
    if (!testCompareByteSequence(expected, expected_len, actual, actual_len, test_name, stage, file_offset)) {
        g_nFailed++;
        return 0;
    }

    g_nPassed++;
    return 1;
}

/**
 * @brief 比较两段等长字节流，并自动计入断言统计
 * @param expected 期望字节流
 * @param actual 实际字节流
 * @param len 字节长度
 * @param test_name 测试名称
 * @param stage 测试阶段
 * @param file_offset 基准偏移
 * @return 1 一致，0 不一致
 */
int assertBytesEqual(const uint8_t* expected, const uint8_t* actual, size_t len,
                     const char* test_name, TestStage stage, size_t file_offset) {
    return assertByteSequenceEqual(expected, len, actual, len, test_name, stage, file_offset);
}

TestBitmap* createTestBitmap(int width, int rows, int num_grays, int seed) {
    TestBitmap* bmp = (TestBitmap*)malloc(sizeof(TestBitmap));
    if (!bmp) return NULL;
    
    bmp->width = width;
    bmp->rows = rows;
    bmp->num_grays = num_grays;
    
    if (num_grays == 2) {
        bmp->pitch = (width + 7) / 8;
    } else {
        bmp->pitch = width;
    }
    
    size_t size = (size_t)bmp->pitch * rows;
    bmp->pixels = (uint8_t*)malloc(size);
    if (!bmp->pixels) {
        free(bmp);
        return NULL;
    }
    
    uint32_t rng = (uint32_t)seed;
    for (size_t i = 0; i < size; i++) {
        rng = rng * 1103515245 + 12345;
        bmp->pixels[i] = (uint8_t)(rng % num_grays);
    }
    
    return bmp;
}

void freeTestBitmap(TestBitmap* bmp) {
    if (bmp) {
        free(bmp->pixels);
        free(bmp);
    }
}

TestOutline* createTestOutline(int n_contours, int n_points, int seed) {
    TestOutline* outline = (TestOutline*)malloc(sizeof(TestOutline));
    if (!outline) return NULL;
    
    outline->n_contours = n_contours;
    outline->n_points = n_points;
    
    outline->points = (TestPoint*)malloc(n_points * sizeof(TestPoint));
    outline->tags = (uint8_t*)malloc(n_points);
    outline->contours = (int*)malloc(n_contours * sizeof(int));
    
    if (!outline->points || !outline->tags || !outline->contours) {
        freeTestOutline(outline);
        return NULL;
    }
    
    uint32_t rng = (uint32_t)seed;
    for (int i = 0; i < n_points; i++) {
        rng = rng * 1103515245 + 12345;
        outline->points[i].x = (int16_t)(rng % 256 - 128);
        rng = rng * 1103515245 + 12345;
        outline->points[i].y = (int16_t)(rng % 256 - 128);
        outline->tags[i] = (uint8_t)(rng % 4);
    }
    
    int points_per_contour = n_points / n_contours;
    int extra_points = n_points % n_contours;
    int pos = 0;
    for (int i = 0; i < n_contours; i++) {
        outline->contours[i] = pos;
        pos += points_per_contour;
        if (i < extra_points) pos++;
    }
    
    return outline;
}

void freeTestOutline(TestOutline* outline) {
    if (outline) {
        free(outline->points);
        free(outline->tags);
        free(outline->contours);
        free(outline);
    }
}

MemoryFile* createMemoryFile(size_t initial_capacity) {
    MemoryFile* mf = (MemoryFile*)malloc(sizeof(MemoryFile));
    if (!mf) return NULL;
    
    mf->capacity = initial_capacity > 0 ? initial_capacity : 4096;
    mf->data = (uint8_t*)malloc(mf->capacity);
    if (!mf->data) {
        free(mf);
        return NULL;
    }
    
    mf->size = 0;
    mf->pos = 0;
    return mf;
}

void freeMemoryFile(MemoryFile* mf) {
    if (mf) {
        free(mf->data);
        free(mf);
    }
}

int memoryFileWrite(MemoryFile* mf, const void* data, size_t len) {
    if (!mf || !data) return -1;
    
    while (mf->pos + len > mf->capacity) {
        size_t new_capacity = mf->capacity * 2;
        uint8_t* new_data = (uint8_t*)realloc(mf->data, new_capacity);
        if (!new_data) return -1;
        mf->data = new_data;
        mf->capacity = new_capacity;
    }
    
    memcpy(mf->data + mf->pos, data, len);
    mf->pos += len;
    if (mf->pos > mf->size) {
        mf->size = mf->pos;
    }
    
    return 0;
}

int memoryFileRead(MemoryFile* mf, void* data, size_t len) {
    if (!mf || !data || mf->pos + len > mf->size) return -1;
    
    memcpy(data, mf->data + mf->pos, len);
    mf->pos += len;
    return 0;
}

int memoryFileSeek(MemoryFile* mf, size_t offset) {
    if (!mf || offset > mf->size) return -1;
    mf->pos = offset;
    return 0;
}

size_t memoryFileTell(MemoryFile* mf) {
    return mf ? mf->pos : 0;
}

void memoryFileTruncate(MemoryFile* mf, size_t size) {
    if (mf && size < mf->size) {
        mf->size = size;
        if (mf->pos > mf->size) {
            mf->pos = mf->size;
        }
    }
}

/**
 * @brief 输出测试通过/失败摘要
 * @param suite_name 测试套件名称
 */
void printTestSummary(const char* suite_name) {
    printf("\n====================================\n");
    printf("Test Suite: %s\n", suite_name);
    printf("Passed: %d\n", g_nPassed);
    printf("Failed: %d\n", g_nFailed);
    printf("Total:  %d\n", g_nPassed + g_nFailed);
    printf("====================================\n");
}

/**
 * @brief 输出带耗时的测试摘要
 * @param suite_name 测试套件名称
 * @param timer 计时器
 */
void printTestSummaryTimed(const char* suite_name, const TestTimer* timer) {
    printTestSummary(suite_name);
    if (timer) {
        printf("Elapsed: %.2f ms\n", testTimerElapsedMs(timer));
    }
}
