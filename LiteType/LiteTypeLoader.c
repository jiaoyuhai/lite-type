/**
 * @brief LiteType 加载器（Loader）实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现字体加载器（Loader）的创建、探测、解码器管理和销毁功能。
 *          加载器负责根据流内容自动探测匹配的格式解码器（Decoder），
 *          支持 GBF、GVF、GCF 等格式的自动识别。
 */
#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"

//-----------------------------------------------------------------------------
// Local Functions Declare
//-----------------------------------------------------------------------------
/**
 * @brief 格式探测函数声明
 * @param library 字体库句柄
 * @param loader 加载器句柄
 * @return 匹配成功的解码器，失败返回 NULL
 */
static LT_Decoder  LiteType_Loader_Probe(LT_Library library, LT_Loader loader);

//-----------------------------------------------------------------------------
// Loader
//-----------------------------------------------------------------------------
#ifdef ENABLE_STREAMIO
/**
 * @brief 创建文件路径加载器
 * @param library 字体库句柄
 * @param filepathname 字体文件路径
 * @return 加载器句柄，失败返回 0
 */
LTHANDLE LiteType_Loader_New(LTHANDLE library, const char* filepathname)
{
    LT_Library ltLib = (LT_Library)library;
    LT_Loader loader = (LT_Loader)LiteType_Malloc(ltLib->ltMem, sizeof(LT_LoaderRec));
    if (loader)
    {
        loader->ltLibrary = ltLib;
        loader->ltMem    = ltLib->ltMem;
        loader->ltStream = LiteType_Stream_New(filepathname, 0);
        if (loader->ltStream)
        {
            loader->ltDecoder  = LiteType_Loader_Probe(ltLib, loader);
        }

        // 流或解码器创建失败时清理资源
        if (loader->ltStream == 0 || loader->ltDecoder == 0)
        {
            LiteType_Loader_Done(loader);
            return 0;
        }
    }
    return loader;
}
#endif

/**
 * @brief 创建子流加载器
 * @param library 字体库句柄
 * @param stream 父流句柄
 * @param size 数据大小
 * @return 加载器句柄，失败返回 0
 */
LTHANDLE LiteType_Loader_New_Stream(LTHANDLE library, LTHANDLE stream, LT_INT32 size)
{
    LT_Library ltLib = (LT_Library)library;
    LT_Loader loader = (LT_Loader)LiteType_Malloc(ltLib->ltMem, sizeof(LT_LoaderRec));
    if (loader)
    {
        loader->ltLibrary = ltLib;
        loader->ltMem    = ltLib->ltMem;
        loader->ltStream = LiteType_Stream_New_Child(stream);
        if (loader->ltStream)
        {
            loader->ltDecoder  = LiteType_Loader_Probe(ltLib, loader);
        }

        // 流或解码器创建失败时清理资源
        if (loader->ltStream == 0 || loader->ltDecoder == 0)
        {
            LiteType_Loader_Done(loader);
            return 0;
        }
    }
    return loader;
}

/**
 * @brief 创建内存加载器
 * @param library 字体库句柄
 * @param pBuf 内存缓冲区指针
 * @param nBufSize 缓冲区大小
 * @return 加载器句柄，失败返回 0
 */
LTHANDLE LiteType_Loader_New_Memory(LTHANDLE library, const void *pBuf, LT_INT32 nBufSize)
{
    LT_Library ltLib = (LT_Library)library;
    LT_Loader loader = (LT_Loader)LiteType_Malloc(ltLib->ltMem, sizeof(LT_LoaderRec));
    if (loader)
    {
        loader->ltLibrary = ltLib;
        loader->ltMem    = ltLib->ltMem;
        loader->ltStream = LiteType_Stream_New_Memory(pBuf, nBufSize);
        if (loader->ltStream)
        {
            loader->ltDecoder  = LiteType_Loader_Probe(ltLib, loader);
        }

        // 流或解码器创建失败时清理资源
        if (loader->ltStream == 0 || loader->ltDecoder == 0)
        {
            LiteType_Loader_Done(loader);
            return 0;
        }
    }
    return loader;
}

/**
 * @brief 获取字形数量
 * @param loader 加载器句柄
 * @return 字形数量
 */
LT_UINT32 LiteType_Loader_GetCount(LTHANDLE loader)
{
    LT_Loader me = (LT_Loader)loader;
    return LiteType_Decoder_GetCount(me->ltDecoder);
}

/**
 * @brief 设置加载器参数
 * @param loader 加载器句柄
 * @param nParam 参数类型
 * @param dwParam 参数值
 * @return 0 表示成功，非 0 表示失败
 */
int LiteType_Loader_SetParam(LTHANDLE loader, LT_Param nParam, LT_UINT32 dwParam)
{
    LT_Loader me = (LT_Loader)loader;
    return LiteType_Decoder_SetParam(me->ltDecoder, nParam, dwParam);
}

/**
 * @brief 检查字形是否存在
 * @param loader 加载器句柄
 * @param nCode 字符编码
 * @param nSize 字号大小（为 0 时不设置字号）
 * @return LT_TRUE 存在，LT_FALSE 不存在
 */
LT_BOOL LiteType_Loader_IsExist(LTHANDLE loader, LT_UINT16 nCode, LT_UINT16 nSize)
{
    LT_Loader me = (LT_Loader)loader;
    LT_MetricRec metric;

    // 指定字号时先设置字号
    if (nSize > 0)
    {
        LiteType_Decoder_SetFontSize(me->ltDecoder, (LT_INT16)nSize);
    }

    // 获取字形度量，成功则说明字形存在
    if (LiteType_Decoder_GetMetric(me->ltDecoder, nCode, &metric) != 0)
    {
        return LT_FALSE;
    }
    return LT_TRUE;
}

/**
 * @brief 销毁加载器
 * @param loader 加载器句柄
 */
void LiteType_Loader_Done(LTHANDLE loader)
{
    LT_Loader me = (LT_Loader)loader;
    // 先销毁解码器
    if (me->ltDecoder)
    {
        LiteType_Decoder_Done(me->ltDecoder);
    }
    // 再销毁流
    if (me->ltStream)
    {
        LiteType_Stream_Done(me->ltStream);
    }
    // 最后释放加载器自身内存
    LiteType_Free(me->ltMem, me);
}
//-----------------------------------------------------------------------------
// Local Functions
//-----------------------------------------------------------------------------
/**
 * @brief 探测匹配的格式解码器
 * @param library 字体库句柄
 * @param loader 加载器句柄
 * @return 匹配成功的解码器，无匹配时返回 NULL
 */
static LT_Decoder LiteType_Loader_Probe(LT_Library library, LT_Loader loader)
{
    LT_Format format = library->ltFormatHeader;
    LT_Decoder decoder  = 0;
    LT_DIAG_LOG("Loader Probe: starting format scan");
    // 遍历已注册的格式链表，逐个探测匹配
    while (format)
    {
        LT_DIAG_LOG("Loader Probe: trying tag='%c%c%c'", format->tag[0], format->tag[1], format->tag[2]);
        if (LiteType_Format_Probe(format, loader->ltStream))
        {
            LT_DIAG_LOG("Loader Probe: matched tag='%c%c%c'", format->tag[0], format->tag[1], format->tag[2]);
            // 匹配成功，创建对应的解码器
            decoder = LiteType_Format_DecoderNew(format, loader, loader->ltStream);
            break;
        }
        format = format->next;
    }
    // 所有格式均未匹配
    if (!decoder)
    {
        LT_DIAG_LOG("Loader Probe: no format matched");
    }
    return decoder;
}
