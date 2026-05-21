/**
 * @brief LiteVec 文件序列化/反序列化与格式注册实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 本文件实现了 LVF 文件格式的基础操作，包括：
 *          - 文件头、信息头、度量记录、点、轮廓的序列化与反序列化
 *          - Tags 压缩辅助函数（打包/解包/大小计算）
 *          - LVF 格式探测与格式对象注册
 *          所有序列化操作采用显式字节读写，不依赖编译器对齐。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#ifdef ENABLE_LITEVECTORFILE
#include "LiteVecFile.h"
//=============================================================================
// Tags 压缩辅助函数
//=============================================================================
/**
 * @brief 将 4 个 2bit tag 打包到 1 个字节中
 * @param tag0 第 0 个 tag（低 2 位）
 * @param tag1 第 1 个 tag
 * @param tag2 第 2 个 tag
 * @param tag3 第 3 个 tag（高 2 位）
 * @return 打包后的字节
 */
LT_BYTE LVF_PackTags(LT_BYTE tag0, LT_BYTE tag1, LT_BYTE tag2, LT_BYTE tag3) {
    return ((tag0 & LVF_TAG_MASK) << 6) |           ((tag1 & LVF_TAG_MASK) << 4) |           ((tag2 & LVF_TAG_MASK) << 2) |           (tag3 & LVF_TAG_MASK);

}

/**
 * @brief 从打包字节中解包指定索引的 tag
 * @param packed 打包后的字节
 * @param index tag 索引（0~3）
 * @return 解包后的 tag 值
 */
LT_BYTE LVF_UnpackTag(LT_BYTE packed, int index) {
    int shift = 6 - (index * 2);
    return (packed >> shift) & LVF_TAG_MASK;

}

/**
 * @brief 计算 n_points 个 tag 打包后所需的字节数
 * @param n_points 点数
 * @return 打包后的字节数
 */
LT_UINT32 LVF_GetPackedTagsSize(LT_UINT16 n_points) {
    return (n_points + LVF_TAGS_PER_BYTE - 1) / LVF_TAGS_PER_BYTE;

}
//=============================================================================
// 序列化/反序列化 — 显式字节操作
//=============================================================================
/**
 * @brief 序列化 LVF 文件头到字节缓冲区
 * @param hdr 文件头结构体指针
 * @param buf 目标字节缓冲区
 * @return 写入的字节数（固定为 LVF_FILEHEADER_SERIALIZED_SIZE）
 */
LT_UINT32 LVF_FileHeader_Serialize(const LiteVecFileHEADER *hdr, LT_BYTE *buf) {
    buf[0] = (LT_BYTE)hdr->lvfTag[0];
    buf[1] = (LT_BYTE)hdr->lvfTag[1];
    buf[2] = (LT_BYTE)hdr->lvfTag[2];
    buf[3] = hdr->lvfVersion;
    return LVF_FILEHEADER_SERIALIZED_SIZE;

}

/**
 * @brief 从字节缓冲区反序列化 LVF 文件头
 * @param hdr 目标文件头结构体指针
 * @param buf 源字节缓冲区
 */
void LVF_FileHeader_Deserialize(LiteVecFileHEADER *hdr, const LT_BYTE *buf) {
    hdr->lvfTag[0] = (char)buf[0];
    hdr->lvfTag[1] = (char)buf[1];
    hdr->lvfTag[2] = (char)buf[2];
    hdr->lvfVersion = buf[3];

}

/**
 * @brief 序列化 LVF 信息头到字节缓冲区
 * @param hdr 信息头结构体指针
 * @param buf 目标字节缓冲区
 * @return 写入的字节数
 */
LT_UINT32 LVF_InfoHeader_Serialize(const LiteVecINFOHEADER *hdr, LT_BYTE *buf) {
    LT_BYTE *p = buf;
    LiteTypeSerDes_WriteU32(p, hdr->ltiSize);
    p += 4;
    LiteTypeSerDes_WriteU32(p, hdr->ltiCount);
    p += 4;
    LiteTypeSerDes_WriteI16(p, hdr->ltiMaxPoints);
    p += 2;
    LiteTypeSerDes_WriteI16(p, hdr->ltiMaxContours);
    p += 2;
    LiteTypeSerDes_WriteI16(p, hdr->ltiMaxWidth);
    p += 2;
    LiteTypeSerDes_WriteI16(p, hdr->ltiFontHeight);
    p += 2;
    LiteTypeSerDes_WriteU32(p, hdr->ltiOffSectionBlocks);
    p += 4;
    LiteTypeSerDes_WriteU32(p, hdr->ltiReserved);
    p += 4;
    LiteTypeSerDes_WriteU32(p, hdr->ltiOffLiteBits);
    p += 4;
    {
        int i;
        for (i = 0; i < UNICODE_SECTION_NUM; i++) {
            LiteTypeSerDes_WriteU32(p, hdr->ltiSectionOff.ltSectionOff[i]);
            p += 4;
        }
    }
    return (LT_UINT32)(p - buf);

}

