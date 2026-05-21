/**
 * @brief LBF（LiteBitFile）位图字体格式头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义 LBF 位图字体文件格式的数据结构、序列化常量和编解码器接口。
 *          LBF 格式使用 Tag "lbf"，支持 1bit 和 8bit 位图，RLE 压缩，
 *          以及基于 Unicode 区段的索引结构。
 */
#ifndef LITEBITFILE_H_
#define LITEBITFILE_H_
#include "LiteType.h"
#include "UnicodeSection.h"
#include "LiteType_Def.h"
#include "LiteTypeSerDes.h"
#include "LiteTypeVarInt.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_COUNT       0x10000     // 最大字符数（65536）

//=============================================================================
// RLE 压缩宏 — 支持 1 字节和 2 字节长度编码
//=============================================================================
#define LEN_MASK        0x80        // 长度标志位掩码
#define LEN_EXT_MASK    0x40        // 扩展长度标志: bit6=1 表示随后的字节也是长度的一部分
#define MAX_LEN_1BYTE() (LEN_MASK-1)        // 单字节最大长度 127
#define MAX_LEN_2BYTE() 0x7FFF              // 双字节最大长度 32767
#define GET_LEN(d)      (((d)&(~LEN_MASK))+1)   // 从编码字节中提取长度
#define SET_LEN(d)      ((d)|LEN_MASK)          // 设置长度标志位
#define IS_LEN(d)       ((d)&LEN_MASK)          // 判断是否为长度字节

//=============================================================================
// RAM 索引宏 — 用于区分数据在 RAM 中还是文件中
//=============================================================================
#define RAM_MASK        0x80000000      // RAM 标志位掩码
#define IS_INRAM(d)     ((d)&RAM_MASK)  // 判断是否在 RAM 中
#define SET_RAM(d)      ((d)|RAM_MASK)  // 设置为 RAM 索引
#define GET_INDEX(d)    ((d)&(~RAM_MASK))   // 获取实际索引值

#define LBF_INVALID_OFFSET ((LBF_Offset)(-1))  // 无效偏移标记

//=============================================================================
// LBF 类型别名 — Unicode 区段相关
//=============================================================================
typedef LT_INT8     LBF_Width;      // 宽度（像素）
typedef LT_INT8     LBF_Height;     // 高度（像素）
typedef LT_INT8     LBF_XOffset;    // 水平偏移（像素）
typedef LT_INT8     LBF_YOffset;    // 垂直偏移（像素）
typedef LT_INT8     LBF_Advance;    // 步进宽度（像素）
typedef LT_UINT32   LBF_Offset;     // 数据偏移（文件中的位置）
typedef LT_UINT32   LBF_Index;      // Section 偏移
typedef LT_UINT16   LBF_Length;     // 数据长度

//=============================================================================
// LBF 度量记录 — 字符尺寸和位置信息
//=============================================================================
typedef struct _LBF_MetricRec {
    LBF_Width       width;          // 字形宽度
    LBF_Height      height;         // 字形高度
    LBF_XOffset     xoffset;        // 水平偏移
    LBF_YOffset     yoffset;        // 垂直偏移
    LBF_Advance     advance;        // 步进宽度
} LBF_MetricRec, *LBF_Metric;

//=============================================================================
// LBF 文件头 — 4 字节 Tag + 1 字节版本号
//=============================================================================
typedef struct tagLiteBitFileHEADER {
    char            lbfTag[3];      // 文件标识 "lbf"
    LT_BYTE         lbfVersion;     // 文件版本号，当前为 1
} LiteBitFileHEADER, *PLiteBitFileHEADER;

//=============================================================================
// Unicode 区段信息表 — 每个区段对应一个偏移值
//=============================================================================
typedef struct tagSECTIONINFO {
    LBF_Index         ltSectionOff[UNICODE_SECTION_NUM];  // 各区段偏移，0 表示不可用
} SECTIONINFO, *PSECTIONINFO;

//=============================================================================
// LBF 信息头 — 包含字体元数据和区段表
//=============================================================================
typedef struct tagLITEBITINFOHEADER {
    LT_UINT32       ltiSize;               // 结构体大小
    LT_UINT32       ltiCount;              // 包含字符个数
    LT_INT16        ltiBitCount;           // 位深（1 或 8）
    LT_INT16        ltiCompression;        // 是否启用压缩
    LT_INT16        ltiMaxWidth;           // 最大字形宽度
    LT_INT16        ltiMaxHeight;          // 最大字形高度
    LT_UINT32       ltiOffSectionBlocks;   // 区段数据块区偏移
    LT_UINT32       ltiReserved;           // 保留字段
    LT_UINT32       ltiOffLiteBits;        // 位图数据在数据区的偏移
    SECTIONINFO    ltiSectionOff;         // 各区段块偏移（替代原 MetricSection+IndexSection）
} LITEBITINFOHEADER, *PLITEBITINFOHEADER;

//=============================================================================
// 序列化大小常量 — 用于显式序列化/反序列化
//=============================================================================
#define LBF_FILE_VERSION                   1       // 当前 LBF 文件格式版本
#define LBF_FILEHEADER_SERIALIZED_SIZE     4       // 3 字节 Tag + 1 字节版本号
#define LBF_INFOHEADER_SERIALIZED_SIZE     612     // 28(基础字段) + 584(区段偏移表)
#define LBF_METRIC_REC_SIZE                5       // 5×LT_INT8, sizeof(LBF_MetricRec) 必须等于此值

