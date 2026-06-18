/**
 * @brief LiteType 矢量轮廓（LVF）通用操作实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 本文件实现了 LiteVec 轮廓（LVF_Outline）的创建、克隆、销毁、序列化数据获取、
 *          大小计算，以及与 LT_Outline 之间的归一化/反归一化转换功能。
 *          所有轮廓坐标均以 8-bit 定点格式存储，参考高度为 LVF_REF_HEIGHT。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteVecFile.h"
#include <string.h>

#ifdef ENABLE_LITEVECTORFILE

//=============================================================================
// 轮廓（LVF_Outline）基础操作
//=============================================================================

//-----------------------------------------------------------------------------
// 坐标范围限制（保持原有范围以保持兼容性）
//-----------------------------------------------------------------------------
#define COORD_MIN (-128)
#define COORD_MAX 127

/**
 * @brief 创建新的 LVF 轮廓对象
 * @param library    库句柄
 * @param n_contours 轮廓数
 * @param n_points   总点数
 * @return 成功返回轮廓指针，失败返回 NULL
 */
LVF_Outline LiteVec_Outline_New(LTHANDLE library, LT_UINT16 n_contours, LT_UINT16 n_points)
{
    LT_Library ltLib = (LT_Library)library;

    /* 计算各数据区大小 */
    LT_UINT32 nContoursSize = n_contours * sizeof(LT_BYTE);
    LT_UINT32 nPointsSize   = n_points * sizeof(LVF_PointRec);
    LT_UINT32 nTagsSize     = n_points * sizeof(LT_BYTE);

    /* 计算各数据区在内存块中的偏移量 */
    LT_UINT32 nContoursOff  = sizeof(LVF_OutlineRec);
    LT_UINT32 nPointsOff    = LT_ALIGN_UP(nContoursOff + nContoursSize, sizeof(LVF_Pos));
    LT_UINT32 nTagsOff      = nPointsOff + nPointsSize;
    LT_UINT32 nSize         = nTagsOff + nTagsSize;

    /* 分配连续内存块，内部包含头部、轮廓、点坐标和标签 */
    LVF_Outline outline = (LVF_Outline)LiteType_Malloc(ltLib->ltMem, nSize);
    if (outline)
    {
        LT_BYTE *pBase = (LT_BYTE *)outline;

        /* 填充头部信息 */
        outline->n_contours = n_contours;
        outline->n_points   = n_points;

        /* 设置各数据区指针（指向同一内存块内的偏移位置） */
        outline->contours   = pBase + nContoursOff;
        outline->points     = (LVF_Point)(pBase + nPointsOff);
        outline->tags       = pBase + nTagsOff;
    }
    return outline;
}

/**
 * @brief 克隆 LVF 轮廓对象
 * @param library 库句柄
 * @param source  源轮廓
 * @return 成功返回克隆后的轮廓指针，失败返回 NULL
 */
LVF_Outline LiteVec_Outline_Clone(LTHANDLE library, LVF_Outline source)
{
    /* 创建相同大小的新轮廓 */
    LVF_Outline outline = LiteVec_Outline_New(library, source->n_contours, source->n_points);
    if (outline)
    {
        /* 逐区拷贝数据：轮廓端点、点坐标、标签 */
        LiteType_Memcpy_Sys(outline->contours, source->contours, source->n_contours * sizeof(LT_BYTE));
        LiteType_Memcpy_Sys(outline->points,   source->points,   source->n_points * sizeof(LVF_PointRec));
        LiteType_Memcpy_Sys(outline->tags,     source->tags,     source->n_points * sizeof(LT_BYTE));
    }
    return outline;
}

//=============================================================================
// 轮廓序列化辅助接口
//=============================================================================

/**
 * @brief 获取轮廓数据区起始指针
 * @details 返回 LVF_OutlineRec 头部之后的数据起始位置，用于显式序列化。
 * @param outline 轮廓对象
 * @return 数据区指针（即 contours 字段）
 */
