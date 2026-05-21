/**
 * @brief LBF 位图字体编码器实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 LBF 格式位图字体的编码流程，包括字形数据收集、
 *          RLE 压缩、Unicode 区段索引构建和文件序列化写入等功能。
 *          支持 1bit 和 8bit 位深，可选 RLE 压缩。
 */
#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

#ifdef ENABLE_LITEBITFILE
#ifdef ENABLE_ENCODER
#include "LiteBitFile.h"

//=============================================================================
// 前向声明
//=============================================================================

/**
 * @brief 单遍 RLE 压缩函数
 * @param pOutData 输出缓冲区
 * @param pnInOutLen 输入时指向输出缓冲区大小，返回时指向实际压缩后数据大小
 * @param pInData 输入原始数据
 * @param nInDataLen 输入数据大小
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Encoder_Compress(LT_BYTE *pOutData, LT_INT32 *pnInOutLen, LT_BYTE *pInData, LT_INT32 nInDataLen);

static int LiteBitFile_Encoder_Init(LBF_Encoder me);
static int LiteBitFile_Encoder_BuildAll(LBF_Encoder me);
static int LiteBitFile_Encoder_WriteAll(LBF_Encoder me);
static int LiteBitFile_Encoder_InfoInit(LBF_Encoder me, LT_INT32 nBitCount, LT_INT32 bCompress);

static void LiteBitFile_Encoder_ClearCache(LBF_Encoder me);

//=============================================================================
// 编码器公共接口
//=============================================================================

/**
 * @brief 创建 LBF 编码器实例
 * @param creator 创建器实例
 * @param stream 输出流
 * @return 编码器对象指针，失败返回 NULL
 */
LT_Encoder LiteBitFile_Encoder_New(LT_Creator creator, LT_Stream stream)
{
    LBF_Encoder codec = (LBF_Encoder)LiteType_Malloc(creator->ltMem, sizeof(LBF_EncoderRec));
    if (codec)
    {
        LT_MEMSET(codec, 0, sizeof(LBF_EncoderRec));
        codec->ltEncoder.getcount       = LiteBitFile_Encoder_GetCount;
        codec->ltEncoder.setparam       = LiteBitFile_Encoder_SetParam;
        codec->ltEncoder.remove         = LiteBitFile_Encoder_Delete;
        codec->ltEncoder.encode         = LiteBitFile_Encoder_Encode;
        codec->ltEncoder.flush          = LiteBitFile_Encoder_Flush;
        codec->ltEncoder.done           = LiteBitFile_Encoder_Done;
        codec->ltLibrary                = creator->ltLibrary;
        codec->ltMem                    = creator->ltMem;
        codec->ltStream                 = stream;
        codec->nCacheItem              = 0;
        codec->nItemCount               = 0;
        codec->ltBitCount               = 8;
        codec->ltCompress               = LT_FALSE;
        codec->ltOffDataBits            = LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE;
        LiteBitFile_Encoder_Init(codec);
    }
    return (LT_Encoder)codec;
}

/**
 * @brief 获取已编码字形数量
 * @param codec 编码器对象
 * @return 字形数量
 */
LT_UINT32 LiteBitFile_Encoder_GetCount(LT_Encoder codec)
{
    LBF_Encoder me = (LBF_Encoder)codec;
    return me->nItemCount;
}

/**
 * @brief 设置编码器参数
 * @param codec 编码器对象
 * @param nParam 参数类型（LT_PARAM_BITCOUNT 或 LT_PARAM_COMPRESS）
 * @param dwParam 参数值
 * @return 0 表示成功，-1 表示失败
 */
int  LiteBitFile_Encoder_SetParam(LT_Encoder codec, LT_Param nParam, LT_UINT32 dwParam)
{
    LBF_Encoder me = (LBF_Encoder)codec;

    switch (nParam) {
    case LT_PARAM_BITCOUNT:
        me->ltBitCount = (LT_BYTE)dwParam;
        break;
        
    case LT_PARAM_COMPRESS:
        me->ltCompress = (LT_BOOL)dwParam;
        break;
        
    default:
        return -1;
    }
    
    return LiteBitFile_Encoder_InfoInit(me, me->ltBitCount, me->ltCompress);
}

