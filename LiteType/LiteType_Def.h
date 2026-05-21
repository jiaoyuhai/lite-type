/**
 * @brief LiteType 内部数据结构定义
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义引擎内部使用的所有数据结构，包括 Library、Loader、Layout、Creator、
 *          Format、Decoder、Encoder 等核心对象的内部布局。
 *          同时定义解码器/编码器的函数指针类型和调度层 API。
 *          此头文件仅供 LiteType 内部模块使用，外部使用者不应直接包含。
 */
#ifndef LITETYPE_DEF_H_
#define LITETYPE_DEF_H_
#include "LiteType.h"
#include "LiteTypeSystem.h"

#ifdef __cplusplus
extern "C" {
#endif

//=============================================================================
// 前向声明 — 内部类型指针
//=============================================================================
typedef struct _LT_FormatRec*   LT_Format;      // 格式处理器
typedef struct _LT_DecoderRec*  LT_Decoder;     // 解码器
typedef struct _LT_EncoderRec*  LT_Encoder;     // 编码器

//=============================================================================
// Library — 引擎实例，管理内存分配器和格式链表
//=============================================================================
typedef struct _LT_LibraryRec {
    LT_Memory       ltMem;              // 内存分配器
    LT_Format       ltFormatHeader;     // 格式链表头指针
} LT_LibraryRec, *LT_Library;

//=============================================================================
// Loader — 字体加载器，封装流和解码器
//=============================================================================
typedef struct _LT_LoaderRec {
    LT_Library      ltLibrary;          // 所属 Library
    LT_Memory       ltMem;              // 内存分配器
    LT_Stream       ltStream;           // 数据流
    LT_Decoder      ltDecoder;          // 解码器实例
} LT_LoaderRec, *LT_Loader;

//=============================================================================
// Layout — 布局引擎，管理字形渲染和样式处理
//=============================================================================
typedef struct _LT_LayoutRec {
    LT_Library      ltLibrary;          // 所属 Library
    LT_Memory       ltMem;              // 内存分配器
    LT_Stream       ltStream;           // 数据流
    LT_Decoder      ltDecoder;          // 解码器实例
    LT_Bitmap       ltBitmap;           // 输出位图
    LT_Bitmap       ltBitmap8;          // 8bit 中间位图（用于样式处理）
#ifdef ENABLE_LITEVECTORFILE
    LTHANDLE        ltRaster;           // 光栅化器句柄（向量字体使用）
#endif
    LT_UINT32       dwCode;             // 当前加载的字符编码
    LT_BYTE        *ltTmpBuf;           /**< @brief 临时缓冲区，供 Bold/Italic 处理使用 */
    LT_UINT32       nTmpBufLen;         /**< @brief 临时缓冲区大小（字节数）*/
    LT_INT16        nWidth;             // 当前字形宽度
    LT_INT16        nHeight;            // 当前字形高度
    LT_INT16        nSize;              // 字体大小
    LT_BYTE         nBitCount;          // 位深（1 或 8）
    LT_BOOL         bItalic;            // 是否启用斜体
    LT_BOOL         bBold;              // 是否启用粗体
    LT_INT16        nLastFontSize;      // 上次使用的字体大小（用于缓存判断）
} LT_LayoutRec, *LT_Layout;

#ifdef ENABLE_ENCODER
//=============================================================================
// Creator — 字体创建器，封装流和编码器
//=============================================================================
typedef struct _LT_CreatorRec {
    LT_Library      ltLibrary;          // 所属 Library
    LT_Memory       ltMem;              // 内存分配器
    LT_Stream       ltStream;           // 输出数据流
    LT_Encoder      ltEncoder;          // 编码器实例
} LT_CreatorRec, *LT_Creator;
#endif

//=============================================================================
// 解码器函数指针类型 — 每种字体格式需实现这些接口
//=============================================================================
typedef LT_BOOL     (*LT_PROBE)(LT_Stream stream);                              // 探测文件格式
typedef LT_Decoder  (*LT_DECODER_NEW)(LT_Loader loader, LT_Stream stream);      // 创建解码器
typedef int         (*LT_DECODER_SETCACHE)(LT_Decoder decoder, LT_INT32 nCacheItem);  // 设置缓存数
typedef int         (*LT_DECODER_SETPARAM)(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);  // 设置参数
typedef LT_UINT32   (*LT_DECODER_GETCOUNT)(LT_Decoder decoder);                 // 获取字符总数
typedef LT_INT16    (*LT_DECODER_GETMAXHEIGHT)(LT_Decoder decoder);             // 获取最大高度
typedef LT_INT16    (*LT_DECODER_GETMAXWIDTH)(LT_Decoder decoder);              // 获取最大宽度
typedef int         (*LT_DECODER_SETFONTSIZE)(LT_Decoder decoder, LT_INT16 nFontSize);  // 设置字号
typedef int         (*LT_DECODER_GETMETRIC)(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);  // 获取度量
typedef int         (*LT_DECODER_DECODE)(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);  // 解码字形
typedef void        (*LT_DECODER_DONE)(LT_Decoder decoder);                     // 销毁解码器

#ifdef ENABLE_ENCODER
//=============================================================================
// 编码器函数指针类型 — 每种字体格式需实现这些接口
//=============================================================================
typedef LT_Encoder  (*LT_ENCODER_NEW)(LT_Creator creator, LT_Stream stream);    // 创建编码器
typedef LT_UINT32   (*LT_ENCODER_GETCOUNT)(LT_Encoder encoder);                 // 获取字符总数
typedef int         (*LT_ENCODER_SETPARAM)(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);  // 设置参数
typedef int         (*LT_ENCODER_DELETE)(LT_Encoder encoder, LT_UINT16 nCode);  // 删除字符
typedef int         (*LT_ENCODER_ENCODE)(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);  // 编码字形
typedef int         (*LT_ENCODER_FLUSH)(LT_Encoder encoder);                    // 刷新到文件
typedef void        (*LT_ENCODER_DONE)(LT_Encoder encoder);                     // 销毁编码器
#endif

//=============================================================================
// Format — 格式处理器，管理格式探测和编解码器创建
//=============================================================================
typedef struct _LT_FormatRec {
    LT_Format       next;               // 链表下一节点
    char            tag[4];             // 文件格式标识（4 字节 Tag）
    LT_PROBE        probe;              // 格式探测函数
    LT_DECODER_NEW  decodernew;         // 解码器创建函数
#ifdef ENABLE_ENCODER
    LT_ENCODER_NEW  encodernew;         // 编码器创建函数
#endif
} LT_FormatRec;

//=============================================================================
// Format 调度 API
//=============================================================================
extern LT_Decoder   LiteType_Format_DecoderNew(LT_Format format, LT_Loader loader, LT_Stream stream);
#ifdef ENABLE_ENCODER
extern LT_Encoder   LiteType_Format_EncoderNew(LT_Format format, LT_Creator creator, LT_Stream stream);
#endif
extern int          LiteType_Format_Probe(LT_Format format, LT_Stream stream);
extern void         LiteType_Format_Done(LT_Format format, LT_Memory mem);

//=============================================================================
// Decoder — 解码器虚表结构
//=============================================================================
typedef struct _LT_DecoderRec {
    LT_DECODER_SETPARAM     setparam;       // 设置参数
    LT_DECODER_GETCOUNT     getcount;       // 获取字符总数
    LT_DECODER_GETMAXHEIGHT getmaxheight;   // 获取最大高度
    LT_DECODER_GETMAXWIDTH  getmaxwidth;    // 获取最大宽度
    LT_DECODER_SETFONTSIZE  setfontsize;    // 设置字号
    LT_DECODER_GETMETRIC    getmetric;      // 获取度量
    LT_DECODER_DECODE       decode;         // 解码字形
    LT_DECODER_DONE         done;           // 销毁
} LT_DecoderRec;

//=============================================================================
// Decoder 调度 API
//=============================================================================
extern int          LiteType_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);
extern LT_UINT32    LiteType_Decoder_GetCount(LT_Decoder decoder);
extern LT_INT16     LiteType_Decoder_GetMaxHeight(LT_Decoder decoder);
extern LT_INT16     LiteType_Decoder_GetMaxWidth(LT_Decoder decoder);
extern int          LiteType_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);
extern int          LiteType_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);
extern int          LiteType_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);
extern void         LiteType_Decoder_Done(LT_Decoder decoder);

