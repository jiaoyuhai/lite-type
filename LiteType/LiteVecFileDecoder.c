/**
 * @brief   LiteVecFile 解码器实现
 *          提供LVF字体文件的解码功能，包括文件头读取、
 *          字形轮廓解码、RAM缓存管理等。
 * @author  Gemsea
 * @date    2024-01-01
 * @details 本文件实现了LT_Decoder接口，用于解码LiteVecFile (LVF)格式的矢量字体文件。
 *          支持从文件流或RAM缓存中读取字形轮廓数据，并按指定字体大小进行缩放。
 *          主要功能包括：
 *          - LVF 文件头和信息头的读取与校验
 *          - 字形度量信息（Metric）的获取与缩放
 *          - 字形轮廓数据的解码（支持文件读取与RAM缓存两种模式）
 *          - 缓存管理（LRU风格的RAM缓存）
 *          - 参数设置（如缓存条目数）
 */
#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#ifdef ENABLE_LITEVECTORFILE
#include "LiteVecFile.h"
static int LiteVecFile_Decoder_Init(LVF_Decoder me);
static int LiteVecFile_Decoder_ReadHeader(LVF_Decoder me);
static int LiteVecFile_Decoder_InfoInit(LVF_Decoder me, LT_INT16 nMaxWidth, LT_INT16 nHeight, LT_INT16 nMaxPoints, LT_INT16 nMaxContours);
static LVF_Offset LiteVecFile_Decoder_GetDataOffset(LVF_Decoder me, LT_UINT16 nCode);
static int  LiteVecFile_Decoder_CacheItem(LVF_Decoder me, LT_UINT16 nCode, LVF_Outline outline);
static void LiteVecFile_Decoder_ClearRAMCache(LVF_Decoder me);
static void LiteVecFile_Decoder_ClearCache(LVF_Decoder me);
static int LiteVecFile_Decoder_GetMetricRaw(LVF_Decoder me, LT_UINT16 nCode, LVF_MetricRec *metric);
/**
 * @brief  在升序码点数组中二分搜索目标码点
 * @param map    升序码点数组
 * @param nCount 数组元素个数
 * @param nCode  目标码点
 * @return 找到返回索引，未找到返回 -1
 */
static LT_INT16 LVF_Decoder_BinarySearchCodepoint(const LT_UINT16 *map, LT_UINT16 nCount, LT_UINT16 nCode) {
    LT_INT16 lo = 0;
    LT_INT16 hi = (LT_INT16)(nCount - 1);
    while (lo <= hi) {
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
/**
 * @brief  创建 LVF 解码器实例
 * @param loader  字体加载器，提供内存分配器和库句柄
 * @param stream  输入数据流
 * @return 成功返回 LVF 解码器指针，失败返回 NULL
 */
LT_Decoder LiteVecFile_Decoder_New(LT_Loader loader, LT_Stream stream) {
    LVF_Decoder decoder = (LVF_Decoder)LiteType_Malloc(loader->ltMem, sizeof(LVF_DecoderRec));
    if (decoder) {
        LT_MEMSET(decoder, 0, sizeof(LVF_DecoderRec));
        decoder->ltDecoder.setparam     = LiteVecFile_Decoder_SetParam;
        decoder->ltDecoder.getcount     = LiteVecFile_Decoder_GetCount;
        decoder->ltDecoder.getmaxheight = LiteVecFile_Decoder_GetMaxHeight;
        decoder->ltDecoder.getmaxwidth  = LiteVecFile_Decoder_GetMaxWidth;
        decoder->ltDecoder.setfontsize  = LiteVecFile_Decoder_SetFontSize;
        decoder->ltDecoder.getmetric    = LiteVecFile_Decoder_GetMetric;
        decoder->ltDecoder.decode       = LiteVecFile_Decoder_Decode;
        decoder->ltDecoder.done         = LiteVecFile_Decoder_Done;
        decoder->ltLibrary              = loader->ltLibrary;
        decoder->ltMem                  = loader->ltMem;
        decoder->ltStream               = stream;
        decoder->nCacheItem             = 0;
        decoder->nItemCount             = 0;
        decoder->ltOffDataBits          = LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE;
        if (LiteVecFile_Decoder_Init(decoder) != 0)
        {
            LiteVecFile_Decoder_Done((LT_Decoder)decoder);
            return 0;
        }
    }
    return (LT_Decoder)decoder;
}
/**
 * @brief  设置 LVF 解码器参数
 * @param decoder  解码器实例
 * @param nParam   参数类型标识
 * @param dwParam  参数值
 * @return 0 成功，-1 失败
 */
int LiteVecFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    switch (nParam) {
    case LT_PARAM_CACHEITEM:
        if (dwParam) {
            if (me->gpLiteBits) {
                return -1;
            }
            me->nCacheItem = dwParam;
            me->gpLiteBits = (LVF_Outline *)LiteType_Malloc(me->ltMem, me->nCacheItem * sizeof(LVF_Outline));
            if (!me->gpLiteBits) {
                me->nCacheItem = 0;
                return -1;
            }
            LT_MEMSET(me->gpLiteBits, 0, me->nCacheItem * sizeof(LVF_Outline));
            me->nLiteBitsCount = 0;
        }
        break;
    default:
        return -1;
    }
    return 0;
}
/**
 * @brief  获取字形总数
 * @param decoder  解码器实例
 * @return 字体中包含的字形数量
 */
LT_UINT32 LiteVecFile_Decoder_GetCount(LT_Decoder decoder) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    return me->nItemCount;
}
/**
 * @brief  获取最大高度
 * @param decoder  解码器实例
 * @return 最大高度（像素）
 */
