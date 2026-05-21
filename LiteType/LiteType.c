/**
 * @brief LiteType 字体引擎核心实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 LiteType 引擎的初始化、销毁、位图管理、轮廓操作、
 *          格式注册与调度等核心功能。作为引擎的主入口文件，
 *          负责协调各子模块的初始化和资源管理。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#include "LiteTypeSerDes.h"
#include <string.h>

static LT_Format LiteType_Format_Init(LT_Library library);
static void      LiteType_FormatList_Done(LT_Library library);
static void      LiteType_Format_Insert(LT_Library library, LT_Format format);

//-----------------------------------------------------------------------------
// Library
//-----------------------------------------------------------------------------
LTHANDLE LiteType_Init(void)
{
    LiteTypeSerDes_Init();
    LT_Library ltLib = (LT_Library)LiteType_Malloc_Sys(sizeof(LT_LibraryRec));
    if (ltLib)
    {
        ltLib->ltMem = LiteType_Memory_New();
        ltLib->ltFormatHeader = LiteType_Format_Init(ltLib);
    }
    return ltLib;
}

void LiteType_Done(LTHANDLE library)
{
    LT_Library ltLib = (LT_Library)library;
    LiteType_FormatList_Done(ltLib);
    LiteType_Memory_Done(ltLib->ltMem);
    LiteType_Free_Sys(ltLib);
}
#ifdef ENABLE_LITECOMBINEFILE
extern LT_Format LiteCombineFile_Format_New(LT_Library library);
#endif
#ifdef ENABLE_LITEBITFILE
extern LT_Format LiteBitFile_Format_New(LT_Library library);
#endif
#ifdef ENABLE_TRUETYPEFILE
extern LT_Format TrueTypeFile_Format_New(LT_Library library);
#endif
#ifdef ENABLE_LITEVECTORFILE
extern LT_Format LiteVecFile_Format_New(LT_Library library);
#endif
static LT_Format LiteType_Format_Init(LT_Library library)
{
    LT_Format format = 0;
#ifdef ENABLE_LITECOMBINEFILE
    format = LiteCombineFile_Format_New(library);
    LiteType_Format_Insert(library, format);
#endif
#ifdef ENABLE_LITEBITFILE
    format = LiteBitFile_Format_New(library);
    LiteType_Format_Insert(library, format);
#endif
#ifdef ENABLE_TRUETYPEFILE
    format = TrueTypeFile_Format_New(library);
    LiteType_Format_Insert(library, format);
#endif
#ifdef ENABLE_LITEVECTORFILE
    format = LiteVecFile_Format_New(library);
    LiteType_Format_Insert(library, format);
#endif
    return library->ltFormatHeader;
}

static void LiteType_FormatList_Done(LT_Library library)
{
    LT_Format next;
    while (library->ltFormatHeader)
    {
        next = library->ltFormatHeader->next;
        LiteType_Format_Done(library->ltFormatHeader, library->ltMem);
        library->ltFormatHeader = next;
    }
}

static void LiteType_Format_Insert(LT_Library library, LT_Format format)
{
    if (format)
    {
        LT_Format curr = library->ltFormatHeader;
        library->ltFormatHeader = format;
        format->next = curr;
    }
}
//-----------------------------------------------------------------------------
// Bitmap
//-----------------------------------------------------------------------------
LT_Bitmap LiteType_Bitmap_New(LTHANDLE library, LT_UINT16 nWidth, LT_UINT16 nHeight, LT_UINT16 bitcount, LT_BYTE *pInitBuf)
{
    LT_Library ltLib = (LT_Library)library;
    LT_BitmapRec currBmp;
    LT_Bitmap bitmap;
    LT_INT32 nBufSize;
    
    currBmp.width       = nWidth;
    currBmp.height      = nHeight;
    currBmp.bitcount    = bitcount;
    currBmp.pitch       = LiteType_CalcPitch(nWidth, bitcount);
    nBufSize = (LT_INT32)LiteType_CalcBitmapBufferSize(nWidth, nHeight, bitcount);
    
    bitmap = (LT_Bitmap)LiteType_Malloc(ltLib->ltMem, sizeof(LT_BitmapRec));
    if (bitmap)
    {
        bitmap->width       = nWidth;
        bitmap->height      = nHeight;
        bitmap->bitcount    = bitcount;
        bitmap->pitch       = currBmp.pitch;
        bitmap->xoffset     = LT_XOFFSET_DEFAULT;
        bitmap->yoffset     = LT_YOFFSET_DEFAULT;
        bitmap->advance     = LT_ADVANCE_DEFAULT;
        bitmap->fontheight  = 0;
        bitmap->buffer      = (LT_BYTE *)LiteType_Malloc(ltLib->ltMem, nBufSize);
        if (!bitmap->buffer)
        {
            LiteType_Free(ltLib->ltMem, bitmap);
            return 0;
        }
        bitmap->bufSize = nBufSize;
        
        if (pInitBuf)
        {
            LT_MEMCPY(bitmap->buffer, pInitBuf, nBufSize);
        }
    }
    return bitmap;
}

void LiteType_Bitmap_Done(LTHANDLE library, LT_Bitmap bitmap)
{
    LT_Library ltLib = (LT_Library)library;
    LiteType_Free(ltLib->ltMem, bitmap->buffer);
    LiteType_Free(ltLib->ltMem, bitmap);
}

/**
 * @brief 确保 Bitmap buffer 容量足够容纳指定的 width/height/bitcount
 * @param library 库句柄
 * @param bitmap 目标位图
 * @param nWidth 所需宽度
 * @param nHeight 所需高度
 * @param nBitCount 所需位深
 * @return 0 成功，-1 失败
 */
