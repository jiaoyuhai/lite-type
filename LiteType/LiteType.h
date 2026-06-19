/**
 * @brief LiteType 主公共 API 头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义 LiteType 字体引擎的所有公共类型、枚举、常量和 API 函数声明。
 *          包括位图（Bitmap）、轮廓（Outline）、加载器（Loader）、布局（Layout）
 *          和创建器（Creator）等核心模块的接口。
 *          所有外部使用者只需包含此头文件即可使用完整引擎功能。
 */
#ifndef LITETYPE_H_
#define LITETYPE_H_
#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

//=============================================================================
// 特性开关宏 — 通过 LiteTypeConfig.h 或构建系统控制
//=============================================================================
#include "LiteTypeConfig.h"
#include <stddef.h>

#ifdef LT_DIAG
#include <stdio.h>
#define LT_DIAG_LOG(fmt, ...) printf("[LT_DIAG] " fmt "\n", ##__VA_ARGS__)
#else
#define LT_DIAG_LOG(fmt, ...)
#endif

//=============================================================================
// 曲线点 Tag 标志 — 用于轮廓点类型标记
//=============================================================================
#define LT_CURVE_TAG( flag )  ( flag & 3 )  // 提取低 2 位作为 Tag

#define LT_CURVE_TAG_ON            1   // 点在曲线上（On）
#define LT_CURVE_TAG_CONIC         0   // 圆锥 Bezier 控制点（Conic）
#define LT_CURVE_TAG_CUBIC         2   // 三次 Bezier 控制点（Cubic）

//=============================================================================
// 布尔值与状态常量
//=============================================================================
#define LT_TRUE                    1
#define LT_FALSE                   0
#define LT_SUCCESS                 0
#define LT_FAILED                  1

//=============================================================================
// 度量默认值
//=============================================================================
#define LT_WIDTH_DEFAULT           0
#define LT_HEIGHT_DEFAULT          0
#define LT_XOFFSET_DEFAULT         0
#define LT_YOFFSET_DEFAULT         0
#define LT_ADVANCE_DEFAULT         0

//=============================================================================
// 数学辅助宏
//=============================================================================
/* LT_CEIL_DIV：向上取整除法（支持正负数；b=0 时返回 0 避免 UB）
 * 实现：ceil(a/b) = a/b（C 截断）+ (a%b != 0 && sign(a) == sign(b))
 * 注意：a 和 b 可能各被求值 2-3 次（用于 /、%、> 三个位置），
 *       因此要求 a/b 必须是"无副作用表达式"（变量或单次求值的算术表达式），
 *       不要传入 func()、*p++ 等有副作用的参数。 */
#define LT_CEIL_DIV(a, b)  ((b) == 0 ? 0 : ((a)/(b) + (((a)%(b))!=0 && ((a)>0)==((b)>0))))
#define LT_ALIGN_UP(size, align) (((size) + (align) - 1) & ~((align) - 1))  // 向上对齐

#define BITMAP8TO1_SWITCH_VALUE    0x10  // 8bit 位图转 1bit 的阈值

//=============================================================================
// 基础类型定义 — 跨平台统一类型别名
//=============================================================================
typedef void*           LTHANDLE;       // 通用句柄类型
typedef unsigned char   LT_BOOL;        // 布尔类型
typedef unsigned char   LT_BYTE;        // 无符号 8 位
typedef unsigned short  LT_UINT16;      // 无符号 16 位
typedef unsigned int    LT_UINT32;      // 无符号 32 位
typedef signed short    LT_INT16;       // 有符号 16 位
typedef signed int      LT_INT32;       // 有符号 32 位
typedef LT_INT16        LT_Pos;         // 坐标类型（26.6 定点格式）
typedef char            LT_CHAR;        // 字符类型
typedef signed char     LT_INT8;        // 有符号 8 位
typedef unsigned short  LT_WCHAR;       // 宽字符类型