LT_INT16 LiteVecFile_Decoder_GetMaxHeight(LT_Decoder decoder) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    if (me->nFontSize > 0) {
        return me->nFontSize;
    }
    return me->ltInfoHeader.ltiFontHeight;
}
/**
 * @brief  获取最大宽度
 * @param decoder  解码器实例
 * @return 最大宽度（像素）
 */
LT_INT16 LiteVecFile_Decoder_GetMaxWidth(LT_Decoder decoder) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    if (me->nFontSize > 0 && me->ltInfoHeader.ltiFontHeight > 0) {
        return (LT_INT16)LT_CEIL_DIV((LT_INT32)me->ltInfoHeader.ltiMaxWidth * me->nFontSize, me->ltInfoHeader.ltiFontHeight);
    }
    return me->ltInfoHeader.ltiMaxWidth;
}
/**
 * @brief  设置字体大小
 * @param decoder   解码器实例
 * @param nFontSize 字体大小（像素）
 * @return 0 成功，-1 失败
 */
int LiteVecFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    if (nFontSize != me->nFontSize) {
        me->nFontSize = nFontSize;
    }
    return 0;
}
/**
 * @brief  获取字形度量信息（按当前字体大小缩放）
 * @param decoder  解码器实例
 * @param nCode    字符编码
 * @param metric   输出度量信息
 * @return 0 成功，-1 失败
 */
int LiteVecFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    LVF_MetricRec rawMetric;
    LT_INT16 nSize = me->nFontSize > 0 ? me->nFontSize : me->ltInfoHeader.ltiFontHeight;
    if (!metric || me->ltInfoHeader.ltiFontHeight == 0) {
        return -1;
    }
    if (LiteVecFile_Decoder_GetMetricRaw(me, nCode, &rawMetric) != 0) {
        return -1;
    }
    /* 缩放度量到当前字号（向上取整，保证窄字符显示像素空间） */
    metric->width   = LT_ScaleMetricValue((LT_INT16)rawMetric.width,   nSize, me->ltInfoHeader.ltiFontHeight);
    metric->height  = LT_ScaleMetricValue((LT_INT16)rawMetric.height,  nSize, me->ltInfoHeader.ltiFontHeight);
    metric->xoffset = LT_ScaleMetricValue((LT_INT16)rawMetric.xoffset, nSize, me->ltInfoHeader.ltiFontHeight);
    metric->yoffset = LT_ScaleMetricValue((LT_INT16)rawMetric.yoffset, nSize, me->ltInfoHeader.ltiFontHeight);
    metric->advance = LT_ScaleMetricValue((LT_INT16)rawMetric.advance, nSize, me->ltInfoHeader.ltiFontHeight);
    return 0;
}
/**
 * @brief  解码字形轮廓数据
 * @param decoder  解码器实例
 * @param nCode    字符编码
 * @param pData    输出数据缓冲区
 * @return 0 成功，-1 失败
 */
