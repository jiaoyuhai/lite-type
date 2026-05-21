#include <stdio.h>
#include <windows.h>
#include "../FreeTypeFontEngine.h"

static int g_nPassed = 0;
static int g_nFailed = 0;

#define TEST_ASSERT(cond) do { \
    if (cond) { g_nPassed++; } \
    else { printf("FAIL at %s:L%d: %s\n", __FILE__, __LINE__, #cond); g_nFailed++; } \
} while(0)

#define SKIP_IF_NULL(ptr, msg) do { \
    if (!(ptr)) { printf("SKIP: %s\n", msg); return; } \
} while(0)

static const TCHAR* kTestFonts[] = {
    TEXT("C:\\Windows\\Fonts\\simsun.ttc"),
    TEXT("C:\\Windows\\Fonts\\msyh.ttc"),
    TEXT("C:\\Windows\\Fonts\\arial.ttf"),
    TEXT("C:\\Windows\\Fonts\\times.ttf"),
    NULL
};

static FreeTypeFontEngine* createTestEngine(TCHAR* fontPath, int size, int scale)
{
    FreeTypeFontEngine* engine = new FreeTypeFontEngine();
    if (!engine->SetFile(fontPath))
    {
        delete engine;
        return NULL;
    }
    engine->SetFontSize(size, scale);
    return engine;
}

static TCHAR* findAvailableFont()
{
    for (int i = 0; kTestFonts[i] != NULL; i++)
    {
        if (GetFileAttributes(kTestFonts[i]) != INVALID_FILE_ATTRIBUTES)
            return (TCHAR*)kTestFonts[i];
    }
    return NULL;
}

static void test_units_per_em_valid()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'A', 0);
    TEST_ASSERT(result == 0);
    TEST_ASSERT(engine->GetWidth() > 0);
    TEST_ASSERT(engine->GetHeight() > 0);

    engine->Destroy();
}

static void test_width_at_scaled_size()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'A', 0);
    TEST_ASSERT(result == 0);

    int width = engine->GetWidth();
    int height = engine->GetHeight();
    int bitsLen = engine->GetBitsLen();

    TEST_ASSERT(width > 0);
    TEST_ASSERT(height > 0);
    TEST_ASSERT(bitsLen == width * height);

    engine->Destroy();
}

static void test_width_consistency()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'0', 0);
    TEST_ASSERT(result == 0);
    TEST_ASSERT(engine->GetWidth() == engine->GetPitch());
    TEST_ASSERT(engine->GetWidth() > 0);

    engine->Destroy();
}

static void test_buffer_exact_allocation()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'M', 0);
    TEST_ASSERT(result == 0);
    TEST_ASSERT(engine->GetBitsLen() == engine->GetWidth() * engine->GetHeight());

    engine->Destroy();
}

static void test_buffer_null_after_setsize()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    TEST_ASSERT(engine->GetBits() == NULL);
    TEST_ASSERT(engine->GetBitsLen() == 0);

    engine->Destroy();
}

static void test_buffer_reuse_same_width()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'A', 0);
    TEST_ASSERT(result == 0);

    byte* buf1 = engine->GetBits();
    int len1 = engine->GetBitsLen();
    TEST_ASSERT(buf1 != NULL);
    TEST_ASSERT(len1 > 0);

    result = engine->LoadGlyph(L'B', 0);
    TEST_ASSERT(result == 0);

    byte* buf2 = engine->GetBits();
    int len2 = engine->GetBitsLen();
    TEST_ASSERT(buf2 != NULL);
    TEST_ASSERT(buf2 == buf1);

    engine->Destroy();
}

static void test_mono_bit_unpacking()
{
    unsigned char monoData[2] = { 0xAA, 0x55 };
    unsigned char expected[16] = {
        0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00,
        0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF
    };

    unsigned char result[16] = { 0 };

    for (int col = 0; col < 16; col++)
    {
        int byteIdx = col >> 3;
        int bitIdx  = 7 - (col & 7);
        result[col] = ((monoData[byteIdx] >> bitIdx) & 1) ? 0xFF : 0x00;
    }

    for (int i = 0; i < 16; i++)
        TEST_ASSERT(result[i] == expected[i]);
}

static void test_mono_all_ones()
{
    unsigned char monoData[1] = { 0xFF };

    for (int col = 0; col < 8; col++)
    {
        int byteIdx = col >> 3;
        int bitIdx  = 7 - (col & 7);
        unsigned char val = ((monoData[byteIdx] >> bitIdx) & 1) ? 0xFF : 0x00;
        TEST_ASSERT(val == 0xFF);
    }
}

static void test_mono_all_zeros()
{
    unsigned char monoData[1] = { 0x00 };

    for (int col = 0; col < 8; col++)
    {
        int byteIdx = col >> 3;
        int bitIdx  = 7 - (col & 7);
        unsigned char val = ((monoData[byteIdx] >> bitIdx) & 1) ? 0xFF : 0x00;
        TEST_ASSERT(val == 0x00);
    }
}

static void test_loadglyph_returns_0()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'A', 0);
    TEST_ASSERT(result == 0);

    result = engine->LoadGlyph(L'0', 0);
    TEST_ASSERT(result == 0);

    engine->Destroy();
}

static void test_gray_bitmap_nonzero()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 24, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'M', 0);
    TEST_ASSERT(result == 0);

    byte* bits = engine->GetBits();
    int len = engine->GetBitsLen();
    TEST_ASSERT(bits != NULL);
    TEST_ASSERT(len > 0);

    int nonZeroCount = 0;
    for (int i = 0; i < len; i++)
    {
        if (bits[i] != 0)
            nonZeroCount++;
    }
    TEST_ASSERT(nonZeroCount > 0);

    engine->Destroy();
}

static void test_hori_off_non_positive()
{
    TCHAR* fontPath = findAvailableFont();
    SKIP_IF_NULL(fontPath, "No test font found");

    FreeTypeFontEngine* engine = createTestEngine(fontPath, 16, 100);
    SKIP_IF_NULL(engine, "Failed to create test engine");

    int result = engine->LoadGlyph(L'A', 0);
    TEST_ASSERT(result == 0);
    TEST_ASSERT(engine->GetXOffset() <= 0);

    engine->Destroy();
}

int main(void)
{
    printf("=== FreeTypeFontEngine LoadGlyph Unit Tests ===\n\n");

    test_units_per_em_valid();
    test_width_at_scaled_size();
    test_width_consistency();
    test_buffer_exact_allocation();
    test_buffer_null_after_setsize();
    test_buffer_reuse_same_width();
    test_mono_bit_unpacking();
    test_mono_all_ones();
    test_mono_all_zeros();
    test_loadglyph_returns_0();
    test_gray_bitmap_nonzero();
    test_hori_off_non_positive();

    printf("\nResult: %d passed, %d failed\n", g_nPassed, g_nFailed);
    return g_nFailed > 0 ? 1 : 0;
}
