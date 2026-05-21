/**
 * @brief LiteCombineFile — 组合文件格式 (Lite Combine File Format)
 * @author Gemsea
 * @date 2024-01-01
 * @details LiteType 引擎自定义的组合文件格式，用于将多个数据项（如字形、度量信息等）
 *          打包到一个文件中，通过文件头（FileHeader）中的偏移量表实现随机访问。
 *          文件结构：
 *          ┌─────────────────────────────────────┐
 *          │   FileHeader (4+1+5*8 = 45 bytes)   │
 *          ├─────────────────────────────────────┤
 *          │   Item 0 数据区                      │
 *          ├─────────────────────────────────────┤
 *          │   Item 1 数据区                      │
 *          ├─────────────────────────────────────┤
 *          │   ...                               │
 *          └─────────────────────────────────────┘
 *
 *          FileHeader 包含 4 字节魔数标签 "lcf"、1 字节版本号、
 *          以及 LCF_ITEM_MAX(5) 个条目信息（偏移量 + 大小）。
 *          序列化/反序列化采用显式逐字段读写，不依赖编译器内存对齐。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#ifdef ENABLE_LITECOMBINEFILE
#include "LiteCombineFile.h"

//=============================================================================
// FileHeader 显式序列化 / 反序列化
// 说明：手动逐字节读写，避免不同平台下编译器对齐方式带来的兼容性问题
//=============================================================================

/**
 * @brief  将 LITECOMBINEFILEHDR 结构序列化为字节缓冲区
 * @param  hdr [in]  待序列化的文件头结构指针
 * @param  buf [out] 目标字节缓冲区（长度至少为 LCF_FILEHEADER_SERIALIZED_SIZE）
 * @return 写入的字节数，固定为 LCF_FILEHEADER_SERIALIZED_SIZE
 */
LT_UINT32 LCF_FileHeader_Serialize(const LITECOMBINEFILEHDR *hdr, LT_BYTE *buf)
{
    LT_BYTE *p = buf;   /* 当前写入位置指针 */
    int i;

    /* 写入 3 字节魔数标签 */
    buf[0] = (LT_BYTE)hdr->lcfTag[0];
    buf[1] = (LT_BYTE)hdr->lcfTag[1];
    buf[2] = (LT_BYTE)hdr->lcfTag[2];
    p += 3;

    /* 写入 1 字节版本号 */
    *p++ = hdr->lcfVersion;

    /* 写入每个条目的偏移量和大小（各 4 字节，小端序） */
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        LiteTypeSerDes_WriteU32(p, hdr->lcfInfo[i].ltiDataOff);   p += 4;
        LiteTypeSerDes_WriteU32(p, hdr->lcfInfo[i].ltiDataSize);  p += 4;
    }

    return LCF_FILEHEADER_SERIALIZED_SIZE;
}

/**
 * @brief  从字节缓冲区反序列化出 LITECOMBINEFILEHDR 结构
 * @param  hdr [out] 反序列化结果写入的文件头结构指针
 * @param  buf [in]  源字节缓冲区（长度至少为 LCF_FILEHEADER_SERIALIZED_SIZE）
 * @return 读取的字节数，固定为 LCF_FILEHEADER_SERIALIZED_SIZE
 */
LT_UINT32 LCF_FileHeader_Deserialize(LITECOMBINEFILEHDR *hdr, const LT_BYTE *buf)
{
    const LT_BYTE *p = buf; /* 当前读取位置指针 */
    int i;

    /* 读取 3 字节魔数标签 */
    hdr->lcfTag[0] = (char)buf[0];
    hdr->lcfTag[1] = (char)buf[1];
    hdr->lcfTag[2] = (char)buf[2];
    p += 3;

    /* 读取 1 字节版本号 */
    hdr->lcfVersion = *p++;

    /* 读取每个条目的偏移量和大小 */
    for (i = 0; i < LCF_ITEM_MAX; i++)
    {
        hdr->lcfInfo[i].ltiDataOff   = LiteTypeSerDes_ReadU32(p); p += 4;
        hdr->lcfInfo[i].ltiDataSize  = LiteTypeSerDes_ReadU32(p); p += 4;
    }

    return LCF_FILEHEADER_SERIALIZED_SIZE;
}

//=============================================================================
// Format 注册与探测
// 说明：向 LiteType 引擎注册组合文件格式，并提供探测回调以识别文件类型
//=============================================================================

/**
 * @brief  探测流是否为 LiteCombineFile 格式
 *         读取文件头并检查魔数标签是否为 "lcf"
 * @param  stream 待探测的输入流
 * @return LT_TRUE   — 该流是合法的 LiteCombineFile 格式
 *         LT_FALSE  — 不是该格式（或读取失败）
 */
LT_BOOL LiteCombineFile_Probe(LT_Stream stream)
{
    LT_BYTE buf[LCF_FILEHEADER_SERIALIZED_SIZE];
    LITECOMBINEFILEHDR fileHeader;

    /* 定位到流起始位置，读取完整的文件头 */
    LiteType_Stream_Seek(stream, 0);
    if (LiteType_Stream_Read(stream, buf, LCF_FILEHEADER_SERIALIZED_SIZE) == LCF_FILEHEADER_SERIALIZED_SIZE)
    {
        /* 反序列化文件头，检查魔数标签 */
        LCF_FileHeader_Deserialize(&fileHeader, buf);
        if ( fileHeader.lcfTag[0] == 'l'
          && fileHeader.lcfTag[1] == 'c'
          && fileHeader.lcfTag[2] == 'f' )
        {
            return LT_TRUE;
        }
    }

    return LT_FALSE;
}

/**
 * @brief  创建 LiteCombineFile 格式对象并注册到库
 *         设置格式标签 "lcf"、探测回调、解码器工厂，
 *         若启用编码器则同时注册编码器工厂
 * @param  library LiteType 库实例指针
 * @return 成功返回格式对象指针，失败返回 NULL
 */
LT_Format LiteCombineFile_Format_New(LT_Library library)
{
    LT_Format format = (LT_Format)LiteType_Malloc(library->ltMem, sizeof(LT_FormatRec));
    if (format)
    {
        /* 初始化格式记录 */
        format->next        = 0;
        format->tag[0]      = 'l';
        format->tag[1]      = 'c';
        format->tag[2]      = 'f';
        format->probe       = LiteCombineFile_Probe;
        format->decodernew  = LiteCombineFile_Decoder_New;
#ifdef ENABLE_ENCODER
        format->encodernew  = LiteCombineFile_Encoder_New;
#endif
    }
    return format;
}
#endif

