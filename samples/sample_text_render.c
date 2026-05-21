/**
 * @file sample_text_render.c
 * @brief LiteType 字体引擎文本渲染示例
 * @details 展示基于 LiteType API 的完整文本渲染流程，包括 UTF-8 转 UTF-16LE、
 *          文本测量、RGB565 Alpha 混合渲染、多行对齐等功能。
 * @author Gemsea (jiaoyuhai@foxmail.com)
 * @copyright Copyright (c) 2025, BZI
 * @date 2025-05-19
 */

#include "LiteType.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RGB565_GET_R(color)       ((unsigned short)((color) >> 11))
#define RGB565_GET_G(color)       ((unsigned short)((unsigned short)((color) << 5) >> 10))
#define RGB565_GET_B(color)       ((unsigned short)((unsigned short)((color) << 11) >> 11))
#define RGB565_GET_RGB(r,g,b)     ((unsigned short)(((r) << 11) | ((g) << 5) | (b)))

#define ALIGN_H_LEFT     0x01
#define ALIGN_H_CENTER   0x02
#define ALIGN_H_RIGHT    0x04
#define ALIGN_V_TOP      0x08
#define ALIGN_V_CENTER   0x10
#define ALIGN_V_BOTTOM   0x20

typedef struct _LTFont {
    LTHANDLE  pLibrary;
    LTHANDLE  pLoader;
    LTHANDLE  pLayout;
    int       nHeight;
} LTFont;

/**
 * @brief 将UTF-8字符串转换为UTF-16LE编码
 * @param utf8 输入的UTF-8字符串
 * @param utf16_buf 输出缓冲区，用于存储转换后的UTF-16LE数据
 * @param buf_size 输出缓冲区的大小（以UTF-16字符数为单位）
 * @return 成功转换的UTF-16字符数（不含终止符），失败返回0
 */
size_t utf8_to_utf16le(const char* utf8, LT_WCHAR* utf16_buf, size_t buf_size)
{
    if (!utf8 || !utf16_buf || buf_size == 0) return 0;

    const unsigned char* p = (const unsigned char*)utf8;
    size_t idx = 0;

    while (*p && idx < buf_size) {
        if ((*p & 0x80) == 0) {
            utf16_buf[idx++] = (LT_WCHAR)*p;
            p++;
        } else if ((*p & 0xE0) == 0xC0) {
            LT_UINT32 code = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
            utf16_buf[idx++] = (LT_WCHAR)code;
            p += 2;
        } else if ((*p & 0xF0) == 0xE0) {
            LT_UINT32 code = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            utf16_buf[idx++] = (LT_WCHAR)code;
            p += 3;
        } else if ((*p & 0xF8) == 0xF0) {
            LT_UINT32 code = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
                           ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
            code -= 0x10000;
            utf16_buf[idx++] = 0xD800 | (LT_WCHAR)((code >> 10) & 0x03FF);
            utf16_buf[idx++] = 0xDC00 | (LT_WCHAR)(code & 0x03FF);
            p += 4;
        } else {
            p++;
        }
    }

    utf16_buf[idx] = 0x0000;
    return idx;
}

/**
 * @brief 验证位图有效性
 * @param bmp 待验证的位图对象指针
 * @return LT_TRUE 有效，LT_FALSE 无效
 */
LT_BOOL LTFont_ValidateBitmap(LT_Bitmap bmp)
{
    if (bmp == NULL) {
        return LT_FALSE;
    }
    if (bmp->buffer == NULL || bmp->width == 0 || bmp->height == 0) {
        return LT_FALSE;
    }
    if (bmp->bitcount != 8) {
        return LT_FALSE;
    }
    return LT_TRUE;
}

/**
 * @brief 测量文本宽度
 * @param pMe 字体对象指针
 * @param pcText 待测量的UTF-16文本
 * @param nChars 字符数
 * @param nHSpace 水平间距
 * @param nMaxWidth 最大宽度限制（<=0表示不限制）
 * @param pnCharFits 输出：实际可容纳的字符数
 * @param pnPixels 输出：实际像素宽度
 * @return 0 成功，-1 失败
 */
