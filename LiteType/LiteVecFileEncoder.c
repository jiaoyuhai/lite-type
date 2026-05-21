/**
 * @brief LiteVec 文件编码器实现
 *        提供矢量轮廓数据的编码、序列化与文件写入功能，
 *        将 LT_Outline 转换为 LVF 格式并写入流中。
 * @author Gemsea
 * @date 2024-01-01
 * @details 该编码器实现了 LT_Encoder 接口，支持以下功能：
 *          - 编码：将 LT_Outline 转换为 LVF_Outline 并缓存
 *          - 构建：计算度量表、偏移表和轮廓数据的布局
 *          - 写入：将文件头、信息头、度量表、偏移表和轮廓数据序列化到流
 *          - 删除：移除指定编码的轮廓数据
 *          - 刷新：执行构建和写入操作
 *          - 清理：释放所有缓存资源
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

#ifdef ENABLE_LITEVECTORFILE
#ifdef ENABLE_ENCODER
#include "LiteVecFile.h"

//=============================================================================
// 宏定义
//=============================================================================

/** @brief 坐标最小值 */
#define COORD_MIN (-128)
/** @brief 坐标最大值 */
#define COORD_MAX 127

//=============================================================================
// 内部函数声明
//=============================================================================

/** @brief 初始化编码器内部缓存 */
static int LiteVecFile_Encoder_Init(LVF_Encoder me);
/** @brief 构建所有数据的布局信息（度量表、偏移表、轮廓数据） */
static int LiteVecFile_Encoder_BuildAll(LVF_Encoder me);
/** @brief 将所有数据写入输出流 */
static int LiteVecFile_Encoder_WriteAll(LVF_Encoder me);
/** @brief 重置信息头数据 */
static int LiteVecFile_Encoder_InfoInit(LVF_Encoder me);
/** @brief 清理编码器所有缓存 */
static void LiteVecFile_Encoder_ClearCache(LVF_Encoder me);

//=============================================================================
// 编码器接口实现
//=============================================================================

/**
 * @brief 创建新的 LiteVec 文件编码器
 * @param creator 创建者对象，包含内存分配器和库句柄
 * @param stream  输出流，用于写入编码后的数据
 * @return 成功返回 LT_Encoder 指针，失败返回 NULL
 */
LT_Encoder LiteVecFile_Encoder_New(LT_Creator creator, LT_Stream stream)
{
    // 分配编码器内存
    LVF_Encoder codec = (LVF_Encoder)LiteType_Malloc(creator->ltMem, sizeof(LVF_EncoderRec));
    if (codec)
    {
        // 清零编码器内存
        LT_MEMSET(codec, 0, sizeof(LVF_EncoderRec));
        // 注册编码器接口函数
        codec->ltEncoder.getcount       = LiteVecFile_Encoder_GetCount;
        codec->ltEncoder.setparam       = LiteVecFile_Encoder_SetParam;
        codec->ltEncoder.remove         = LiteVecFile_Encoder_Delete;
        codec->ltEncoder.encode         = LiteVecFile_Encoder_Encode;
        codec->ltEncoder.flush          = LiteVecFile_Encoder_Flush;
        codec->ltEncoder.done           = LiteVecFile_Encoder_Done;
        // 保存创建者资源
        codec->ltLibrary                = creator->ltLibrary;
        codec->ltMem                    = creator->ltMem;
        codec->ltStream                 = stream;
        // 初始化计数器
        codec->nCacheItem               = 0;
        codec->nItemCount               = 0;
        // 计算数据区起始偏移（文件头 + 信息头）
        codec->ltOffDataBits            = LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE;
        // 初始化内部缓存
        LiteVecFile_Encoder_Init(codec);
    }
    return (LT_Encoder)codec;
}

/**
 * @brief 获取已编码的字符数量
 * @param codec 编码器对象
 * @return 已编码的字符数量
 */
LT_UINT32 LiteVecFile_Encoder_GetCount(LT_Encoder codec)
{
    LVF_Encoder me = (LVF_Encoder)codec;
    return me->nItemCount;
}

/**
 * @brief 设置编码器参数（当前实现仅重置信息头）
 * @param codec  编码器对象
 * @param nParam 参数类型
 * @param dwParam 参数值
 * @return 成功返回 0，失败返回 -1
 */
int LiteVecFile_Encoder_SetParam(LT_Encoder codec, LT_Param nParam, LT_UINT32 dwParam)
{
    LVF_Encoder me = (LVF_Encoder)codec;
    // 重置信息头数据
    LiteVecFile_Encoder_InfoInit(me);
    return 0;
}

/**
 * @brief 删除指定编码的字符数据
 * @param codec 编码器对象
 * @param nCode 字符编码
 * @return 成功返回 0，失败返回 -1
 */
