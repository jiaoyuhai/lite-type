/**
 * @file sample_basic.c
 * @brief LiteType 字体引擎基础用法示例
 * @details 展示 LiteType 的最小使用流程：初始化、加载字体、设置参数、
 *          创建布局、渲染字符、打印度量信息、清理资源。
 * @author Gemsea (jiaoyuhai@foxmail.com)
 * @copyright Copyright (c) 2025, BZI
 * @date 2025-05-19
 */

#include "LiteType.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("Usage: sample_basic <font_file_path>\n");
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

    int ret = LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 256);
    if (ret != 0) {
        printf("Error: LiteType_Loader_SetParam failed (ret=%d)\n", ret);
        LiteType_Loader_Done(loader);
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

    LT_Bitmap bmp = NULL;
    ret = LiteType_Layout_LoadChar(layout, 0x41, &bmp);
    if (ret != 0 || !bmp) {
        printf("Error: LiteType_Layout_LoadChar failed (ret=%d)\n", ret);
        LiteType_Layout_Done(layout);
        LiteType_Loader_Done(loader);
        LiteType_Done(library);
        return 1;
    }

    printf("Glyph metrics for 'A' (0x41):\n");
    printf("  width    = %u\n", bmp->width);
    printf("  height   = %u\n", bmp->height);
    printf("  xoffset  = %d\n", bmp->xoffset);
    printf("  yoffset  = %d\n", bmp->yoffset);
    printf("  advance  = %d\n", bmp->advance);
    printf("  pitch    = %u\n", bmp->pitch);
    printf("  bitcount = %u\n", bmp->bitcount);

    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    LiteType_Done(library);

    return 0;
}
