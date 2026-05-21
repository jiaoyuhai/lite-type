/**
 * @brief LiteCombineFile (LCF) 解码器实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 LCF 组合字体文件的解码功能，包括文件头读取、子项查找、
 *          子解码器创建和数据解码。支持通过 Loader 接口进行 3 段式查找：
 *          先查找 Loader 链表，再查找文件内部子项，最后查找默认解码器。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

#ifdef ENABLE_LITECOMBINEFILE
#include "LiteCombineFile.h"

/*************************************************************************/
/*                                                                       */
/*                              Struct                                   */
/*                                                                       */
/*************************************************************************/
static int LiteCombineFile_Decoder_Init(LCF_Decoder me);
static int LiteCombineFile_Decoder_QueryMetric(LT_Loader loader, LT_UINT16 nCode, LT_Metric metric);
static LT_FileType LiteCombineFile_Decoder_DetectItemType(LT_Loader loader);
static LT_Loader LiteCombineFile_Decoder_FindLoader(LCF_Decoder me, LT_UINT16 nCode, LT_INT16 nSize, LT_Metric metric);

//-----------------------------------------------------------------------------
// Decoder
//-----------------------------------------------------------------------------
/**
 * @brief 创建 GCF 解码器实例
 * @param loader 字体加载器
 * @param stream 数据流
 * @return 成功返回 LT_Decoder 指针，失败返回 NULL
 */
LT_Decoder LiteCombineFile_Decoder_New(LT_Loader loader, LT_Stream stream)
{
    LCF_Decoder decoder = (LCF_Decoder)LiteType_Malloc(loader->ltMem, sizeof(LCF_DecoderRec));
    if (decoder)
    {
        decoder->ltDecoder.setparam     = LiteCombineFile_Decoder_SetParam;
        decoder->ltDecoder.getcount     = LiteCombineFile_Decoder_GetCount;
        decoder->ltDecoder.getmaxheight = LiteCombineFile_Decoder_GetMaxHeight;
        decoder->ltDecoder.getmaxwidth  = LiteCombineFile_Decoder_GetMaxWidth;
        decoder->ltDecoder.setfontsize  = LiteCombineFile_Decoder_SetFontSize;
        decoder->ltDecoder.getmetric    = LiteCombineFile_Decoder_GetMetric;
        decoder->ltDecoder.decode       = LiteCombineFile_Decoder_Decode;
        decoder->ltDecoder.done         = LiteCombineFile_Decoder_Done;
        decoder->ltLibrary              = loader->ltLibrary;
        decoder->ltMem                  = loader->ltMem;
        decoder->ltStream               = stream;
        LT_MEMSET(decoder->ltLoader, 0, sizeof(decoder->ltLoader));
        LiteCombineFile_Decoder_Init(decoder);
    }
    return (LT_Decoder)decoder;
}

/**
 * @brief 设置解码器参数，透传给所有子解码器
 * @param decoder 解码器
 * @param nParam 参数类型
 * @param dwParam 参数值
 * @return 0
 */
int LiteCombineFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_Loader loader;
    int i;
    
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        loader = (LT_Loader)me->ltLoader[i];
        if (loader)
        {
            LiteType_Decoder_SetParam(loader->ltDecoder, nParam, dwParam);
        }
    }
    return 0;
}

/**
 * @brief 获取所有子解码器的字符总数
 * @param decoder 解码器
 * @return 字符总数
 */
LT_UINT32 LiteCombineFile_Decoder_GetCount(LT_Decoder decoder)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_Loader loader;
    int i;
    LT_INT32 nCount = 0;
    
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        loader = (LT_Loader)me->ltLoader[i];
        if (loader)
        {
            nCount += LiteType_Decoder_GetCount(loader->ltDecoder);
        }
    }
    return nCount;
}

/**
 * @brief 获取所有子解码器中的最大高度
 * @param decoder 解码器
 * @return 最大高度值
 */