int LiteVecFile_Encoder_Delete(LT_Encoder codec, LT_UINT16 nCode)
{
    LVF_Encoder me = (LVF_Encoder)codec;
    // 检查编码范围
    if (nCode >= MAX_COUNT)
    {
        return -1;
    }
    // 重置偏移表
    me->ltOffsetTable[nCode] = 0;
    // 恢复度量表默认值
    me->ltMetricTable[nCode].width = LT_WIDTH_DEFAULT;
    me->ltMetricTable[nCode].height = LT_HEIGHT_DEFAULT;
    me->ltMetricTable[nCode].xoffset = LT_XOFFSET_DEFAULT;
    me->ltMetricTable[nCode].yoffset = LT_YOFFSET_DEFAULT;
    me->ltMetricTable[nCode].advance = LT_ADVANCE_DEFAULT;
    // 释放轮廓数据
    if (me->gpLiteBits[nCode])
    {
        LiteVec_Outline_Done(me->ltLibrary, me->gpLiteBits[nCode]);
        me->gpLiteBits[nCode] = 0;
        me->pnLiteSize[nCode] = 0;
    }
    // 更新计数
    if (me->nItemCount > 0)
    {
        me->nItemCount--;
    }
    return 0;
}

/**
 * @brief 编码一个字符的轮廓数据
 * @param codec 编码器对象
 * @param nCode 字符编码
 * @param pData 输入数据，格式必须为 LT_FORMAT_OUTLINE
 * @return 成功返回 0，失败返回 -1
 */
int LiteVecFile_Encoder_Encode(LT_Encoder codec, LT_UINT16 nCode, LT_Data pData)
{
    LVF_Encoder me = (LVF_Encoder)codec;
    LT_Outline source;
    LVF_Outline outOutline;
    LT_INT16 fromHeight;
    // 参数有效性检查
    if (!pData || pData->format != LT_FORMAT_OUTLINE || !pData->data)
    {
        return -1;
    }
    // 检查编码范围
    if (nCode >= MAX_COUNT)
    {
        return -1;
    }
    // 获取源轮廓数据
    source = (LT_Outline)pData->data;
    // 检查字体高度
    fromHeight = source->fontheight;
    if (fromHeight <= 0) {
        return -1;
    }
    // 如果该编码已有轮廓数据，先释放
    if (me->gpLiteBits[nCode])
    {
        LiteVec_Outline_Done(me->ltLibrary, me->gpLiteBits[nCode]);
    }
    // 创建新的 GVF 轮廓对象
    outOutline = LiteVec_Outline_New(me->ltLibrary, source->n_contours, source->n_points);
    if (!outOutline)
    {
        return -1;
    }
    // 将 LT_Outline 转换为 LVF_Outline，同时计算度量信息
    if (LiteVec_Outline_NewByLT(me->ltLibrary, source, fromHeight,
                                  outOutline, &me->ltMetricTable[nCode]) != 0)
    {
        LiteVec_Outline_Done(me->ltLibrary, outOutline);
        return -1;
    }
    // 保存转换后的轮廓
    me->gpLiteBits[nCode] = outOutline;
    // 更新信息头中的全局最大值
    me->ltInfoHeader.ltiFontHeight = LVF_REF_HEIGHT;
    if (me->ltInfoHeader.ltiMaxWidth < me->ltMetricTable[nCode].width)
    {
        me->ltInfoHeader.ltiMaxWidth = me->ltMetricTable[nCode].width;
    }
    if (me->ltInfoHeader.ltiMaxPoints < outOutline->n_points)
    {
        me->ltInfoHeader.ltiMaxPoints = outOutline->n_points;
    }
    if (me->ltInfoHeader.ltiMaxContours < outOutline->n_contours)
    {
        me->ltInfoHeader.ltiMaxContours = outOutline->n_contours;
    }
    // 计算轮廓序列化大小
    {
        LT_UINT32 nSize = LiteVec_Outline_GetSizeEx(outOutline->n_contours, outOutline->n_points);
        if (nSize >= MAX_COUNT)
        {
            LiteVec_Outline_Done(me->ltLibrary, outOutline);
            me->gpLiteBits[nCode] = NULL;
            return -1;
        }
        me->pnLiteSize[nCode] = (LVF_Length)nSize;
    }
    // 标记该编码为已占用，并增加计数
    me->ltOffsetTable[nCode] = SET_RAM(nCode);
    me->nItemCount++;
    return 0;
}

/**
 * @brief 刷新编码器，执行构建和写入操作
 * @param codec 编码器对象
 * @return 成功返回 0，失败返回 -1
 */