LT_BYTE* LiteVec_Outline_GetData(LVF_Outline outline)
{
    return outline->contours;
}

/**
 * @brief 计算轮廓序列化后的数据区大小
 * @details 返回不含 LVF_OutlineRec 头部的紧凑数据区大小。
 *          序列化格式：n_contours(2B) + n_points(2B) + contours + points + packed_tags
 * @param n_contours 轮廓数
 * @param n_points   总点数
 * @return 数据区总字节数
 */
LT_UINT32 LiteVec_Outline_GetSizeEx(LT_UINT16 n_contours, LT_UINT16 n_points)
{
    LT_UINT32 tags_size = LVF_GetPackedTagsSize(n_points);
    return (sizeof(LT_UINT16) + sizeof(LT_UINT16) +
            n_contours * sizeof(LT_BYTE) +
            n_points * sizeof(LVF_PointRec) +
            tags_size);
}

/**
 * @brief 销毁 LVF 轮廓对象
 * @param library 库句柄
 * @param outline 待销毁的轮廓对象
 */
void LiteVec_Outline_Done(LTHANDLE library, LVF_Outline outline)
{
    LT_Library ltLib = (LT_Library)library;
    LiteType_Free(ltLib->ltMem, outline);
}

//=============================================================================
// 轮廓归一化与反归一化
//=============================================================================

/**
 * @brief 将 LT_Outline 归一化为 LVF_Outline
 * @details 将 FreeType 风格的 26.6 定点格式轮廓归一化为 LVF 8-bit 定点格式。
 *          坐标从源字体高度（fromHeight）缩放到参考高度（LVF_REF_HEIGHT），
 *          并钳制到 [-128, 127] 范围内。
 * @param library    库句柄
 * @param source     源轮廓（26.6 定点格式，at fromHeight）
 * @param fromHeight 源轮廓的字体高度（像素26.6 定点格式）
 * @param outOutline 输出轮廓（由调用者提供存储空间）
 * @param outMetric  输出归一化后的度量信息（可为 NULL）
 * @return 0 成功，-1 失败
 */
int LiteVec_Outline_NewByLT(LTHANDLE library, LT_Outline source, LT_INT16 fromHeight,
                               LVF_Outline outOutline, LVF_MetricRec *outMetric)
{
    if (!outOutline || !source || fromHeight <= 0) {
        return -1;
    }

    int i;
    LT_INT16 raw;
    LT_INT32 fromHeight26_6 = (LT_INT32)fromHeight;
    LT_INT32 toHeight26_6 = (LT_INT32)LVF_REF_HEIGHT << 6;

    /* 拷贝轮廓数与点数 */
    outOutline->n_contours = source->n_contours;
    outOutline->n_points = source->n_points;

    /* 拷贝轮廓端点标志 */
    for (i = 0; i < source->n_contours; i++)
    {
        outOutline->contours[i] = (LT_BYTE)source->contours[i];
    }

    /* 逐点缩放坐标并拷贝标签（向上取整） */
    for (i = 0; i < source->n_points; i++)
    {
        /* 缩放 X 坐标：fromHeight -> LVF_REF_HEIGHT，并钳制范围 */
        raw = (LT_INT16)(LT_ScaleOutlinePoint(source->points[i].x, toHeight26_6, fromHeight26_6) >> 6);
        if (raw > COORD_MAX) raw = COORD_MAX;
        if (raw < COORD_MIN) raw = COORD_MIN;
        outOutline->points[i].x = (LVF_Pos)raw;

        /* 缩放 Y 坐标：fromHeight -> LVF_REF_HEIGHT，并钳制范围 */
        raw = (LT_INT16)(LT_ScaleOutlinePoint(source->points[i].y, toHeight26_6, fromHeight26_6) >> 6);
        if (raw > COORD_MAX) raw = COORD_MAX;
        if (raw < COORD_MIN) raw = COORD_MIN;
        outOutline->points[i].y = (LVF_Pos)raw;

        /* 直接拷贝标签（无需缩放） */
        outOutline->tags[i] = source->tags[i];
    }

    /* 若提供了度量输出，则缩放度量信息（向上取整） */
    if (outMetric)
    {
        outMetric->width   = (LVF_Width)  (LT_ScaleMetricValue(source->width,   toHeight26_6, fromHeight26_6) >> 6);
        outMetric->height  = (LVF_Height) (LT_ScaleMetricValue(source->height,  toHeight26_6, fromHeight26_6) >> 6);
        outMetric->xoffset = (LVF_XOffset)(LT_ScaleMetricValue(source->xoffset, toHeight26_6, fromHeight26_6) >> 6);
        outMetric->yoffset = (LVF_YOffset)(LT_ScaleMetricValue(source->yoffset, toHeight26_6, fromHeight26_6) >> 6);
        outMetric->advance = (LVF_Advance)(LT_ScaleMetricValue(source->advance, toHeight26_6, fromHeight26_6) >> 6);
    }
    return 0;
}

