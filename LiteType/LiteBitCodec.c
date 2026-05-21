/**
 * @brief LiteType 编解码器调度层实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现解码器（Decoder）和编码器（Encoder）的通用接口函数，
 *          包括参数设置、计数查询、度量获取、数据解码/编码等操作。
 *          作为调度层，将具体操作委托给各格式（LBF/GVF/GCF）的具体实现。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

//-----------------------------------------------------------------------------
// Decoder - 解码器接口实现
//-----------------------------------------------------------------------------

/**
 * @brief 设置解码器参数
 * @param decoder 解码器对象
 * @param nParam 参数标识
 * @param dwParam 参数值
 * @return 成功返回0，失败返回-1
 */
int LiteType_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam)
{
    //if (decoder->setparam)
    {
        return decoder->setparam(decoder, nParam, dwParam);
    }
    //return -1;
}

/**
 * @brief 获取解码器支持的字符计数
 * @param decoder 解码器对象
 * @return 字符总数
 */
LT_UINT32 LiteType_Decoder_GetCount(LT_Decoder decoder)
{
    //if (decoder->getcount)
    {
        return decoder->getcount(decoder);
    }
    //return 0;
}

/**
 * @brief 获取解码器支持的最大字形高度
 * @param decoder 解码器对象
 * @return 最大高度值
 */
LT_INT16 LiteType_Decoder_GetMaxHeight(LT_Decoder decoder)
{
    if (decoder->getmaxheight)
    {
        return decoder->getmaxheight(decoder);
    }
    return 0;
}

/**
 * @brief 获取解码器支持的最大字形宽度
 * @param decoder 解码器对象
 * @return 最大宽度值
 */
LT_INT16 LiteType_Decoder_GetMaxWidth(LT_Decoder decoder)
{
    if (decoder->getmaxwidth)
    {
        return decoder->getmaxwidth(decoder);
    }
    return 0;
}

/**
 * @brief 设置解码器字号
 * @param decoder 解码器对象
 * @param nFontSize 字号大小
 * @return 成功返回0，失败返回-1
 */
int LiteType_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize)
{
    if (decoder->setfontsize)
    {
        return decoder->setfontsize(decoder, nFontSize);
    }
    return -1;
}

/**
 * @brief 获取指定字符的度量信息
 * @param decoder 解码器对象
 * @param nCode 字符编码
 * @param metric 度量结构体指针，用于返回宽度、高度、偏移量等度量值
 * @return 成功返回0，失败返回-1
 * @note 先使用默认值初始化度量结构体，再交由具体实现填充实际值
 */
int LiteType_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric)
{
    // 使用默认值初始化度量结构体
    if (metric)
    {
        metric->width = LT_WIDTH_DEFAULT;
        metric->height = LT_HEIGHT_DEFAULT;
        metric->xoffset = LT_XOFFSET_DEFAULT;
        metric->yoffset = LT_YOFFSET_DEFAULT;
        metric->advance = LT_ADVANCE_DEFAULT;
    }

    // 委托具体实现填充实际度量值
    if (decoder->getmetric)
    {
        return decoder->getmetric(decoder, nCode, metric);
    }
    return -1;
}

/**
 * @brief 解码指定字符为位图数据
 * @param decoder 解码器对象
 * @param nCode 字符编码
 * @param pData 数据缓冲区，用于返回解码后的位图数据
 * @return 成功返回0，失败返回-1
 */
int LiteType_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData)
{
    //if (decoder->decode)
    {
        return decoder->decode(decoder, nCode, pData);
    }
    //return -1;
}

/**
 * @brief 销毁解码器，释放资源
 * @param decoder 解码器对象
 */
void LiteType_Decoder_Done(LT_Decoder decoder)
{
    //if (decoder->done)
    {
        decoder->done(decoder);
    }
}

#ifdef ENABLE_ENCODER
//-----------------------------------------------------------------------------
// Encoder - 编码器接口实现
//-----------------------------------------------------------------------------

/**
 * @brief 获取编码器支持的字符计数
 * @param encoder 编码器对象
 * @return 字符总数
 */
LT_UINT32 LiteType_Encoder_GetCount(LT_Encoder encoder)
{
    //if (encoder->getcount)
    {
        return encoder->getcount(encoder);
    }
    //return 0;
}

/**
 * @brief 设置编码器参数
 * @param encoder 编码器对象
 * @param nParam 参数标识
 * @param dwParam 参数值
 * @return 成功返回0，失败返回-1
 */
int LiteType_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam)
{
    //if (encoder->setparam)
    {
        return encoder->setparam(encoder, nParam, dwParam);
    }
    //return -1;
}

/**
 * @brief 从编码器中删除指定字符
 * @param encoder 编码器对象
 * @param nCode 要删除的字符编码
 * @return 成功返回0，失败返回-1
 */
int LiteType_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode)
{
    //if (encoder->remove)
    {
        return encoder->remove(encoder, nCode);
    }
    //return -1;
}

/**
 * @brief 编码指定字符的位图数据
 * @param encoder 编码器对象
 * @param nCode 字符编码
 * @param pData 待编码的位图数据
 * @return 成功返回0，失败返回-1
 */
int LiteType_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData)
{
    //if (encoder->encode)
    {
        return encoder->encode(encoder, nCode, pData);
    }
    //return -1;
}

/**
 * @brief 刷新编码器缓冲区，确保数据写入
 * @param encoder 编码器对象
 * @return 成功返回0，失败返回-1
 */
int LiteType_Encoder_Flush(LT_Encoder encoder)
{
    //if (encoder->flush)
    {
        return encoder->flush(encoder);
    }
    //return -1;
}

/**
 * @brief 销毁编码器，释放资源
 * @param encoder 编码器对象
 */
void LiteType_Encoder_Done(LT_Encoder encoder)
{
    //if (encoder->done)
    {
        encoder->done(encoder);
    }
}
#endif