/**
 * @brief 计算位图每行所需的紧凑字节数
 * @param width 像素宽度
 * @param bitcount 位深，仅支持项目当前使用的 1/8 bit 场景
 * @return 按字节向上取整后的 pitch，不做额外对齐
 */
static __inline LT_UINT16 LiteType_CalcPitch(LT_UINT16 width, LT_UINT16 bitcount)
{
    LT_UINT32 bitsPerRow = (LT_UINT32)width * (LT_UINT32)bitcount;
    return (LT_UINT16)((bitsPerRow + 7U) >> 3);
}

/**
 * @brief 计算位图缓冲区总字节数
 * @param width 像素宽度
 * @param height 像素高度
 * @param bitcount 位深
 * @return width/height/bitcount 对应的总字节数
 */
static __inline LT_UINT32 LiteType_CalcBitmapBufferSize(LT_UINT16 width, LT_UINT16 height, LT_UINT16 bitcount)
{
    return (LT_UINT32)LiteType_CalcPitch(width, bitcount) * (LT_UINT32)height;
}

/**
 * @brief 按比例缩放度量字段（向上取整）
 * @param raw   原始值（LT_INT16，像素）
 * @param nSize 目标尺寸（LT_INT32）
 * @param nRef  参考尺寸（LT_INT32）
 * @return 缩放后的 LT_INT16 结果
 * @note 公式：LT_CEIL_DIV((LT_INT32)raw * nSize, nRef)
 *       避免 C 整数除法的截断（round-down）导致窄字符缺像素。
 */
static __inline LT_INT16 LT_ScaleMetricValue(LT_INT16 raw, LT_INT32 nSize, LT_INT32 nRef)
{
    return (LT_INT16)LT_CEIL_DIV((LT_INT32)raw * nSize, nRef);
}

/**
 * @brief 按比例缩放 26.6 定点坐标（向上取整）
 * @param pos26_6 源 26.6 定点坐标（LT_Pos = LT_INT16）
 * @param nSize   目标尺寸（LT_INT32）
 * @param nRef    参考尺寸（LT_INT32）
 * @return 缩放后的 LT_Pos（26.6 定点）
 * @note 公式：LT_CEIL_DIV((LT_INT32)pos26_6 * nSize, nRef)
 *       适用于 LT_Outline 缩放：避免字形轮廓在缩放后被内缩导致变形。
 */
static __inline LT_Pos LT_ScaleOutlinePoint(LT_Pos pos26_6, LT_INT32 nSize, LT_INT32 nRef)
{
    return (LT_Pos)LT_CEIL_DIV((LT_INT32)pos26_6 * nSize, nRef);
}

/**
 * @brief 数据格式枚举 — 标识 LT_DataRec 中存储的数据类型
 */
typedef enum {
    LT_FORMAT_NONE,         // 无格式
    LT_FORMAT_BITMAP,       // 位图数据
    LT_FORMAT_OUTLINE,      // 轮廓数据
    LT_FORMAT_STREAM,       // 流数据
    LT_FORMAT_MAX
}LT_DataFormat;

/**
 * @brief 参数类型枚举 — 用于 SetParam 接口的参数标识
 */
typedef enum {
    LT_PARAM_NONE,          // 无参数
    LT_PARAM_CACHEITEM,     // 缓存条目数
#ifdef ENABLE_ENCODER
    LT_PARAM_BITCOUNT,      // GBF 位深
    LT_PARAM_COMPRESS,      // 是否启用压缩
#endif
    LT_PARAM_MAX
}LT_Param;

/**
 * @brief 通用数据记录 — 用于在编解码器之间传递数据
 */
typedef struct _LT_DataRec
{
    LT_UINT32       format;     // 数据格式（LT_DataFormat）
    LT_UINT32       length;     // 数据长度（字节数）
    void           *data;       // 数据缓冲区指针
} LT_DataRec, *LT_Data;