/**
 * @brief 从字节缓冲区反序列化 LVF 信息头
 * @param hdr 目标信息头结构体指针
 * @param buf 源字节缓冲区
 * @return 读取的字节数
 */
LT_UINT32 LVF_InfoHeader_Deserialize(LiteVecINFOHEADER *hdr, const LT_BYTE *buf) {
    const LT_BYTE *p = buf;
    hdr->ltiSize             = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiCount            = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiMaxPoints        = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiMaxContours      = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiMaxWidth         = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiFontHeight       = LiteTypeSerDes_ReadI16(p);
    p += 2;
    hdr->ltiOffSectionBlocks = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiReserved         = LiteTypeSerDes_ReadU32(p);
    p += 4;
    hdr->ltiOffLiteBits      = LiteTypeSerDes_ReadU32(p);
    p += 4;
    {
        int i;
        for (i = 0; i < UNICODE_SECTION_NUM; i++) {
            hdr->ltiSectionOff.ltSectionOff[i] = LiteTypeSerDes_ReadU32(p);
            p += 4;
        }
    }
    return (LT_UINT32)(p - buf);

}

/**
 * @brief 序列化 LVF 度量记录到字节缓冲区
 * @param metric 度量记录结构体指针
 * @param buf 目标字节缓冲区
 * @return 写入的字节数（固定为 LVF_METRIC_REC_SIZE）
 */
LT_UINT32 LVF_Metric_Serialize(const LVF_MetricRec *metric, LT_BYTE *buf) {
    buf[0] = (LT_BYTE)metric->width;
    buf[1] = (LT_BYTE)metric->height;
    buf[2] = (LT_BYTE)metric->xoffset;
    buf[3] = (LT_BYTE)metric->yoffset;
    buf[4] = (LT_BYTE)metric->advance;
    return LVF_METRIC_REC_SIZE;

}

/**
 * @brief 从字节缓冲区反序列化 LVF 度量记录
 * @param metric 目标度量记录结构体指针
 * @param buf 源字节缓冲区
 */
void LVF_Metric_Deserialize(LVF_MetricRec *metric, const LT_BYTE *buf) {
    metric->width   = (LVF_Width)((LT_INT8)buf[0]);
    metric->height  = (LVF_Height)((LT_INT8)buf[1]);
    metric->xoffset = (LVF_XOffset)((LT_INT8)buf[2]);
    metric->yoffset = (LVF_YOffset)((LT_INT8)buf[3]);
    metric->advance = (LVF_Advance)((LT_INT8)buf[4]);

}

/**
 * @brief 序列化 LVF 点到字节缓冲区
 * @param pt 点结构体指针
 * @param buf 目标字节缓冲区
 * @return 写入的字节数（固定为 LVF_POINT_SERIALIZED_SIZE）
 */
LT_UINT32 LVF_Point_Serialize(LVF_Point pt, LT_BYTE *buf) {
    buf[0] = pt->x;
    buf[1] = pt->y;
    return LVF_POINT_SERIALIZED_SIZE;

}

/**
 * @brief 从字节缓冲区反序列化 LVF 点
 * @param pt 目标点结构体指针
 * @param buf 源字节缓冲区
 */
void LVF_Point_Deserialize(LVF_Point pt, const LT_BYTE *buf) {
    pt->x = buf[0];
    pt->y = buf[1];

}

/**
 * @brief 序列化 LVF 轮廓到字节缓冲区
 *
 * 序列化顺序：n_contours(2B) → n_points(2B) → contours(n_contours B) → points(n_points×2B) → tags(压缩)
 *
 * @param outline 轮廓结构体指针
 * @param buf 目标字节缓冲区
 * @return 写入的总字节数
 */
LT_UINT32 LVF_Outline_Serialize(LVF_Outline outline, LT_BYTE *buf) {
    LT_BYTE *p = buf;
    int i;
    LiteTypeSerDes_WriteU16(p, outline->n_contours);
    p += 2;
    LiteTypeSerDes_WriteU16(p, outline->n_points);
    p += 2;
    // contours
    for (i = 0; i < outline->n_contours; i++) {
        *p = outline->contours[i];
        p++;
    }
    // points
    for (i = 0; i < outline->n_points; i++) {
        p += LVF_Point_Serialize(&outline->points[i], p);
    }
    // tags - 压缩存储（每4个2bit tag打包成1字节）
    for (i = 0; i < outline->n_points; i += LVF_TAGS_PER_BYTE) {
        LT_BYTE tag0 = (i < outline->n_points) ? outline->tags[i] : 0;
        LT_BYTE tag1 = (i + 1 < outline->n_points) ? outline->tags[i + 1] : 0;
        LT_BYTE tag2 = (i + 2 < outline->n_points) ? outline->tags[i + 2] : 0;
        LT_BYTE tag3 = (i + 3 < outline->n_points) ? outline->tags[i + 3] : 0;
        *p = LVF_PackTags(tag0, tag1, tag2, tag3);
        p++;
    }
    return (LT_UINT32)(p - buf);

}