/**
 * @brief 删除指定码点的字形数据
 * @param codec 编码器对象
 * @param nCode Unicode 码点
 * @return 0 表示成功，-1 表示失败
 */
int  LiteBitFile_Encoder_Delete(LT_Encoder codec, LT_UINT16 nCode)
{
    LBF_Encoder me = (LBF_Encoder)codec;

    if (nCode >= MAX_COUNT)
    {
        return -1;
    }
    me->ltOffsetTable[nCode] = 0;
    me->ltMetricTable[nCode].width = LT_WIDTH_DEFAULT;
    me->ltMetricTable[nCode].height = LT_HEIGHT_DEFAULT;
    me->ltMetricTable[nCode].xoffset = LT_XOFFSET_DEFAULT;
    me->ltMetricTable[nCode].yoffset = LT_YOFFSET_DEFAULT;
    me->ltMetricTable[nCode].advance = LT_ADVANCE_DEFAULT;
    if (me->gpLiteBits[nCode])
    {
        LiteType_Free(me->ltMem, me->gpLiteBits[nCode]);
        me->gpLiteBits[nCode] = 0;
    }
    me->pnLiteSize[nCode] = 0;
    if (me->nItemCount > 0)
    {
        me->nItemCount--;
    }
    return 0;
}

/**
 * @brief 编码一个字形数据
 * @param codec 编码器对象
 * @param nCode Unicode 码点
 * @param pData 输入字形数据（必须为 LT_FORMAT_BITMAP 格式）
 * @return 0 表示成功，-1 表示失败
 */
int  LiteBitFile_Encoder_Encode(LT_Encoder codec, LT_UINT16 nCode, LT_Data pData)
{
    LBF_Encoder me = (LBF_Encoder)codec;
    LT_Bitmap bitmap;
    LT_INT32 nInDataLen, nOutLen;
    LT_BYTE *pByteData;
    
    if (!pData || pData->format != LT_FORMAT_BITMAP)
    {
        return -1;
    }

    if (nCode >= MAX_COUNT)
    {
        return -1;
    }

    if (!pData->data)
    {
        return -1;
    }
    bitmap = (LT_Bitmap)pData->data;

    if (bitmap->bitcount != me->ltInfoHeader.ltiBitCount)
    {
        return -1;
    }
    
    if (me->ltInfoHeader.ltiMaxWidth < bitmap->width)
    {
        me->ltInfoHeader.ltiMaxWidth = bitmap->width;
    }

    if (me->ltInfoHeader.ltiMaxHeight < bitmap->fontheight)
    {
        me->ltInfoHeader.ltiMaxHeight = bitmap->fontheight;
    }

    nInDataLen = (LT_INT32)bitmap->height * (LT_INT32)bitmap->pitch;
    if (bitmap->height > 0 && nInDataLen / bitmap->height != (LT_INT32)bitmap->pitch)
    {
        return -1;
    }
    if (me->ltInfoHeader.ltiCompression)
    {
        // 压缩模式：先压缩再存储
        nOutLen = nInDataLen * 2;  // 最坏情况预留空间
        pByteData = (LT_BYTE *)LiteType_Malloc(me->ltMem, nOutLen);
        if (!pByteData)
        {
            return -1;
        }
        LiteBitFile_Encoder_Compress(pByteData, &nOutLen, bitmap->buffer, nInDataLen);
    }
    else
    {
        // 非压缩模式：直接拷贝
        nOutLen = nInDataLen;
        pByteData = (LT_BYTE *)LiteType_Malloc(me->ltMem, nOutLen);
        if (!pByteData)
        {
            return -1;
        }
        LT_MEMCPY(pByteData, bitmap->buffer, nInDataLen);
    }
    if (nOutLen >= MAX_COUNT)
    {
        LiteType_Free(me->ltMem, pByteData);
        return -1;
    }
    if (me->gpLiteBits[nCode])
    {
        LiteType_Free(me->ltMem, me->gpLiteBits[nCode]);
    }

    me->gpLiteBits[nCode]     = pByteData;
    me->pnLiteSize[nCode]     = (LBF_Length)nOutLen;
    me->ltOffsetTable[nCode]  = SET_RAM(nCode);
    me->ltMetricTable[nCode].width = (LBF_Width)bitmap->width;
    me->ltMetricTable[nCode].height = (LBF_Height)bitmap->height;
    me->ltMetricTable[nCode].xoffset = (LBF_XOffset)bitmap->xoffset;
    me->ltMetricTable[nCode].yoffset = (LBF_YOffset)bitmap->yoffset;
    me->ltMetricTable[nCode].advance = (LBF_Advance)bitmap->advance;
    me->nItemCount++;
    return 0;
}