int LTFont_MeasureText(LTFont* pMe, const LT_WCHAR* pcText, int nChars, int nHSpace,
    int nMaxWidth, int* pnCharFits, int* pnPixels)
{
    int nFits, nTotalWidth = 0;
    LT_WCHAR ch;

    if (pMe->pLayout == NULL) {
        return -1;
    }

    if (!pcText) {
        return 0;
    }

    if (nMaxWidth <= 0) {
        nMaxWidth = 0x0FFFFFFF;
    }

    for (nFits = 0; nFits < nChars; nFits++) {
        ch = *pcText++;
        if (ch < ' ') {
            continue;
        }

        {
            LT_MetricRec metric;
            LT_INT16 chWidth = 0;
            if (LiteType_Layout_GetMetric(pMe->pLayout, ch, &metric) == 0) {
                chWidth = metric.advance;
            }
            nTotalWidth += chWidth + nHSpace;
        }

        if (nTotalWidth >= nMaxWidth) {
            nTotalWidth = nMaxWidth;
            break;
        }
    }

    if (pnCharFits) {
        *pnCharFits = nFits;
    }

    if (pnPixels) {
        *pnPixels = nTotalWidth;
    }

    return 0;
}

/**
 * @brief 将字符渲染到RGB565帧缓冲区
 * @param pMe 字体对象指针
 * @param pBmp 帧缓冲区指针
 * @param nPitch 帧缓冲区行字节数
 * @param pcText 待渲染的UTF-16文本
 * @param nChars 字符数
 * @param nHSpace 水平间距
 * @param x 起始X坐标（笔位置）
 * @param xMin X最小裁剪值
 * @param xMax X最大裁剪值
 * @param sy 起始Y坐标（笔位置/基线位置）
 * @param dy 绘制高度
 * @param clrText 前景色（RGB565）
 * @param clrBack 背景色（RGB565）
 * @param bTransparency 是否透明模式
 * @param pOutWidth 输出：实际绘制宽度
 */