/**
 * @brief 将 LVF_Outline 反归一化为 LT_Outline
 * @details 将 LVF 8-bit 定点格式轮廓还原为 FreeType 风格的 26.6 定点格式。
 *          坐标从参考高度（LVF_REF_HEIGHT）缩放到目标字体高度（toFontSize）。
 *          度量字段（width/height/xoffset/yoffset/advance/fontheight）输出为 26.6 定点格式。
 * @param library    库句柄
 * @param source     源轮廓（8-bit 归一化值，at LVF_REF_HEIGHT）
 * @param toFontSize 目标字体高度（像素）
 * @param outOutline 输出轮廓（26.6 定点格式，由调用者提供存储空间）
 * @param inMetric   输入度量信息（像素格式）
 * @return 0 成功，-1 失败
 */
int LiteType_Outline_NewByLVF(LTHANDLE library, LVF_Outline source, LT_INT16 toFontSize,
                                 LT_Outline outOutline, LT_Metric inMetric)
{
    if (!outOutline || !source) {
        return -1;
    }

    int i;
    outOutline->n_contours = source->n_contours;
    outOutline->n_points = source->n_points;

    /* 拷贝轮廓端点标志 */
    for (i = 0; i < source->n_contours; i++)
    {
        outOutline->contours[i] = source->contours[i];
    }

    /* 逐点缩放坐标并拷贝标签（向上取整） */
    for (i = 0; i < source->n_points; i++)
    {
        /* 缩放 X 坐标：LVF_REF_HEIGHT -> toFontSize（向上取整） */
        outOutline->points[i].x = LT_ScaleOutlinePoint(
            (LT_Pos)((LT_INT16)(source->points[i].x << 6)),
            toFontSize, LVF_REF_HEIGHT);
        /* 缩放 Y 坐标：LVF_REF_HEIGHT -> toFontSize（向上取整） */
        outOutline->points[i].y = LT_ScaleOutlinePoint(
            (LT_Pos)((LT_INT16)(source->points[i].y << 6)),
            toFontSize, LVF_REF_HEIGHT);
        outOutline->tags[i] = source->tags[i];
    }

    /* 若提供了度量信息，则拷贝并设置字体高度 */
    if (inMetric) {
        outOutline->width   = (LT_UINT16)((LT_UINT32)inMetric->width << 6);
        outOutline->height  = (LT_UINT16)((LT_UINT32)inMetric->height << 6);
        outOutline->xoffset = (LT_INT16)((LT_INT32)inMetric->xoffset << 6);
        outOutline->yoffset = (LT_INT16)((LT_INT32)inMetric->yoffset << 6);
        outOutline->advance = (LT_INT16)((LT_INT32)inMetric->advance << 6);
        outOutline->fontheight = (LT_INT16)((LT_INT32)toFontSize << 6);
    }
    return 0;
}

#endif