LT_INT32 LiteVecFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    LT_INT16 nSize = me->nFontSize > 0 ? me->nFontSize : me->ltInfoHeader.ltiFontHeight;
    LVF_Offset Offset = LiteVecFile_Decoder_GetDataOffset(me, nCode);
    LT_MetricRec metric;
    LVF_Outline LVFOutline = NULL;
    LT_BOOL bNeedFree = LT_FALSE;
    if (Offset == LVF_INVALID_OFFSET) {
        LT_DIAG_LOG("LVF Decode: Offset=LVF_INVALID_OFFSET, glyph not found");
        return -1;
    }
    if (LiteVecFile_Decoder_GetMetric(decoder, nCode, &metric) != 0) {
        LT_DIAG_LOG("LVF Decode: metric lookup failed");
        return -1;
    }
    if (IS_INRAM(Offset)) {
        /**
         * 从 RAM 缓存中获取 LVF_Outline（归一化轮廓，与字体大小无关），
         * 再按当前字体大小缩放到 LT_Outline
         */
        Offset = GET_INDEX(Offset);
        LVFOutline = me->gpLiteBits[Offset];
        bNeedFree = LT_FALSE;
    }
    else {
        LT_INT32 nSeekPos = (LT_INT32)(Offset + me->ltOffDataBits + me->ltInfoHeader.ltiOffLiteBits);
        LVF_Length Length;
        LT_BYTE lenBuf[sizeof(LVF_Length)];
        if (LiteType_Stream_Seek(me->ltStream, nSeekPos) != 0) {
            LT_DIAG_LOG("LVF Decode: seek failed, pos=%d", nSeekPos);
            return -1;
        }
        if (LiteType_Stream_Read(me->ltStream, lenBuf, sizeof(LVF_Length)) != sizeof(LVF_Length)) {
            LT_DIAG_LOG("LVF Decode: Length read failed");
            return -1;
        }
        Length = LiteTypeSerDes_ReadU16(lenBuf);
        if (me->nBuffSize < sizeof(LVF_Length) || Length > me->nBuffSize - sizeof(LVF_Length)) {
            LT_DIAG_LOG("LVF Decode: Length=%u > nBuffSize=%u - %u", Length, me->nBuffSize, (LT_UINT32)sizeof(LVF_Length));
            return -1;
        }
        if (LiteType_Stream_Read(me->ltStream, me->pBuff, Length) != Length) {
            LT_DIAG_LOG("LVF Decode: outline data read failed, requested=%u", Length);
            return -1;
        }
        {
            LT_INT16 n_contours = (LT_INT16)LiteTypeSerDes_ReadU16(me->pBuff);
            LT_INT16 n_points   = (LT_INT16)LiteTypeSerDes_ReadU16(me->pBuff + 2);
            LVFOutline = LiteVec_Outline_New(me->ltLibrary, n_contours, n_points);
        }
        if (!LVFOutline || LVF_Outline_Deserialize(LVFOutline, me->pBuff, Length) == 0) {
            LT_DIAG_LOG("LVF Decode: Deserialize failed, Length=%u", Length);
            if (LVFOutline) LiteVec_Outline_Done(me->ltLibrary, LVFOutline);
            return -1;
        }
        bNeedFree = LT_TRUE;
    }
    if (LiteType_Outline_NewByLVF(me->ltLibrary, LVFOutline, nSize,
                                    me->ltOutline, &metric) != 0) {
        LT_DIAG_LOG("LVF Decode: NewByLVF failed");
        if (bNeedFree) LiteVec_Outline_Done(me->ltLibrary, LVFOutline);
        return -1;
    }
    if (bNeedFree) {
        LiteVecFile_Decoder_CacheItem(me, nCode, LVFOutline);
        LiteVec_Outline_Done(me->ltLibrary, LVFOutline);
    }
    if (pData) {
        pData->format = LT_FORMAT_OUTLINE;
        pData->data   = me->ltOutline;
        pData->length = LiteType_Outline_GetSize(me->ltOutline);
    }
    return 0;
}
/**
 * @brief  销毁解码器实例并释放资源
 * @param decoder  解码器实例
 */
