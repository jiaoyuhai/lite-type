/**
 * @brief LBF 位图字体解码器实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 LBF 格式位图字体的解码流程，包括文件头解析、区段索引构建、
 *          字形度量查询、位图数据解码和 RLE 解压缩等功能。
 *          支持从流和 RAM 缓存两种方式获取字形数据。
 */
#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

#ifdef ENABLE_LITEBITFILE
#include "LiteBitFile.h"

//=============================================================================
// 前向声明
//=============================================================================

/**
 * @brief RLE 解压缩函数
 * @param pOutData 输出缓冲区
 * @param pnInOutLen 输入时指向输出缓冲区大小，返回时指向实际解压后数据大小
 * @param pInData 输入压缩数据
 * @param nInDataLen 输入数据大小
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_Decompress(LT_BYTE *pOutData, LT_INT32 *pnInOutLen, LT_BYTE *pInData, LT_INT32 nInDataLen);

static int LiteBitFile_Decoder_Init(LBF_Decoder me);
static int LiteBitFile_Decoder_ReadHeader(LBF_Decoder me);
static int LiteBitFile_Decoder_InfoInit(LBF_Decoder me, LT_INT16 nMaxWidth, LT_INT16 nMaxHeight, LT_INT16 nBitCount, LT_INT16 bCompress);

static LBF_Offset LiteBitFile_Decoder_GetDataOffset(LBF_Decoder me, LT_UINT16 nCode);
static int  LiteBitFile_Decoder_CacheItem(LBF_Decoder me, LT_UINT16 nCode, LT_BYTE *pData, LT_INT32 nDataSize);
static void LiteBitFile_Decoder_ClearCache(LBF_Decoder me);
static int LiteBitFile_Decoder_GetMetricRaw(LBF_Decoder me, LT_UINT16 nCode, LBF_MetricRec *metric);

/**
 * @brief 在升序码点数组中二分搜索
 * @param map 码点数组
 * @param nCount 数组长度
 * @param nCode 目标码点
 * @return 找到返回下标，未找到返回 -1
 */
static LT_INT16 LBF_Decoder_BinarySearchCodepoint(const LT_UINT16 *map, LT_UINT16 nCount, LT_UINT16 nCode)
{
    LT_INT16 lo = 0;
    LT_INT16 hi = (LT_INT16)(nCount - 1);
    while (lo <= hi)
    {
        LT_INT16 mid = (LT_INT16)(lo + (hi - lo) / 2);
        if (map[mid] < nCode)
            lo = (LT_INT16)(mid + 1);
        else if (map[mid] > nCode)
            hi = (LT_INT16)(mid - 1);
        else
            return mid;
    }
    return -1;
}

//=============================================================================
// 解码器公共接口
//=============================================================================

/**
 * @brief 创建 LBF 解码器实例
 * @param loader 加载器实例
 * @param stream 输入流
 * @return 解码器对象指针，失败返回 NULL
 */
LT_Decoder LiteBitFile_Decoder_New(LT_Loader loader, LT_Stream stream)
{
    LBF_Decoder decoder = (LBF_Decoder)LiteType_Malloc(loader->ltMem, sizeof(LBF_DecoderRec));
    if (decoder)
    {
        LT_MEMSET(decoder, 0, sizeof(LBF_DecoderRec));
        decoder->ltDecoder.setparam     = LiteBitFile_Decoder_SetParam;
        decoder->ltDecoder.getcount     = LiteBitFile_Decoder_GetCount;
        decoder->ltDecoder.getmaxheight = LiteBitFile_Decoder_GetMaxHeight;
        decoder->ltDecoder.getmaxwidth  = LiteBitFile_Decoder_GetMaxWidth;
        decoder->ltDecoder.setfontsize  = LiteBitFile_Decoder_SetFontSize;
        decoder->ltDecoder.getmetric    = LiteBitFile_Decoder_GetMetric;
        decoder->ltDecoder.decode       = LiteBitFile_Decoder_Decode;
        decoder->ltDecoder.done         = LiteBitFile_Decoder_Done;
        decoder->ltLibrary              = loader->ltLibrary;
        decoder->ltMem                  = loader->ltMem;
        decoder->ltStream               = stream;
        decoder->nCacheItem             = 0;
        decoder->nItemCount             = 0;
        decoder->ltOffDataBits          = LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE;
        if (LiteBitFile_Decoder_Init(decoder) != 0)
        {
            LiteType_Free(loader->ltMem, decoder);
            decoder = 0;
        }
    }
    return (LT_Decoder)decoder;
}