//=============================================================================
// 稀疏区段块结构 — 解码后的内存表示
//=============================================================================
typedef struct _LBF_SectionBlock {
    LT_UINT16       nActive;            // 该区段活动字符数
    LT_UINT16      *codepointMap;       // 活动码点数组（升序，大小 nActive）
    LBF_Metric      metrics;            // 度量记录数组（大小 nActive）
    LBF_Offset     *offsets;            // 偏移数组（大小 nActive，从 VarInt 解码为 U32）
} LBF_SectionBlock;

//=============================================================================
// LBF 解码器结构 — 管理 LBF 文件的解码状态和缓存
//=============================================================================
typedef struct _LBF_DecoderRec{
    LT_DecoderRec       ltDecoder;          // 解码器虚表
    LT_Library          ltLibrary;          // 所属 Library
    LT_Memory           ltMem;              // 内存分配器
    LT_Stream           ltStream;           // 数据流
    LT_Bitmap           ltBitmap;           // 解码输出的位图
    LT_INT16            nFontSize;          // 当前字体大小
    LT_UINT32           nCacheItem;         // 缓存条目数
    LT_UINT32           nItemCount;         // 字符总数
    LT_BYTE            *pBuff;              // 临时数据缓冲区
    LT_UINT32           nBuffSize;          // 临时缓冲区大小
    LT_UINT32           ltOffDataBits;      // 数据区相对于文件头的偏移
    LiteBitFileHEADER   LBFileHeader;       // 文件头
    LITEBITINFOHEADER   ltInfoHeader;       // 信息头
    LBF_SectionBlock    ltSectionBlocks[UNICODE_SECTION_NUM];  // 区段块数组
    LT_BYTE           **gpLiteBits;         // 字形位图缓存
    LT_UINT32           nLiteBitsCount;     // 缓存中的位图数量
    LBF_Length         *pnLiteSize;         // 各字形数据大小
} LBF_DecoderRec, *LBF_Decoder;

//=============================================================================
// 序列化/反序列化函数声明
//=============================================================================
extern LT_UINT32 LBF_FileHeader_Serialize  (const LiteBitFileHEADER *hdr, LT_BYTE *buf);
extern void      LBF_FileHeader_Deserialize(LiteBitFileHEADER *hdr, const LT_BYTE *buf);
extern LT_UINT32 LBF_InfoHeader_Serialize  (const LITEBITINFOHEADER *hdr, LT_BYTE *buf);
extern LT_UINT32 LBF_InfoHeader_Deserialize(LITEBITINFOHEADER *hdr, const LT_BYTE *buf);
extern LT_UINT32 LBF_Metric_Serialize  (const LBF_MetricRec *metric, LT_BYTE *buf);
extern void      LBF_Metric_Deserialize(LBF_MetricRec *metric, const LT_BYTE *buf);

//=============================================================================
// LBF 解码器 API
//=============================================================================
extern LT_Decoder   LiteBitFile_Decoder_New(LT_Loader loader, LT_Stream stream);
extern int          LiteBitFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);
extern LT_UINT32    LiteBitFile_Decoder_GetCount(LT_Decoder decoder);
extern LT_INT16     LiteBitFile_Decoder_GetMaxHeight(LT_Decoder decoder);
extern LT_INT16     LiteBitFile_Decoder_GetMaxWidth(LT_Decoder decoder);
extern int          LiteBitFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);
extern int          LiteBitFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);
extern int          LiteBitFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);
extern void         LiteBitFile_Decoder_Done(LT_Decoder decoder);

#ifdef ENABLE_ENCODER
//=============================================================================
// LBF 编码器结构 — 管理 LBF 文件的编码状态和缓存
//=============================================================================
typedef struct _LBF_EncoderRec{
    LT_EncoderRec       ltEncoder;          // 编码器虚表
    LT_Library          ltLibrary;          // 所属 Library
    LT_Memory           ltMem;              // 内存分配器
    LT_Stream           ltStream;           // 输出数据流
    LT_BYTE             ltBitCount;         // 位深
    LT_BOOL             ltCompress;         // 是否启用压缩
    LT_UINT32           nCacheItem;         // 缓存条目数
    LT_UINT32           nItemCount;         // 字符总数
    LT_UINT32           ltOffDataBits;      // 数据区相对于文件头的偏移
    LiteBitFileHEADER   LBFileHeader;       // 文件头
    LITEBITINFOHEADER   ltInfoHeader;       // 信息头
    LBF_Metric          ltMetricTable;      // 度量缓存
    LBF_Offset         *ltOffsetTable;      // 索引缓存
    LT_BYTE           **gpLiteBits;         // 字形位图缓存
    LBF_Length         *pnLiteSize;         // 各字形数据大小
} LBF_EncoderRec, *LBF_Encoder;

//=============================================================================
// LBF 编码器 API
//=============================================================================
extern LT_Encoder   LiteBitFile_Encoder_New(LT_Creator creator, LT_Stream stream);
extern LT_UINT32    LiteBitFile_Encoder_GetCount(LT_Encoder encoder);
extern int          LiteBitFile_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);
extern int          LiteBitFile_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);
extern int          LiteBitFile_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);
extern int          LiteBitFile_Encoder_Flush(LT_Encoder encoder);
extern void         LiteBitFile_Encoder_Done(LT_Encoder encoder);
#endif
#ifdef __cplusplus
}
#endif 
#endif