void LiteVecFile_Decoder_Done(LT_Decoder decoder) {
    LVF_Decoder me = (LVF_Decoder)decoder;
    LiteVecFile_Decoder_ClearCache(me);
    LiteType_Free(me->ltMem, decoder);
}
/**
 * @brief  获取字形数据在文件中的偏移量
 * @param me     解码器实例
 * @param nCode  字符编码
 * @return 数据偏移量，失败返回 LVF_INVALID_OFFSET
 */
static LVF_Offset LiteVecFile_Decoder_GetDataOffset(LVF_Decoder me, LT_UINT16 nCode) {
    LT_INT32 uniIndex;
    LT_INT16 mapIndex;
    uniIndex = UnicodeSection_GetIndex((LT_UINT16)nCode);
    if (uniIndex >= UNICODE_SECTION_NUM) {
        return LVF_INVALID_OFFSET;
    }
    if (me->ltSectionBlocks[uniIndex].nActive == 0) {
        return LVF_INVALID_OFFSET;
    }
    mapIndex = LVF_Decoder_BinarySearchCodepoint(
        me->ltSectionBlocks[uniIndex].codepointMap,
        me->ltSectionBlocks[uniIndex].nActive,
        (LT_UINT16)nCode);
    if (mapIndex < 0) {
        return LVF_INVALID_OFFSET;
    }
    return me->ltSectionBlocks[uniIndex].offsets[(LT_UINT16)mapIndex];
}
/**
 * @brief 缓存 LVF_Outline（归一化轮廓，与字体大小无关）
 * @param me      解码器实例
 * @param nCode   字符编码
 * @param outline 要缓存的 LVF_Outline
 * @return 0 成功，-1 失败
 */
static int LiteVecFile_Decoder_CacheItem(LVF_Decoder me, LT_UINT16 nCode, LVF_Outline outline) {
    LT_INT32 uniIndex;
    LT_INT16 mapIndex;
    if (me->nLiteBitsCount >= me->nCacheItem) {
        return -1;
    }
    uniIndex = UnicodeSection_GetIndex((LT_UINT16)nCode);
    if (uniIndex >= UNICODE_SECTION_NUM) {
        return -1;
    }
    if (me->ltSectionBlocks[uniIndex].nActive == 0) {
        return -1;
    }
    mapIndex = LVF_Decoder_BinarySearchCodepoint(
        me->ltSectionBlocks[uniIndex].codepointMap,
        me->ltSectionBlocks[uniIndex].nActive,
        (LT_UINT16)nCode);
    if (mapIndex < 0) {
        return -1;
    }
    me->gpLiteBits[me->nLiteBitsCount] = LiteVec_Outline_Clone(me->ltLibrary, outline);
    if (!me->gpLiteBits[me->nLiteBitsCount]) {
        return -1;
    }
    me->ltSectionBlocks[uniIndex].offsets[(LT_UINT16)mapIndex] = SET_RAM(me->nLiteBitsCount);
    me->nLiteBitsCount++;
    return 0;
}
/**
 * @brief  清空 RAM 缓存中的所有 LVF_Outline
 * @param me  解码器实例
 */
