/**
 * @brief LiteType 布局（Layout）引擎实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现字形布局与渲染功能，包括字形加载、度量计算、轮廓光标化、
 *           空格处理等。支持 GBF 位图和 GVF 向量两种字形的布局与渲染。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#ifdef ENABLE_LITEVECTORFILE
#include "LiteTypeRaster.h"
#endif
//-----------------------------------------------------------------------------
// Local Functions Declare
//-----------------------------------------------------------------------------
static int       LiteType_Layout_LoadSpace(LT_Layout me);
#ifdef ENABLE_LITEVECTORFILE
static int       LiteType_Layout_LoadOutlineData(LT_Layout me, LT_DataRec *pData, LT_Bitmap *ppBitmap);
#endif
static int       LiteType_Layout_ResolveBitmap(LT_Layout me, LT_Bitmap bitmap);
static int       LiteType_Layout_Bold(LT_Layout layout);
static int       LiteType_Layout_Italic(LT_Layout layout);
static int       LiteType_Layout_ScaleBitmap(LT_Layout layout, LT_Bitmap dst, LT_Bitmap src, LT_INT16 nTargetSize);
static int       LiteType_Layout_ExpandForStyles(LT_Layout layout);

//-----------------------------------------------------------------------------
// Layout
//-----------------------------------------------------------------------------
/**
 * @brief 创建布局引擎实例
 * @param loader 字体加载器句柄
 * @param nSize 字体大小（像素）
 * @param nBitCount 位图位深（1 或 8）
 * @param bBold 是否启用粗体样式
 * @param bItalic 是否启用斜体样式
 * @return 布局引擎句柄，失败返回 NULL
 */
LTHANDLE LiteType_Layout_New(LTHANDLE loader, LT_INT16 nSize, LT_INT16 nBitCount, LT_BOOL bBold, LT_BOOL bItalic)
{
    LT_Loader ltLoader = (LT_Loader)loader;
    LT_Layout me = (LT_Layout)LiteType_Malloc(ltLoader->ltMem, sizeof(LT_LayoutRec));
    if (me)
    {
        me->ltLibrary       = ltLoader->ltLibrary;
        me->ltMem           = ltLoader->ltMem;
        me->ltStream        = ltLoader->ltStream;
        me->ltDecoder       = ltLoader->ltDecoder;
        me->dwCode          = (LT_UINT32)-1;
        me->nSize           = nSize;
        me->nBitCount       = (LT_BYTE)nBitCount;
        me->bBold           = bBold;
        me->bItalic         = bItalic;
        me->nLastFontSize   = 0;

        LiteType_Decoder_SetFontSize(me->ltDecoder, nSize);
        LT_INT16 nBmpHeight = LiteType_Decoder_GetMaxHeight(me->ltDecoder);
        LT_INT16 nBmpWidth  = LiteType_Decoder_GetMaxWidth(me->ltDecoder);

        /*
         * 预计算 Bold/Italic 样式扩展宽度，以便在 Layout_New 中预先分配足够的
         * bitmap 和 tmpBuf 空间，避免后续每次 LoadChar 时频繁释放和重新分配内存。
         * 对于资源受限设备，这种预分配策略能节约频繁 realloc 的开销。
         */
        LT_INT16 nExpandMax = 0;
        if (me->bBold || me->bItalic)
        {
            LT_INT16 nLeftPad  = 0;
            LT_INT16 nRightPad = 0;

            if (me->bItalic)
            {
                LT_INT16 nOffMax = nBmpHeight >> 2;
                if (nOffMax > 8) nOffMax = 8;
                LT_INT16 nHalfOffMax = nOffMax >> 1;
                nLeftPad  = nHalfOffMax;
                nRightPad = nHalfOffMax;
            }

            if (me->bBold)
            {
                LT_INT16 nOff = nBmpHeight >> 5;
                if (nOff > 0)
                {
                    if (nOff > 4) nOff = 4;
                    nRightPad += nOff;
                }
            }

            nExpandMax = nLeftPad + nRightPad;
        }
        LT_INT16 nBmpMaxWidth = nBmpWidth + nExpandMax;

        me->ltBitmap        = LiteType_Bitmap_New(me->ltLibrary, nBmpMaxWidth, nBmpHeight, nBitCount, 0);
        if (nBitCount != 8)
        {
            me->ltBitmap8   = LiteType_Bitmap_New(me->ltLibrary, nBmpMaxWidth, nBmpHeight, 8, 0);
        }
#ifdef ENABLE_LITEVECTORFILE
        me->ltRaster        = LiteType_Raster_New(me->ltLibrary, 0);
#endif
        me->nTmpBufLen   = me->ltBitmap->pitch*me->ltBitmap->height;
        me->ltTmpBuf     = (LT_BYTE *)LiteType_Malloc(me->ltMem, me->nTmpBufLen);
    }
    return me;
    
}

/**
 * @brief 销毁布局引擎实例，释放所有资源
 * @param layout 布局引擎句柄
 */
void LiteType_Layout_Done(LTHANDLE layout)
{
    LT_Layout me = (LT_Layout)layout;
    if (me->ltBitmap)
    {
        if (me->ltTmpBuf)
        {
            LiteType_Free(me->ltMem, me->ltTmpBuf);
        }
        LiteType_Bitmap_Done(me->ltLibrary, me->ltBitmap);
    }
    if (me->ltBitmap8)
    {
        LiteType_Bitmap_Done(me->ltLibrary, me->ltBitmap8);
    }
#ifdef ENABLE_LITEVECTORFILE
    if (me->ltRaster)
    {
        LiteType_Raster_Done(me->ltRaster);
    }
#endif
    LiteType_Free(me->ltMem, me);
}

/**
 * @brief 加载空格字符（空白位图）
 */
