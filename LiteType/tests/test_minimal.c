#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "LiteType.h"
#include "LiteType_Def.h"
#include "LiteTypeSystem.h"

static LTHANDLE g_library = NULL;

static LT_Bitmap createTestBitmap(int width, int height, int bitcount, unsigned int seed)
{
    LT_Bitmap bitmap = LiteType_Bitmap_New(g_library, width, height, bitcount, 0);
    if (!bitmap) return NULL;
    bitmap->fontheight = height;

    LT_UINT32 bufSize = bitmap->bufSize;
    LT_BYTE *buf = bitmap->buffer;
    unsigned int state = seed;

    for (LT_UINT32 i = 0; i < bufSize; i++)
    {
        state = state * 1103515245 + 12345;
        buf[i] = (LT_BYTE)(state >> 16);
    }
    return bitmap;
}

static int writeGlyphFile(const char* path, LT_UINT16 code, LT_Bitmap bitmap)
{
    LTHANDLE creator = LiteType_Creator_New(g_library, path);
    LT_DataRec data;
    int ret;

    if (!creator) return -1;

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, (LT_UINT32)bitmap->bitcount);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, 0);

    LT_MEMSET(&data, 0, sizeof(data));
    data.format = LT_FORMAT_BITMAP;
    data.data   = bitmap;
    data.length = LiteType_CalcBitmapBufferSize(bitmap->width, bitmap->height, bitmap->bitcount);

    if (LiteType_Creator_SaveChar(creator, code, &data) != 0)
    {
        LiteType_Creator_Done(creator);
        return -1;
    }

    ret = LiteType_Creator_Flush(creator);
    LiteType_Creator_Done(creator);
    return ret;
}

static int loadGlyphBitmap(const char* path, LT_UINT16 code, LT_INT16 size,
                           LT_INT16 bitcount, LT_Bitmap* outBitmap)
{
    LTHANDLE loader = LiteType_Loader_New(g_library, path);
    LTHANDLE layout;
    LT_Bitmap temp = NULL;
    int ret;

    if (!loader)
    {
        printf("ERR: Loader_New failed\n");
        return -1;
    }

    layout = LiteType_Layout_New(loader, size, bitcount, 0, 0);
    if (!layout)
    {
        printf("ERR: Layout_New failed\n");
        LiteType_Loader_Done(loader);
        return -1;
    }

    ret = LiteType_Layout_LoadChar(layout, code, &temp);
    if (ret == 0 && temp)
    {
        LT_UINT32 dataSize = (LT_UINT32)temp->pitch * temp->height;
        *outBitmap = LiteType_Bitmap_New(g_library, temp->width, temp->height,
                                          temp->bitcount, NULL);
        if (*outBitmap)
        {
            LT_MEMCPY((*outBitmap)->buffer, temp->buffer, dataSize);
            (*outBitmap)->xoffset   = temp->xoffset;
            (*outBitmap)->yoffset   = temp->yoffset;
            (*outBitmap)->advance   = temp->advance;
            (*outBitmap)->fontheight = temp->fontheight;
        }
    }

    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    return ret;
}

static void buildTempPath(const char* ext, char* outPath, size_t outPathLen)
{
    char tmpDir[MAX_PATH];
    GetTempPathA(sizeof(tmpDir), tmpDir);
    snprintf(outPath, outPathLen, "%slitetype_minimal_%lu.%s",
             tmpDir, (unsigned long)GetTickCount64(), ext);
}

int main(void)
{
    char path[MAX_PATH];
    LT_Bitmap srcBitmap = NULL;
    LT_Bitmap decodedBitmap = NULL;
    int result = 1;

    g_library = LiteType_Init();
    if (!g_library)
    {
        printf("ERR: LiteType_Init failed\n");
        return 1;
    }

    srcBitmap = createTestBitmap(16, 16, 8, 0xAAAA);
    if (!srcBitmap)
    {
        printf("ERR: createTestBitmap failed\n");
        goto cleanup;
    }

    buildTempPath("lbf", path, sizeof(path));

    if (writeGlyphFile(path, (LT_UINT16)L'Z', srcBitmap) != 0)
    {
        printf("ERR: writeGlyphFile failed\n");
        goto cleanup;
    }

    if (loadGlyphBitmap(path, (LT_UINT16)L'Z', srcBitmap->fontheight, 8, &decodedBitmap) != 0)
    {
        printf("ERR: loadGlyphBitmap failed\n");
        goto cleanup;
    }

    if (decodedBitmap)
    {
        printf("OK: decoded w=%d h=%d pitch=%d bitcount=%d fontheight=%d\n",
               decodedBitmap->width, decodedBitmap->height,
               decodedBitmap->pitch, decodedBitmap->bitcount,
               decodedBitmap->fontheight);
    }

    result = 0;
    printf("ALL PASSED\n");

cleanup:
    if (decodedBitmap) LiteType_Bitmap_Done(g_library, decodedBitmap);
    if (srcBitmap) LiteType_Bitmap_Done(g_library, srcBitmap);
    DeleteFileA(path);
    if (g_library) LiteType_Done(g_library);

    return result;
}