/**
 * @brief 将所有编码数据刷新到输出流
 * @param codec 编码器对象
 * @return 0 表示成功，-1 表示失败
 */
int  LiteBitFile_Encoder_Flush(LT_Encoder codec)
{
    LBF_Encoder me = (LBF_Encoder)codec;

    LiteBitFile_Encoder_BuildAll(me);
    LiteBitFile_Encoder_WriteAll(me);
    return 0;
}

/**
 * @brief 销毁编码器，释放所有资源
 * @param codec 编码器对象
 */
void LiteBitFile_Encoder_Done(LT_Encoder codec)
{
    LBF_Encoder me = (LBF_Encoder)codec;

    LiteBitFile_Encoder_ClearCache(me);
    LiteType_Free(me->ltMem, codec);
}

//=============================================================================
// 单遍 RLE 压缩
//=============================================================================

/**
 * @brief 单遍 RLE 压缩 — 合并长度计算和数据写入
 * 
 * 压缩格式与解压缩对称：
 * - 重复运行（>=2 个相同字节）：命令字节高位(0x80)置位，低 7 位为长度-1，后续一个字节为填充值
 * - 字面量运行：命令字节高位清零，低 7 位为长度-1，后续 n 个字节为原始数据
 * 
 * @param pOutData 输出缓冲区，为 NULL 时仅计算压缩后大小
 * @param pnInOutLen 输入时指向输出缓冲区大小，返回时指向实际压缩后数据大小
 * @param pInData 输入原始数据
 * @param nInDataLen 输入数据大小
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Encoder_Compress(LT_BYTE *pOutData, LT_INT32 *pnInOutLen, LT_BYTE *pInData, LT_INT32 nInDataLen)
{
    LT_INT32 i = 0;
    LT_INT32 nCompressLen = 0;
    const LT_INT32 nMaxChunkLen = 128;

    if (!pnInOutLen)
    {
        return -1;
    }

    if (!pInData || nInDataLen <= 0)
    {
        *pnInOutLen = 0;
        return 0;
    }

    while (i < nInDataLen)
    {
        // 查找重复运行长度
        LT_INT32 nRunLen = 1;
        while ((i + nRunLen) < nInDataLen
            && pInData[i + nRunLen] == pInData[i]
            && nRunLen < nMaxChunkLen)
        {
            nRunLen++;
        }

        if (nRunLen >= 2)
        {
            // 重复运行：命令字节高位置位 + 填充值
            if (pOutData)
            {
                pOutData[nCompressLen] = (LT_BYTE)(0x80 | (nRunLen - 1));
                pOutData[nCompressLen + 1] = pInData[i];
            }
            nCompressLen += 2;
            i += nRunLen;
            continue;
        }

        {
            // 字面量运行：收集不重复的连续字节
            LT_INT32 nLiteralStart = i;
            LT_INT32 nLiteralLen = 1;

            i++;
            while (i < nInDataLen && nLiteralLen < nMaxChunkLen)
            {
                nRunLen = 1;
                while ((i + nRunLen) < nInDataLen
                    && pInData[i + nRunLen] == pInData[i]
                    && nRunLen < nMaxChunkLen)
                {
                    nRunLen++;
                }

                if (nRunLen >= 2)
                {
                    break;
                }

                nLiteralLen++;
                i++;
            }

            if (pOutData)
            {
                pOutData[nCompressLen] = (LT_BYTE)(nLiteralLen - 1);
                LT_MEMCPY(pOutData + nCompressLen + 1, pInData + nLiteralStart, (LT_UINT32)nLiteralLen);
            }
            nCompressLen += (1 + nLiteralLen);
        }
    }

    *pnInOutLen = nCompressLen;
    return 0;
}

//=============================================================================
// 内部辅助函数
//=============================================================================

/**
 * @brief 清除编码器缓存，释放所有资源
 * @param me 编码器实例
 */