int LiteVecFile_Encoder_Flush(LT_Encoder codec)
{
    LVF_Encoder me = (LVF_Encoder)codec;
    // 先构建布局信息，再写入流
    LiteVecFile_Encoder_BuildAll(me);
    LiteVecFile_Encoder_WriteAll(me);
    return 0;
}

/**
 * @brief 销毁编码器，释放所有资源
 * @param codec 编码器对象
 */
void LiteVecFile_Encoder_Done(LT_Encoder codec)
{
    LVF_Encoder me = (LVF_Encoder)codec;
    // 清理缓存
    LiteVecFile_Encoder_ClearCache(me);
    // 释放编码器自身内存
    LiteType_Free(me->ltMem, codec);
}

//=============================================================================
// 内部辅助函数
//=============================================================================

/**
 * @brief 清理编码器所有缓存数据
 * @param me 编码器内部对象
 */
static void LiteVecFile_Encoder_ClearCache(LVF_Encoder me)
{
    // 释放度量表
    if (me->ltMetricTable)
    {
        LiteType_Free(me->ltMem, me->ltMetricTable);
    }
    // 释放偏移表
    if (me->ltOffsetTable)
    {
        LiteType_Free(me->ltMem, me->ltOffsetTable);
    }
    // 释放轮廓大小表
    if (me->pnLiteSize)
    {
        LiteType_Free(me->ltMem, me->pnLiteSize);
    }
    // 释放轮廓数据数组
    if (me->gpLiteBits)
    {
        LT_UINT32 i;
        // 先释放每个轮廓对象
        for (i = 0; i < me->nCacheItem; i++)
        {
            if (me->gpLiteBits[i])
            {
                LiteVec_Outline_Done(me->ltLibrary, me->gpLiteBits[i]);
            }
        }
        // 再释放指针数组
        LiteType_Free(me->ltMem, me->gpLiteBits);
    }
}

/**
 * @brief 初始化编码器内部缓存（分配内存并清零）
 * @param me 编码器内部对象
 * @return 成功返回 0，内存分配失败返回 -1
 */
static int LiteVecFile_Encoder_Init(LVF_Encoder me)
{
    // 分配度量表内存
    me->ltMetricTable  = (LVF_Metric)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LVF_MetricRec));
    // 分配偏移表内存
    me->ltOffsetTable  = (LVF_Offset *)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LVF_Offset));
    // 分配轮廓指针数组内存
    me->gpLiteBits     = (LVF_Outline *)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LVF_Outline));
    // 分配轮廓大小数组内存
    me->pnLiteSize     = (LVF_Length *)LiteType_Malloc(me->ltMem, MAX_COUNT * sizeof(LVF_Length));
    // 检查内存分配是否全部成功
    if (!me->ltMetricTable || !me->ltOffsetTable || !me->gpLiteBits || !me->pnLiteSize)
    {
        // 部分分配成功时，释放已分配的内存
        if (me->ltMetricTable) LiteType_Free(me->ltMem, me->ltMetricTable);
        if (me->ltOffsetTable) LiteType_Free(me->ltMem, me->ltOffsetTable);
        if (me->gpLiteBits)    LiteType_Free(me->ltMem, me->gpLiteBits);
        if (me->pnLiteSize)    LiteType_Free(me->ltMem, me->pnLiteSize);
        // 将所有指针置空
        me->ltMetricTable = 0;
        me->ltOffsetTable = 0;
        me->gpLiteBits    = 0;
        me->pnLiteSize    = 0;
        me->nCacheItem    = 0;
        return -1;
    }
    // 记录缓存项数量
    me->nCacheItem     = MAX_COUNT;
    // 将所有缓存清零
    LT_MEMSET(me->ltMetricTable, 0, MAX_COUNT * sizeof(LVF_MetricRec));
    LT_MEMSET(me->ltOffsetTable, 0, MAX_COUNT * sizeof(LVF_Offset));
    LT_MEMSET(me->gpLiteBits, 0, MAX_COUNT * sizeof(LVF_Outline));
    LT_MEMSET(me->pnLiteSize, 0, MAX_COUNT * sizeof(LVF_Length));
    return 0;
}

/**
 * @brief 构建所有数据的布局信息
 *        计算度量表、偏移表和轮廓数据在文件中的偏移位置
 * @param me 编码器内部对象
 * @return 成功返回 0，失败返回 -1
 */