/**
 * @brief 字符度量记录 — 描述单个字符的尺寸和位置信息
 */
typedef struct _LT_MetricRec
{
    LT_INT16   width;           // 字形宽度（像素）
    LT_INT16   height;          // 字形高度（像素）
    LT_INT16   xoffset;         // 水平偏移（像素）
    LT_INT16   yoffset;         // 垂直偏移（像素）
    LT_INT16   advance;         // 步进宽度（像素）
} LT_MetricRec, *LT_Metric;

/**
 * @brief 位图记录 — 存储光栅化后的字形位图数据
 */
typedef struct _LT_BitmapRec
{
    LT_UINT16  width;           // 位图宽度（像素）
    LT_UINT16  height;          // 位图高度（像素）
    LT_INT16   xoffset;         // 水平偏移（像素）
    LT_INT16   yoffset;         // 垂直偏移（像素）
    LT_INT16   advance;         // 步进宽度（像素）
    LT_UINT16  pitch;           // 每行字节数
    LT_UINT16  bitcount;        // 位深（1 或 8）
    LT_INT16   fontheight;      // 字体高度（像素）
    LT_BYTE   *buffer;          // 位图数据缓冲区
    LT_UINT32  bufSize;         // 缓冲区大小（字节数）
} LT_BitmapRec, *LT_Bitmap;

/**
 * @brief 二维点记录 — 表示轮廓中的一个坐标点
 */
typedef struct _LT_PointRec
{
    LT_Pos x;                   // X 坐标（26.6 定点格式）
    LT_Pos y;                   // Y 坐标（26.6 定点格式）
} LT_PointRec, *LT_Point;

/**
 * @brief 轮廓记录 — 存储字形的向量轮廓数据
 */
typedef struct _LT_OutlineRec
{
    LT_UINT16       n_contours;     // 轮廓数
    LT_UINT16       n_points;       // 总点数
    LT_UINT16       width;          // 字形宽度（26.6 定点格式）
    LT_UINT16       height;         // 字形高度（26.6 定点格式）
    LT_INT16        xoffset;        // 水平偏移（26.6 定点格式）
    LT_INT16        yoffset;        // 垂直偏移（26.6 定点格式）
    LT_INT16        advance;        // 步进宽度（26.6 定点格式）
    LT_INT16        fontheight;     // 字体高度（26.6 定点格式）
    LT_Point        points;         // 点数组
    LT_BYTE*        tags;           // 点标志数组（On/Conic/Cubic）
    LT_INT16       *contours;       // 轮廓结束点索引数组
} LT_OutlineRec, *LT_Outline;



//=============================================================================
// Library API — 引擎初始化和销毁
//=============================================================================

/**
 * @brief 初始化 LiteType 引擎
 * @return 成功返回 Library 句柄，失败返回 NULL
 */
extern LTHANDLE     LiteType_Init(void);

/**
 * @brief 销毁 LiteType 引擎，释放所有资源
 * @param library Library 句柄
 */
extern void         LiteType_Done(LTHANDLE library);

//=============================================================================
// Bitmap API — 位图对象的创建、销毁和容量管理
//=============================================================================

/**
 * @brief 创建位图对象
 * @param library Library 句柄
 * @param nWidth 位图宽度（像素）
 * @param nHeight 位图高度（像素）
 * @param bitcount 位深（1 或 8）
 * @param pInitBuf 初始数据缓冲区（可为 NULL）
 * @return 成功返回位图指针，失败返回 NULL
 */
extern LT_Bitmap    LiteType_Bitmap_New(LTHANDLE library, LT_UINT16 nWidth, LT_UINT16 nHeight, LT_UINT16 bitcount, LT_BYTE *pInitBuf);

/**
 * @brief 销毁位图对象，释放缓冲区
 * @param library Library 句柄
 * @param bitmap 位图指针
 */