#ifdef ENABLE_ENCODER
//=============================================================================
// Encoder — 编码器虚表结构
//=============================================================================
typedef struct _LT_EncoderRec {
    LT_ENCODER_GETCOUNT     getcount;       // 获取字符总数
    LT_ENCODER_SETPARAM     setparam;       // 设置参数
    LT_ENCODER_DELETE       remove;         // 删除字符
    LT_ENCODER_ENCODE       encode;         // 编码字形
    LT_ENCODER_FLUSH        flush;          // 刷新到文件
    LT_ENCODER_DONE         done;           // 销毁
} LT_EncoderRec;

//=============================================================================
// Encoder 调度 API
//=============================================================================
extern LT_UINT32    LiteType_Encoder_GetCount(LT_Encoder encoder);
extern int          LiteType_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);
extern int          LiteType_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);
extern int          LiteType_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);
extern int          LiteType_Encoder_Flush(LT_Encoder encoder);
extern void         LiteType_Encoder_Done(LT_Encoder encoder);
#endif

//=============================================================================
// 系统内存分配函数
//=============================================================================
extern void *       LiteType_Malloc_Sys(LT_UINT32 size);
extern void         LiteType_Free_Sys(void *p);

//=============================================================================
// 文件格式标识与类型检测
//=============================================================================