/**
 * @brief 设置解码器参数
 * @param decoder 解码器对象
 * @param nParam 参数类型（如 LT_PARAM_CACHEITEM）
 * @param dwParam 参数值
 * @return 0 表示成功，-1 表示失败
 */
int LiteBitFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    switch (nParam) {
    case LT_PARAM_CACHEITEM:
        if (dwParam)
        {
            if (me->gpLiteBits)
            {
                return -1;
            }
            me->nCacheItem = dwParam;
            me->gpLiteBits = (LT_BYTE **)LiteType_Malloc(me->ltMem, me->nCacheItem * sizeof(LT_BYTE *));
            me->pnLiteSize = (LBF_Length *)LiteType_Malloc(me->ltMem, me->nCacheItem * sizeof(LBF_Length));
            if (!me->gpLiteBits || !me->pnLiteSize)
            {
                goto fail_cache_alloc;
            }
            LT_MEMSET(me->gpLiteBits, 0, me->nCacheItem * sizeof(LT_BYTE *));
            LT_MEMSET(me->pnLiteSize, 0, me->nCacheItem * sizeof(LBF_Length));
            me->nLiteBitsCount = 0;
        }
        break;
        
    default:
        return -1;
    }
    return 0;

fail_cache_alloc:
    if (me->gpLiteBits)
    {
        LiteType_Free(me->ltMem, me->gpLiteBits);
        me->gpLiteBits = 0;
    }
    if (me->pnLiteSize)
    {
        LiteType_Free(me->ltMem, me->pnLiteSize);
        me->pnLiteSize = 0;
    }
    me->nCacheItem = 0;
    me->nLiteBitsCount = 0;
    return -1;
}

/**
 * @brief 获取字形总数
 * @param decoder 解码器对象
 * @return 字形数量
 */
LT_UINT32 LiteBitFile_Decoder_GetCount(LT_Decoder decoder)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    return me->nItemCount;
}

/**
 * @brief 获取最大高度
 * @param decoder 解码器对象
 * @return 最大高度值
 */
LT_INT16 LiteBitFile_Decoder_GetMaxHeight(LT_Decoder decoder)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    return me->ltInfoHeader.ltiMaxHeight;
}

/**
 * @brief 获取最大宽度
 * @param decoder 解码器对象
 * @return 最大宽度值
 */
LT_INT16 LiteBitFile_Decoder_GetMaxWidth(LT_Decoder decoder)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    return me->ltInfoHeader.ltiMaxWidth;
}

/**
 * @brief 设置字体大小
 * @param decoder 解码器对象
 * @param nFontSize 字体大小
 * @return 0 表示成功
 */
int LiteBitFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    me->nFontSize = nFontSize;
    return 0;
}

/**
 * @brief 获取字形度量信息
 * @param decoder 解码器对象
 * @param nCode Unicode 码点
 * @param metric 输出度量信息
 * @return 0 表示成功，-1 表示失败
 */
int LiteBitFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    LBF_MetricRec rawMetric;

    if (!metric || me->ltInfoHeader.ltiMaxHeight == 0)
    {
        return -1;
    }
    if (LiteBitFile_Decoder_GetMetricRaw(me, nCode, &rawMetric) != 0)
    {
        return -1;
    }

    /* 返回原始度量值，不做缩放。由 Layout 层统一处理缩放 */
    metric->width   = rawMetric.width;
    metric->height  = rawMetric.height;
    metric->xoffset = rawMetric.xoffset;
    metric->yoffset = rawMetric.yoffset;
    metric->advance = rawMetric.advance;
    return 0;
}

