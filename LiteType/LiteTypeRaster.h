/**
 * @brief 向量轮廓光栅化头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义向量轮廓光栅化（Rasterization）的数据结构和函数接口。
 *          将 GVF 向量轮廓数据转换为位图（Bitmap），
 *          支持 1bit 和 8bit 位深的光栅化输出。
 *          本文件基于 FreeType 光栅化接口实现。
 *          本文件基于 FreeType 光栅化算法实现，保留 FreeType 风格注释作为历史标记。
 */
#ifndef LITETYPERASTER_H_
#define LITETYPERASTER_H_
#include "LiteType.h"

#define DEFAULT_POOL_SIZE   (16384)     // 默认内存池大小

/**
 * @brief 轴对齐包围盒
 */
typedef struct LT_BBox_
{
    LT_Pos  xMin, yMin;                 // 包围盒最小坐标
    LT_Pos  xMax, yMax;                 // 包围盒最大坐标
} LT_BBox;

#ifdef __cplusplus
  extern "C" {
#endif

#define LT_Vector   LT_PointRec         // 向量类型别名，等价于 LT_PointRec

/**
 * @brief 光栅化向量
 */
typedef struct _RST_Vector
{
    LT_INT32 x;                         // 向量 x 分量
    LT_INT32 y;                         // 向量 y 分量
} RST_Vector;

/**
 * @brief 轮廓 MoveTo 回调函数类型
 * @param to 目标点指针
 * @param user 用户自定义数据指针
 * @return 错误码，0 表示成功
 */
typedef int
(*LT_Outline_MoveToFunc)( const RST_Vector*  to,
                          void*             user );

#define LT_Outline_MoveTo_Func  LT_Outline_MoveToFunc

/**
 * @brief 轮廓 LineTo 回调函数类型
 * @param to 目标点指针
 * @param user 用户自定义数据指针
 * @return 错误码，0 表示成功
 */
typedef int
(*LT_Outline_LineToFunc)( const RST_Vector*  to,
                          void*             user );

#define LT_Outline_LineTo_Func  LT_Outline_LineToFunc

/**
 * @brief 轮廓 ConicTo 回调函数类型（二阶贝塞尔弧）
 * @param control 控制点指针
 * @param to 目标端点指针
 * @param user 用户自定义数据指针
 * @return 错误码，0 表示成功
 */
typedef int
(*LT_Outline_ConicToFunc)( const RST_Vector*  control,
                           const RST_Vector*  to,
                           void*             user );

#define LT_Outline_ConicTo_Func  LT_Outline_ConicToFunc

/**
 * @brief 轮廓 CubicTo 回调函数类型（三阶贝塞尔弧）
 * @param control1 第一个贝塞尔控制点指针
 * @param control2 第二个贝塞尔控制点指针
 * @param to 目标端点指针
 * @param user 用户自定义数据指针
 * @return 错误码，0 表示成功
 */
typedef int
(*LT_Outline_CubicToFunc)( const RST_Vector*  control1,
                           const RST_Vector*  control2,
                           const RST_Vector*  to,
                           void*             user );

#define LT_Outline_CubicTo_Func  LT_Outline_CubicToFunc

/**
 * @brief 轮廓分解回调函数集合
 * @param move_to MoveTo 回调函数指针
 * @param line_to LineTo 回调函数指针
 * @param conic_to ConicTo 回调函数指针（二阶贝塞尔弧）
 * @param cubic_to CubicTo 回调函数指针（三阶贝塞尔弧）
 * @param shift 坐标左移位数，变换公式：x' = (x << shift) - delta
 * @param delta 坐标偏移量，在移位之后应用，shift 和 delta 均为 0 时使用原始坐标
 */
typedef struct LT_Outline_Funcs_
{
    LT_Outline_MoveToFunc   move_to;    // MoveTo 回调函数指针
    LT_Outline_LineToFunc   line_to;    // LineTo 回调函数指针
    LT_Outline_ConicToFunc  conic_to;   // ConicTo 回调函数指针
    LT_Outline_CubicToFunc  cubic_to;   // CubicTo 回调函数指针

    LT_BYTE                 shift;      // 坐标左移位数
    LT_Pos                  delta;      // 坐标偏移量
} LT_Outline_Funcs;

/**
 * @brief 单行像素跨度，用于单色或抗锯齿位图渲染
 * @param x 跨度水平起始位置
 * @param len 跨度长度（像素数）
 * @param coverage 跨度颜色/覆盖率（0-255），仅用于抗锯齿渲染
 */
typedef struct LT_Span_
{
    LT_INT16           x;               // 跨度水平起始位置
    LT_UINT16  len;                     // 跨度长度（像素数）
    LT_BYTE   coverage;                 // 跨度颜色/覆盖率（0-255）

} LT_Span;

/**
 * @brief 抗锯齿渲染跨度回调函数类型
 * @param y 扫描线 y 坐标
 * @param count 当前扫描线上的跨度数量
 * @param spans 跨度数组指针
 * @param user 用户自定义数据指针
 */
typedef void
(*LT_SpanFunc)( int             y,
                int             count,
                const LT_Span*  spans,
                void*           user );

#define LT_Raster_Span_Func  LT_SpanFunc

/**
 * @brief 创建光栅化器实例
 * @param library 字体引擎库句柄
 * @param nPoolSize 内存池大小
 * @return 成功返回光栅化器句柄，失败返回 NULL
 */
extern LTHANDLE LiteType_Raster_New(LTHANDLE library, int nPoolSize);

/**
 * @brief 执行光栅化渲染
 * @param raster 光栅化器句柄
 * @param tobitmap 目标位图
 * @param fromoutline 源轮廓数据
 * @return 成功返回 0，失败返回错误码
 */
extern int      LiteType_Raster_Render(LTHANDLE raster, LT_Bitmap tobitmap, LT_Outline fromoutline);

/**
 * @brief 销毁光栅化器实例
 * @param raster 光栅化器句柄
 */
extern void     LiteType_Raster_Done(LTHANDLE raster);

#ifdef __cplusplus
  }
#endif
#endif