static int LiteType_Layout_LoadSpace(LT_Layout me)
{
    LT_UINT16 nNewWidth  = me->nSize / 2;
    LT_UINT16 nNewPitch  = LiteType_CalcPitch(nNewWidth, me->nBitCount);
    LT_UINT32 nRequired  = (LT_UINT32)nNewPitch * me->nSize;

    if (LiteType_Bitmap_EnsureCapacity(me->ltLibrary, me->ltBitmap,
                                          nNewWidth, me->nSize, me->nBitCount) != 0)
    {
        return -1;
    }

    me->ltBitmap->bitcount   = me->nBitCount;
    me->ltBitmap->height     = me->nSize;
    me->ltBitmap->width      = nNewWidth;
    me->ltBitmap->xoffset    = 0;
    me->ltBitmap->yoffset    = 0;
    me->ltBitmap->advance    = me->nSize / 2;
    me->ltBitmap->fontheight = me->nSize;
    me->ltBitmap->pitch      = nNewPitch;
    LT_MEMSET(me->ltBitmap->buffer, 0, nRequired);
    return 0;
}

#ifdef ENABLE_LITEVECTORFILE
/**
 * @brief 加载轮廓数据：选择目标 bitmap，调用 raster render 光栅化
 */
static int LiteType_Layout_LoadOutlineData(LT_Layout me, LT_DataRec *pData, LT_Bitmap *ppBitmap)
{
    LT_Outline outline = (LT_Outline)pData->data;
    LT_Bitmap bitmap = me->ltBitmap8 ? me->ltBitmap8 : me->ltBitmap;
    LT_UINT16 nPixelW = (LT_UINT16)(outline->width >> 6);
    LT_UINT16 nPixelH = (LT_UINT16)(outline->height >> 6);

    if (LiteType_Bitmap_EnsureCapacity(me->ltLibrary, bitmap,
                                          nPixelW, nPixelH, bitmap->bitcount) != 0)
    {
        return -1;
    }

    bitmap->width      = nPixelW;
    bitmap->height     = nPixelH;
    bitmap->xoffset    = outline->xoffset >> 6;
    bitmap->yoffset    = outline->yoffset >> 6;
    bitmap->advance    = outline->advance >> 6;
    bitmap->fontheight = outline->fontheight >> 6;
    bitmap->pitch      = nPixelW;
    LT_MEMSET(bitmap->buffer, 0, (LT_UINT32)bitmap->pitch * bitmap->height);

    (void)LiteType_Raster_Render(me->ltRaster, bitmap, outline);
    *ppBitmap = bitmap;
    return 0;
}
#endif

/**
 * @brief 将临时 bitmap 结果同步到 me->ltBitmap
 * 
 * 同 bitcount 且同高度时直接交换 buffer 指针（零拷贝），
 * 否则调用 ScaleBitmap 缩放。
 */
static int LiteType_Layout_ResolveBitmap(LT_Layout me, LT_Bitmap bitmap)
{
    if (bitmap->bitcount == me->ltBitmap->bitcount && bitmap->fontheight == me->nSize)
    {
        if (LiteType_Bitmap_EnsureCapacity(me->ltLibrary, me->ltBitmap,
                                            bitmap->width, bitmap->height, bitmap->bitcount) != 0)
        {
            return -1;
        }
        me->ltBitmap->width      = bitmap->width;
        me->ltBitmap->height     = bitmap->height;
        me->ltBitmap->xoffset    = bitmap->xoffset;
        me->ltBitmap->yoffset    = bitmap->yoffset;
        me->ltBitmap->advance    = bitmap->advance;
        me->ltBitmap->fontheight = bitmap->fontheight;
        me->ltBitmap->pitch      = bitmap->pitch;
        LiteType_Memcpy_Sys(me->ltBitmap->buffer, bitmap->buffer, (LT_UINT32)bitmap->pitch * bitmap->height);
    }
    else
    {
        LiteType_Layout_ScaleBitmap(me, me->ltBitmap, bitmap, me->nSize);
    }
    return 0;
}

/**
 * @brief 加载字形：解码并渲染到内部 bitmap，支持位图和轮廓格式
 */
int LiteType_Layout_LoadChar(LTHANDLE layout, LT_UINT16 nCode, LT_Bitmap *pBmp)
{
    LT_Layout me = (LT_Layout)layout;
    LT_DataRec data;
    LT_Bitmap bitmap = NULL;
    int nRet;

    if (me->ltBitmap == 0)
    {
        return -1;
    }

    /* 缓存命中：直接返回当前 bitmap */
    if (me->dwCode == nCode)
    {
        goto output;
    }

    /* 空格特殊处理 */
    if (nCode == L' ')
    {
        nRet = LiteType_Layout_LoadSpace(me);
        if (nRet != 0) return -1;
        me->dwCode = nCode;
        goto output;
    }

    /* 设置字体大小（带缓存避免重复调用） */
    if (me->nLastFontSize != me->nSize)
    {
        nRet = LiteType_Decoder_SetFontSize(me->ltDecoder, me->nSize);
        if (nRet != 0) return -1;
        me->nLastFontSize = me->nSize;
    }

    /* 解码字形 */
    nRet = LiteType_Decoder_Decode(me->ltDecoder, nCode, &data);
    if (nRet != 0)
    {
        LT_DIAG_LOG("Layout LoadChar: nCode=0x%04X decode failed, ret=%d", nCode, nRet);
        return -1;
    }

    /* 根据格式分发处理 */
    switch (data.format)
    {
    case LT_FORMAT_BITMAP:
        bitmap = (LT_Bitmap)data.data;
        break;
#ifdef ENABLE_LITEVECTORFILE
    case LT_FORMAT_OUTLINE:
        nRet = LiteType_Layout_LoadOutlineData(me, &data, &bitmap);
        if (nRet != 0) return -1;
        break;
#endif
    default:
        LT_DIAG_LOG("Layout LoadChar: unknown format=%d", data.format);
        return -1;
    }

    /* 将临时 bitmap 结果同步到 me->ltBitmap */
    if (bitmap != me->ltBitmap)
    {
        nRet = LiteType_Layout_ResolveBitmap(me, bitmap);
        if (nRet != 0) return -1;
    }

    /* 预扩展 bitmap 以容纳 Bold/Italic 样式变换 */
    if (me->bBold || me->bItalic)
    {
        nRet = LiteType_Layout_ExpandForStyles(me);
        if (nRet != 0) return -1;
    }

    /* 应用 Bold/Italic 样式 */
    if (me->bBold)
    {
        LiteType_Layout_Bold(me);
    }
    if (me->bItalic)
    {
        LiteType_Layout_Italic(me);
    }

    me->dwCode = nCode;

output:
    if (pBmp)
    {
        *pBmp = me->ltBitmap;
    }
    return 0;
}

/**
 * @brief 获取指定字符的度量信息（不渲染字形）
 * @param layout Layout 句柄
 * @param nCode Unicode 编码
 * @param pMetric 输出度量结构体指针
 * @return 0 成功，非 0 失败
 *
 * @note 缩放公式：scaled = nSize * raw / maxHeight
 *       对 GBF：maxHeight = gbiMaxHeight（存储参考高度），执行缩放
 *       对 GVF：maxHeight = nFontSize = nSize，缩放恒等通过
 */
int LiteType_Layout_GetMetric(LTHANDLE layout, LT_UINT16 nCode, LT_Metric pMetric)
{
    LT_Layout me = (LT_Layout)layout;
    LT_MetricRec metric;
    LT_INT16 nMaxHeight;
    int nRet;

    if (!me || !pMetric)
        return -1;

    /* 空格特殊处理 */
    if (nCode == L' ')
    {
        pMetric->width   = me->nSize / 2;
        pMetric->height  = me->nSize;
        pMetric->xoffset = 0;
        pMetric->yoffset = 0;
        pMetric->advance = me->nSize / 2;
        return 0;
    }

    /* 设置字体大小（带缓存避免重复调用） */
    if (me->nLastFontSize != me->nSize)
    {
        nRet = LiteType_Decoder_SetFontSize(me->ltDecoder, me->nSize);
        if (nRet != 0) return -1;
        me->nLastFontSize = me->nSize;
    }

    /* 获取参考字体高度用于缩放 */
    nMaxHeight = LiteType_Decoder_GetMaxHeight(me->ltDecoder);
    if (nMaxHeight <= 0)
        return -1;

    /* 从解码器获取原始度量 */
    LT_MEMSET(&metric, 0, sizeof(metric));
    nRet = LiteType_Decoder_GetMetric(me->ltDecoder, nCode, &metric);
    if (nRet != 0)
        return -1;

    /* 缩放度量到当前字号（向上取整，保证窄字符显示像素空间） */
    metric.width   = LT_ScaleMetricValue(metric.width,   me->nSize, nMaxHeight);
    metric.height  = LT_ScaleMetricValue(metric.height,  me->nSize, nMaxHeight);
    metric.xoffset = LT_ScaleMetricValue(metric.xoffset, me->nSize, nMaxHeight);
    metric.yoffset = LT_ScaleMetricValue(metric.yoffset, me->nSize, nMaxHeight);
    metric.advance = LT_ScaleMetricValue(metric.advance, me->nSize, nMaxHeight);

    /* 应用 Bold/Italic 样式调整 */
    if (me->bBold)
    {
        LT_INT16 nOff = me->nSize >> 5;
        if (nOff > 4) nOff = 4;
        metric.advance += nOff;
    }
    if (me->bItalic)
    {
        LT_INT16 nOffMax = me->nSize >> 2;
        if (nOffMax > 8) nOffMax = 8;
        LT_INT16 nHalfOff = nOffMax >> 1;
        metric.xoffset -= nHalfOff;
        metric.advance += nHalfOff;
    }

    /* 输出结果 */
    *pMetric = metric;
    return 0;
}

//-----------------------------------------------------------------------------
// Local Functions
//-----------------------------------------------------------------------------
/**
 * @brief 对位图应用粗体效果（水平方向像素偏移叠加）
 * @param layout 布局上下文
 * @return 0 成功，-1 失败（不支持的位深）
 */
static int LiteType_Layout_Bold(LT_Layout layout)
{
#ifdef ENABLE_BOLD
    LT_Layout me = (LT_Layout)layout;
    LT_Bitmap bitmap = me->ltBitmap;
    LT_UINT32 nBitmapSize = (LT_UINT32)bitmap->pitch * bitmap->height;
    int x,y;
    LT_BYTE *pSrc = bitmap->buffer;
    LT_BYTE *pDst;
    LT_INT16 yMax = bitmap->height;
    LT_INT16 xMax;
    LT_INT16 nOff = bitmap->height>>5; // 1/16

    if (nOff == 0)
    {
        return 0;
    }
    else if (nOff > 4)
    {
        nOff = 4;
    }

    if (bitmap->bitcount == 8)
    {
        LT_INT16 nGrey;
        pDst = me->ltTmpBuf+nOff;
        xMax = bitmap->pitch-nOff;

        LT_MEMCPY(me->ltTmpBuf, bitmap->buffer, nBitmapSize);

        for (y = 0; y < yMax; y++)
        {
            for (x = 0; x < xMax; x++)
            {
                nGrey   = pDst[x]+pSrc[x];
                pDst[x] = (LT_BYTE)(nGrey>0xFF?0xFF:nGrey);
            }
            pSrc += bitmap->pitch;
            pDst += bitmap->pitch;
        }
        /* 将处理结果拷回 bitmap->buffer */
        LT_MEMCPY(bitmap->buffer, me->ltTmpBuf, nBitmapSize);
    }
    else if (bitmap->bitcount == 1)
    {
        LT_BYTE bitMove;
        LT_INT16 nOff_R = 8-nOff;
        LT_BYTE OffMask = 0xFF>>nOff_R;
        pDst = me->ltTmpBuf;
        xMax = bitmap->pitch;

        for (y = 0; y < yMax; y++)
        {
            bitMove = 0;
            for (x = 0; x < xMax; x++)
            {
                pDst[x] = (pSrc[x]>>nOff)|(bitMove<<nOff_R);
                bitMove = pSrc[x]&OffMask;
            }
            pSrc += bitmap->pitch;
            pDst += bitmap->pitch;
        }
        /* 将处理结果拷回 bitmap->buffer */
        LT_MEMCPY(bitmap->buffer, me->ltTmpBuf, nBitmapSize);
    }
    else
    {
        // Not Support
        return -1;
    }
#endif
    return 0;
}

