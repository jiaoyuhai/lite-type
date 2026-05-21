/**
 * @file test_utils.h
 * @brief LiteType 测试公共工具声明
 */

#ifndef TEST_UTILS_H
#define TEST_UTILS_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TEST_STAGE_ENCODE = 0,
    TEST_STAGE_SERIALIZE = 1,
    TEST_STAGE_DESERIALIZE = 2,
    TEST_STAGE_DECODE = 3,
    TEST_STAGE_COMPARE = 4
} TestStage;

typedef struct {
    uint64_t started_ms;
} TestTimer;

extern int g_nPassed;
extern int g_nFailed;

#define TEST_ASSERT(expr) do { \
    if (!(expr)) { \
        testFail(__FILE__, __LINE__, #expr, "ASSERT", NULL, NULL, 0, NULL, 0); \
    } else { \
        g_nPassed++; \
    } \
} while (0)

#define TEST_ASSERT_EQUAL(a, b) do { \
    if ((a) != (b)) { \
        testFail(__FILE__, __LINE__, #a " != " #b, "ASSERT_EQUAL", \
                 (const uint8_t*)&(a), (const uint8_t*)&(b), sizeof(a), NULL, 0); \
    } else { \
        g_nPassed++; \
    } \
} while (0)

#define TEST_ASSERT_NOT_NULL(ptr) do { \
    if ((ptr) == NULL) { \
        testFail(__FILE__, __LINE__, #ptr " is NULL", "ASSERT_NOT_NULL", \
                 NULL, NULL, 0, NULL, 0); \
    } else { \
        g_nPassed++; \
    } \
} while (0)

void testFail(const char* file, int line, const char* msg, const char* type,
              const uint8_t* expected, const uint8_t* actual, size_t len,
              const uint8_t* data, size_t data_len);

const char* testStageName(TestStage stage);

void testResetCounts(void);

void testTimerStart(TestTimer* timer);

double testTimerElapsedMs(const TestTimer* timer);

int testBuildTempPath(const char* prefix, const char* ext, char* outPath, size_t outPathLen);

uint8_t* testReadWholeFile(const char* path, size_t* outSize);

void printHexDump(const uint8_t* data, size_t len, size_t offset);

int testCompareByteSequence(
    const uint8_t* expected,
    size_t expected_len,
    const uint8_t* actual,
    size_t actual_len,
    const char* test_name,
    TestStage stage,
    size_t file_offset);

int assertByteSequenceEqual(
    const uint8_t* expected,
    size_t expected_len,
    const uint8_t* actual,
    size_t actual_len,
    const char* test_name,
    TestStage stage,
    size_t file_offset);

int assertBytesEqual(const uint8_t* expected, const uint8_t* actual, size_t len,
                     const char* test_name, TestStage stage, size_t file_offset);

typedef struct {
    int width;
    int rows;
    int pitch;
    int num_grays;
    uint8_t* pixels;
} TestBitmap;

TestBitmap* createTestBitmap(int width, int rows, int num_grays, int seed);

void freeTestBitmap(TestBitmap* bmp);

typedef struct {
    int x;
    int y;
} TestPoint;

typedef struct {
    int n_contours;
    int n_points;
    TestPoint* points;
    uint8_t* tags;
    int* contours;
} TestOutline;

TestOutline* createTestOutline(int n_contours, int n_points, int seed);

void freeTestOutline(TestOutline* outline);

typedef struct {
    uint8_t* data;
    size_t size;
    size_t capacity;
    size_t pos;
} MemoryFile;

MemoryFile* createMemoryFile(size_t initial_capacity);

void freeMemoryFile(MemoryFile* mf);

int memoryFileWrite(MemoryFile* mf, const void* data, size_t len);

int memoryFileRead(MemoryFile* mf, void* data, size_t len);

int memoryFileSeek(MemoryFile* mf, size_t offset);

size_t memoryFileTell(MemoryFile* mf);

void memoryFileTruncate(MemoryFile* mf, size_t size);

void printTestSummary(const char* suite_name);

void printTestSummaryTimed(const char* suite_name, const TestTimer* timer);

#ifdef __cplusplus
}
#endif

#endif