extern void         LiteType_Bitmap_Done(LTHANDLE library, LT_Bitmap bitmap);

/**
 * @brief 确保位图缓冲区能容纳指定尺寸的数据
 * @param library Library 句柄
 * @param bitmap 位图指针
 * @param nWidth 所需宽度
 * @param nHeight 所需高度
 * @param nBitCount 所需位深
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Bitmap_EnsureCapacity(LTHANDLE library, LT_Bitmap bitmap, LT_UINT16 nWidth, LT_UINT16 nHeight, LT_UINT16 nBitCount);

#ifdef ENABLE_LITEVECTORFILE
//=============================================================================
// Outline API — 轮廓对象的创建、克隆、变换和销毁
//=============================================================================

/**
 * @brief 创建轮廓对象
 * @param library Library 句柄
 * @param n_contours 轮廓数
 * @param n_points 总点数
 * @return 成功返回轮廓指针，失败返回 NULL
 */
extern LT_Outline   LiteType_Outline_New(LTHANDLE library, LT_UINT16 n_contours, LT_UINT16 n_points);

/**
 * @brief 克隆轮廓对象
 * @param library Library 句柄
 * @param source 源轮廓指针
 * @return 成功返回新轮廓指针，失败返回 NULL
 */
extern LT_Outline   LiteType_Outline_Clone(LTHANDLE library, LT_Outline source);

/**
 * @brief 移除轮廓中指定索引的轮廓
 * @param outline 轮廓指针
 * @param idx 要移除的轮廓索引
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Outline_Remove(LT_Outline outline, LT_INT32 idx);

/**
 * @brief 获取轮廓序列化后的数据大小
 * @param outline 轮廓指针
 * @return 序列化数据大小（字节数）
 */
extern LT_INT32     LiteType_Outline_GetSize(LT_Outline outline);

/**
 * @brief 对轮廓进行缩放变换
 * @param outline 目标轮廓指针
 * @param source 源轮廓指针
 * @param tosize 目标字体大小
 * @param fromsize 源字体大小
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Outline_Transform(LT_Outline outline, LT_Outline source, LT_INT16 tosize, LT_INT16 fromsize);

/**
 * @brief 销毁轮廓对象，释放所有资源
 * @param library Library 句柄
 * @param outline 轮廓指针
 */
extern void         LiteType_Outline_Done(LTHANDLE library, LT_Outline outline);
#endif

#ifdef ENABLE_ENCODER
//=============================================================================
// Creator API — 字体文件的创建和写入
//=============================================================================

/**
 * @brief 创建字体创建器
 * @param library Library 句柄
 * @param filepathname 输出文件路径
 * @return 成功返回 Creator 句柄，失败返回 NULL
 */
extern LTHANDLE     LiteType_Creator_New(LTHANDLE library, const LT_CHAR* filepathname);

/**
 * @brief 设置创建器参数
 * @param creator Creator 句柄
 * @param nParam 参数类型（LT_Param）
 * @param dwParam 参数值
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Creator_SetParam(LTHANDLE creator, LT_Param nParam, LT_UINT32 dwParam);

/**
 * @brief 从创建器中删除指定字符
 * @param creator Creator 句柄
 * @param nCode Unicode 编码
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Creator_DelChar(LTHANDLE creator, LT_UINT16 nCode);

/**
 * @brief 保存字符数据到创建器
 * @param creator Creator 句柄
 * @param nCode Unicode 编码
 * @param pData 字符数据
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Creator_SaveChar(LTHANDLE creator, LT_UINT16 nCode, LT_Data pData);

/**
 * @brief 刷新创建器，将所有数据写入文件
 * @param creator Creator 句柄
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Creator_Flush(LTHANDLE creator);

/**
 * @brief 销毁创建器，释放所有资源
 * @param creator Creator 句柄
 */
extern void         LiteType_Creator_Done(LTHANDLE creator);
#endif