static void LiteVecFile_Decoder_ClearRAMCache(LVF_Decoder me) {
    if (me->gpLiteBits) {
        LT_UINT32 i;
        for (i = 0; i < me->nCacheItem; i++) {
            if (me->gpLiteBits[i]) {
                LiteVec_Outline_Done(me->ltLibrary, me->gpLiteBits[i]);
                me->gpLiteBits[i] = 0;
            }
        }
    }
    {
        LT_INT32 i;
        for (i = 0; i < UNICODE_SECTION_NUM; i++) {
            LVF_SectionBlock *blk = &me->ltSectionBlocks[i];
            if (blk->offsets && blk->nActive > 0) {
                LT_UINT16 j;
                for (j = 0; j < blk->nActive; j++) {
                    if (IS_INRAM(blk->offsets[j])) {
                        blk->offsets[j] = GET_INDEX(blk->offsets[j]);
                    }
                }
            }
        }
    }
    me->nLiteBitsCount = 0;
}
/**
 * @brief  清空所有缓存（轮廓、缓冲区、度量表、偏移表、RAM缓存条目）
 * @param me  解码器实例
 */
static void LiteVecFile_Decoder_ClearCache(LVF_Decoder me) {
    if (me->ltOutline) {
        LiteType_Outline_Done(me->ltLibrary, me->ltOutline);
        me->ltOutline = 0;
    }
    if (me->pBuff) {
        LiteType_Free(me->ltMem, me->pBuff);
        me->pBuff = 0;
    }
    {
        LT_INT32 i;
        for (i = 0; i < UNICODE_SECTION_NUM; i++) {
            LVF_SectionBlock *blk = &me->ltSectionBlocks[i];
            if (blk->codepointMap) {
                LiteType_Free(me->ltMem, blk->codepointMap);
                blk->codepointMap = 0;
            }
            if (blk->metrics) {
                LiteType_Free(me->ltMem, blk->metrics);
                blk->metrics = 0;
            }
            if (blk->offsets) {
                LiteType_Free(me->ltMem, blk->offsets);
                blk->offsets = 0;
            }
            blk->nActive = 0;
        }
    }
    if (me->gpLiteBits) {
        LT_UINT32 i;
        for (i = 0; i < me->nCacheItem; i++) {
            if (me->gpLiteBits[i]) {
                LiteVec_Outline_Done(me->ltLibrary, me->gpLiteBits[i]);
            }
        }
        LiteType_Free(me->ltMem, me->gpLiteBits);
        me->gpLiteBits = 0;
    }
}
/**
 * @brief  初始化解码器，读取稀疏区段块数据
 * @param me  解码器实例
 * @return 0 成功，-1 失败
 */