LT_UINT16 LiteCombineFile_Decoder_GetMaxHeight(LT_Decoder decoder)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_INT16 nMaxHeight = 0;
    int i;
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        LT_Loader loader = (LT_Loader)me->ltLoader[i];
        if (loader && loader->ltDecoder)
        {
            LT_INT16 h = LiteType_Decoder_GetMaxHeight(loader->ltDecoder);
            if (h > nMaxHeight) nMaxHeight = h;
        }
    }
    return (LT_UINT16)nMaxHeight;
}

/**
 * @brief 获取所有子解码器中的最大宽度
 * @param decoder 解码器
 * @return 最大宽度值
 */
LT_UINT16 LiteCombineFile_Decoder_GetMaxWidth(LT_Decoder decoder)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_INT16 nMaxWidth = 0;
    int i;
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        LT_Loader loader = (LT_Loader)me->ltLoader[i];
        if (loader && loader->ltDecoder)
        {
            LT_INT16 w = LiteType_Decoder_GetMaxWidth(loader->ltDecoder);
            if (w > nMaxWidth) nMaxWidth = w;
        }
    }
    return (LT_UINT16)nMaxWidth;
}

/**
 * @brief 设置字体大小，透传给所有子解码器
 * @param decoder 解码器
 * @param nFontSize 字体大小
 * @return 0
 */
int LiteCombineFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_Loader loader;
    int i;

    me->nFontSize = nFontSize;
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        loader = (LT_Loader)me->ltLoader[i];
        if (loader && loader->ltDecoder)
        {
            LiteType_Decoder_SetFontSize(loader->ltDecoder, nFontSize);
        }
    }
    return 0;
}

/**
 * @brief 获取指定字符的度量信息，通过 FindLoader 查找匹配的子解码器
 * @param decoder 解码器
 * @param nCode 字符编码
 * @param metric 输出度量信息
 * @return 成功返回 0，失败返回 -1
 */
int LiteCombineFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_INT16 nSize = me->nFontSize;
    if (LiteCombineFile_Decoder_FindLoader(me, nCode, nSize, metric))
    {
        return 0;
    }
    return -1;
}

/**
 * @brief 解码指定字符的字形数据
 * @param decoder 解码器
 * @param nCode 字符编码
 * @param pData 输出字形数据
 * @return 成功返回 0，失败返回 -1
 */
int  LiteCombineFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    LT_INT16 nSize = me->nFontSize;
    LT_MetricRec tmpMetric;
    LT_Loader loader = LiteCombineFile_Decoder_FindLoader(me, nCode, nSize, &tmpMetric);

    if (loader)
    {
        return LiteType_Decoder_Decode(loader->ltDecoder, nCode, pData);
    }
    return -1;
}

/**
 * @brief 销毁解码器，释放所有子解码器资源
 * @param decoder 解码器
 */
void LiteCombineFile_Decoder_Done(LT_Decoder decoder)
{
    LCF_Decoder me = (LCF_Decoder)decoder;
    int i;
    
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        if (me->ltLoader[i])
        {
            LiteType_Loader_Done(me->ltLoader[i]);
            me->ltLoader[i] = 0;
        }
    }
    LiteType_Free(me->ltMem, decoder);
}

//-----------------------------------------------------------------------------
// Local function
//-----------------------------------------------------------------------------
/**
 * @brief 初始化 GCF 解码器，读取文件头并创建子解码器
 * @param me GCF 解码器
 * @return 成功返回 0，失败返回 -1
 */
