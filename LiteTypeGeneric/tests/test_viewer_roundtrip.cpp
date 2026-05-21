/**
 * @file test_viewer_roundtrip.cpp
 * @brief 验证 LiteTypeViewFontEngine 对 GBF/GVF 文件的真实打开链路
 */

#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <tchar.h>
#include "../LiteTypeFontEngine.h"
#include "../../LiteType/LiteType.h"

static int g_nPassed = 0;
static int g_nFailed = 0;

#define TEST_ASSERT(cond) do { \
    if (cond) { g_nPassed++; } \
    else { printf("FAIL at %s:L%d: %s\n", __FILE__, __LINE__, #cond); g_nFailed++; } \
} while(0)

static void buildTempPath(const TCHAR* ext, TCHAR* outPath, size_t outPathLen)
{
    DWORD baseLen = GetTempPath((DWORD)outPathLen, outPath);
    _sntprintf_s(
        outPath + baseLen,
        outPathLen - baseLen,
        _TRUNCATE,
        _T("viewer_roundtrip_%lu.%s"),
        (unsigned long)GetTickCount(),
        ext);
}

static void fillBitmapPattern(unsigned char* buffer, int width, int height)
{
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            buffer[y * width + x] = (unsigned char)(((x * 23) + (y * 17) + (x ^ y)) & 0xFF);
        }
    }
}

static LT_Outline createTestOutline(LTHANDLE library, int shiftX, int shiftY)
{
    LT_Outline outline = LiteType_Outline_New(library, 2, 4);
    if (!outline)
    {
        return NULL;
    }

    outline->width = 20 << 6;
    outline->height = 18 << 6;
    outline->xoffset = (-2 + shiftX) << 6;
    outline->yoffset = (3 + shiftY) << 6;
    outline->advance = 21 << 6;
    outline->fontheight = 60 << 6;

    outline->contours[0] = 1;
    outline->contours[1] = 3;

    outline->points[0].x = (LT_INT16)((1 + shiftX) << 6);
    outline->points[0].y = (LT_INT16)((1 + shiftY) << 6);
    outline->tags[0] = 1;
    outline->points[1].x = (LT_INT16)((4 + shiftX) << 6);
    outline->points[1].y = (LT_INT16)((1 + shiftY) << 6);
    outline->tags[1] = 1;
    outline->points[2].x = (LT_INT16)((4 + shiftX) << 6);
    outline->points[2].y = (LT_INT16)((5 + shiftY) << 6);
    outline->tags[2] = 1;
    outline->points[3].x = (LT_INT16)((1 + shiftX) << 6);
    outline->points[3].y = (LT_INT16)((5 + shiftY) << 6);
    outline->tags[3] = 1;

    return outline;
}

static void test_viewer_roundtrip_gbf_scan_and_load(void)
{
    const int glyphWidth = 12;
    const int glyphHeight = 10;
    const int fontHeight = 20;
    const int codeA = L'A';
    const int codeB = L'B';
    const int codeCjk = 0x4E2D;
    TCHAR path[MAX_PATH];
    unsigned char bitmap[glyphWidth * glyphHeight];

    buildTempPath(_T("lbf"), path, MAX_PATH);
    fillBitmapPattern(bitmap, glyphWidth, glyphHeight);

    {
        LiteTypeFontEngine editor;
        TEST_ASSERT(editor.SetFile(path) == true);
        TEST_ASSERT(editor.PrepareCreate(fontHeight, 8, false) == 0);
        TEST_ASSERT(editor.SetBits(codeA, bitmap, glyphWidth, glyphHeight, 8, -1, 2, glyphWidth + 1, fontHeight) == 0);
        TEST_ASSERT(editor.SetBits(codeB, bitmap, glyphWidth, glyphHeight, 8, -1, 2, glyphWidth + 1, fontHeight) == 0);
        TEST_ASSERT(editor.SetBits(codeCjk, bitmap, glyphWidth, glyphHeight, 8, -1, 2, glyphWidth + 1, fontHeight) == 0);
        TEST_ASSERT(editor.FinishCreate() == 0);
    }

    {
        LiteTypeViewFontEngine viewer;
        TEST_ASSERT(viewer.SetFile(path) == true);
        viewer.SetFontSize(fontHeight, 100);

        TEST_ASSERT(viewer.IsCodeAvaliable(codeA) == true);
        TEST_ASSERT(viewer.IsCodeAvaliable(codeB) == true);
        TEST_ASSERT(viewer.IsCodeAvaliable(codeCjk) == true);
        TEST_ASSERT(viewer.IsCodeAvaliable(L'Z') == false);

        TEST_ASSERT(viewer.LoadGlyph(codeA, 0) == 0);
        {
            LT_Bitmap bitmapView = viewer.GetBitmap();
            TEST_ASSERT(bitmapView != NULL);
            if (bitmapView)
            {
                TEST_ASSERT(bitmapView->width > 0);
                TEST_ASSERT(bitmapView->height > 0);
                TEST_ASSERT(bitmapView->advance > 0);
                TEST_ASSERT(bitmapView->buffer != NULL);
            }
        }
    }

    DeleteFile(path);
}