/**
 * @brief 对位图应用斜体效果（逐行水平偏移剪切变换）
 * @param layout 布局上下文
 * @return 0 成功，-1 失败（不支持的位深）
 */
static int LiteType_Layout_Italic(LT_Layout layout)
{
#ifdef ENABLE_ITALIC
    LT_Layout me = (LT_Layout)layout;
    LT_Bitmap bitmap = me->ltBitmap;
    LT_UINT32 nBitmapSize = (LT_UINT32)bitmap->pitch * bitmap->height;
    int x,y;
    LT_BYTE *pSrc = bitmap->buffer;
    LT_BYTE *pDst;
    LT_INT16 yMax = bitmap->height;
    LT_INT16 xMax;
    LT_INT16 nOffMax = bitmap->height>>2; // 1/4
    LT_INT16 nHalfOffMax = nOffMax>>1;
    LT_INT16 nOff;

    if (nOffMax == 0)
    {
        return 0;
    }
    else if (nOffMax > 8)
    {
        nOffMax = 8;
    }

    if (bitmap->bitcount == 8)
    {
        LT_BYTE *pDstCurr;
        pDst = me->ltTmpBuf;
        
        LT_MEMSET(me->ltTmpBuf, 0, nBitmapSize);

        for (y = 0; y < yMax; y++)
        {
            nOff = (y>>2)-nHalfOffMax;
            
            if (nOff < 0)
            {
                pDstCurr = pDst+nOff;
                xMax = bitmap->pitch;
                for (x = -nOff; x < xMax; x++)
                {
                    pDstCurr[x] = pSrc[x];
                }
            }
            else
            {
                pDstCurr = pDst+nOff;
                xMax = bitmap->pitch-nOff;
                for (x = 0; x < xMax; x++)
                {
                    pDstCurr[x] = pSrc[x];
                }
            }
            
            pSrc += bitmap->pitch;
            pDst += bitmap->pitch;
        }
        /* 将处理结果拷回 bitmap->buffer */
        LT_MEMCPY(bitmap->buffer, me->ltTmpBuf, nBitmapSize);
    }
    else if (bitmap->bitcount == 1)
    {
        LT_BYTE bitMove;
        LT_INT16 nOff_R;
        LT_BYTE OffMask;
        pDst = me->ltTmpBuf;
        xMax = bitmap->pitch;

        for (y = 0; y < yMax; y++)
        {
            nOff = (y>>2)-nHalfOffMax;
            bitMove = 0;
            if (nOff < 0)
            {
                LT_INT16 nAbsOff = (LT_INT16)(-(LT_INT16)nOff);
                nOff_R = 8 - nAbsOff;
                OffMask = 0xFF<<nOff_R;
                xMax--;
                for (x = 0; x < xMax; x++)
                {
                    bitMove = pSrc[x+1]&OffMask;
                    pDst[x] = (pSrc[x]>>nAbsOff)|(bitMove>>nOff_R);
                }
                pDst[x] = (pSrc[x]>>nAbsOff);
            }
            else
            {
                nOff_R = (LT_INT16)(8 - nOff);
                OffMask = (nOff_R >= 8) ? 0 : (LT_BYTE)(0xFF >> nOff_R);
                for (x = 0; x < xMax; x++)
                {
                    pDst[x] = (pSrc[x]>>nOff)|(bitMove<<nOff_R);
                    bitMove = pSrc[x]&OffMask;
                }
            }
            pSrc += bitmap->pitch;
            pDst += bitmap->pitch;
        }
        /* 将处理结果拷回 bitmap->buffer */
        LT_MEMCPY(bitmap->buffer, me->ltTmpBuf, nBitmapSize);
    }
    else
    {
        // Not Support
        return -1;
    }
#endif
    return 0;
}

/**
 * @brief 预扩展 bitmap 尺寸以容纳 Bold/Italic 样式变换
 * 
 * 在调用 Bold/Italic 之前，根据计算出的样式偏移量扩展 bitmap 宽度，
 * 将原字形内容右移 nLeftPad 像素，并更新 xoffset/advance 度量值。
 * 
 * @note tmpBuf 已在 Layout_New 中预先分配了足够大的空间，此处无需重新分配。
 * 
 * @param layout 布局上下文
 * @return 0 成功，-1 失败
 */