static void LiteBitFile_Encoder_ClearCache(LBF_Encoder me)
{
    if (me->ltMetricTable)
    {
        LiteType_Free(me->ltMem, me->ltMetricTable);
    }

    if (me->ltOffsetTable)
    {
        LiteType_Free(me->ltMem, me->ltOffsetTable);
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

/**
 * @brief 初始化编码器 — 分配所有内部表
 * 
 * 为 MAX_COUNT(0x10000) 个码点预分配度量表、偏移表、数据指针表和大小表。
 * 
 * @param me 编码器实例
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Encoder_Init(LBF_Encoder me)
{
    me->ltMetricTable  = (LBF_Metric)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LBF_MetricRec));
    me->ltOffsetTable  = (LBF_Offset *)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LBF_Offset));
    me->gpLiteBits     = (LT_BYTE **)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LT_BYTE *));
    me->pnLiteSize     = (LBF_Length *)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LBF_Length));

    if (!me->ltMetricTable || !me->ltOffsetTable || !me->gpLiteBits || !me->pnLiteSize)
    {
        if (me->ltMetricTable) LiteType_Free(me->ltMem, me->ltMetricTable);
        if (me->ltOffsetTable) LiteType_Free(me->ltMem, me->ltOffsetTable);
        if (me->gpLiteBits)    LiteType_Free(me->ltMem, me->gpLiteBits);
        if (me->pnLiteSize)    LiteType_Free(me->ltMem, me->pnLiteSize);
        me->ltMetricTable = 0;
        me->ltOffsetTable = 0;
        me->gpLiteBits    = 0;
        me->pnLiteSize    = 0;
        me->nCacheItem    = 0;
        return -1;
    }
    me->nCacheItem     = MAX_COUNT;
    LT_MEMSET(me->ltMetricTable, 0, MAX_COUNT * sizeof(LBF_MetricRec));
    LT_MEMSET(me->ltOffsetTable, 0, MAX_COUNT * sizeof(LBF_Offset));
    LT_MEMSET(me->gpLiteBits, 0, MAX_COUNT * sizeof(LT_BYTE *));
    LT_MEMSET(me->pnLiteSize, 0, MAX_COUNT * sizeof(LBF_Length));
    return 0;
}

//=============================================================================
// 构建与写入
//=============================================================================

/**
 * @brief 构建文件结构 — 计算各表大小和偏移
 * 
 * 遍历所有码点，统计非空字形，构建 Unicode 区段索引，
 * 计算度量表、偏移表和位图数据区的大小和偏移位置。
 * 
 * @param me 编码器实例
 * @return 0 表示成功
 */
static int LiteBitFile_Encoder_BuildAll(LBF_Encoder me)
{
    LT_INT32 nSection, nSectionLen;
    LT_UINT16 nMaxCode, nMinCode;
    LT_INT32 nCode;
    LT_UINT32 nSectionBlocksSize = 0, nLiteBitSize = 0, nCount = 0;
    LBF_Length nSize;

    if (me->ltInfoHeader.ltiCompression && me->ltInfoHeader.ltiBitCount == 8)
    {
        for (nCode = 0; nCode < MAX_COUNT; nCode++)
        {
            nSize = me->pnLiteSize[nCode];
            if (nSize)
            {
                me->ltOffsetTable[nCode] = nLiteBitSize;
                nLiteBitSize += nSize + sizeof(LBF_Length);
                nCount++;
            }
        }
    }
    else
    {
        for (nCode = 0; nCode < MAX_COUNT; nCode++)
        {
            nSize = me->pnLiteSize[nCode];
            if (nSize)
            {
                me->ltOffsetTable[nCode] = nLiteBitSize;
                nLiteBitSize += nSize;
                nCount++;
            }
        }
    }

    me->ltInfoHeader.ltiCount = nCount;
    me->nItemCount = nCount;

    for (nSection = 0; nSection < UNICODE_SECTION_NUM; nSection++)
    {
        LT_UINT16 nActive = 0;
        LT_UINT32 nOffsetSlotsBytes = 0;
        LT_BOOL bHasData = LT_FALSE;

        UnicodeSection_GetSectionInfo(nSection, &nMinCode, &nMaxCode);
        nSectionLen = (nMaxCode - nMinCode + 1);

        for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
        {
            if (me->pnLiteSize[nCode] != 0)
            {
                bHasData = LT_TRUE;
                nActive++;
            }
        }

        if (bHasData)
        {
            me->ltInfoHeader.ltiSectionOff.ltSectionOff[nSection] = (LBF_Index)(nSectionBlocksSize + 1);

            for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
            {
                if (me->pnLiteSize[nCode] != 0)
                {
                    nOffsetSlotsBytes += LiteTypeVarInt_EncodedSize(me->ltOffsetTable[nCode]);
                }
            }

            nSectionBlocksSize += (LT_UINT32)(2 + nActive * 2 + nActive * LBF_METRIC_REC_SIZE + nOffsetSlotsBytes);
        }
    }

    me->ltInfoHeader.ltiOffSectionBlocks = 0;
    me->ltInfoHeader.ltiReserved = 0;
    me->ltInfoHeader.ltiOffLiteBits = nSectionBlocksSize;
    me->ltInfoHeader.ltiSize = LBF_INFOHEADER_SERIALIZED_SIZE;
    LT_STRNCPY(me->LBFileHeader.lbfTag, "lbf", LT_STRLEN("lbf"));
    me->LBFileHeader.lbfVersion = LBF_FILE_VERSION;
    return 0;
}

/**
 * @brief 将所有数据写入输出流
 * 
 * 写入顺序：文件头 → 信息头 → 度量表 → 偏移表 → 位图数据
 * 
 * @param me 编码器实例
 * @return 0 表示成功，-1 表示失败
 */
static int LiteBitFile_Encoder_WriteAll(LBF_Encoder me)
{
    LT_INT32 nSection;
    LT_UINT32 nCode;
    LT_BYTE *pData;
    LT_INT32 nDataSize;
    LT_BYTE headerBuf[LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE];

    if (LiteType_Stream_Seek(me->ltStream, 0) != 0) return -1;
    LBF_FileHeader_Serialize(&me->LBFileHeader, headerBuf);
    LBF_InfoHeader_Serialize(&me->ltInfoHeader, headerBuf + LBF_FILEHEADER_SERIALIZED_SIZE);
    if (LiteType_Stream_Write(me->ltStream, headerBuf, LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE)
        != LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE)
        return -1;

    for (nSection = 0; nSection < UNICODE_SECTION_NUM; nSection++)
    {
        LT_UINT16 nMinCode, nMaxCode;
        LT_INT32 nCode;
        LT_UINT16 nActive;
        LT_UINT32 nOffsetSlotsAlloc;
        LT_BYTE *pBlockBuf;
        LT_BYTE *pWrite;
        LT_UINT32 nBlockSize;

        if (me->ltInfoHeader.ltiSectionOff.ltSectionOff[nSection] == 0)
            continue;

        UnicodeSection_GetSectionInfo(nSection, &nMinCode, &nMaxCode);

        nActive = 0;
        nOffsetSlotsAlloc = 0;
        for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
        {
            if (me->pnLiteSize[nCode] != 0)
            {
                nActive++;
                nOffsetSlotsAlloc += LiteTypeVarInt_EncodedSize(me->ltOffsetTable[nCode]);
            }
        }

        nBlockSize = (LT_UINT32)(2 + (LT_UINT32)nActive * 2 + (LT_UINT32)nActive * LBF_METRIC_REC_SIZE + nOffsetSlotsAlloc);
        pBlockBuf = (LT_BYTE *)LiteType_Malloc(me->ltMem, nBlockSize);
        if (!pBlockBuf) return -1;

        pWrite = pBlockBuf;
        LiteTypeSerDes_WriteU16(pWrite, nActive);
        pWrite += 2;

        for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
        {
            if (me->pnLiteSize[nCode] != 0)
            {
                LiteTypeSerDes_WriteU16(pWrite, (LT_UINT16)nCode);
                pWrite += 2;
            }
        }

        for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
        {
            if (me->pnLiteSize[nCode] != 0)
            {
                LT_BYTE metricBuf[LBF_METRIC_REC_SIZE];
                LBF_Metric_Serialize(&me->ltMetricTable[nCode], metricBuf);
                LT_MEMCPY(pWrite, metricBuf, LBF_METRIC_REC_SIZE);
                pWrite += LBF_METRIC_REC_SIZE;
            }
        }

        for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
        {
            if (me->pnLiteSize[nCode] != 0)
            {
                pWrite = LiteTypeVarInt_Write(pWrite, me->ltOffsetTable[nCode]);
            }
        }

        {
            LT_INT32 nWrote = LiteType_Stream_Write(me->ltStream, pBlockBuf, (LT_INT32)nBlockSize);
            LiteType_Free(me->ltMem, pBlockBuf);
            if (nWrote != (LT_INT32)nBlockSize) return -1;
        }
    }

    if (me->ltInfoHeader.ltiCompression && me->ltInfoHeader.ltiBitCount == 8)
    {
        for (nCode = 0; nCode < me->nCacheItem; nCode++)
        {
            nDataSize = me->pnLiteSize[nCode];
            if (nDataSize)
            {
                LT_BYTE lenBuf[sizeof(LBF_Length)];
                LiteTypeSerDes_WriteU16(lenBuf, (LT_UINT16)nDataSize);
                {
                    LT_INT32 nWrote = LiteType_Stream_Write(me->ltStream, lenBuf, sizeof(LBF_Length));
                    if (nWrote != sizeof(LBF_Length)) return -1;
                }
                pData = me->gpLiteBits[nCode];
                {
                    LT_INT32 nWrote = LiteType_Stream_Write(me->ltStream, pData, nDataSize);
                    if (nWrote != nDataSize) return -1;
                }
            }
        }
    }
    else
    {
        for (nCode = 0; nCode < me->nCacheItem; nCode++)
        {
            nDataSize = me->pnLiteSize[nCode];
            if (nDataSize)
            {
                pData = me->gpLiteBits[nCode];
                {
                    LT_INT32 nWrote = LiteType_Stream_Write(me->ltStream, pData, nDataSize);
                    if (nWrote != nDataSize) return -1;
                }
            }
        }
    }
    return 0;
}

/**
 * @brief 初始化编码器信息头参数
 * @param me 编码器实例
 * @param nBitCount 位深
 * @param bCompress 是否启用压缩
 * @return 0 表示成功
 */
static int LiteBitFile_Encoder_InfoInit(LBF_Encoder me, LT_INT32 nBitCount, LT_INT32 bCompress)
{
    me->ltInfoHeader.ltiBitCount  = nBitCount;
    if (nBitCount ==  8)
    {
        me->ltInfoHeader.ltiCompression = bCompress;
    }
    else
    {
        me->ltInfoHeader.ltiCompression = 0;
    }
    return 0;
}
#endif
#endif //#ifdef ENABLE_LITEBITFILE
