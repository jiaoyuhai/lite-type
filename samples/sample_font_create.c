/**
 * @file sample_font_create.c
 * @brief 使用 Creator API 创建 LBF 位图字体文件示例（仅 Win32 平台）
 * @author Gemsea (jiaoyuhai@foxmail.com)
 * @copyright Copyright (c) 2025, BZI
 * @date 2025-05-19
 */

#include "LiteType.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef WIN32

/**
 * @brief 创建 LBF 位图字体文件并验证
 * @return 成功返回 0，失败返回 -1
 */
int main(void)
{
    LTHANDLE library = NULL;
    LTHANDLE creator = NULL;
    LTHANDLE loader = NULL;
    LT_Bitmap bitmap = NULL;
    LT_DataRec datarec;
    LT_UINT32 count;
    LT_UINT16 code;
    int ret;

    library = LiteType_Init();
    if (!library)
    {
        printf("LiteType_Init failed\n");
        return -1;
    }

    creator = LiteType_Creator_New(library, "output.lbf");
    if (!creator)
    {
        printf("LiteType_Creator_New failed\n");
        LiteType_Done(library);
        return -1;
    }

    ret = LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, 8);
    if (ret != 0)
    {
        printf("SetParam BITCOUNT failed\n");
        LiteType_Creator_Done(creator);
        LiteType_Done(library);
        return -1;
    }

    ret = LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, 1);
    if (ret != 0)
    {
        printf("SetParam COMPRESS failed\n");
        LiteType_Creator_Done(creator);
        LiteType_Done(library);
        return -1;
    }

    for (code = 0x20; code <= 0x7E; code++)
    {
        bitmap = LiteType_Bitmap_New(library, 12, 16, 8, NULL);
        if (!bitmap)
        {
            printf("Bitmap_New failed for code 0x%04X\n", code);
            LiteType_Creator_Done(creator);
            LiteType_Done(library);
            return -1;
        }

        bitmap->xoffset = 0;
        bitmap->yoffset = -2;
        bitmap->advance = 12;
        bitmap->fontheight = 16;

        {
            LT_UINT32 i;
            LT_UINT32 bufSize = (LT_UINT32)bitmap->pitch * bitmap->height;
            for (i = 0; i < bufSize; i++)
            {
                bitmap->buffer[i] = (LT_BYTE)((i * 255) / (bufSize > 1 ? bufSize - 1 : 1));
            }
        }

        datarec.format = LT_FORMAT_BITMAP;
        datarec.length = LiteType_CalcBitmapBufferSize(bitmap->width, bitmap->height, bitmap->bitcount);
        datarec.data = bitmap;

        ret = LiteType_Creator_SaveChar(creator, code, &datarec);
        if (ret != 0)
        {
            printf("SaveChar failed for code 0x%04X\n", code);
            LiteType_Bitmap_Done(library, bitmap);
            LiteType_Creator_Done(creator);
            LiteType_Done(library);
            return -1;
        }

        LiteType_Bitmap_Done(library, bitmap);
        bitmap = NULL;
    }

    ret = LiteType_Creator_Flush(creator);
    if (ret != 0)
    {
        printf("Creator_Flush failed\n");
        LiteType_Creator_Done(creator);
        LiteType_Done(library);
        return -1;
    }

    LiteType_Creator_Done(creator);
    creator = NULL;

    loader = LiteType_Loader_New(library, "output.lbf");
    if (!loader)
    {
        printf("Loader_New failed\n");
        LiteType_Done(library);
        return -1;
    }

    count = LiteType_Loader_GetCount(loader);
    printf("Font created successfully, char count: %u\n", count);

    LiteType_Loader_Done(loader);
    LiteType_Done(library);

    return 0;
}

#else

int main(void)
{
    printf("This sample requires Win32 platform\n");
    return 0;
}

#endif