/**
 * @brief 解码字形数据
 * @param decoder 解码器对象
 * @param nCode Unicode 码点
 * @param pData 输出字形数据
 * @return 0 表示成功，-1 表示失败
 */
int  LiteBitFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    LBF_Offset Offset = LiteBitFile_Decoder_GetDataOffset(me, nCode);
    LT_BYTE *pByteData;
    LT_INT32 nDataLen, nInDataLen;
    LBF_MetricRec rawMetric;
    LT_MetricRec metric;
    LBF_Length Length;

    if (Offset == LBF_INVALID_OFFSET)
    {
        LT_DIAG_LOG("LBF Decode: Offset=LBF_INVALID_OFFSET, glyph not found");
        return -1;
    }

    if (LiteBitFile_Decoder_GetMetricRaw(me, nCode, &rawMetric) != 0)
    {
        LT_DIAG_LOG("LBF Decode: metric lookup failed");
        return -1;
    }

    if (me->ltInfoHeader.ltiMaxHeight > 0)
    {
        /* 使用原始度量值，不做缩放。由 Layout 层统一处理缩放 */
        metric.width   = rawMetric.width;
        metric.height  = rawMetric.height;
        metric.xoffset = rawMetric.xoffset;
        metric.yoffset = rawMetric.yoffset;
        metric.advance = rawMetric.advance;
    }
    else
    {
        return -1;
    }

    if (metric.width == 0)
    {
        LT_DIAG_LOG("LBF Decode: width=0, glyph not found");
        return -1;
    }
    
    me->ltBitmap->width = (LT_INT16)metric.width;
    me->ltBitmap->height = (LT_INT16)metric.height;
    me->ltBitmap->xoffset = metric.xoffset;
    me->ltBitmap->yoffset = metric.yoffset;
    me->ltBitmap->advance = metric.advance;
    me->ltBitmap->fontheight = me->ltInfoHeader.ltiMaxHeight;
    me->ltBitmap->pitch = LiteType_CalcPitch((LT_UINT16)metric.width, me->ltBitmap->bitcount);
    nDataLen = (LT_INT32)metric.height * (LT_INT32)me->ltBitmap->pitch;
    if (metric.height > 0 && nDataLen / metric.height != me->ltBitmap->pitch)
    {
        LT_DIAG_LOG("LBF Decode: nDataLen overflow, height=%d pitch=%d", metric.height, me->ltBitmap->pitch);
        return -1;
    }

    if (IS_INRAM(Offset))
    {
        // 从 RAM 缓存中获取数据
        Offset = GET_INDEX(Offset);
        pByteData = me->gpLiteBits[Offset];
        nInDataLen = me->pnLiteSize[Offset];
    }
    else
    {
        // 从流中读取数据
        LT_INT32 nSeekPos = (LT_INT32)(Offset + me->ltOffDataBits + me->ltInfoHeader.ltiOffLiteBits);
        if (LiteType_Stream_Seek(me->ltStream, nSeekPos) != 0)
        {
            LT_DIAG_LOG("LBF Decode: seek failed, pos=%d", nSeekPos);
            return -1;
        }

        if (me->ltInfoHeader.ltiCompression && me->ltInfoHeader.ltiBitCount == 8)
        {
            // 压缩模式下先读取压缩块长度
            LT_BYTE lenBuf[sizeof(LBF_Length)];
            if (LiteType_Stream_Read(me->ltStream, lenBuf, sizeof(LBF_Length)) != sizeof(LBF_Length))
            {
                LT_DIAG_LOG("LBF Decode: Length read failed");
                return -1;
            }
            Length = LiteTypeSerDes_ReadU16(lenBuf);
            if (Length > me->nBuffSize)
            {
                LT_DIAG_LOG("LBF Decode: Length=%u > nBuffSize=%u", Length, me->nBuffSize);
                return -1;
            }
            nInDataLen = Length;
        }
        else
        {
            nInDataLen = nDataLen;
        }
        if (LiteType_Stream_Read(me->ltStream, me->pBuff, nInDataLen) != nInDataLen)
        {
            LT_DIAG_LOG("LBF Decode: data read failed, requested=%d", nInDataLen);
            return -1;
        }
        pByteData = me->pBuff;
        LiteBitFile_Decoder_CacheItem(me, nCode, pByteData, nInDataLen);
    }

    if (pByteData)
    {
        if (nInDataLen > nDataLen && !me->ltInfoHeader.ltiCompression)
            nInDataLen = nDataLen;

        if (me->ltInfoHeader.ltiCompression)
        {
            // 需要 RLE 解压缩
            if (LiteBitFile_Decoder_Decompress(me->ltBitmap->buffer, &nDataLen, pByteData, nInDataLen) != 0)
            {
                LT_DIAG_LOG("LBF Decode: decompress failed");
                return -1;
            }
            if (nDataLen != (me->ltBitmap->height * me->ltBitmap->pitch))
            {
                LT_DIAG_LOG("LBF Decode: decompress size mismatch, got=%d expected=%d",
                    nDataLen, me->ltBitmap->height * me->ltBitmap->pitch);
                return -1;
            }
        }
        else
        {
            // 直接拷贝未压缩数据
            LT_MEMCPY(me->ltBitmap->buffer, pByteData, nDataLen);
        }

        if (pData)
        {
            pData->format = LT_FORMAT_BITMAP;
            pData->data   = me->ltBitmap;
            pData->length = nDataLen;
        }
    }
    else
    {
        LT_DIAG_LOG("LBF Decode: pByteData is NULL");
        return -1;
    }
    return 0;
}

/**
 * @brief 销毁解码器，释放所有资源
 * @param decoder 解码器对象
 */
void LiteBitFile_Decoder_Done(LT_Decoder decoder)
{
    LBF_Decoder me = (LBF_Decoder)decoder;
    LiteBitFile_Decoder_ClearCache(me);
    LiteType_Free(me->ltMem, decoder);
}

//=============================================================================
// 无损 RLE 解压缩
//=============================================================================

/**
 * @brief 无损 RLE 解压缩
 * 
 * 压缩格式：每个块由命令字节 nCmd 开头
 * - 高位(0x80)置位：重复填充模式，nChunkLen = (nCmd & 0x7F) + 1，后续一个字节为填充值
 * - 高位清零：直接拷贝模式，nChunkLen = (nCmd & 0x7F) + 1，后续 nChunkLen 个字节为原始数据
 * 
 * @param pOutData 输出缓冲区
 * @param pnInOutLen 输入时指向输出缓冲区大小，返回时指向实际解压后数据大小
 * @param pInData 输入压缩数据
 * @param nInDataLen 输入数据大小
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_Decompress(LT_BYTE *pOutData, LT_INT32 *pnInOutLen, LT_BYTE *pInData, LT_INT32 nInDataLen)
{
    LT_INT32 nInPos = 0;
    LT_INT32 nOutPos = 0;
    LT_INT32 nOutBufSize;

    if (!pnInOutLen)
    {
        return -1;
    }

    nOutBufSize = *pnInOutLen;
    *pnInOutLen = 0;

    if (!pInData || nInDataLen < 0)
    {
        return -1;
    }

    while (nInPos < nInDataLen)
    {
        LT_BYTE nCmd = pInData[nInPos++];
        LT_INT32 nChunkLen = (LT_INT32)(nCmd & 0x7F) + 1;

        if (nCmd & 0x80)
        {
            // 重复填充模式：用单个字节填充 nChunkLen 长度
            if (nInPos >= nInDataLen || nOutPos + nChunkLen > nOutBufSize)
            {
                return -1;
            }

            if (pOutData)
            {
                LT_MEMSET(pOutData + nOutPos, pInData[nInPos], (LT_UINT32)nChunkLen);
            }
            nInPos++;
            nOutPos += nChunkLen;
        }
        else
        {
            // 直接拷贝模式：拷贝 nChunkLen 个字节
            if (nInPos + nChunkLen > nInDataLen || nOutPos + nChunkLen > nOutBufSize)
            {
                return -1;
            }

            if (pOutData)
            {
                LT_MEMCPY(pOutData + nOutPos, pInData + nInPos, (LT_UINT32)nChunkLen);
            }
            nInPos += nChunkLen;
            nOutPos += nChunkLen;
        }
    }

    *pnInOutLen = nOutPos;
    return 0;
}

//=============================================================================
// 内部辅助函数
//=============================================================================

/**
 * @brief 获取字形数据在文件中的偏移量
 * @param me 解码器实例
 * @param nCode Unicode 码点
 * @return 数据偏移量，失败返回 LBF_INVALID_OFFSET
 */