/**
 * @brief 从字节缓冲区反序列化 LVF 轮廓
 * @param outline 目标轮廓结构体指针
 * @param buf 源字节缓冲区
 * @param bufSize 缓冲区大小
 * @return 读取的字节数，失败返回 0
 */
LT_UINT32 LVF_Outline_Deserialize(LVF_Outline outline, const LT_BYTE *buf, LT_UINT32 bufSize) {
    const LT_BYTE *p = buf;
    const LT_BYTE *end = buf + bufSize;
    LT_UINT16 n_contours, n_points;
    int i;
    if (p + 4 > end) return 0;
    n_contours = LiteTypeSerDes_ReadU16(p);
    p += 2;
    n_points   = LiteTypeSerDes_ReadU16(p);
    p += 2;
    // 计算需要的大小
    LT_UINT32 tags_size = LVF_GetPackedTagsSize(n_points);
    if (p + n_contours + n_points * 2 + tags_size > end) return 0;
    outline->n_contours = n_contours;
    outline->n_points   = n_points;
    // contours
    for (i = 0; i < n_contours; i++) {
        outline->contours[i] = *p;
        p++;
    }
    // points
    for (i = 0; i < n_points; i++) {
        LVF_Point_Deserialize(&outline->points[i], p);
        p += LVF_POINT_SERIALIZED_SIZE;
    }
    // tags - 解压缩
    for (i = 0; i < n_points; i += LVF_TAGS_PER_BYTE) {
        LT_BYTE packed = *p;
        p++;
        if (i < n_points) outline->tags[i] = LVF_UnpackTag(packed, 0);
        if (i + 1 < n_points) outline->tags[i + 1] = LVF_UnpackTag(packed, 1);
        if (i + 2 < n_points) outline->tags[i + 2] = LVF_UnpackTag(packed, 2);
        if (i + 3 < n_points) outline->tags[i + 3] = LVF_UnpackTag(packed, 3);
    }
    return (LT_UINT32)(p - buf);

}
//=============================================================================
// 格式探测与注册
//=============================================================================
/**
 * @brief 探测流是否为 LVF 格式
 * @param stream 输入流
 * @return LT_TRUE 表示匹配 LVF 格式（Tag="lvf"），否则返回 LT_FALSE
 */
LT_BOOL LiteVecFile_Probe(LT_Stream stream) {
    LT_BYTE buf[LVF_FILEHEADER_SERIALIZED_SIZE];
    LiteVecFileHEADER fileHeader;
    LiteType_Stream_Seek(stream, 0);
    if (LiteType_Stream_Read(stream, buf, LVF_FILEHEADER_SERIALIZED_SIZE) == LVF_FILEHEADER_SERIALIZED_SIZE) {
        LVF_FileHeader_Deserialize(&fileHeader, buf);
        LT_DIAG_LOG("LVF Probe: tag='%c%c%c' ver=%u", fileHeader.lvfTag[0], fileHeader.lvfTag[1], fileHeader.lvfTag[2], fileHeader.lvfVersion);
        if (fileHeader.lvfTag[0] == 'l' && fileHeader.lvfTag[1] == 'v' && fileHeader.lvfTag[2] == 'f') {
            LT_DIAG_LOG("LVF Probe: matched 'lvf'");
            return LT_TRUE;
        }
        LT_DIAG_LOG("LVF Probe: tag mismatch");
    }
    else {
        LT_DIAG_LOG("LVF Probe: read failed or incomplete");
    }
    return LT_FALSE;

}

/**
 * @brief 创建 LVF 格式对象并注册到库
 * @param library 库实例
 * @return 新创建的 LT_Format 对象，失败返回 NULL
 */
LT_Format LiteVecFile_Format_New(LT_Library library) {
    LT_Format format = (LT_Format)LiteType_Malloc(library->ltMem, sizeof(LT_FormatRec));
    if (format) {
        format->next       = 0;
        format->tag[0]     = 'l';
        format->tag[1]     = 'v';
        format->tag[2]     = 'f';
        format->probe      = LiteVecFile_Probe;
        format->decodernew  = LiteVecFile_Decoder_New;
#ifdef ENABLE_ENCODER
        format->encodernew  = LiteVecFile_Encoder_New;
#endif
    }
    return format;

}
#endif