// 文件类型标识
#define LT_FILE_TAG_BITMAP    "lbf"   // 位图字体
#define LT_FILE_TAG_VECTOR    "lvf"   // 矢量字体
#define LT_FILE_TAG_COMBINE   "lcf"   // 组合字体

// 文件类型枚举
typedef enum {
    LT_FILE_TYPE_UNKNOWN = 0,   // 未知类型
    LT_FILE_TYPE_BITMAP  = 1,   // 位图字体（LBF）
    LT_FILE_TYPE_VECTOR  = 2,   // 矢量字体（LVF）
    LT_FILE_TYPE_COMBINE = 3    // 组合字体（LCF）
} LT_FileType;

/**
 * @brief 根据 4 字节 Tag 检测文件类型
 * @param tag 4 字节文件格式标识
 * @return 文件类型枚举值
 */
static inline LT_FileType LT_File_DetectType(const char *tag)
{
    if (!tag) return LT_FILE_TYPE_UNKNOWN;
    if (tag[0] == 'l' && tag[1] == 'b' && tag[2] == 'f')
        return LT_FILE_TYPE_BITMAP;
    if (tag[0] == 'l' && tag[1] == 'v' && tag[2] == 'f')
        return LT_FILE_TYPE_VECTOR;
    if (tag[0] == 'l' && tag[1] == 'c' && tag[2] == 'f')
        return LT_FILE_TYPE_COMBINE;
    return LT_FILE_TYPE_UNKNOWN;
}

#define LT_IS_BITMAP_TYPE(tag)  (LT_File_DetectType(tag) == LT_FILE_TYPE_BITMAP)  // 判断是否为位图字体
#define LT_IS_VECTOR_TYPE(tag)  (LT_File_DetectType(tag) == LT_FILE_TYPE_VECTOR)  // 判断是否为矢量字体

#ifdef __cplusplus
}
#endif 
#endif //LITETYPE_DEF_H_