static LBF_Offset LiteBitFile_Decoder_GetDataOffset(LBF_Decoder me, LT_UINT16 nCode)
{
    LT_INT32 uniIndex;
    LT_INT16 mapIndex;

    uniIndex = UnicodeSection_GetIndex((LT_UINT16)nCode);
    if (uniIndex >= UNICODE_SECTION_NUM)
    {
        return LBF_INVALID_OFFSET;
    }

    if (me->ltSectionBlocks[uniIndex].nActive == 0)
    {
        return LBF_INVALID_OFFSET;
    }

    mapIndex = LBF_Decoder_BinarySearchCodepoint(
        me->ltSectionBlocks[uniIndex].codepointMap,
        me->ltSectionBlocks[uniIndex].nActive,
        (LT_UINT16)nCode);

    if (mapIndex < 0)
    {
        return LBF_INVALID_OFFSET;
    }

    return me->ltSectionBlocks[uniIndex].offsets[(LT_UINT16)mapIndex];
}

/**
 * @brief 缓存字形数据到 RAM（用于加速重复访问）
 * @param me 解码器实例
 * @param nCode Unicode 码点
 * @param pData 字形数据
 * @param nDataSize 数据大小
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_CacheItem(LBF_Decoder me, LT_UINT16 nCode, LT_BYTE *pData, LT_INT32 nDataSize)
{
    LT_INT32 uniIndex;
    LT_INT16 mapIndex;

    if (me->nLiteBitsCount >= me->nCacheItem)
    {
        return -1;
    }

    uniIndex = UnicodeSection_GetIndex((LT_UINT16)nCode);
    if (uniIndex >= UNICODE_SECTION_NUM)
    {
        return -1;
    }

    if (me->ltSectionBlocks[uniIndex].nActive == 0)
    {
        return -1;
    }

    mapIndex = LBF_Decoder_BinarySearchCodepoint(
        me->ltSectionBlocks[uniIndex].codepointMap,
        me->ltSectionBlocks[uniIndex].nActive,
        (LT_UINT16)nCode);

    if (mapIndex < 0)
    {
        return -1;
    }

    me->gpLiteBits[me->nLiteBitsCount] = (LT_BYTE *)LiteType_Malloc(me->ltMem, nDataSize);
    me->pnLiteSize[me->nLiteBitsCount] = (LBF_Length)nDataSize;
    LT_MEMCPY(me->gpLiteBits[me->nLiteBitsCount], pData, nDataSize);

    me->ltSectionBlocks[uniIndex].offsets[(LT_UINT16)mapIndex] = SET_RAM(me->nLiteBitsCount);
    me->nLiteBitsCount++;
    return 0;
}

/**
 * @brief 清除所有缓存数据，释放资源
 * @param me 解码器实例
 */
static void LiteBitFile_Decoder_ClearCache(LBF_Decoder me)
{
    LT_INT32 i;

    if (me->ltBitmap)
    {
        LiteType_Bitmap_Done(me->ltLibrary, me->ltBitmap);
    }

    if (me->pBuff)
    {
        LiteType_Free(me->ltMem, me->pBuff);
    }

    for (i = 0; i < UNICODE_SECTION_NUM; i++)
    {
        LBF_SectionBlock *blk = &me->ltSectionBlocks[i];
        if (blk->codepointMap)
        {
            LiteType_Free(me->ltMem, blk->codepointMap);
            blk->codepointMap = 0;
        }
        if (blk->metrics)
        {
            LiteType_Free(me->ltMem, blk->metrics);
            blk->metrics = 0;
        }
        if (blk->offsets)
        {
            LiteType_Free(me->ltMem, blk->offsets);
            blk->offsets = 0;
        }
        blk->nActive = 0;
    }

    if (me->pnLiteSize)
    {
        LiteType_Free(me->ltMem, me->pnLiteSize);
    }

    if (me->gpLiteBits)
    {
        LT_UINT32 i;
        for (i = 0; i < me->nCacheItem; i++)
        {
            if (me->gpLiteBits[i])
            {
                LiteType_Free(me->ltMem, me->gpLiteBits[i]);
            }
        }
        LiteType_Free(me->ltMem, me->gpLiteBits);
    }
}

//=============================================================================
// 初始化流程
//=============================================================================

