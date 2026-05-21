/**
 * @file sample_memory_font.c
 * @brief LiteType 内存加载示例 — 从嵌入式数据缓冲区加载字体
 * @author Gemsea (jiaoyuhai@foxmail.com)
 * @copyright Copyright (c) 2025, BZI
 * @date 2025-05-19
 * @details 演示在嵌入式场景下使用 LiteType_Loader_New_Memory 从内存缓冲区
 *          加载字体，展示同一 Loader 创建多个不同字号 Layout 的典型用法。
 */

#include "LiteType.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief LT 字体布局结构体
 * @details 封装单个字号的 Layout 句柄，多个布局可共享同一 Loader
 */
typedef struct _LTFontLayout {
    LTHANDLE pLayout;   ///< Layout 句柄
    int      nHeight;   ///< 字体高度（像素）
    int      bBold;     ///< 是否粗体
    int      bItalic;   ///< 是否斜体
} LTFontLayout;

/**
 * @brief 从共享 Loader 创建字体布局
 * @details 使用已有的 Loader 创建指定字号的 Layout
 * @param pLoader 已创建的 Loader 句柄
 * @param pFontLayout 布局实例指针，nHeight/bBold/bItalic 需预先设置
 * @return 0 成功，-1 失败
 */
int LTFontLayout_Create(LTHANDLE pLoader, LTFontLayout* pFontLayout)
{
    pFontLayout->pLayout = LiteType_Layout_New(pLoader,
                            (LT_INT16)pFontLayout->nHeight, 8,
                            (LT_BOOL)pFontLayout->bBold, (LT_BOOL)pFontLayout->bItalic);
    if (!pFontLayout->pLayout)
    {
        printf("Failed to create layout (size=%d)\n", pFontLayout->nHeight);
        return -1;
    }

    return 0;
}

/**
 * @brief 销毁字体布局
 * @details 释放 Layout 句柄并置 NULL
 * @param pFontLayout 布局实例指针
 */
void LTFontLayout_Destroy(LTFontLayout* pFontLayout)
{
    if (pFontLayout->pLayout)
    {
        LiteType_Layout_Done(pFontLayout->pLayout);
        pFontLayout->pLayout = NULL;
    }
}

/**
 * @brief 从文件读取全部内容到内存缓冲区
 * @param filepath 文件路径
 * @param pSize 输出缓冲区大小
 * @return 成功返回缓冲区指针，失败返回 NULL
 */
static unsigned char* read_file_to_buffer(const char* filepath, unsigned int* pSize)
{
    FILE* fp = fopen(filepath, "rb");
    if (!fp)
    {
        printf("Cannot open file: %s\n", filepath);
        return NULL;
    }

    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fileSize <= 0)
    {
        printf("Invalid file size: %ld\n", fileSize);
        fclose(fp);
        return NULL;
    }

    unsigned char* buffer = (unsigned char*)malloc((size_t)fileSize);
    if (!buffer)
    {
        printf("Failed to allocate %ld bytes\n", fileSize);
        fclose(fp);
        return NULL;
    }

    if (fread(buffer, 1, (size_t)fileSize, fp) != (size_t)fileSize)
    {
        printf("Failed to read file content\n");
        free(buffer);
        fclose(fp);
        return NULL;
    }

    fclose(fp);
    *pSize = (unsigned int)fileSize;
    return buffer;
}

/**
 * @brief 打印字符渲染度量信息
 * @param label 标签文本
 * @param bmp 位图指针
 */
static void print_metrics(const char* label, LT_Bitmap bmp)
{
    printf("[%s] width=%u height=%u xoffset=%d yoffset=%d advance=%d pitch=%u bitcount=%u fontheight=%d\n",
           label, bmp->width, bmp->height,
           bmp->xoffset, bmp->yoffset, bmp->advance,
           bmp->pitch, bmp->bitcount, bmp->fontheight);
}

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        printf("Usage: %s <font_file>\n", argv[0]);
        return 1;
    }

    unsigned int dwBufSize = 0;
    unsigned char* pFontData = read_file_to_buffer(argv[1], &dwBufSize);
    if (!pFontData)
    {
        return 1;
    }
    printf("Font data loaded: %u bytes\n", dwBufSize);

    LTHANDLE library = LiteType_Init();
    if (!library)
    {
        printf("LiteType_Init failed\n");
        free(pFontData);
        return 1;
    }

    LTHANDLE pLoader = LiteType_Loader_New_Memory(library, pFontData, (LT_INT32)dwBufSize);
    if (!pLoader)
    {
        printf("Failed to create loader from memory buffer\n");
        LiteType_Done(library);
        free(pFontData);
        return 1;
    }
    printf("Loader created from memory buffer\n");

    LTFontLayout layoutNormal;
    memset(&layoutNormal, 0, sizeof(LTFontLayout));
    layoutNormal.nHeight = 20;
    layoutNormal.bBold   = 0;
    layoutNormal.bItalic = 0;

    LTFontLayout layoutLarge;
    memset(&layoutLarge, 0, sizeof(LTFontLayout));
    layoutLarge.nHeight = 40;
    layoutLarge.bBold   = 0;
    layoutLarge.bItalic = 0;

    if (LTFontLayout_Create(pLoader, &layoutNormal) != 0)
    {
        printf("Failed to create normal layout\n");
        LiteType_Loader_Done(pLoader);
        LiteType_Done(library);
        free(pFontData);
        return 1;
    }

    if (LTFontLayout_Create(pLoader, &layoutLarge) != 0)
    {
        printf("Failed to create large layout\n");
        LTFontLayout_Destroy(&layoutNormal);
        LiteType_Loader_Done(pLoader);
        LiteType_Done(library);
        free(pFontData);
        return 1;
    }
    printf("Two layouts created from same loader: 20px and 40px\n");

    LT_Bitmap bmpNormal = NULL;
    if (LiteType_Layout_LoadChar(layoutNormal.pLayout, 'A', &bmpNormal) == 0 && bmpNormal)
    {
        print_metrics("Normal 20px", bmpNormal);
    }
    else
    {
        printf("[Normal 20px] Failed to render 'A'\n");
    }

    LT_Bitmap bmpLarge = NULL;
    if (LiteType_Layout_LoadChar(layoutLarge.pLayout, 'A', &bmpLarge) == 0 && bmpLarge)
    {
        print_metrics("Large  40px", bmpLarge);
    }
    else
    {
        printf("[Large  40px] Failed to render 'A'\n");
    }

    LTFontLayout_Destroy(&layoutNormal);
    LTFontLayout_Destroy(&layoutLarge);
    LiteType_Loader_Done(pLoader);
    LiteType_Done(library);
    free(pFontData);

    printf("Done.\n");
    return 0;
}