static int LiteCombineFile_Decoder_Init(LCF_Decoder me)
{
    int i;
    LT_BYTE buf[LCF_FILEHEADER_SERIALIZED_SIZE];
    
    LiteType_Stream_Seek(me->ltStream, 0);
    if (LiteType_Stream_Read(me->ltStream, buf, LCF_FILEHEADER_SERIALIZED_SIZE) != LCF_FILEHEADER_SERIALIZED_SIZE)
    {
        return -1;
    }
    LCF_FileHeader_Deserialize(&me->ltFileHeader, buf);
    
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        me->ltItemType[i] = LT_FILE_TYPE_UNKNOWN;
        if (me->ltFileHeader.lcfInfo[i].ltiDataOff)
        {
            LiteType_Stream_Offset(me->ltStream, me->ltFileHeader.lcfInfo[i].ltiDataOff);
            me->ltLoader[i] = LiteType_Loader_New_Stream(me->ltLibrary, me->ltStream, me->ltFileHeader.lcfInfo[i].ltiDataSize);
            if (me->ltLoader[i])
            {
                me->ltItemType[i] = LiteCombineFile_Decoder_DetectItemType((LT_Loader)me->ltLoader[i]);
            }
            LiteType_Stream_Offset(me->ltStream, 0);
        }
    }
    return 0;
}

/**
 * @brief 查询指定字符在子加载器中的度量信息
 * @param loader 子加载器
 * @param nCode 字符编码
 * @param metric 输出度量信息
 * @return 成功返回 0，失败返回 -1
 */
static int LiteCombineFile_Decoder_QueryMetric(LT_Loader loader, LT_UINT16 nCode, LT_Metric metric)
{
    if (!loader)
    {
        return -1;
    }
    return LiteType_Decoder_GetMetric(loader->ltDecoder, nCode, metric);
}

/**
 * @brief 检测子加载器中字体文件的类型
 * @param loader 子加载器
 * @return 文件类型枚举值
 */
static LT_FileType LiteCombineFile_Decoder_DetectItemType(LT_Loader loader)
{
    if (!loader || !loader->ltStream)
        return LT_FILE_TYPE_UNKNOWN;
    
    char tag[4];
    LiteType_Stream_Seek(loader->ltStream, 0);
    LiteType_Stream_Read(loader->ltStream, (LT_BYTE*)tag, 4);
    
    return LT_File_DetectType(tag);
}

/**
 * @brief 查找匹配指定字符和尺寸的子加载器（3 段式查找）
 * @param me GCF 解码器
 * @param nCode 字符编码
 * @param nSize 字体大小
 * @param metric 输出度量信息
 * @return 成功返回匹配的 LT_Loader，失败返回 NULL
 */
static LT_Loader LiteCombineFile_Decoder_FindLoader(LCF_Decoder me, LT_UINT16 nCode, LT_INT16 nSize, LT_Metric metric)
{
    LT_Loader loader;
    int i;

    if (nSize == 0)
    {
        for (i = 0; i < LCF_ITEM_MAX; i++)
        {
            loader = (LT_Loader)me->ltLoader[i];
            if (loader && LiteCombineFile_Decoder_QueryMetric(loader, nCode, metric) == 0)
            {
                return loader;
            }
        }
        return 0;
    }

    /* 第一轮：位图 exact size 匹配（最高优先级） */
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        loader = (LT_Loader)me->ltLoader[i];
        if (loader && me->ltItemType[i] == LT_FILE_TYPE_BITMAP)
        {
            LT_UINT16 h = LiteType_Decoder_GetMaxHeight(loader->ltDecoder);
            if (h == nSize)
            {
                if (LiteCombineFile_Decoder_QueryMetric(loader, nCode, metric) == 0)
                {
                    return loader;
                }
            }
        }
    }

    /* 第二轮：向量字体匹配 */
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        loader = (LT_Loader)me->ltLoader[i];
        if (loader && me->ltItemType[i] == LT_FILE_TYPE_VECTOR)
        {
            if (LiteCombineFile_Decoder_QueryMetric(loader, nCode, metric) == 0)
            {
                return loader;
            }
        }
    }

    /* 第三轮：位图缩放回退 — 任意尺寸的位图 loader（最低优先级，由 Layout 层缩放） */
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        loader = (LT_Loader)me->ltLoader[i];
        if (loader && me->ltItemType[i] == LT_FILE_TYPE_BITMAP)
        {
            if (LiteCombineFile_Decoder_QueryMetric(loader, nCode, metric) == 0)
            {
                return loader;
            }
        }
    }

    return 0;
}

#endif