void LTFont_DrawCharRGB565(LTFont* pMe, LT_BYTE* pBmp, int nPitch, const LT_WCHAR* pcText,
    int nChars, int nHSpace, int x, int xMin, int xMax, int sy, int dy,
    LT_UINT16 clrText, LT_UINT16 clrBack, LT_BOOL bTransparency, int* pOutWidth)
{
    int i, dispWidth = 0;
    LT_UINT16 cText, cBack;
    LT_WCHAR ch;
    LT_Bitmap charBmp;
    LT_INT16 foreR, foreG, foreB, backR, backG, backB, diffR, diffG, diffB;

    int original_nPitch = nPitch;

    cText = (LT_UINT16)(clrText & 0xFFFF);
    cBack = (LT_UINT16)(clrBack & 0xFFFF);

    nPitch >>= 1;

    foreR = RGB565_GET_R(cText);
    foreG = RGB565_GET_G(cText);
    foreB = RGB565_GET_B(cText);
    backR = RGB565_GET_R(cBack);
    backG = RGB565_GET_G(cBack);
    backB = RGB565_GET_B(cBack);
    diffR = foreR - backR;
    diffG = foreG - backG;
    diffB = foreB - backB;

    for (i = 0; i < nChars && pcText[i]; i++) {
        ch = pcText[i];
        if (ch < ' ') continue;

        if (0 != LiteType_Layout_LoadChar(pMe->pLayout, ch, &charBmp))
            continue;
        if (LTFont_ValidateBitmap(charBmp) != LT_TRUE)
            continue;

        int pen_x = x;
        int pen_y = sy;

        int bmp_w = charBmp->width;
        int bmp_h = charBmp->height;
        int bmp_pitch = charBmp->pitch;
        int nAdvance = charBmp->advance;

        int bx = pen_x + charBmp->xoffset;
        int by = pen_y + charBmp->yoffset;

        int src_x0 = 0;
        int src_x1 = bmp_w;
        if (bx < xMin)
            src_x0 = xMin - bx;
        if (bx + bmp_w > xMax + 1)
            src_x1 = xMax + 1 - bx;
        if (src_x0 >= src_x1) {
            x = pen_x + nAdvance + nHSpace;
            dispWidth += nAdvance + nHSpace;
            continue;
        }

        int src_y0 = 0;
        int src_y1 = dy;
        if (src_y1 > bmp_h)
            src_y1 = bmp_h;
        if (src_y0 >= src_y1) {
            x = pen_x + nAdvance + nHSpace;
            dispWidth += nAdvance + nHSpace;
            continue;
        }

        int draw_w = src_x1 - src_x0;
        int draw_h = src_y1 - src_y0;
        int dst_x = bx + src_x0;
        int dst_y_base = by + src_y0;

        LT_BYTE *pSrcBase = charBmp->buffer + src_y0 * bmp_pitch;

        if (bTransparency) {
            for (int row = 0; row < draw_h; row++) {
                LT_BYTE *sp = pSrcBase + row * bmp_pitch + src_x0;
                LT_UINT16 *dp = (LT_UINT16*)(pBmp + (dst_y_base + row) * original_nPitch) + dst_x;
                for (int col = 0; col < draw_w; col++) {
                    switch (sp[col]) {
                    case 0:
                        break;
                    case 0xFF:
                        dp[col] = cText;
                        break;
                    default: {
                        LT_UINT16 cur = dp[col];
                        LT_INT16 curR = RGB565_GET_R(cur);
                        LT_INT16 curG = RGB565_GET_G(cur);
                        LT_INT16 curB = RGB565_GET_B(cur);
                        LT_INT16 blendedR = (((foreR - curR) * sp[col]) >> 8) + curR;
                        LT_INT16 blendedG = (((foreG - curG) * sp[col]) >> 8) + curG;
                        LT_INT16 blendedB = (((foreB - curB) * sp[col]) >> 8) + curB;
                        dp[col] = (LT_UINT16)RGB565_GET_RGB(blendedR, blendedG, blendedB);
                        break;
                    }
                    }
                }
            }
        } else {
            for (int row = 0; row < draw_h; row++) {
                LT_BYTE *sp = pSrcBase + row * bmp_pitch + src_x0;
                LT_UINT16 *dp = (LT_UINT16*)(pBmp + (dst_y_base + row) * original_nPitch) + dst_x;
                for (int col = 0; col < draw_w; col++) {
                    switch (sp[col]) {
                    case 0:
                        dp[col] = cBack;
                        break;
                    case 0xFF:
                        dp[col] = cText;
                        break;
                    default: {
                        LT_INT16 r = ((diffR * sp[col]) >> 8) + backR;
                        LT_INT16 g = ((diffG * sp[col]) >> 8) + backG;
                        LT_INT16 b = ((diffB * sp[col]) >> 8) + backB;
                        dp[col] = (LT_UINT16)RGB565_GET_RGB(r, g, b);
                        break;
                    }
                    }
                }
            }
        }

        x = pen_x + nAdvance + nHSpace;
        dispWidth += nAdvance + nHSpace;
    }

    if (pOutWidth) {
        *pOutWidth = dispWidth;
    }
}

/**
 * @brief 绘制文本到帧缓冲区
 * @param pMe 字体对象指针
 * @param pFrameBuf 帧缓冲区指针
 * @param nPitch 帧缓冲区行字节数
 * @param xMin 绘制区域左边
 * @param yMin 绘制区域上边
 * @param xMax 绘制区域右边
 * @param yMax 绘制区域下边
 * @param str UTF-8文本字符串
 * @param clrText 前景色（RGB565）
 * @param clrBack 背景色（RGB565）
 * @param hSpace 水平间距
 * @param vSpace 垂直间距
 * @param align 对齐标志
 */
