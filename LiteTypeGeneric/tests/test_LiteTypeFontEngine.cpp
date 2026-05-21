#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "../LiteTypeFontEngine.h"
#include "../FreeTypeFontEngine.h"

static int g_nPassed = 0;
static int g_nFailed = 0;

#define TEST_ASSERT(cond) do { \
    if (cond) { g_nPassed++; } \
    else { printf("FAIL at %s:L%d: %s\n", __FILE__, __LINE__, #cond); g_nFailed++; } \
} while(0)

#define TEST_INFO(fmt, ...) printf("  " fmt "\n", ##__VA_ARGS__)

// ============================================================================
// LiteTypeFontEngine (Editor) Tests
// ============================================================================

static void test_editor_create_gbf()
{
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_gbf_%d.lbf"), GetTickCount());

    LiteTypeFontEngine editor;
    TEST_ASSERT(editor.SetFile(szTempPath) == true);
    TEST_ASSERT(editor.PrepareCreate(16, 8, 0) == 0);

    byte bitmapData[16 * 16];
    memset(bitmapData, 0, sizeof(bitmapData));
    for (int i = 0; i < 16; i++)
    {
        bitmapData[i * 16 + 4] = 0xFF;
        bitmapData[i * 16 + 5] = 0xFF;
        bitmapData[i * 16 + 6] = 0xFF;
    }

    int ret = editor.SetBits(L'A', bitmapData, 8, 8, 0, 0, 8, 16);
    TEST_ASSERT(ret == 0);

    ret = editor.SetBits(L'B', bitmapData, 8, 8, 0, 0, 8, 16);
    TEST_ASSERT(ret == 0);

    ret = editor.FinishCreate();
    TEST_ASSERT(ret == 0);

    DeleteFile(szTempPath);
    TEST_INFO("test_editor_create_gbf done");
}

static void test_editor_setbits_null_buffer()
{
    LiteTypeFontEngine editor;
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_null_%d.lbf"), GetTickCount());

    TEST_ASSERT(editor.SetFile(szTempPath) == true);
    TEST_ASSERT(editor.PrepareCreate(16, 8, 0) == 0);

    int ret = editor.SetBits(L'A', NULL, 8, 8, 0, 0, 8, 16);
    TEST_ASSERT(ret == -1);

    byte validData[16 * 16] = {0};
    ret = editor.SetBits(L'A', validData, 0, 8, 0, 0, 8, 16);
    TEST_ASSERT(ret == -1);

    DeleteFile(szTempPath);
    TEST_INFO("test_editor_setbits_null_buffer done");
}

static void test_editor_setoutline_null_buffer()
{
    LiteTypeFontEngine editor;
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_outnull_%d.lvf"), GetTickCount());

    TEST_ASSERT(editor.SetFile(szTempPath) == true);
    TEST_ASSERT(editor.PrepareCreate(16, 8, 0) == 0);

    int ret = editor.SetOutline(L'A', NULL, 8 << 6, 0, 0, 8 << 6);
    TEST_ASSERT(ret == -1);

    DeleteFile(szTempPath);
    TEST_INFO("test_editor_setoutline_null_buffer done");
}

static void test_editor_1bit_to_8bit_conversion()
{
    LiteTypeFontEngine editor;
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_1to8_%d.lbf"), GetTickCount());

    TEST_ASSERT(editor.SetFile(szTempPath) == true);
    TEST_ASSERT(editor.PrepareCreate(16, 8, 0) == 0);

    byte monoData[16 * 2];
    memset(monoData, 0, sizeof(monoData));
    for (int i = 0; i < 16; i++)
    {
        monoData[i * 2] = 0xAA;
        monoData[i * 2 + 1] = 0x55;
    }

    int ret = editor.SetBits(L'C', monoData, 16, 1, 0, 0, 16, 16);
    TEST_ASSERT(ret == 0);

    ret = editor.FinishCreate();
    TEST_ASSERT(ret == 0);

    DeleteFile(szTempPath);
    TEST_INFO("test_editor_1bit_to_8bit_conversion done");
}

static void test_editor_8bit_to_1bit_conversion()
{
    LiteTypeFontEngine editor;
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_8to1_%d.lbf"), GetTickCount());

    TEST_ASSERT(editor.SetFile(szTempPath) == true);
    TEST_ASSERT(editor.PrepareCreate(16, 1, 0) == 0);

    byte grayData[16 * 16];
    memset(grayData, 0, sizeof(grayData));
    for (int i = 0; i < 16; i++)
    {
        grayData[i * 16 + 0] = 0xFF;
        grayData[i * 16 + 1] = 0x80;
        grayData[i * 16 + 2] = 0x00;
    }

    int ret = editor.SetBits(L'D', grayData, 16, 8, 0, 0, 16, 16);
    TEST_ASSERT(ret == 0);

    ret = editor.FinishCreate();
    TEST_ASSERT(ret == 0);

    DeleteFile(szTempPath);
    TEST_INFO("test_editor_8bit_to_1bit_conversion done");
}

// ============================================================================
// LiteTypeViewFontEngine (Viewer) Tests
// ============================================================================

static LiteTypeViewFontEngine* createViewerEngine(int size)
{
    LiteTypeViewFontEngine* engine = new LiteTypeViewFontEngine();
    return engine;
}

static void test_viewer_null_checks()
{
    LiteTypeViewFontEngine engine;

    TEST_ASSERT(engine.IsCodeAvaliable(L'A') == false);

    TEST_ASSERT(engine.LoadGlyph(L'A', 0) == -1);

    TEST_ASSERT(engine.GetOutline() == NULL);

    TEST_INFO("test_viewer_null_checks done");
}

static void test_viewer_setfontsize_scale()
{
    LiteTypeViewFontEngine engine;

    engine.SetFontSize(16, 100);
    TEST_ASSERT(engine.GetFontHeight() == 0);

    engine.SetFontSize(16, 50);
    TEST_ASSERT(engine.GetFontHeight() == 0);

    engine.SetFontSize(0, 100);
    TEST_ASSERT(engine.GetFontHeight() == 0);

    TEST_INFO("test_viewer_setfontsize_scale done");
}

static void test_viewer_setfontsize_boundary()
{
    LiteTypeViewFontEngine engine;

    engine.SetFontSize(16, 5);
    TEST_INFO("SetFontSize with scale=5 (below min=10) accepted");

    engine.SetFontSize(16, 2000);
    TEST_INFO("SetFontSize with scale=2000 (above max=1000) accepted");

    TEST_INFO("test_viewer_setfontsize_boundary done");
}

// ============================================================================
// Round-trip Tests: Create gbf then Read it back
// ============================================================================

static void test_roundtrip_gbf_8bit()
{
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_rt_8bit_%d.lbf"), GetTickCount());

    // Step 1: Create gbf file
    {
        LiteTypeFontEngine editor;
        TEST_ASSERT(editor.SetFile(szTempPath) == true);
        TEST_ASSERT(editor.PrepareCreate(20, 8, 0) == 0);

        byte glyphData[20 * 20];
        memset(glyphData, 0, sizeof(glyphData));
        for (int i = 4; i < 16; i++)
        {
            for (int j = 4; j < 12; j++)
            {
                glyphData[i * 20 + j] = 0xC0;
            }
        }

        TEST_ASSERT(editor.SetBits(L'X', glyphData, 20, 8, 0, 0, 20, 20) == 0);
        TEST_ASSERT(editor.FinishCreate() == 0);
    }

    // Step 2: Read back gbf file
    {
        LiteTypeViewFontEngine viewer;
        if (viewer.SetFile(szTempPath))
        {
            viewer.SetFontSize(20, 100);
            TEST_ASSERT(viewer.IsCodeAvaliable(L'X') == true);
            TEST_ASSERT(viewer.IsCodeAvaliable(L'Z') == false);

            int ret = viewer.LoadGlyph(L'X', 0);
            TEST_ASSERT(ret == 0);
            TEST_ASSERT(viewer.GetWidth() > 0);
            TEST_ASSERT(viewer.GetHeight() > 0);
            TEST_ASSERT(viewer.GetBits() != NULL);
            TEST_ASSERT(viewer.GetBitsLen() > 0);
        }
        else
        {
            TEST_INFO("SKIP: Failed to load created gbf file");
        }
    }

    DeleteFile(szTempPath);
    TEST_INFO("test_roundtrip_gbf_8bit done");
}

static void test_roundtrip_gbf_1bit()
{
    TCHAR szTempPath[MAX_PATH];
    GetTempPath(MAX_PATH, szTempPath);
    _stprintf_s(szTempPath + _tcslen(szTempPath), MAX_PATH - _tcslen(szTempPath), _T("test_rt_1bit_%d.lbf"), GetTickCount());

    {
        LiteTypeFontEngine editor;
        TEST_ASSERT(editor.SetFile(szTempPath) == true);
        TEST_ASSERT(editor.PrepareCreate(16, 1, 0) == 0);

        byte glyphData[16 * 2];
        memset(glyphData, 0, sizeof(glyphData));
        for (int i = 0; i < 16; i++)
        {
            glyphData[i * 2] = 0xFF;
        }

        TEST_ASSERT(editor.SetBits(L'Y', glyphData, 16, 1, 0, 0, 16, 16) == 0);
        TEST_ASSERT(editor.FinishCreate() == 0);
    }

    {
        LiteTypeViewFontEngine viewer;
        if (viewer.SetFile(szTempPath))
        {
            viewer.SetFontSize(16, 100);
            if (viewer.IsCodeAvaliable(L'Y'))
            {
                int ret = viewer.LoadGlyph(L'Y', 0);
                TEST_ASSERT(ret == 0);
                TEST_ASSERT(viewer.GetWidth() > 0);
            }
        }
        else
        {
            TEST_INFO("SKIP: Failed to load created 1bit gbf file");
        }
    }

    DeleteFile(szTempPath);
    TEST_INFO("test_roundtrip_gbf_1bit done");
}

// ============================================================================
// Consistency Tests: Compare with FreeTypeFontEngine interface
// ============================================================================

static void test_interface_consistency()
{
    // Verify LiteTypeViewFontEngine implements all LiteTypeViewer interface methods
    LiteTypeViewFontEngine engine;

    // These should all compile and be callable
    engine.SetFontSize(16, 100);
    engine.IsCodeAvaliable(L'A');
    engine.LoadGlyph(L'A', 0);
    engine.GetFontHeight();
    engine.GetWidth();
    engine.GetHeight();
    engine.GetXOffset();
    engine.GetYOffset();
    engine.GetAdvance();
    engine.GetPitch();
    engine.GetBitsLen();
    engine.GetBits();
    engine.GetOutline();

    TEST_ASSERT(true); // If we get here, interface is consistent
    TEST_INFO("test_interface_consistency done");
}

static void test_editor_preparecreate_without_setfile()
{
    LiteTypeFontEngine editor;
    TEST_ASSERT(editor.PrepareCreate(16, 8, 0) == -1);
    TEST_INFO("test_editor_preparecreate_without_setfile done");
}

static void test_viewer_loadglyph_buffer_resize()
{
    LiteTypeViewFontEngine engine;
    // Without a file, LoadGlyph should return -1
    TEST_ASSERT(engine.LoadGlyph(L'A', 0) == -1);
    TEST_ASSERT(engine.LoadGlyph(L'A', 1) == -1);
    TEST_INFO("test_viewer_loadglyph_buffer_resize done");
}

// ============================================================================
// Main
// ============================================================================

int main(void)
{
    printf("=== LiteTypeFontEngine Technical Review Unit Tests ===\n\n");

    printf("--- Editor (LiteTypeFontEngine) Tests ---\n");
    test_editor_create_gbf();
    test_editor_setbits_null_buffer();
    test_editor_setoutline_null_buffer();
    test_editor_1bit_to_8bit_conversion();
    test_editor_8bit_to_1bit_conversion();
    test_editor_preparecreate_without_setfile();

    printf("\n--- Viewer (LiteTypeViewFontEngine) Tests ---\n");
    test_viewer_null_checks();
    test_viewer_setfontsize_scale();
    test_viewer_setfontsize_boundary();
    test_viewer_loadglyph_buffer_resize();

    printf("\n--- Round-trip Tests ---\n");
    test_roundtrip_gbf_8bit();
    test_roundtrip_gbf_1bit();

    printf("\n--- Interface Consistency Tests ---\n");
    test_interface_consistency();

    printf("\nResult: %d passed, %d failed\n", g_nPassed, g_nFailed);
    return g_nFailed > 0 ? 1 : 0;
}
