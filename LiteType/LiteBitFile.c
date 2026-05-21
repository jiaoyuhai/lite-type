/**
 * @brief LBF 位图字体序列化/反序列化与格式注册实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 LBF 文件头、信息头和度量记录的显式序列化与反序列化，
 *          不依赖编译器对齐；同时实现 LBF 格式探测和格式对象注册。
 */
#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#ifdef ENABLE_LITEBITFILE
#include "LiteBitFile.h"
//=============================================================================
// FileHeader 显式序列化/反序列化 — 不依赖编译器对齐
//=============================================================================
/** * @brief 序列化 LBF 文件头到字节缓冲区 * @param hdr 文件头结构体指针 * @param buf 目标字节缓冲区 * @return 写入的字节数（固定为 LBF_FILEHEADER_SERIALIZED_SIZE） */
LT_UINT32 LBF_FileHeader_Serialize(const LiteBitFileHEADER *hdr, LT_BYTE *buf) {
    buf[0] = (LT_BYTE)hdr->lbfTag[0];
    buf[1] = (LT_BYTE)hdr->lbfTag[1];
    buf[2] = (LT_BYTE)hdr->lbfTag[2];
    buf[3] = hdr->lbfVersion;
    return LBF_FILEHEADER_SERIALIZED_SIZE;
}
/** * @brief 从字节缓冲区反序列化 LBF 文件头 * @param hdr 目标文件头结构体指针 * @param buf 源字节缓冲区 */
void LBF_FileHeader_Deserialize(LiteBitFileHEADER *hdr, const LT_BYTE *buf) {
    hdr->lbfTag[0] = (char)buf[0];
    hdr->lbfTag[1] = (char)buf[1];
    hdr->lbfTag[2] = (char)buf[2];
    hdr->lbfVersion = buf[3];
}
//=============================================================================
// InfoHeader 显式序列化/反序列化 — 不依赖编译器对齐
//=============================================================================
/** * @brief 序列化 LBF 信息头到字节缓冲区 * @param hdr 信息头结构体指针 * @param buf 目标字节缓冲区 * @return 写入的字节数（固定为 LBF_INFOHEADER_SERIALIZED_SIZE） */
LT_UINT32 LBF_InfoHeader_Serialize(const LITEBITINFOHEADER *hdr, LT_BYTE *buf) {
    LT_BYTE *p = buf;
    int i;
    LiteTypeSerDes_WriteU32(p, hdr->ltiSize);
    p += 4;
    LiteTypeSerDes_WriteU32(p, hdr->ltiCount);
    p += 4;
    LiteTypeSerDes_WriteI16(p, hdr->ltiBitCount);
    p += 2;
    LiteTypeSerDes_WriteI16(p, hdr->ltiCompression);
    p += 2;
    LiteTypeSerDes_WriteI16(p, hdr->ltiMaxWidth);
    p += 2;
    LiteTypeSerDes_WriteI16(p, hdr->ltiMaxHeight);
    p += 2;
    LiteTypeSerDes_WriteU32(p, hdr->ltiOffSectionBlocks);
    p += 4;
    LiteTypeSerDes_WriteU32(p, hdr->ltiReserved);
    p += 4;
    LiteTypeSerDes_WriteU32(p, hdr->ltiOffLiteBits);
    p += 4;
    for (i = 0; i < UNICODE_SECTION_NUM; i++) {
        LiteTypeSerDes_WriteU32(p, hdr->ltiSectionOff.ltSectionOff[i]);
        p += 4;
    }
    return LBF_INFOHEADER_SERIALIZED_SIZE;
}
/** * @brief 从字节缓冲区反序列化 LBF 信息头 * @param hdr 目标信息头结构体指针 * @param buf 源字节缓冲区 * @return 读取的字节数（固定为 LBF_INFOHEADER_SERIALIZED_SIZE） */
LT_UINT32 LBF_InfoHeader_Deserialize(LITEBITINFOHEADER *hdr, const LT_BYTE *buf) {
    const LT_BYTE *p = buf;
    int i;
    hdr->ltiSize            = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiCount           = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiBitCount        = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiCompression     = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiMaxWidth        = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiMaxHeight       = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiOffSectionBlocks = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiReserved         = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiOffLiteBits      = LiteTypeSerDes_ReadU32(p);
    p += 4;
    for (i = 0; i < UNICODE_SECTION_NUM; i++) {
        hdr->ltiSectionOff.ltSectionOff[i] = LiteTypeSerDes_ReadU32(p);
        p += 4;
    }
    return LBF_INFOHEADER_SERIALIZED_SIZE;
}
//=============================================================================
// Metric 度量记录序列化/反序列化
//=============================================================================
/** * @brief 序列化 LBF 度量记录到字节缓冲区 * @param metric 度量记录结构体指针 * @param buf 目标字节缓冲区 * @return 写入的字节数（固定为 LBF_METRIC_REC_SIZE） */
LT_UINT32 LBF_Metric_Serialize(const LBF_MetricRec *metric, LT_BYTE *buf) {
    buf[0] = (LT_BYTE)metric->width;
    buf[1] = (LT_BYTE)metric->height;
    buf[2] = (LT_BYTE)metric->xoffset;
    buf[3] = (LT_BYTE)metric->yoffset;
    buf[4] = (LT_BYTE)metric->advance;
    return LBF_METRIC_REC_SIZE;
}
/** * @brief 从字节缓冲区反序列化 LBF 度量记录 * @param metric 目标度量记录结构体指针 * @param buf 源字节缓冲区 */
void LBF_Metric_Deserialize(LBF_MetricRec *metric, const LT_BYTE *buf) {
    metric->width   = (LBF_Width)((LT_INT8)buf[0]);
    metric->height  = (LBF_Height)((LT_INT8)buf[1]);
    metric->xoffset = (LBF_XOffset)((LT_INT8)buf[2]);
    metric->yoffset = (LBF_YOffset)((LT_INT8)buf[3]);
    metric->advance = (LBF_Advance)((LT_INT8)buf[4]);
}
//=============================================================================
// 格式探测与注册
//=============================================================================
/** * @brief 探测流是否为 LBF 格式 * @param stream 输入流 * @return LT_TRUE 表示匹配 LBF 格式（Tag="lbf"），否则返回 LT_FALSE */
LT_BOOL LiteBitFile_Probe(LT_Stream stream) {
    LT_BYTE buf[LBF_FILEHEADER_SERIALIZED_SIZE];
    LiteType_Stream_Seek(stream, 0);
    if (LiteType_Stream_Read(stream, buf, LBF_FILEHEADER_SERIALIZED_SIZE) == LBF_FILEHEADER_SERIALIZED_SIZE) {
        LT_DIAG_LOG("LBF Probe: tag='%c%c%c%c' ver=%u", buf[0], buf[1], buf[2], buf[3], buf[4]);
        if (buf[0] == 'l' && buf[1] == 'b' && buf[2] == 'f') {
            LT_DIAG_LOG("LBF Probe: matched 'lbf'");
            return LT_TRUE;
        }
        LT_DIAG_LOG("LBF Probe: tag mismatch");
    }
    else {
        LT_DIAG_LOG("LBF Probe: read failed or incomplete");
    }
    return LT_FALSE;
}
/** * @brief 创建 LBF 格式对象并注册到库 * @param library 库实例 * @return 新创建的 LT_Format 对象，失败返回 NULL */
LT_Format LiteBitFile_Format_New(LT_Library library) {
    LT_Format format = (LT_Format)LiteType_Malloc(library->ltMem,sizeof(LT_FormatRec));
    if (format) {
        format->next        = 0;
        format->tag[0]      = 'l';
        format->tag[1]      = 'b';
        format->tag[2]      = 'f';
        format->probe       = LiteBitFile_Probe;
        format->decodernew  = LiteBitFile_Decoder_New;
#ifdef ENABLE_ENCODER
        format->encodernew  = LiteBitFile_Encoder_New;
#endif
    }
    return format;
}
#endif