static int LiteType_Layout_ExpandForStyles(LT_Layout layout)
{
    LT_Bitmap bitmap = layout->ltBitmap;
    LT_INT16 nLeftPad = 0;
    LT_INT16 nRightPad = 0;
    LT_INT16 nOldWidth, nNewWidth, nOldPitch, nNewPitch;
    int y, x;

    /* 1. 计算 Italic 偏移量（与 Italic 函数逻辑保持一致） */
    if (layout->bItalic)
    {
        LT_INT16 nOffMax = bitmap->height >> 2;
        if (nOffMax > 8) nOffMax = 8;
        LT_INT16 nHalfOffMax = nOffMax >> 1;
        nLeftPad  = nHalfOffMax;
        nRightPad = nHalfOffMax;
    }

    /* 2. 计算 Bold 偏移量（与 Bold 函数逻辑保持一致） */
    if (layout->bBold)
    {
        LT_INT16 nOff = bitmap->height >> 5;
        if (nOff > 0)
        {
            if (nOff > 4) nOff = 4;
            nRightPad += nOff;
        }
    }

    if (nLeftPad == 0 && nRightPad == 0)
        return 0;

    /* 3. 计算新尺寸 */
    nOldWidth   = bitmap->width;
    nOldPitch   = bitmap->pitch;
    nNewWidth   = nOldWidth + nLeftPad + nRightPad;
    nNewPitch   = LiteType_CalcPitch(nNewWidth, bitmap->bitcount);

    /* 4. 扩展 buffer（EnsureCapacity 使用 realloc，保留旧数据） */
    if (LiteType_Bitmap_EnsureCapacity(layout->ltLibrary, bitmap,
                                          nNewWidth, bitmap->height, bitmap->bitcount) != 0)
    {
        return -1;
    }

    /* 5. 从最后一行往上逐行处理，将原内容右移 nLeftPad 像素 */
    if (bitmap->bitcount == 8)
    {
        for (y = bitmap->height - 1; y >= 0; y--)
        {
            LT_BYTE *pRowDst = bitmap->buffer + (LT_UINT32)y * nNewPitch;
            LT_BYTE *pRowSrc = bitmap->buffer + (LT_UINT32)y * nOldPitch;

            /* 从右往左移动像素，避免覆盖 */
            for (x = nOldWidth - 1; x >= 0; x--)
            {
                pRowDst[x + nLeftPad] = pRowSrc[x];
            }
            /* 左侧 nLeftPad 像素清零 */
            LT_MEMSET(pRowDst, 0, (LT_UINT32)nLeftPad);
        }
    }
    else if (bitmap->bitcount == 1)
    {
        for (y = bitmap->height - 1; y >= 0; y--)
        {
            LT_BYTE *pRowDst = bitmap->buffer + (LT_UINT32)y * nNewPitch;
            LT_BYTE *pRowSrc = bitmap->buffer + (LT_UINT32)y * nOldPitch;

            /*
             * 从右往左逐像素处理：先读取旧像素值，清除旧位，再设置到新位置。
             * 不能先 memset 再逐像素写入，因为当 nNewPitch==nOldPitch 时
             * pRowDst==pRowSrc，memset 会把源数据也清零。
             */
            for (x = nOldWidth - 1; x >= 0; x--)
            {
                LT_BYTE bVal = (pRowSrc[x >> 3] >> (7 - (x & 7))) & 1;
                if (bVal)
                {
                    /* 清除旧位（仅在 pRowDst==pRowSrc 时有必要） */
                    pRowDst[x >> 3] &= (LT_BYTE)~(1 << (7 - (x & 7)));
                    /* 设置新位置（从右往左处理，新位置在右边，不会影响后续读取） */
                    LT_INT16 nDstBit = x + nLeftPad;
                    pRowDst[nDstBit >> 3] |= (LT_BYTE)(1 << (7 - (nDstBit & 7)));
                }
            }
        }
    }
    else
    {
        return -1; /* 不支持的位深 */
    }

    /* 6. 更新 bitmap 度量值 */
    bitmap->pitch   = nNewPitch;
    bitmap->width   = nNewWidth;
    bitmap->xoffset = bitmap->xoffset - (LT_INT16)nLeftPad;
    bitmap->advance = bitmap->advance + (LT_INT16)nLeftPad + (LT_INT16)nRightPad;

    /*
     * 7. tmpBuf 不再需要重新分配——已在 Layout_New 中按最大扩展尺寸预分配，
     *    扩展后的尺寸不会超过预分配尺寸，且 TmpBuf 大小基于 bitmap 最大高度，
     *    而 ExpandForStyles 只扩展宽度，不改变高度。
     */

    return 0;
}

#define MATH_FACTOR_BIT         10

/**
 * @brief 8bit→8bit 双线性插值缩放，边缘像素边界安全复制
 */
static void LiteType_Layout_BMP8Scale8(LT_BYTE *pBitsDst, LT_INT16 wWidthDst, LT_INT16 wHeightDst, LT_INT16 nPitchDst,
                                          LT_BYTE *pBitsSrc, LT_INT16 wWidthSrc, LT_INT16 wHeightSrc, LT_INT16 nPitchSrc)
{
    LT_UINT32 fScalex = ((LT_UINT32)wWidthSrc << MATH_FACTOR_BIT) / wWidthDst;
    LT_UINT32 fScaley = ((LT_UINT32)wHeightSrc << MATH_FACTOR_BIT) / wHeightDst;
    LT_UINT32 fracMask = (1 << MATH_FACTOR_BIT) - 1;

    LT_BYTE* pbyDst = pBitsDst;
    int i, j;

    for (i = 0; i < wHeightDst; i++)
    {
        // 源坐标 y（定点数）
        LT_UINT32 fy = (LT_UINT32)i * fScaley;
        LT_UINT32 iy = fy >> MATH_FACTOR_BIT;
        LT_UINT32 dy = fy & fracMask;

        // 边界限制：iy 不会越界，但 iy+1 可能越界
        LT_BYTE* pRow0 = pBitsSrc + iy * nPitchSrc;
        LT_BYTE* pRow1 = (iy + 1 < (LT_UINT32)wHeightSrc) ? (pRow0 + nPitchSrc) : pRow0;

        // 当 iy+1 越界时强制 dy=0（单行退化）
        if (iy + 1 >= (LT_UINT32)wHeightSrc)
        {
            dy = 0;
        }

        for (j = 0; j < wWidthDst; j++)
        {
            // 源坐标 x（定点数）
            LT_UINT32 fx = (LT_UINT32)j * fScalex;
            LT_UINT32 ix = fx >> MATH_FACTOR_BIT;
            LT_UINT32 dx = fx & fracMask;

            // 边界限制：ix 不会越界，但 ix+1 可能越界
            LT_UINT32 p00 = pRow0[ix];
            LT_UINT32 p10 = pRow1[ix];
            LT_UINT32 p01, p11;

            if (ix + 1 < (LT_UINT32)wWidthSrc)
            {
                p01 = pRow0[ix + 1];
                p11 = pRow1[ix + 1];
            }
            else
            {
                p01 = p00;
                p11 = p10;
                dx = 0;
            }

            // 双线性插值：按距离加权平均
            LT_UINT32 invDx = (1 << MATH_FACTOR_BIT) - dx;
            LT_UINT32 invDy = (1 << MATH_FACTOR_BIT) - dy;

            // top = (1-dx)*p00 + dx*p01
            LT_UINT32 top = (p00 * invDx + p01 * dx) >> MATH_FACTOR_BIT;
            // bot = (1-dx)*p10 + dx*p11
            LT_UINT32 bot = (p10 * invDx + p11 * dx) >> MATH_FACTOR_BIT;
            // dst = (1-dy)*top + dy*bot
            LT_UINT32 val = (top * invDy + bot * dy) >> MATH_FACTOR_BIT;

            pbyDst[j] = (LT_BYTE)val;
        }
        pbyDst += nPitchDst;
    }
}