void LTFont_DrawText(LTFont* pMe, LT_BYTE* pFrameBuf, int nPitch,
    int xMin, int yMin, int xMax, int yMax,
    const char* str, LT_UINT16 clrText, LT_UINT16 clrBack,
    int hSpace, int vSpace, int align)
{
    LT_WCHAR *pwStr, *wc, *wstr;
    int sl, rc, linewidth;
    int xp, yp;

    if (pMe == NULL || pMe->pLayout == NULL) return;
    if (str == NULL) return;
    if ((yMax - yMin + 1) < pMe->nHeight) return;

    rc = 1;
    sl = 0;
    const char *c = str;
    while (*c != 0) {
        if (*c == '\n') rc++;
        c++;
        sl++;
    }

    pwStr = (LT_WCHAR*)malloc((size_t)((sl + 1) * sizeof(LT_WCHAR)));
    if (pwStr == NULL) return;
    utf8_to_utf16le(str, pwStr, (size_t)(sl + 1));
    wstr = pwStr;

    yp = 0;
    if (align & (ALIGN_V_CENTER | ALIGN_V_BOTTOM)) {
        yp = yMax - yMin + 1;
        yp -= pMe->nHeight * rc;
        yp -= vSpace * (rc - 1);
        if (yp < 0) goto __exit;
    }
    if (align & ALIGN_V_CENTER) yp >>= 1;
    yp += yMin;

    while (*wstr) {
        sl = 0;
        wc = wstr;
        xp = xMax - xMin + 1;
        while ((*wc != 0) && (*wc != '\n')) {
            wc++;
            sl++;
        }

        linewidth = 0;
        LTFont_MeasureText(pMe, wstr, sl, hSpace, -1, NULL, &linewidth);
        xp -= linewidth;
        if (xp < 0) goto __exit;

        if (align & ALIGN_H_LEFT) xp = 0;
        else if (align & ALIGN_H_CENTER) xp >>= 1;
        xp += xMin;

        LTFont_DrawCharRGB565(pMe, pFrameBuf, nPitch, wstr, sl, hSpace,
            xp, xp, xp + linewidth, yp, pMe->nHeight, clrText, clrBack, LT_FALSE, NULL);

        wstr = wc;
        if (*wstr == 0) break;
        wstr++;
        yp += pMe->nHeight + vSpace;
    }

__exit:
    if (pwStr) free((void*)pwStr);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("Usage: sample_text_render <font_file_path>\n");
        return 1;
    }

    const LT_CHAR *fontPath = argv[1];

    LTHANDLE library = LiteType_Init();
    if (!library) {
        printf("Error: LiteType_Init failed\n");
        return 1;
    }

    LTHANDLE loader = LiteType_Loader_New(library, fontPath);
    if (!loader) {
        printf("Error: LiteType_Loader_New failed for '%s'\n", fontPath);
        LiteType_Done(library);
        return 1;
    }

    LTHANDLE layout = LiteType_Layout_New(loader, 20, 8, LT_FALSE, LT_FALSE);
    if (!layout) {
        printf("Error: LiteType_Layout_New failed\n");
        LiteType_Loader_Done(loader);
        LiteType_Done(library);
        return 1;
    }

    LTFont font;
    font.pLibrary = library;
    font.pLoader  = loader;
    font.pLayout  = layout;
    font.nHeight  = 20;

    int fbWidth  = 320;
    int fbHeight = 240;
    int nPitch   = fbWidth * 2;
    LT_BYTE *pFrameBuf = (LT_BYTE*)malloc((size_t)(fbHeight * nPitch));
    if (!pFrameBuf) {
        printf("Error: framebuffer allocation failed\n");
        LiteType_Layout_Done(layout);
        LiteType_Loader_Done(loader);
        LiteType_Done(library);
        return 1;
    }
    memset(pFrameBuf, 0, (size_t)(fbHeight * nPitch));

    LTFont_DrawText(&font, pFrameBuf, nPitch, 0, 0, fbWidth - 1, fbHeight - 1,
        "Hello LiteType!\n你好世界", 0xFFFF, 0x0000, 0, 0, ALIGN_H_LEFT | ALIGN_V_TOP);

    printf("Text rendered to framebuffer\n");

    free(pFrameBuf);
    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    LiteType_Done(library);

    return 0;
}