int LiteType_Bitmap_EnsureCapacity(LTHANDLE library, LT_Bitmap bitmap, LT_UINT16 nWidth, LT_UINT16 nHeight, LT_UINT16 nBitCount)
{
    LT_Library ltLib = (LT_Library)library;
    LT_UINT32 nRequired = LiteType_CalcBitmapBufferSize(nWidth, nHeight, nBitCount);

    if (bitmap->bufSize >= nRequired)
    {
        return 0;
    }

    LT_BYTE *pNewBuf = (LT_BYTE *)LiteType_Realloc(ltLib->ltMem, bitmap->buffer, nRequired);
    if (!pNewBuf)
    {
        return -1;
    }
    bitmap->buffer = pNewBuf;
    bitmap->bufSize = nRequired;
    return 0;
}
#ifdef ENABLE_LITEVECTORFILE
//-----------------------------------------------------------------------------
// Outline
//-----------------------------------------------------------------------------
LT_Outline LiteType_Outline_New(LTHANDLE library, LT_UINT16 n_contours, LT_UINT16 n_points)
{
    LT_Library ltLib = (LT_Library)library;
    LT_UINT32 nContoursSize = n_contours * sizeof(LT_INT16);
    LT_UINT32 nPointsSize   = n_points * sizeof(LT_PointRec);
    LT_UINT32 nTagsSize     = n_points * sizeof(LT_BYTE);
    LT_UINT32 nContoursOff  = sizeof(LT_OutlineRec);
    LT_UINT32 nPointsOff    = LT_ALIGN_UP(nContoursOff + nContoursSize, sizeof(LT_Pos));
    LT_UINT32 nTagsOff      = nPointsOff + nPointsSize;
    LT_UINT32 nSize         = nTagsOff + nTagsSize;
    LT_Outline outline = (LT_Outline)LiteType_Malloc(ltLib->ltMem, nSize);
    if (outline)
    {
        LT_BYTE *pBase = (LT_BYTE *)outline;

        outline->n_contours = n_contours;
        outline->n_points   = n_points;
        outline->width      = LT_WIDTH_DEFAULT;
        outline->height     = LT_HEIGHT_DEFAULT;
        outline->xoffset    = LT_XOFFSET_DEFAULT;
        outline->yoffset    = LT_YOFFSET_DEFAULT;
        outline->advance    = LT_ADVANCE_DEFAULT;
        outline->fontheight = 0;

        outline->contours   = (LT_INT16 *)(pBase + nContoursOff);
        outline->points     = (LT_Point)(pBase + nPointsOff);
        outline->tags       = pBase + nTagsOff;
    }
    return outline;
}

LT_Outline LiteType_Outline_Clone(LTHANDLE library, LT_Outline source)
{
    LT_Outline outline = LiteType_Outline_New(library, source->n_contours, source->n_points);
    if (outline)
    {
        outline->width      = source->width;
        outline->height     = source->height;
        outline->xoffset    = source->xoffset;
        outline->yoffset    = source->yoffset;
        outline->advance    = source->advance;
        outline->fontheight = source->fontheight;

        LiteType_Memcpy_Sys(outline->contours, source->contours, source->n_contours * sizeof(LT_INT16));
        LiteType_Memcpy_Sys(outline->points,   source->points,   source->n_points * sizeof(LT_PointRec));
        LiteType_Memcpy_Sys(outline->tags,     source->tags,     source->n_points * sizeof(LT_BYTE));
    }
    return outline;
}