/**
 * @brief 1bit→1bit 最近邻缩放
 * @param pBitsDst 目标位图像素数据
 * @param wWidthDst 目标位图宽度
 * @param wHeightDst 目标位图高度
 * @param nPitchDst 目标位图每行字节数
 * @param pBitsSrc 源位图像素数据
 * @param wWidthSrc 源位图宽度
 * @param wHeightSrc 源位图高度
 * @param nPitchSrc 源位图每行字节数
 */
static void LiteType_Layout_BMP1Scale1(LT_BYTE *pBitsDst, LT_INT16 wWidthDst, LT_INT16 wHeightDst, LT_INT16 nPitchDst,
                                          LT_BYTE *pBitsSrc, LT_INT16 wWidthSrc, LT_INT16 wHeightSrc, LT_INT16 nPitchSrc)
{
    // 第一步, 进行参数合法性检测
    // 宽度缩放比
    LT_UINT32 fScalex = (wWidthSrc << MATH_FACTOR_BIT) / wWidthDst;
    LT_UINT32 fScaley = (wHeightSrc << MATH_FACTOR_BIT) / wHeightDst;
    
    // 指向目标数据
    LT_BYTE* pbyDst = pBitsDst;
    LT_BYTE* pbySrc;
    int i,j;
    LT_UINT32 xx,yy;

    // 完成变换
    for (i = 0; i < wHeightDst; i++)
    {
        // 取整
        for (j = 0; j < nPitchDst; j++)
        {
            *(pbyDst+j) = 0;
        }

        yy = (i * fScaley) >> MATH_FACTOR_BIT;
        pbySrc = pBitsSrc + yy * nPitchSrc;

        for (j = 0; j < wWidthDst; j++)
        {
            // 取整
            xx = (j * fScalex) >> MATH_FACTOR_BIT;

            // 获取数据
            *(pbyDst+(j>>3)) |= ((*(pbySrc + (xx >> 3)) >> (7 - (xx % 8)))&0x1)<<(7-(j%8));
        }
        pbyDst += nPitchDst;
    }
}

static void LiteType_Layout_BMP8Scale1(LT_BYTE *pBitsDst, LT_INT16 wWidthDst, LT_INT16 wHeightDst, LT_INT16 nPitchDst,
                                          LT_BYTE *pBitsSrc, LT_INT16 wWidthSrc, LT_INT16 wHeightSrc, LT_INT16 nPitchSrc)
{
    /**
     * @brief 8bit→1bit 双线性插值缩放 + 阈值化
     *        先对 8bit 灰度做双线性插值得到平滑灰度，再与阈值比较输出 1bit
     */
    LT_UINT32 fScalex = ((LT_UINT32)wWidthSrc << MATH_FACTOR_BIT) / wWidthDst;
    LT_UINT32 fScaley = ((LT_UINT32)wHeightSrc << MATH_FACTOR_BIT) / wHeightDst;
    LT_UINT32 fracMask = (1 << MATH_FACTOR_BIT) - 1;

    LT_BYTE* pbyDst = pBitsDst;
    int i, j;

    for (i = 0; i < wHeightDst; i++)
    {
        // 清除当前行
        for (j = 0; j < nPitchDst; j++)
        {
            pbyDst[j] = 0;
        }

        // 源坐标 y（定点数）
        LT_UINT32 fy = (LT_UINT32)i * fScaley;
        LT_UINT32 iy = fy >> MATH_FACTOR_BIT;
        LT_UINT32 dy = fy & fracMask;

        // 边界限制：iy 不会越界，iy+1 可能越界
        LT_BYTE* pRow0 = pBitsSrc + iy * nPitchSrc;
        LT_BYTE* pRow1 = (iy + 1 < (LT_UINT32)wHeightSrc) ? (pRow0 + nPitchSrc) : pRow0;

        if (iy + 1 >= (LT_UINT32)wHeightSrc)
        {
            dy = 0;
        }

        for (j = 0; j < wWidthDst; j++)
        {
            // 源坐标 x（定点数）
            LT_UINT32 fx = (LT_UINT32)j * fScalex;
            LT_UINT32 ix = fx >> MATH_FACTOR_BIT;
            LT_UINT32 dx = fx & fracMask;

            // 边界限制：ix 不会越界，ix+1 可能越界
            LT_UINT32 p00 = pRow0[ix];
            LT_UINT32 p10 = pRow1[ix];
            LT_UINT32 p01, p11;

            if (ix + 1 < (LT_UINT32)wWidthSrc)
            {
                p01 = pRow0[ix + 1];
                p11 = pRow1[ix + 1];
            }
            else
            {
                p01 = p00;
                p11 = p10;
                dx = 0;
            }

            // 双线性插值得到平滑灰度值
            LT_UINT32 invDx = (1 << MATH_FACTOR_BIT) - dx;
            LT_UINT32 invDy = (1 << MATH_FACTOR_BIT) - dy;

            LT_UINT32 top = (p00 * invDx + p01 * dx) >> MATH_FACTOR_BIT;
            LT_UINT32 bot = (p10 * invDx + p11 * dx) >> MATH_FACTOR_BIT;
            LT_UINT32 val = (top * invDy + bot * dy) >> MATH_FACTOR_BIT;

            // 与阈值比较，输出 1bit
            if (val > BITMAP8TO1_SWITCH_VALUE)
            {
                pbyDst[j >> 3] |= (LT_BYTE)(1 << (7 - (j & 7)));
            }
        }
        pbyDst += nPitchDst;
    }
}