/**
 * @brief 初始化解码器 — 合并流读取宽度表和偏移表
 * 
 * 一次性从流中读取度量表和偏移表数据，减少 I/O 次数。
 * 先读取文件头和信息头，然后一次性读取度量表和偏移表到内存。
 * 
 * @param me 解码器实例
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_Init(LBF_Decoder me)
{
    int nRet;
    int nDataSize;

    nRet = LiteBitFile_Decoder_ReadHeader(me);
    if (nRet < 0)
    {
        return nRet;
    }

    if (me->ltInfoHeader.ltiOffLiteBits < me->ltInfoHeader.ltiOffSectionBlocks)
    {
        LT_DIAG_LOG("LBF Init: ltiOffLiteBits < ltiOffSectionBlocks, corrupted file");
        return -1;
    }

    nDataSize = me->ltInfoHeader.ltiOffLiteBits - me->ltInfoHeader.ltiOffSectionBlocks;
    if (nDataSize <= 0)
    {
        LT_DIAG_LOG("LBF Init: no section block data");
        return 0;
    }
    {
        LT_BYTE *pAll = (LT_BYTE *)LiteType_Malloc(me->ltMem, nDataSize);
        const LT_BYTE *pAllEnd = pAll ? (pAll + nDataSize) : 0;
        LT_INT32 nSection;
        if (!pAll) return -1;
        if (LiteType_Stream_Seek(me->ltStream, (LT_INT32)(me->ltOffDataBits + me->ltInfoHeader.ltiOffSectionBlocks)) != 0)
        {
            LiteType_Free(me->ltMem, pAll);
            return -1;
        }
        {
            LT_INT32 nRead = LiteType_Stream_Read(me->ltStream, pAll, nDataSize);
            if (nRead != nDataSize)
            {
                LiteType_Free(me->ltMem, pAll);
                return -1;
            }
        }

        LT_MEMSET(me->ltSectionBlocks, 0, sizeof(me->ltSectionBlocks));

        for (nSection = 0; nSection < UNICODE_SECTION_NUM; nSection++)
        {
            LBF_Index secOff = me->ltInfoHeader.ltiSectionOff.ltSectionOff[nSection];
            if (secOff == 0)
                continue;

            {
                const LT_BYTE *pBlock;
                const LT_BYTE *pBlockStart;
                LBF_SectionBlock *blk = &me->ltSectionBlocks[nSection];
                LT_UINT16 nActive;
                LT_UINT16 i;
                LT_UINT32 nMinBlockSize;

                if ((LT_UINT32)secOff > (LT_UINT32)nDataSize)
                {
                    LT_DIAG_LOG("LBF Init: section offset out of range, section=%d secOff=%u nDataSize=%d", nSection, secOff, nDataSize);
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }
                pBlock = pAll + (secOff - 1);
                if ((LT_UINT32)(pAllEnd - pBlock) < 2)
                {
                    LT_DIAG_LOG("LBF Init: section block too small for nActive, section=%d", nSection);
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }

                pBlockStart = pBlock;
                nActive = LiteTypeSerDes_ReadU16(pBlock);
                pBlock += 2;
                if (nActive == 0)
                    continue;

                nMinBlockSize = 2u + (LT_UINT32)nActive * 2u + (LT_UINT32)nActive * LBF_METRIC_REC_SIZE;
                if (nMinBlockSize > (LT_UINT32)(pAllEnd - pBlockStart))
                {
                    LT_DIAG_LOG("LBF Init: section block fixed fields overflow, section=%d nActive=%u", nSection, nActive);
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }

                blk->nActive = nActive;
                blk->codepointMap = (LT_UINT16 *)LiteType_Malloc(me->ltMem, (LT_UINT32)nActive * sizeof(LT_UINT16));
                blk->metrics = (LBF_Metric)LiteType_Malloc(me->ltMem, (LT_UINT32)nActive * sizeof(LBF_MetricRec));
                blk->offsets = (LBF_Offset *)LiteType_Malloc(me->ltMem, (LT_UINT32)nActive * sizeof(LBF_Offset));
                if (!blk->codepointMap || !blk->metrics || !blk->offsets)
                {
                    if (blk->codepointMap) LiteType_Free(me->ltMem, blk->codepointMap);
                    if (blk->metrics) LiteType_Free(me->ltMem, blk->metrics);
                    if (blk->offsets) LiteType_Free(me->ltMem, blk->offsets);
                    blk->codepointMap = 0;
                    blk->metrics = 0;
                    blk->offsets = 0;
                    blk->nActive = 0;
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }

                for (i = 0; i < nActive; i++)
                {
                    blk->codepointMap[i] = LiteTypeSerDes_ReadU16(pBlock);
                    pBlock += 2;
                }

                for (i = 0; i < nActive; i++)
                {
                    LBF_Metric_Deserialize(&blk->metrics[i], pBlock);
                    pBlock += LBF_METRIC_REC_SIZE;
                }

                for (i = 0; i < nActive; i++)
                {
                    LT_UINT32 val;
                    const LT_BYTE *pNext = LiteTypeVarInt_ReadSafe(pBlock, pAllEnd, &val);
                    if (!pNext)
                    {
                        LT_DIAG_LOG("LBF Init: section offset varint overflow, section=%d index=%u", nSection, i);
                        LiteType_Free(me->ltMem, blk->codepointMap);
                        LiteType_Free(me->ltMem, blk->metrics);
                        LiteType_Free(me->ltMem, blk->offsets);
                        blk->codepointMap = 0;
                        blk->metrics = 0;
                        blk->offsets = 0;
                        blk->nActive = 0;
                        LiteType_Free(me->ltMem, pAll);
                        return -1;
                    }
                    pBlock = pNext;
                    blk->offsets[i] = (LBF_Offset)val;
                }
            }
        }

        LiteType_Free(me->ltMem, pAll);
    }
    return 0;
}

/**
 * @brief 读取并验证 LBF 文件头和信息头
 * @param me 解码器实例
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_ReadHeader(LBF_Decoder me)
{
    LT_BYTE buf[LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE];

    if (LiteType_Stream_Seek(me->ltStream, 0) != 0)
    {
        return -1;
    }
    if (LiteType_Stream_Read(me->ltStream, buf, LBF_FILEHEADER_SERIALIZED_SIZE) != LBF_FILEHEADER_SERIALIZED_SIZE)
    {
        LT_DIAG_LOG("LBF ReadHeader: file header read failed");
        return -1;
    }
    LBF_FileHeader_Deserialize(&me->LBFileHeader, buf);
    if (me->LBFileHeader.lbfTag[0] != 'l' || me->LBFileHeader.lbfTag[1] != 'b'
      || me->LBFileHeader.lbfTag[2] != 'f')
    {
        LT_DIAG_LOG("LBF ReadHeader: tag validation failed");
        return -1;
    }
    if (me->LBFileHeader.lbfVersion != LBF_FILE_VERSION)
    {
        LT_DIAG_LOG("LBF ReadHeader: version mismatch, expected=%u got=%u", LBF_FILE_VERSION, me->LBFileHeader.lbfVersion);
        return -1;
    }

    if (LiteType_Stream_Read(me->ltStream, buf, LBF_INFOHEADER_SERIALIZED_SIZE) != LBF_INFOHEADER_SERIALIZED_SIZE)
    {
        LT_DIAG_LOG("LBF ReadHeader: info header read failed");
        return -1;
    }
    LBF_InfoHeader_Deserialize(&me->ltInfoHeader, buf);
    me->nItemCount = me->ltInfoHeader.ltiCount;
    me->ltOffDataBits = LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE;
    if (LiteBitFile_Decoder_InfoInit(me, me->ltInfoHeader.ltiMaxWidth, me->ltInfoHeader.ltiMaxHeight, me->ltInfoHeader.ltiBitCount, me->ltInfoHeader.ltiCompression) != 0)
    {
        return -1;
    }
    return 0;
}

/**
 * @brief 初始化位图缓冲区和数据缓冲区
 * @param me 解码器实例
 * @param nMaxWidth 最大宽度
 * @param nMaxHeight 最大高度
 * @param nBitCount 位深
 * @param bCompress 是否压缩
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_InfoInit(LBF_Decoder me, LT_INT16 nMaxWidth, LT_INT16 nMaxHeight, LT_INT16 nBitCount, LT_INT16 bCompress)
{
    LT_UINT32 nRawSize;

    me->ltBitmap = LiteType_Bitmap_New(me->ltLibrary, nMaxWidth, nMaxHeight, nBitCount, 0);
    if (!me->ltBitmap)
    {
        return -1;
    }
    nRawSize = LiteType_CalcBitmapBufferSize((LT_UINT16)nMaxWidth, (LT_UINT16)nMaxHeight, (LT_UINT16)nBitCount);
    me->nBuffSize = nRawSize;
    if (bCompress && nBitCount == 8)
    {
        // 压缩块是临时编码格式，最坏情况下可能比原始位图更大
        me->nBuffSize = nRawSize * 2U;
    }
    me->pBuff    = (LT_BYTE *)LiteType_Malloc(me->ltMem, me->nBuffSize);
    if (!me->pBuff)
    {
        LiteType_Bitmap_Done(me->ltLibrary, me->ltBitmap);
        me->ltBitmap = 0;
        return -1;
    }
    return 0;
}

/**
 * @brief 获取原始度量记录（不缩放）
 * @param me 解码器实例
 * @param nCode Unicode 码点
 * @param metric 输出原始度量记录
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Decoder_GetMetricRaw(LBF_Decoder me, LT_UINT16 nCode, LBF_MetricRec *metric)
{
    LT_INT32 uniIndex;
    LT_INT16 mapIndex;

    if (!metric)
    {
        return -1;
    }

    metric->width = LT_WIDTH_DEFAULT;
    metric->height = LT_HEIGHT_DEFAULT;
    metric->xoffset = LT_XOFFSET_DEFAULT;
    metric->yoffset = LT_YOFFSET_DEFAULT;
    metric->advance = LT_ADVANCE_DEFAULT;

    uniIndex = UnicodeSection_GetIndex((LT_UINT16)nCode);
    if (uniIndex >= UNICODE_SECTION_NUM)
    {
        return -1;
    }

    if (me->ltSectionBlocks[uniIndex].nActive == 0)
    {
        return -1;
    }

    mapIndex = LBF_Decoder_BinarySearchCodepoint(
        me->ltSectionBlocks[uniIndex].codepointMap,
        me->ltSectionBlocks[uniIndex].nActive,
        (LT_UINT16)nCode);

    if (mapIndex < 0)
    {
        return -1;
    }

    *metric = me->ltSectionBlocks[uniIndex].metrics[(LT_UINT16)mapIndex];
    return 0;
}
#endif