static int LiteVecFile_Decoder_Init(LVF_Decoder me) {
    int nRet;
    int nDataSize;
    nRet = LiteVecFile_Decoder_ReadHeader(me);
    if (nRet < 0) {
        return nRet;
    }
    if (me->ltInfoHeader.ltiOffLiteBits < me->ltInfoHeader.ltiOffSectionBlocks) {
        LT_DIAG_LOG("LVF Init: ltiOffLiteBits < ltiOffSectionBlocks, corrupted file");
        return -1;
    }
    nDataSize = me->ltInfoHeader.ltiOffLiteBits - me->ltInfoHeader.ltiOffSectionBlocks;
    if (nDataSize <= 0) {
        LT_DIAG_LOG("LVF Init: no section block data");
        return 0;
    }
    {
        LT_BYTE *pAll = (LT_BYTE *)LiteType_Malloc(me->ltMem, nDataSize);
        const LT_BYTE *pAllEnd = pAll ? (pAll + nDataSize) : 0;
        LT_INT32 nSection;
        if (!pAll) return -1;
        if (LiteType_Stream_Seek(me->ltStream, (LT_INT32)(me->ltOffDataBits + me->ltInfoHeader.ltiOffSectionBlocks)) != 0) {
            LiteType_Free(me->ltMem, pAll);
            return -1;
        }
        {
            LT_INT32 nRead = LiteType_Stream_Read(me->ltStream, pAll, nDataSize);
            if (nRead != nDataSize) {
                LiteType_Free(me->ltMem, pAll);
                return -1;
            }
        }
        LT_MEMSET(me->ltSectionBlocks, 0, sizeof(me->ltSectionBlocks));
        for (nSection = 0; nSection < UNICODE_SECTION_NUM; nSection++) {
            LVF_Index secOff = me->ltInfoHeader.ltiSectionOff.ltSectionOff[nSection];
            if (secOff == 0) continue;
            {
                const LT_BYTE *pBlock;
                const LT_BYTE *pBlockStart;
                LVF_SectionBlock *blk = &me->ltSectionBlocks[nSection];
                LT_UINT16 nActive;
                LT_UINT16 i;
                LT_UINT32 nMinBlockSize;
                if ((LT_UINT32)secOff > (LT_UINT32)nDataSize) {
                    LT_DIAG_LOG("LVF Init: section offset out of range, section=%d secOff=%u nDataSize=%d", nSection, secOff, nDataSize);
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }
                pBlock = pAll + (secOff - 1);
                if ((LT_UINT32)(pAllEnd - pBlock) < 2) {
                    LT_DIAG_LOG("LVF Init: section block too small for nActive, section=%d", nSection);
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }
                pBlockStart = pBlock;
                nActive = LiteTypeSerDes_ReadU16(pBlock);
                pBlock += 2;
                if (nActive == 0) continue;
                nMinBlockSize = 2u + (LT_UINT32)nActive * 2u + (LT_UINT32)nActive * LVF_METRIC_REC_SIZE;
                if (nMinBlockSize > (LT_UINT32)(pAllEnd - pBlockStart)) {
                    LT_DIAG_LOG("LVF Init: section block fixed fields overflow, section=%d nActive=%u", nSection, nActive);
                    LiteType_Free(me->ltMem, pAll);
                    return -1;
                }
                blk->nActive = nActive;
                blk->codepointMap = (LT_UINT16 *)LiteType_Malloc(me->ltMem, (LT_UINT32)nActive * sizeof(LT_UINT16));
                blk->metrics = (LVF_Metric)LiteType_Malloc(me->ltMem, (LT_UINT32)nActive * sizeof(LVF_MetricRec));
                blk->offsets = (LVF_Offset *)LiteType_Malloc(me->ltMem, (LT_UINT32)nActive * sizeof(LVF_Offset));
                if (!blk->codepointMap || !blk->metrics || !blk->offsets) {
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
                for (i = 0; i < nActive; i++) {
                    blk->codepointMap[i] = LiteTypeSerDes_ReadU16(pBlock);
                    pBlock += 2;
                }
                for (i = 0; i < nActive; i++) {
                    LVF_Metric_Deserialize(&blk->metrics[i], pBlock);
                    pBlock += LVF_METRIC_REC_SIZE;
                }
                for (i = 0; i < nActive; i++) {
                    LT_UINT32 val;
                    const LT_BYTE *pNext = LiteTypeVarInt_ReadSafe(pBlock, pAllEnd, &val);
                    if (!pNext) {
                        LT_DIAG_LOG("LVF Init: section offset varint overflow, section=%d index=%u", nSection, i);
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
                    blk->offsets[i] = (LVF_Offset)val;
                }
            }
        }
        LiteType_Free(me->ltMem, pAll);
    }
    return 0;
}
/**
 * @brief  读取 LVF 文件头部和信息头部并校验
 * @param me  解码器实例
 * @return 0 成功，-1 失败
 */
static int LiteVecFile_Decoder_ReadHeader(LVF_Decoder me) {
    LT_BYTE buf[LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE];
    if (LiteType_Stream_Seek(me->ltStream, 0) != 0) {
        return -1;
    }
    if (LiteType_Stream_Read(me->ltStream, buf, LVF_FILEHEADER_SERIALIZED_SIZE) != LVF_FILEHEADER_SERIALIZED_SIZE) {
        LT_DIAG_LOG("LVF ReadHeader: file header read failed");
        return -1;
    }
    LVF_FileHeader_Deserialize(&me->ltFileHeader, buf);
    if (me->ltFileHeader.lvfTag[0] != 'l'
        || me->ltFileHeader.lvfTag[1] != 'v'
        || me->ltFileHeader.lvfTag[2] != 'f') {
        LT_DIAG_LOG("LVF ReadHeader: tag validation failed");
        return -1;
    }
    if (me->ltFileHeader.lvfVersion != LVF_FILE_VERSION) {
        LT_DIAG_LOG("LVF ReadHeader: version mismatch, expected=%u got=%u", LVF_FILE_VERSION, me->ltFileHeader.lvfVersion);
        return -1;
    }
    if (LiteType_Stream_Read(me->ltStream, buf, LVF_INFOHEADER_SERIALIZED_SIZE) != LVF_INFOHEADER_SERIALIZED_SIZE) {
        LT_DIAG_LOG("LVF ReadHeader: info header read failed");
        return -1;
    }
    LVF_InfoHeader_Deserialize(&me->ltInfoHeader, buf);
    me->nItemCount = me->ltInfoHeader.ltiCount;
    me->ltOffDataBits = LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE;
    if (LiteVecFile_Decoder_InfoInit(me, me->ltInfoHeader.ltiMaxWidth, me->ltInfoHeader.ltiFontHeight, me->ltInfoHeader.ltiMaxPoints, me->ltInfoHeader.ltiMaxContours) != 0) {
        return -1;
    }
    return 0;
}
/**
 * @brief  初始化字形轮廓缓冲区和数据缓冲区
 * @param me           解码器实例
 * @param nMaxWidth    最大宽度
 * @param nHeight      高度
 * @param nMaxPoints   最大点数
 * @param nMaxContours 最大轮廓数
 * @return 0 成功，-1 失败
 */
static int LiteVecFile_Decoder_InfoInit(LVF_Decoder me, LT_INT16 nMaxWidth, LT_INT16 nHeight, LT_INT16 nMaxPoints, LT_INT16 nMaxContours) {
    me->ltOutline = LiteType_Outline_New(me->ltLibrary, nMaxContours, nMaxPoints);
    if (!me->ltOutline) return -1;
    me->nBuffSize = LiteVec_Outline_GetSizeEx(nMaxContours, nMaxPoints) + LVF_POINT_SERIALIZED_SIZE;
    me->pBuff    = (LT_BYTE *)LiteType_Malloc(me->ltMem, me->nBuffSize);
    if (!me->pBuff) {
        LiteType_Outline_Done(me->ltLibrary, me->ltOutline);
        me->ltOutline = 0;
        return -1;
    }
    return 0;
}
/**
 * @brief  获取字形度量信息（按当前字体大小缩放）
 * @param decoder  解码器实例
 * @param nCode    字符编码
 * @param metric   输出度量信息
 * @return 0 成功，-1 失败
 */
static int LiteVecFile_Decoder_GetMetricRaw(LVF_Decoder me, LT_UINT16 nCode, LVF_MetricRec *metric) {
    LT_INT32 uniIndex;
    LT_INT16 mapIndex;
    if (!metric) {
        return -1;
    }
    metric->width = LT_WIDTH_DEFAULT;
    metric->height = LT_HEIGHT_DEFAULT;
    metric->xoffset = LT_XOFFSET_DEFAULT;
    metric->yoffset = LT_YOFFSET_DEFAULT;
    metric->advance = LT_ADVANCE_DEFAULT;
    uniIndex = UnicodeSection_GetIndex((LT_UINT16)nCode);
    if (uniIndex >= UNICODE_SECTION_NUM) {
        return -1;
    }
    if (me->ltSectionBlocks[uniIndex].nActive == 0) {
        return -1;
    }
    mapIndex = LVF_Decoder_BinarySearchCodepoint(
        me->ltSectionBlocks[uniIndex].codepointMap,
        me->ltSectionBlocks[uniIndex].nActive,
        (LT_UINT16)nCode);
    if (mapIndex < 0) {
        return -1;
    }
    *metric = me->ltSectionBlocks[uniIndex].metrics[(LT_UINT16)mapIndex];
    return 0;
}
#endif