/**
 * @brief 8bit→1bit 直接阈值转换（无缩放）
 * @param pBitsDst 目标位图像素数据
 * @param wWidthDst 目标位图宽度
 * @param wHeightDst 目标位图高度
 * @param nPitchDst 目标位图每行字节数
 * @param pBitsSrc 源位图像素数据
 * @param wWidthSrc 源位图宽度
 * @param wHeightSrc 源位图高度
 * @param nPitchSrc 源位图每行字节数
 */
static void LiteType_Layout_BMP8To1(LT_BYTE *pBitsDst, LT_INT16 wWidthDst, LT_INT16 wHeightDst, LT_INT16 nPitchDst,
                                       LT_BYTE *pBitsSrc, LT_INT16 wWidthSrc, LT_INT16 wHeightSrc, LT_INT16 nPitchSrc)
{
    // 指向目标数据
    LT_BYTE* pbyDst = pBitsDst;
    LT_BYTE* pbySrc = pBitsSrc;
    int i,j;

    // 完成变换
    for (i = 0; i < wHeightDst; i++)
    {
        // 取整
        for (j = 0; j < nPitchDst; j++)
        {
            *(pbyDst+j) = 0;
        }

        for (j = 0; j < wWidthDst; j++)
        {
            // 获取数据
            if ((*(pbySrc + j)) > BITMAP8TO1_SWITCH_VALUE)
            {
                *(pbyDst + (j >> 3)) |= 0x1<<(7-(j%8));
            }
        }
        pbyDst += nPitchDst;
        pbySrc += nPitchSrc;
    }
}

/**
 * @brief 从 1bit 位图中读取 (x, y) 位置的像素值（0 或 255）
 */
static __inline LT_UINT32 LiteType_Layout_GetBMP1Pixel(LT_BYTE *pBits, LT_INT16 pitch, LT_INT16 x, LT_INT16 y)
{
    LT_BYTE byteVal = pBits[y * pitch + (x >> 3)];
    return (byteVal >> (7 - (x & 7))) & 1 ? 255 : 0;
}

static void LiteType_Layout_BMP1Scale8(LT_BYTE *pBitsDst, LT_INT16 wWidthDst, LT_INT16 wHeightDst, LT_INT16 nPitchDst,
                                          LT_BYTE *pBitsSrc, LT_INT16 wWidthSrc, LT_INT16 wHeightSrc, LT_INT16 nPitchSrc)
{
    /**
     * @brief 1bit→8bit 双线性插值缩放
     *        将 1bit 像素视为 0/255，做双线性插值得到平滑灰度输出
     */
    LT_UINT32 fScalex = ((LT_UINT32)wWidthSrc << MATH_FACTOR_BIT) / wWidthDst;
    LT_UINT32 fScaley = ((LT_UINT32)wHeightSrc << MATH_FACTOR_BIT) / wHeightDst;
    LT_UINT32 fracMask = (1 << MATH_FACTOR_BIT) - 1;

    LT_BYTE* pbyDst = pBitsDst;
    int i, j;

    for (i = 0; i < wHeightDst; i++)
    {
        // 源坐标 y（定点数）
        LT_UINT32 fy = (LT_UINT32)i * fScaley;
        LT_UINT32 iy = fy >> MATH_FACTOR_BIT;
        LT_UINT32 dy = fy & fracMask;

        // 边界限制：iy 不会越界，iy+1 可能越界
        // 当 iy+1 越界时，退化到 iy 所在行（dy=0）

        for (j = 0; j < wWidthDst; j++)
        {
            // 源坐标 x（定点数）
            LT_UINT32 fx = (LT_UINT32)j * fScalex;
            LT_UINT32 ix = fx >> MATH_FACTOR_BIT;
            LT_UINT32 dx = fx & fracMask;

            // 边界限制：ix 不会越界，ix+1 可能越界
            LT_UINT32 p00 = LiteType_Layout_GetBMP1Pixel(pBitsSrc, nPitchSrc, (LT_INT16)ix, (LT_INT16)iy);
            LT_UINT32 p10 = (iy + 1 < (LT_UINT32)wHeightSrc)
                            ? LiteType_Layout_GetBMP1Pixel(pBitsSrc, nPitchSrc, (LT_INT16)ix, (LT_INT16)(iy + 1))
                            : p00;

            LT_UINT32 p01, p11;
            if (ix + 1 < (LT_UINT32)wWidthSrc)
            {
                p01 = LiteType_Layout_GetBMP1Pixel(pBitsSrc, nPitchSrc, (LT_INT16)(ix + 1), (LT_INT16)iy);
                p11 = (iy + 1 < (LT_UINT32)wHeightSrc)
                      ? LiteType_Layout_GetBMP1Pixel(pBitsSrc, nPitchSrc, (LT_INT16)(ix + 1), (LT_INT16)(iy + 1))
                      : p01;
            }
            else
            {
                p01 = p00;
                p11 = p10;
                dx = 0;
            }

            // 当 iy+1 越界时强制 dy=0
            if (iy + 1 >= (LT_UINT32)wHeightSrc)
            {
                dy = 0;
            }

            // 双线性插值
            LT_UINT32 invDx = (1 << MATH_FACTOR_BIT) - dx;
            LT_UINT32 invDy = (1 << MATH_FACTOR_BIT) - dy;

            LT_UINT32 top = (p00 * invDx + p01 * dx) >> MATH_FACTOR_BIT;
            LT_UINT32 bot = (p10 * invDx + p11 * dx) >> MATH_FACTOR_BIT;
            LT_UINT32 val = (top * invDy + bot * dy) >> MATH_FACTOR_BIT;

            pbyDst[j] = (LT_BYTE)val;
        }
        pbyDst += nPitchDst;
    }
}


/**
 * @brief 1bit→8bit 直接格式转换（无缩放）
 * @param pBitsDst 目标位图像素数据
 * @param wWidthDst 目标位图宽度
 * @param wHeightDst 目标位图高度
 * @param nPitchDst 目标位图每行字节数
 * @param pBitsSrc 源位图像素数据
 * @param wWidthSrc 源位图宽度
 * @param wHeightSrc 源位图高度
 * @param nPitchSrc 源位图每行字节数
 */