LT_INT32 LiteType_Outline_Remove(LT_Outline outline, LT_INT32 idx)
{
    int i;
    int inc = 0;
    int idxinc = 0;
    
    if (idx > outline->n_points || idx < 0)
    {
        return -1;
    }
    
    for (i = 0; i < outline->n_contours; i++)
    {
        LT_INT16 curr = outline->contours[i];
        if (curr >= idx)
        {
            inc = 1;
        }
        
        curr -= inc;
        if (curr < 0)
        {
            // Remove contour
            idxinc++;
        }
        else
        {
            outline->contours[i-idxinc] = curr;
        }
    }
    outline->n_contours -= idxinc;
    
    outline->n_points--;
    for (i = idx; i < outline->n_points; i++)
    {
        int next = i+1;
        outline->points[i].x = outline->points[next].x;
        outline->points[i].y = outline->points[next].y;
        outline->tags[i]     = outline->tags[next];
    }
    return 0;
}

LT_INT32 LiteType_Outline_GetSize(LT_Outline outline)
{
    LT_INT16 n_contours = outline->n_contours;
    LT_INT16 n_points = outline->n_points;
    return (sizeof(LT_OutlineRec)+n_contours*sizeof(LT_INT16)+n_points*(sizeof(LT_PointRec)+sizeof(LT_BYTE)));
}

/** @brief 纯 26.6→26.6 比例缩放
 *  @param outline   目标轮廓
 *  @param source    源轮廓（26.6 定点格式）
 *  @param tosize    目标高度（26.6 格式）
 *  @param fromsize  源高度（26.6 格式）
 */
int LiteType_Outline_Transform(LT_Outline outline, LT_Outline source, LT_INT16 tosize, LT_INT16 fromsize)
{
    int i;

    if (fromsize <= 0)
        fromsize = 1;

    outline->n_contours = source->n_contours;
    outline->n_points   = source->n_points;
    outline->width      = (LT_UINT16)(((LT_UINT32)source->width * tosize) / fromsize);
    outline->height     = (LT_UINT16)(((LT_UINT32)source->height * tosize) / fromsize);
    outline->xoffset    = (LT_INT16)(((LT_INT32)source->xoffset * tosize) / fromsize);
    outline->yoffset    = (LT_INT16)(((LT_INT32)source->yoffset * tosize) / fromsize);
    outline->advance    = (LT_INT16)(((LT_INT32)source->advance * tosize) / fromsize);
    outline->fontheight = tosize;
    for (i = 0; i < outline->n_contours; i++)
    {
        outline->contours[i] = source->contours[i];
    }

    for (i = 0; i < outline->n_points; i++)
    {
        outline->points[i].x = (LT_Pos)(((LT_INT32)source->points[i].x * tosize) / fromsize);
        outline->points[i].y = (LT_Pos)(((LT_INT32)source->points[i].y * tosize) / fromsize);
        outline->tags[i]     = source->tags[i];
    }
    return 0;
}

void LiteType_Outline_Done(LTHANDLE library, LT_Outline outline)
{
    LT_Library ltLib = (LT_Library)library;
    LiteType_Free(ltLib->ltMem, outline);
}
#endif
//-----------------------------------------------------------------------------
// Format
//-----------------------------------------------------------------------------
LT_Decoder LiteType_Format_DecoderNew(LT_Format format, LT_Loader loader, LT_Stream stream)
{
    if (format->decodernew)
    {
        return format->decodernew(loader, stream);
    }
    return 0;
}

#ifdef ENABLE_ENCODER
LT_Encoder LiteType_Format_EncoderNew(LT_Format format, LT_Creator creator, LT_Stream stream)
{
    if (format->encodernew)
    {
        return format->encodernew(creator, stream);
    }
    return 0;
}
#endif

int LiteType_Format_Probe(LT_Format format, LT_Stream stream)
{
    if (format->probe)
    {
        return format->probe(stream);
    }
    return 0;
}

void LiteType_Format_Done(LT_Format format, LT_Memory mem)
{
    LiteType_Free(mem, format);
}