//=============================================================================
// Loader API — 字体文件的加载和查询
//=============================================================================

/**
 * @brief 从文件路径创建字体加载器
 * @param library Library 句柄
 * @param filepathname 字体文件路径
 * @return 成功返回 Loader 句柄，失败返回 NULL
 */
extern LTHANDLE     LiteType_Loader_New(LTHANDLE library, const LT_CHAR* filepathname);

/**
 * @brief 从流对象创建字体加载器
 * @param library Library 句柄
 * @param stream 流句柄
 * @param size 数据大小
 * @return 成功返回 Loader 句柄，失败返回 NULL
 */
extern LTHANDLE     LiteType_Loader_New_Stream(LTHANDLE library, LTHANDLE stream, LT_INT32 size);

/**
 * @brief 从内存缓冲区创建字体加载器
 * @param library Library 句柄
 * @param pBuf 内存缓冲区指针
 * @param nBufSize 缓冲区大小
 * @return 成功返回 Loader 句柄，失败返回 NULL
 */
extern LTHANDLE     LiteType_Loader_New_Memory(LTHANDLE library, const void *pBuf, LT_INT32 nBufSize);

/**
 * @brief 获取加载器中包含的字符总数
 * @param loader Loader 句柄
 * @return 字符总数
 */
extern LT_UINT32    LiteType_Loader_GetCount(LTHANDLE loader);

/**
 * @brief 设置加载器参数
 * @param loader Loader 句柄
 * @param nParam 参数类型（LT_Param）
 * @param dwParam 参数值
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Loader_SetParam(LTHANDLE loader,  LT_Param nParam, LT_UINT32 dwParam);

/**
 * @brief 检查指定字符在指定字号下是否存在
 * @param loader Loader 句柄
 * @param nCode Unicode 编码
 * @param nSize 字号
 * @return LT_TRUE 存在，LT_FALSE 不存在
 */
extern LT_BOOL      LiteType_Loader_IsExist(LTHANDLE loader, LT_UINT16 nCode, LT_UINT16 nSize);

/**
 * @brief 销毁加载器，释放所有资源
 * @param loader Loader 句柄
 */
extern void         LiteType_Loader_Done(LTHANDLE loader);

//=============================================================================
// Layout API — 字形布局和渲染
//=============================================================================

/**
 * @brief 创建布局引擎
 * @param loader Loader 句柄
 * @param nSize 字体大小
 * @param nBitCount 位深（1 或 8）
 * @param bBold 是否启用粗体
 * @param bItalic 是否启用斜体
 * @return 成功返回 Layout 句柄，失败返回 NULL
 */
extern LTHANDLE     LiteType_Layout_New(LTHANDLE loader, LT_INT16 nSize, LT_INT16 nBitCount, LT_BOOL bBold, LT_BOOL bItalic);

/**
 * @brief 加载并渲染指定字符
 * @param layout Layout 句柄
 * @param nCode Unicode 编码
 * @param pBmp 输出位图指针
 * @return 0 成功，非 0 失败
 */
extern int          LiteType_Layout_LoadChar(LTHANDLE layout, LT_UINT16 nCode, LT_Bitmap *pBmp);

/**
 * @brief 获取指定字符的度量信息（不渲染字形）
 * @param layout Layout 句柄
 * @param nCode Unicode 编码
 * @param pMetric 输出度量结构体指针
 * @return 0 成功，非 0 失败（字符不存在或参数错误）
 * @note 此函数只查询度量信息，不加载字形数据，不占用位图缓冲区。
 *       返回的度量已按当前字号缩放，并包含 Bold/Italic 样式调整。
 */
extern int          LiteType_Layout_GetMetric(LTHANDLE layout, LT_UINT16 nCode, LT_Metric pMetric);

/**
 * @brief 销毁布局引擎，释放所有资源
 * @param layout Layout 句柄
 */
extern void         LiteType_Layout_Done(LTHANDLE layout);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif
