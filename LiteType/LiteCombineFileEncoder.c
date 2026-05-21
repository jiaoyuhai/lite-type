/**
 * @brief LiteCombineFile (LCF) 编码器实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 LCF 组合字体文件的编码功能，包括子项添加、数据编码、
 *          文件头构建和序列化写入。支持将多个子字体文件打包到一个 LCF 文件中。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

#ifdef ENABLE_LITECOMBINEFILE
#ifdef ENABLE_ENCODER
#include "LiteCombineFile.h"

/*************************************************************************/
/*                                                                       */
/*                              Struct                                   */
/*                                                                       */
/*************************************************************************/
static int LiteCombineFile_Encoder_BuildAll(LCF_Encoder me);
static int LiteCombineFile_Encoder_WriteAll(LCF_Encoder me);

//-----------------------------------------------------------------------------
// Encoder
//-----------------------------------------------------------------------------
/**
 * @brief 创建新的 GCF 编码器实例
 * @param creator 创建者对象，提供内存分配器和库引用
 * @param stream 输出流，用于编码后的 GCF 数据
 * @return 返回编码器句柄，失败返回 NULL
 */
LT_Encoder LiteCombineFile_Encoder_New(LT_Creator creator, LT_Stream stream)
{
    LCF_Encoder codec = (LCF_Encoder)LiteType_Malloc(creator->ltMem, sizeof(LCF_EncoderRec));
    if (codec)
    {
        codec->ltEncoder.getcount       = LiteCombineFile_Encoder_GetCount;
        codec->ltEncoder.setparam       = LiteCombineFile_Encoder_SetParam;
        codec->ltEncoder.remove         = LiteCombineFile_Encoder_Delete;
        codec->ltEncoder.encode         = LiteCombineFile_Encoder_Encode;
        codec->ltEncoder.flush          = LiteCombineFile_Encoder_Flush;
        codec->ltEncoder.done           = LiteCombineFile_Encoder_Done;
        codec->ltLibrary                = creator->ltLibrary;
        codec->ltMem                    = creator->ltMem;
        codec->ltStream                 = stream;
        LT_MEMSET(&codec->ltFileHeader, 0, sizeof(LITECOMBINEFILEHDR));
        LT_MEMSET(codec->ltItemLoader, 0, sizeof(codec->ltItemLoader));
    }
    return (LT_Encoder)codec;
}

/**
 * @brief 获取当前编码器中已添加的子项数量
 * @param codec 编码器句柄
 * @return 返回非空子项的数量
 */
LT_UINT32 LiteCombineFile_Encoder_GetCount(LT_Encoder codec)
{
    LCF_Encoder me = (LCF_Encoder)codec;
    int i;
    LT_INT32 nCount = 0;

    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        if (me->ltItemLoader[i])
        {
            nCount++;
        }
    }
    return nCount;
}

/**
 * @brief 设置编码器参数（当前未实现）
 * @param codec 编码器句柄
 * @param nParam 参数标识
 * @param dwParam 参数值
 * @return 返回 -1 表示不支持参数设置
 */
int LiteCombineFile_Encoder_SetParam(LT_Encoder codec, LT_Param nParam, LT_UINT32 dwParam)
{
    return -1;
}

/**
 * @brief 删除指定编码子项
 * @param codec 编码器句柄
 * @param nCode 子项索引
 * @return 成功返回 0，失败返回 -1
 */
int LiteCombineFile_Encoder_Delete(LT_Encoder codec, LT_UINT16 nCode)
{
    LCF_Encoder me = (LCF_Encoder)codec;
    if (nCode >= LCF_ITEM_MAX)
    {
        return -1;
    }
    
    me->ltFileHeader.lcfInfo[nCode].ltiDataOff = 0;
    if (me->ltItemLoader[nCode])
    {
        LiteType_Loader_Done(me->ltItemLoader[nCode]);
        me->ltItemLoader[nCode] = 0;
    }
    return 0;
}

/**
 * @brief 向编码器添加一个编码子项
 * @param codec 编码器句柄
 * @param nCode 子项索引
 * @param pData 输入数据，格式必须为 LT_FORMAT_STREAM
 * @return 成功返回 0，失败返回 -1
 */
