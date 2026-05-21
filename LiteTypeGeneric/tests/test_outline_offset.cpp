#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "../FreeTypeFontEngine.h"

static int g_nPassed = 0;
static int g_nFailed = 0;

#define TEST_ASSERT(cond) do { \
    if (cond) { g_nPassed++; } \
    else { printf("FAIL at L%d: %s\n", __LINE__, #cond); g_nFailed++; } \
} while(0)

#define TEST_INFO(fmt, ...) printf("  " fmt "\n", ##__VA_ARGS__)

static FreeTypeFontEngine* createTestEngine()
{
    TCHAR* fonts[] = {
        TEXT("C:\\Windows\\Fonts\\arial.ttf"),
        TEXT("C:\\Windows\\Fonts\\times.ttf"),
        TEXT("C:\\Windows\\Fonts\\cour.ttf"),
        TEXT("C:\\Windows\\Fonts\\verdana.ttf"),
    };
    for (int i = 0; i < 4; i++)
    {
        DWORD attr = GetFileAttributes(fonts[i]);
        if (attr == INVALID_FILE_ATTRIBUTES)
            continue;
        printf("Trying: %ls (attr=0x%lx)\n", fonts[i], attr);
        FreeTypeFontEngine* engine = new FreeTypeFontEngine();
        if (engine->SetFile(fonts[i]))
        {
            engine->SetFontSize(16, 100);
            return engine;
        }
        delete engine;
    }
    return NULL;
}

static int countNonZeroCols(byte* bits, int width, int height)
{
    int first = -1, last = -1;
    for (int x = 0; x < width; x++)
    {
        for (int y = 0; y < height; y++)
        {
            if (bits[y * width + x] != 0)
            {
                if (first < 0) first = x;
                last = x;
                break;
            }
        }
    }
    if (first < 0) return 0;
    return last - first + 1;
}

static void test_outline_bitmap_basic(FreeTypeFontEngine* engine, int code, const char* label)
{
    int r1 = engine->LoadGlyph(code, 0);
    TEST_ASSERT(r1 == 0);
    int w1 = engine->GetWidth();
    int h1 = engine->GetHeight();
    int ho1 = engine->GetXOffset();
    byte* bits1 = engine->GetBits();
    int len1 = engine->GetBitsLen();

    int r2 = engine->LoadGlyph(code, 1);
    TEST_ASSERT(r2 == 0);
    int w2 = engine->GetWidth();
    int h2 = engine->GetHeight();
    int ho2 = engine->GetXOffset();
    byte* bits2 = engine->GetBits();
    int len2 = engine->GetBitsLen();

    TEST_INFO("[%c] bitmap: w=%d/%d h=%d/%d ho=%d/%d", code, w1, w2, h1, h2, ho1, ho2);

    TEST_ASSERT(w1 == w2);
    TEST_ASSERT(h1 == h2);
    TEST_ASSERT(ho1 == ho2);

    if (w1 > 0 && h1 > 0)
    {
        int nonZero1 = 0, nonZero2 = 0;
        int first1 = -1, last1 = -1, first2 = -1, last2 = -1;

        for (int x = 0; x < w1; x++)
        {
            for (int y = 0; y < h1; y++)
            {
                if (bits1[y * w1 + x]) { nonZero1++; if (first1 < 0) first1 = x; last1 = x; break; }
            }
            for (int y = 0; y < h2; y++)
            {
                if (bits2[y * w2 + x]) { nonZero2++; if (first2 < 0) first2 = x; last2 = x; break; }
            }
        }
        TEST_INFO("  nonzero: %d/%d, first=%d/%d, last=%d/%d",
            nonZero1, nonZero2, first1, first2, last1, last2);

        TEST_ASSERT(nonZero1 > 0);
        TEST_ASSERT(nonZero2 > 0);
        TEST_ASSERT(first1 == first2);
        TEST_ASSERT(last1 == last2);
    }
}

int main(void)
{
    printf("=== Outline Horizontal Offset Fix Verification ===\n\n");

    FreeTypeFontEngine* engine = createTestEngine();
    if (!engine)
    {
        printf("SKIP: No test font found\n");
        printf("Result: 0 passed, 0 failed (ALL SKIPPED)\n");
        return 0;
    }

    struct { int code; const char* label; int expectBearingNegative; }
    cases[] = {
        { L'A', "'A' bearing=0", 0 },
        { L'f', "'f' bearing<0", 1 },
        { L'j', "'j' bearing<0", 1 },
        { L'W', "'W' bearing<0", 1 },
        { L'M', "'M' bearing=0", 0 },
        { L'i', "'i' narrow", 0 },
        { L'0', "'0' digit", 0 },
        { L'(', "'(' punct", 1 },
        { L'/', "'/' slash", 1 },
        { L'Z', "'Z' bearing=0", 0 },
    };

    for (int i = 0; i < 10; i++)
    {
        printf("Case %d: %s\n", i + 1, cases[i].label);
        test_outline_bitmap_basic(engine, cases[i].code, cases[i].label);
    }

    printf("\nResult: %d passed, %d failed\n", g_nPassed, g_nFailed);
    engine->Destroy();
    return g_nFailed > 0 ? 1 : 0;
}