static int LiteVecFile_Encoder_BuildAll(LVF_Encoder me)
{
    LT_INT32 nSection;
    LT_UINT16 nMaxCode, nMinCode; 
    LT_INT32 nCode;
    LT_UINT32 nSectionBlocksSize = 0, nLiteTypeSize = 0, nCount = 0;
    LVF_Length nSize;

    for (nCode = 0; nCode < MAX_COUNT; nCode++)
    {
        nSize = me->pnLiteSize[nCode];
        if (nSize)
        {
            me->ltOffsetTable[nCode] = nLiteTypeSize;
            nLiteTypeSize += nSize + sizeof(LVF_Length);
            nCount++;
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
            me->ltInfoHeader.ltiSectionOff.ltSectionOff[nSection] = (LVF_Index)(nSectionBlocksSize + 1);

            for (nCode = nMinCode; nCode <= nMaxCode; nCode++)
            {
                if (me->pnLiteSize[nCode] != 0)
                {
                    nOffsetSlotsBytes += LiteTypeVarInt_EncodedSize(me->ltOffsetTable[nCode]);
                }
            }

            nSectionBlocksSize += (LT_UINT32)(2 + nActive * 2 + nActive * LVF_METRIC_REC_SIZE + nOffsetSlotsBytes);
        }
    }

    me->ltInfoHeader.ltiOffSectionBlocks = 0;
    me->ltInfoHeader.ltiReserved = 0;
    me->ltInfoHeader.ltiOffLiteBits = nSectionBlocksSize;
    me->ltInfoHeader.ltiSize = LVF_INFOHEADER_SERIALIZED_SIZE;
    LT_STRNCPY(me->ltFileHeader.lvfTag, "lvf", LT_STRLEN("lvf"));
    me->ltFileHeader.lvfVersion = LVF_FILE_VERSION;
    return 0;
}

/**
 * @brief 将所有数据写入输出流
 *        依次写入：文件头、信息头、度量表、偏移表、轮廓数据
 * @param me 编码器内部对象
 * @return 成功返回 0，写入失败返回 -1
 */
static int LiteVecFile_Encoder_WriteAll(LVF_Encoder me)
{
    LT_INT32 nSection;
    LT_UINT32 nCode;
    LT_INT32 nDataSize;
    LT_BYTE headerBuf[LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE];

    if (LiteType_Stream_Seek(me->ltStream, 0) != 0) return -1;
    LVF_FileHeader_Serialize(&me->ltFileHeader, headerBuf);
    LVF_InfoHeader_Serialize(&me->ltInfoHeader, headerBuf + LVF_FILEHEADER_SERIALIZED_SIZE);
    if (LiteType_Stream_Write(me->ltStream, headerBuf, LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE)
        != LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE)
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

        nBlockSize = (LT_UINT32)(2 + (LT_UINT32)nActive * 2 + (LT_UINT32)nActive * LVF_METRIC_REC_SIZE + nOffsetSlotsAlloc);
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
                LT_BYTE metricBuf[LVF_METRIC_REC_SIZE];
                LVF_Metric_Serialize(&me->ltMetricTable[nCode], metricBuf);
                LT_MEMCPY(pWrite, metricBuf, LVF_METRIC_REC_SIZE);
                pWrite += LVF_METRIC_REC_SIZE;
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

    for (nCode = 0; nCode < me->nCacheItem; nCode++)
    {
        nDataSize = me->pnLiteSize[nCode];
        if (nDataSize)
        {
            LVF_Outline outline = me->gpLiteBits[nCode];
            LT_BYTE *outBuf = (LT_BYTE *)LiteType_Malloc(me->ltMem, nDataSize + sizeof(LVF_Length));
            if (!outBuf)
            {
                return -1;
            }
            LiteTypeSerDes_WriteU16(outBuf, nDataSize);
            LVF_Outline_Serialize(outline, outBuf + sizeof(LVF_Length));
            {
                LT_INT32 expectSize = nDataSize + (LT_INT32)sizeof(LVF_Length);
                LT_INT32 nWrote = LiteType_Stream_Write(me->ltStream, outBuf, expectSize);
                LiteType_Free(me->ltMem, outBuf);
                if (nWrote != (LT_INT32)expectSize) return -1;
            }
        }
    }
    return 0;
}

/**
 * @brief 重置信息头数据，清空度量表、偏移表和轮廓缓存
 * @param me 编码器内部对象
 * @return 成功返回 0
 */
static int LiteVecFile_Encoder_InfoInit(LVF_Encoder me)
{
    LT_UINT32 i;
    // 清空度量表和偏移表
    LT_MEMSET(me->ltMetricTable, 0, MAX_COUNT * sizeof(LVF_MetricRec));
    LT_MEMSET(me->ltOffsetTable, 0, MAX_COUNT * sizeof(LVF_Offset));
    // 释放并清空所有轮廓数据
    for (i = 0; i < me->nCacheItem; i++)
    {
        if (me->gpLiteBits[i])
        {
            LiteVec_Outline_Done(me->ltLibrary, me->gpLiteBits[i]);
            me->gpLiteBits[i] = 0;
            me->pnLiteSize[i] = 0;
        }
    }
    return 0;
}
#endif
#endif