static void test_viewer_roundtrip_gvf_scan_and_outline(void)
{
    const int fontHeight = 20;
    const int scaledFontHeight = 40;
    const int codeA = L'A';
    const int codeB = L'B';
    const int codeCjk = 0x4E2D;
    TCHAR path[MAX_PATH];
    LTHANDLE library = LiteType_Init();

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    buildTempPath(_T("lvf"), path, MAX_PATH);
    {
        LT_Outline outlineA = createTestOutline(library, 0, 0);
        LT_Outline outlineB = createTestOutline(library, 1, 0);
        LT_Outline outlineCjk = createTestOutline(library, 0, 1);

        TEST_ASSERT(outlineA != NULL);
        TEST_ASSERT(outlineB != NULL);
        TEST_ASSERT(outlineCjk != NULL);

        if (outlineA && outlineB && outlineCjk)
        {
            LiteTypeFontEngine editor;
            TEST_ASSERT(editor.SetFile(path) == true);
            TEST_ASSERT(editor.PrepareCreate(fontHeight, 8, false) == 0);
            TEST_ASSERT(editor.SetOutline(codeA, (byte*)outlineA, outlineA->width, outlineA->height, outlineA->xoffset, outlineA->yoffset, outlineA->advance, outlineA->fontheight) == 0);
            TEST_ASSERT(editor.SetOutline(codeB, (byte*)outlineB, outlineB->width, outlineB->height, outlineB->xoffset, outlineB->yoffset, outlineB->advance, outlineB->fontheight) == 0);
            TEST_ASSERT(editor.SetOutline(codeCjk, (byte*)outlineCjk, outlineCjk->width, outlineCjk->height, outlineCjk->xoffset, outlineCjk->yoffset, outlineCjk->advance, outlineCjk->fontheight) == 0);
            TEST_ASSERT(editor.FinishCreate() == 0);
        }

        if (outlineA) LiteType_Outline_Done(library, outlineA);
        if (outlineB) LiteType_Outline_Done(library, outlineB);
        if (outlineCjk) LiteType_Outline_Done(library, outlineCjk);
    }

    {
        LiteTypeViewFontEngine viewer;
        TEST_ASSERT(viewer.SetFile(path) == true);
        viewer.SetFontSize(fontHeight, 100);

        TEST_ASSERT(viewer.IsCodeAvaliable(codeA) == true);
        TEST_ASSERT(viewer.IsCodeAvaliable(codeB) == true);
        TEST_ASSERT(viewer.IsCodeAvaliable(codeCjk) == true);
        TEST_ASSERT(viewer.IsCodeAvaliable(L'Z') == false);

        TEST_ASSERT(viewer.LoadGlyph(codeA, 1) == 0);
        TEST_ASSERT(viewer.GetOutline() != NULL);
        {
            LT_Bitmap bitmapView = viewer.GetBitmap();
            TEST_ASSERT(bitmapView != NULL);
            if (bitmapView)
            {
                TEST_ASSERT(bitmapView->width > 0);
                TEST_ASSERT(bitmapView->height > 0);
                TEST_ASSERT(bitmapView->advance > 0);
                TEST_ASSERT(bitmapView->fontheight == fontHeight);
                TEST_ASSERT(bitmapView->buffer != NULL);
            }
        }

        viewer.SetFontSize(fontHeight, 200);
        TEST_ASSERT(viewer.LoadGlyph(codeA, 1) == 0);
        {
            LT_Bitmap bitmapView = viewer.GetBitmap();
            TEST_ASSERT(bitmapView != NULL);
            if (bitmapView)
            {
                TEST_ASSERT(bitmapView->fontheight == scaledFontHeight);
                TEST_ASSERT(bitmapView->advance > 0);
            }
        }
    }

    DeleteFile(path);
    LiteType_Done(library);
}

int main(void)
{
    printf("=== LiteTypeViewFontEngine Roundtrip Tests ===\n\n");

    test_viewer_roundtrip_gbf_scan_and_load();
    test_viewer_roundtrip_gvf_scan_and_outline();

    printf("\nResult: %d passed, %d failed\n", g_nPassed, g_nFailed);
    return g_nFailed > 0 ? 1 : 0;
}
