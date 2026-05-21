/**
 * @brief LiteType 创建器（Creator）实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现字体创建器（Creator）的创建、探测、编码器管理和销毁功能。
 *          创建器负责根据流类型选择合适的编码器（Encoder），
 *          并将编码后的数据写入输出流。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

#ifdef ENABLE_ENCODER
//-----------------------------------------------------------------------------
// Local Functions Declare
//-----------------------------------------------------------------------------
/**
 * @brief 探测并创建编码器（前向声明）
 * @param library 字体库实例
 * @param creator 创建器实例
 * @return 成功返回编码器句柄，失败返回 NULL
 */
static LT_Encoder  LiteType_Creator_Probe(LT_Library library, LT_Creator creator);

//-----------------------------------------------------------------------------
// Creator
//-----------------------------------------------------------------------------
#ifdef ENABLE_STREAMIO
/**
 * @brief 创建新的字体创建器
 * @param library 字体库句柄
 * @param filepathname 输出文件路径
 * @return 成功返回创建器句柄，失败返回 0
 * @details 分配创建器内存，创建输出流，并通过探测选择合适的编码器。
 *          若流或编码器创建失败，则自动清理已分配资源并返回 0。
 */
LTHANDLE LiteType_Creator_New(LTHANDLE library, const char* filepathname)
{
    LT_Library ltLib = (LT_Library)library;
    LT_Creator me = (LT_Creator)LiteType_Malloc(ltLib->ltMem, sizeof(LT_CreatorRec));
    if (me)
    {
        me->ltLibrary   = ltLib;
        me->ltMem       = ltLib->ltMem;
        me->ltStream    = LiteType_Stream_New(filepathname, 1);
        
        if (me->ltStream)
        {
            me->ltEncoder  = LiteType_Creator_Probe(ltLib, me);
        }
        
        if (me->ltStream == 0 || me->ltEncoder == 0)
        {
            LiteType_Creator_Done(me);
            return 0;
        }
    }
    return me;
}
#endif
/**
 * @brief 销毁字体创建器，释放所有资源
 * @param creator 创建器句柄
 * @details 依次销毁编码器和输出流，最后释放创建器自身内存。
 */
void LiteType_Creator_Done(LTHANDLE creator)
{
    LT_Creator me = (LT_Creator)creator;
    
    if (me->ltEncoder)
    {
        LiteType_Encoder_Done(me->ltEncoder);
    }
    
    if (me->ltStream)
    {
        LiteType_Stream_Done(me->ltStream);
    }
    LiteType_Free(me->ltMem, me);
}

/**
 * @brief 设置编码器参数
 * @param creator 创建器句柄
 * @param nParam 参数类型
 * @param dwParam 参数值
 * @return 成功返回 0，失败返回错误码
 */
int LiteType_Creator_SetParam(LTHANDLE creator, LT_Param nParam, LT_UINT32 dwParam)
{
    LT_Creator me = (LT_Creator)creator;
    return LiteType_Encoder_SetParam(me->ltEncoder, nParam, dwParam);
}

/**
 * @brief 从字体中删除指定字符
 * @param creator 创建器句柄
 * @param nCode 字符编码（Unicode）
 * @return 成功返回 0，失败返回错误码
 */
int LiteType_Creator_DelChar(LTHANDLE creator, LT_UINT16 nCode)
{
    LT_Creator me = (LT_Creator)creator;
    return LiteType_Encoder_Delete(me->ltEncoder, nCode);
}

/**
 * @brief 保存字符数据到字体中
 * @param creator 创建器句柄
 * @param nCode 字符编码（Unicode）
 * @param pData 字符数据
 * @return 成功返回 0，失败返回错误码
 */
int LiteType_Creator_SaveChar(LTHANDLE creator, LT_UINT16 nCode, LT_Data pData)
{
    LT_Creator me = (LT_Creator)creator;
    return LiteType_Encoder_Encode(me->ltEncoder, nCode, pData);
}

/**
 * @brief 刷新编码器缓冲区，将数据写入输出流
 * @param creator 创建器句柄
 * @return 成功返回 0，失败返回错误码
 */
int LiteType_Creator_Flush(LTHANDLE creator)
{
    LT_Creator me = (LT_Creator)creator;
    return LiteType_Encoder_Flush(me->ltEncoder);
}

//-----------------------------------------------------------------------------
// Local Functions
//-----------------------------------------------------------------------------
/**
 * @brief 探测输出流格式并创建对应的编码器
 * @param library 字体库实例
 * @param creator 创建器实例
 * @return 成功返回编码器句柄，失败返回 0
 * @details 遍历已注册的格式链表，依次尝试探测流格式。
 *          若流探测失败，则尝试通过文件扩展名匹配格式标签（tag）。
 *          匹配成功后创建并返回对应的编码器实例。
 */
static LT_Encoder LiteType_Creator_Probe(LT_Library library, LT_Creator creator)
{
    LT_Format format = library->ltFormatHeader;
    LT_Encoder  encoder  = 0;
    while (format)
    {
        if (LiteType_Format_Probe(format, creator->ltStream))
        {
            encoder = LiteType_Format_EncoderNew(format, creator, creator->ltStream);
            break;
        }
        else
        {
            // 文件扩展名相同
            char *pExt = LT_STRRCHR(creator->ltStream->pfilename, '.');
            if (pExt)
            {
                pExt++;
                if (LT_STRCMP(pExt, format->tag) == 0)
                {
                    encoder = LiteType_Format_EncoderNew(format, creator, creator->ltStream);
                    break;
                }
            }
        }
        format = format->next;
    }
    return encoder;
}
#endif