int LiteCombineFile_Encoder_Encode(LT_Encoder codec, LT_UINT16 nCode, LT_Data pData)
{
    LCF_Encoder me = (LCF_Encoder)codec;
    
    if (!pData || pData->format != LT_FORMAT_STREAM)
    {
        return -1;
    }
    
    if (nCode >= LCF_ITEM_MAX)
    {
        return -1;
    }

    if (!pData->data)
    {
        return -1;
    }
    
    me->ltItemLoader[nCode] = (LT_Loader)pData->data;
    me->ltFileHeader.lcfInfo[nCode].ltiDataOff= 0;
    return 0;
}

/**
 * @brief 执行编码刷新，构建并写入所有子项数据
 * @param codec 编码器句柄
 * @return 成功返回 0
 */
int LiteCombineFile_Encoder_Flush(LT_Encoder codec)
{
    LCF_Encoder me = (LCF_Encoder)codec;

    LiteCombineFile_Encoder_BuildAll(me);
    LiteCombineFile_Encoder_WriteAll(me);
    return 0;
}

/**
 * @brief 销毁编码器，释放所有资源
 * @param codec 编码器句柄
 */
void LiteCombineFile_Encoder_Done(LT_Encoder codec)
{
    LCF_Encoder me = (LCF_Encoder)codec;
    int i;
    
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        if (me->ltItemLoader[i])
        {
            LiteType_Loader_Done(me->ltItemLoader[i]);
            me->ltItemLoader[i] = 0;
        }
    }
    LiteType_Free(me->ltMem, codec);
}

//-----------------------------------------------------------------------------
// Local function
//-----------------------------------------------------------------------------
/**
 * @brief 构建 GCF 文件头，计算各子项的偏移和大小
 * @param me 编码器实例指针
 * @return 成功返回 0
 */
static int LiteCombineFile_Encoder_BuildAll(LCF_Encoder me)
{
    LT_UINT32   dwOffset;
    int         i;

    dwOffset = LCF_FILEHEADER_SERIALIZED_SIZE;
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        if (me->ltItemLoader[i])
        {
            me->ltFileHeader.lcfInfo[i].ltiDataOff  = dwOffset;
            me->ltFileHeader.lcfInfo[i].ltiDataSize = me->ltItemLoader[i]->ltStream->size;
            dwOffset += me->ltItemLoader[i]->ltStream->size;
        }
    }
    LT_STRNCPY(me->ltFileHeader.lcfTag, "lcf", LT_STRLEN("lcf"));
    me->ltFileHeader.lcfVersion = LCF_FILE_VERSION;
    return 0;
}

/**
 * @brief 将文件头和所有子项数据序列化写入输出流
 * @param me 编码器实例指针
 * @return 成功返回 0
 */
static int LiteCombineFile_Encoder_WriteAll(LCF_Encoder me)
{
    LT_Stream pSrc;
    LT_BYTE *pData = me->ltBuffer;
    LT_INT32 nDataSize;
    int      i;
    LT_BYTE headerBuf[LCF_FILEHEADER_SERIALIZED_SIZE];
    
    LiteType_Stream_Seek(me->ltStream, 0);
    LCF_FileHeader_Serialize(&me->ltFileHeader, headerBuf);
    LiteType_Stream_Write(me->ltStream, headerBuf, LCF_FILEHEADER_SERIALIZED_SIZE);
    
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        if (me->ltItemLoader[i])
        {
            pSrc = me->ltItemLoader[i]->ltStream;
            LiteType_Stream_Seek(pSrc, 0);
            while (1)
            {
                nDataSize = LiteType_Stream_Read(pSrc, pData, LCF_BUFF_SIZE);
                if (nDataSize > 0)
                {
                    LiteType_Stream_Write(me->ltStream, pData, nDataSize);
                }
                else
                {
                    break;
                }
            }
        }
    }
    return 0;
}
#endif
#endif //#ifdef ENABLE_LITECOMBINEFILE