static void LiteType_Layout_BMP1To8(LT_BYTE *pBitsDst, LT_INT16 wWidthDst, LT_INT16 wHeightDst, LT_INT16 nPitchDst,
                                       LT_BYTE *pBitsSrc, LT_INT16 wWidthSrc, LT_INT16 wHeightSrc, LT_INT16 nPitchSrc)
{
    // 指向目标数据
    LT_BYTE* pbyDst = pBitsDst;
    LT_BYTE* pbySrc = pBitsSrc;
    int i,j;

    // 完成变换
    for (i = 0; i < wHeightDst; i++)
    {
        for (j = 0; j < wWidthDst; j++)
        {
            // 获取数据
            *(pbyDst+j) = (((*(pbySrc + (j >> 3)) >> (7 - (j % 8)))&0x1) == 0)?0:0xFF;
        }
        pbyDst += nPitchDst;
        pbySrc += nPitchSrc;
    }
}

/**
 * @brief 将 src 位图按等比例缩放到目标字体大小 nTargetSize，写入 dst
 * @param layout      布局上下文
 * @param dst         目标位图
 * @param src         源位图
 * @param nTargetSize 目标字体大小（font size）
 * @return 0 成功，-1 失败
 *
 * @note 缩放比例基于 fontheight：新像素尺寸 = src像素尺寸 * nTargetSize / src->fontheight。
 *       例如 src 的 fontheight=60 pixelheight=40，nTargetSize=120，则 dst pixelheight=80。
 */
static int LiteType_Layout_ScaleBitmap(LT_Layout layout, LT_Bitmap dst, LT_Bitmap src, LT_INT16 nTargetSize)
{
    LT_INT16 nRefFontHeight = src->fontheight;

    // 按字体大小比例计算目标位图各像素尺寸
    LT_INT16 nNewHeight  = (nTargetSize * src->height)   / nRefFontHeight;
    LT_INT16 nNewWidth   = (nTargetSize * src->width)    / nRefFontHeight;
    LT_INT16 nNewXOffset = (nTargetSize * src->xoffset)  / nRefFontHeight;
    LT_INT16 nNewYOffset = (nTargetSize * src->yoffset)  / nRefFontHeight;
    LT_INT16 nNewAdvance = (nTargetSize * src->advance)  / nRefFontHeight;
    LT_BOOL  bPixelSame  = (nNewHeight == src->height);

    if (nNewWidth <= 0 || nNewHeight <= 0)
    {
        return -1;
    }

    if (dst->bitcount == src->bitcount)
    {
        if (dst->bitcount == 8)
        {
            // 8bit → 8bit 等比例缩放
            dst->pitch = LiteType_CalcPitch(nNewWidth, 8);
            if (LiteType_Bitmap_EnsureCapacity(layout->ltLibrary, dst,
                                                   nNewWidth, nNewHeight, 8) != 0)
                return -1;
            dst->width    = nNewWidth;
            dst->height   = nNewHeight;
            dst->xoffset  = nNewXOffset;
            dst->yoffset  = nNewYOffset;
            dst->advance  = nNewAdvance;
            LiteType_Layout_BMP8Scale8(dst->buffer, dst->width, dst->height, dst->pitch,
                                          src->buffer, src->width, src->height, src->pitch);
        }
        else if (dst->bitcount == 1)
        {
            // 1bit → 1bit 等比例缩放
            dst->pitch = LiteType_CalcPitch(nNewWidth, 1);
            if (LiteType_Bitmap_EnsureCapacity(layout->ltLibrary, dst,
                                                   nNewWidth, nNewHeight, 1) != 0)
                return -1;
            dst->width    = nNewWidth;
            dst->height   = nNewHeight;
            dst->xoffset  = nNewXOffset;
            dst->yoffset  = nNewYOffset;
            dst->advance  = nNewAdvance;
            LiteType_Layout_BMP1Scale1(dst->buffer, dst->width, dst->height, dst->pitch,
                                          src->buffer, src->width, src->height, src->pitch);
        }
        else
        {
            return -1; // Not Support
        }
    }
    else if (dst->bitcount == 8 && src->bitcount == 1)
    {
        // 1bit → 8bit：等比例缩放 + 格式转换
        dst->pitch = LiteType_CalcPitch(nNewWidth, 8);
        if (LiteType_Bitmap_EnsureCapacity(layout->ltLibrary, dst,
                                               nNewWidth, nNewHeight, 8) != 0)
            return -1;
        dst->width    = nNewWidth;
        dst->height   = nNewHeight;
        dst->xoffset  = nNewXOffset;
        dst->yoffset  = nNewYOffset;
        dst->advance  = nNewAdvance;
        if (bPixelSame)
        {
            LiteType_Layout_BMP1To8(dst->buffer, dst->width, dst->height, dst->pitch,
                                       src->buffer, src->width, src->height, src->pitch);
        }
        else
        {
            LiteType_Layout_BMP1Scale8(dst->buffer, dst->width, dst->height, dst->pitch,
                                          src->buffer, src->width, src->height, src->pitch);
        }
    }
    else if (dst->bitcount == 1 && src->bitcount == 8)
    {
        // 8bit → 1bit：等比例缩放 + 格式转换
        dst->pitch = LiteType_CalcPitch(nNewWidth, 1);
        if (LiteType_Bitmap_EnsureCapacity(layout->ltLibrary, dst,
                                               nNewWidth, nNewHeight, 1) != 0)
            return -1;
        dst->width    = nNewWidth;
        dst->height   = nNewHeight;
        dst->xoffset  = nNewXOffset;
        dst->yoffset  = nNewYOffset;
        dst->advance  = nNewAdvance;
        if (bPixelSame)
        {
            LiteType_Layout_BMP8To1(dst->buffer, dst->width, dst->height, dst->pitch,
                                       src->buffer, src->width, src->height, src->pitch);
        }
        else
        {
            LiteType_Layout_BMP8Scale1(dst->buffer, dst->width, dst->height, dst->pitch,
                                          src->buffer, src->width, src->height, src->pitch);
        }
    }
    else
    {
        return -1; // Not Support
    }
    return 0;
}
