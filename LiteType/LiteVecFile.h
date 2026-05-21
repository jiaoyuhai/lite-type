/**
 * @brief LiteVec 文件格式定义
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义 LVF 文件格式的数据结构、序列化接口和解码器/编码器声明。
 *          包括文件头、信息头、度量记录、轮廓结构、区段块等核心类型，
 *          以及编解码器的创建、参数设置、数据读写和销毁等操作接口。
 */

#ifndef LITEVECTORFILE_H_
#define LITEVECTORFILE_H_
#include "LiteType.h"
#include "UnicodeSection.h"
#include "LiteType_Def.h"
#include "LiteTypeSerDes.h"
#include "LiteTypeVarInt.h"

#ifdef __cplusplus
extern "C" {
#endif

//=============================================================================
// 压缩与编码常量
//=============================================================================

// Tags 压缩存储：每4个2bit tag打包成1字节
#define LVF_TAGS_PER_BYTE   4
#define LVF_TAG_MASK        0x03        // 每个tag 2bit

#define MAX_COUNT           0x10000
#define LVF_REF_HEIGHT      60          // 归一化参考高度

// 压缩（RLE 复用 GBF 宏）
#define LEN_MASK        0x80
#define MAX_LEN()       (LEN_MASK-1)
#define GET_LEN(d)      (((d)&(~LEN_MASK))+1)
#define SET_LEN(d)      ((d)|LEN_MASK)
#define IS_LEN(d)       ((d)&LEN_MASK)

// RAM 索引
#define RAM_MASK        0x80000000
#define IS_INRAM(d)     ((d)&RAM_MASK)
#define SET_RAM(d)      ((d)|RAM_MASK)
#define GET_INDEX(d)    ((d)&(~RAM_MASK))

#define LVF_INVALID_OFFSET ((LVF_Offset)(-1))

// n_contours/n_points 直接以 LT_UINT16 存储（序列化头部各占 2 字节）

//=============================================================================
// 类型定义
//=============================================================================

// Unicode 区段
typedef LT_INT8     LVF_Width;      // 宽度
typedef LT_INT8     LVF_Height;     // 高度
typedef LT_INT8     LVF_XOffset;    // 水平偏移
typedef LT_INT8     LVF_YOffset;    // 垂直偏移
typedef LT_INT8     LVF_Advance;    // 步进宽度
typedef LT_UINT32   LVF_Offset;     // 数据偏移
typedef LT_UINT32   LVF_Index;      // Section 偏移
typedef LT_UINT16   LVF_Length;     // DataLength
typedef LT_INT8     LVF_Pos;        // 坐标（范围 -64~63）

//=============================================================================
// 度量记录
//=============================================================================

/**
 * @brief LVF 度量记录
 * 存储字形的宽度、高度、偏移和步进宽度，与 GBF 度量记录结构相同
 */
typedef struct _LVF_MetricRec {
    LVF_Width       width;
    LVF_Height      height;
    LVF_XOffset     xoffset;
    LVF_YOffset     yoffset;
    LVF_Advance     advance;
} LVF_MetricRec, *LVF_Metric;

//=============================================================================
// 轮廓与点结构
//=============================================================================

/**
 * @brief LVF 点结构
 * 存储轮廓中一个点的坐标，坐标范围为 -64~63
 */
typedef struct  _LVF_PointRec
{
    LVF_Pos     x;
    LVF_Pos     y;
} LVF_PointRec, *LVF_Point;

/**
 * @brief LVF 轮廓结构
 * 存储字形的轮廓数据，包含轮廓数、点数、点坐标、标签和轮廓结束点索引
 */
typedef struct _LVF_OutlineRec
{
    LT_UINT16       n_contours;      // 轮廓数量
    LT_UINT16       n_points;        // 点数量
    LVF_Point       points;          // 点坐标数组
    LT_BYTE        *tags;            // 点标志数组
    LT_BYTE        *contours;        // 轮廓结束点索引数组
} LVF_OutlineRec, *LVF_Outline;

//=============================================================================
// 文件头与信息头
//=============================================================================

/**
 * @brief LVF 文件头
 * 文件结构：文件头 + 信息头 + 区段表(宽度) + 区段表(索引) + 数据(字形轮廓)
 */
typedef struct tagLiteVecFileHEADER {
    char            lvfTag[3];    // lvf
    LT_BYTE         lvfVersion;   // 文件版本号，当前为 1
} LiteVecFileHEADER, *PLiteVecFileHEADER;

/**
 * @brief Unicode 区段偏移信息
 */
typedef struct tagSECTIONINFO {
    LVF_Index       ltSectionOff[UNICODE_SECTION_NUM];        // Section Info 0为不可用
} SECTIONINFO, *PSECTIONINFO;

/**
 * @brief LVF 信息头
 * 包含字形总数、最大点数/轮廓数、各表偏移等元信息
 */
typedef struct tagLiteVecINFOHEADER {
    LT_UINT32       ltiSize;             // 结构体大小
    LT_UINT32       ltiCount;            // 包含文字个数
    LT_INT16        ltiMaxPoints;        // 字型中最大的Point数目
    LT_INT16        ltiMaxContours;      // 字型中最大的轮廓数目
    LT_INT16        ltiMaxWidth;         // 最大宽度
    LT_INT16        ltiFontHeight;       // 最大字体高度
    LT_UINT32       ltiOffSectionBlocks; // 区段数据块区偏移
    LT_UINT32       ltiReserved;         // 保留字段
    LT_UINT32       ltiOffLiteBits;      // 位图信息在数据区的偏移
    SECTIONINFO    ltiSectionOff;       // 各区段块偏移（替代原 MetricSection+IndexSection）
} LiteVecINFOHEADER, *PLiteVecINFOHEADER;

//=============================================================================
// 序列化/反序列化函数声明
//=============================================================================

// 显式字节操作，不依赖编译器对齐
extern LT_UINT32 LVF_FileHeader_Serialize  (const LiteVecFileHEADER *hdr, LT_BYTE *buf);
extern void      LVF_FileHeader_Deserialize(LiteVecFileHEADER *hdr, const LT_BYTE *buf);

extern LT_UINT32 LVF_InfoHeader_Serialize  (const LiteVecINFOHEADER *hdr, LT_BYTE *buf);
extern LT_UINT32 LVF_InfoHeader_Deserialize(LiteVecINFOHEADER *hdr, const LT_BYTE *buf);

extern LT_UINT32 LVF_Metric_Serialize  (const LVF_MetricRec *metric, LT_BYTE *buf);
extern void      LVF_Metric_Deserialize(LVF_MetricRec *metric, const LT_BYTE *buf);

extern LT_UINT32 LVF_Outline_Serialize  (LVF_Outline outline, LT_BYTE *buf);
extern LT_UINT32 LVF_Outline_Deserialize(LVF_Outline outline, const LT_BYTE *buf, LT_UINT32 bufSize);

extern LT_UINT32 LVF_Point_Serialize  (LVF_Point pt, LT_BYTE *buf);
extern void      LVF_Point_Deserialize(LVF_Point pt, const LT_BYTE *buf);

// Tags 压缩辅助函数
extern LT_BYTE    LVF_PackTags(LT_BYTE tag0, LT_BYTE tag1, LT_BYTE tag2, LT_BYTE tag3);
extern LT_BYTE    LVF_UnpackTag(LT_BYTE packed, int index);
extern LT_UINT32  LVF_GetPackedTagsSize(LT_UINT16 n_points);

//=============================================================================
// 序列化大小常量
//=============================================================================

#define LVF_FILE_VERSION                   1       // 当前 LVF 文件格式版本
#define LVF_FILEHEADER_SERIALIZED_SIZE     4       // 3字节Tag + 1字节版本号
#define LVF_INFOHEADER_SERIALIZED_SIZE     612     // 28(基础字段) + 584(区段偏移表)
#define LVF_POINT_SERIALIZED_SIZE          2
#define LVF_METRIC_REC_SIZE                5       // 5×LT_INT8, sizeof(LVF_MetricRec) 必须等于此值

//=============================================================================
// 稀疏区段块结构 — 解码后的内存表示
//=============================================================================
typedef struct _LVF_SectionBlock {
    LT_UINT16       nActive;            // 该区段活动字符数
    LT_UINT16      *codepointMap;       // 活动码点数组（升序，大小 nActive）
    LVF_Metric      metrics;            // 度量记录数组（大小 nActive）
    LVF_Offset     *offsets;            // 偏移数组（大小 nActive，从 VarInt 解码为 U32）
} LVF_SectionBlock;

//=============================================================================
// 解码器结构体与函数声明
//=============================================================================

/**
 * @brief LVF 解码器结构体
 */
typedef struct _LVF_DecoderRec {
    LT_DecoderRec           ltDecoder;
    LT_Library              ltLibrary;
    LT_Memory               ltMem;
    LT_Stream               ltStream;
    LT_Outline              ltOutline;
    LT_INT16                nFontSize;
    LT_UINT32               nCacheItem;
    LT_UINT32               nItemCount;
    LT_BYTE                *pBuff;
    LT_UINT32               nBuffSize;
    LT_UINT32               ltOffDataBits;
    LT_UINT32               nOffCount;
    LiteVecFileHEADER    ltFileHeader;
    LiteVecINFOHEADER    ltInfoHeader;
    LVF_SectionBlock        ltSectionBlocks[UNICODE_SECTION_NUM];
    LVF_Outline            *gpLiteBits;
    LT_UINT32               nLiteBitsCount;
} LVF_DecoderRec, *LVF_Decoder;

extern LT_Decoder   LiteVecFile_Decoder_New(LT_Loader loader, LT_Stream stream);
extern int          LiteVecFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);
extern LT_UINT32    LiteVecFile_Decoder_GetCount(LT_Decoder decoder);
extern LT_INT16     LiteVecFile_Decoder_GetMaxHeight(LT_Decoder decoder);
extern LT_INT16     LiteVecFile_Decoder_GetMaxWidth(LT_Decoder decoder);
extern int          LiteVecFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);
extern int          LiteVecFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);
extern LT_INT32     LiteVecFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);
extern void         LiteVecFile_Decoder_Done(LT_Decoder decoder);

//=============================================================================
// 编码器结构体与函数声明
//=============================================================================

#ifdef ENABLE_ENCODER

/**
 * @brief LVF 编码器结构体
 */
typedef struct _LVF_EncoderRec {
    LT_EncoderRec           ltEncoder;
    LT_Library              ltLibrary;
    LT_Memory               ltMem;
    LT_Stream               ltStream;
    LT_UINT32               nCacheItem;
    LT_UINT32               nItemCount;
    LT_UINT32               ltOffDataBits;  // 数据区相对于文件头的偏移
    LiteVecFileHEADER    ltFileHeader;
    LiteVecINFOHEADER    ltInfoHeader;
    LVF_Metric              ltMetricTable;  // 度量缓存
    LVF_Offset             *ltOffsetTable;  // 索引缓存
    LVF_Outline            *gpLiteBits;     // 字形轮廓缓存
    LVF_Length             *pnLiteSize;
} LVF_EncoderRec, *LVF_Encoder;

extern LT_Encoder   LiteVecFile_Encoder_New(LT_Creator creator, LT_Stream stream);
extern LT_UINT32    LiteVecFile_Encoder_GetCount(LT_Encoder encoder);
extern int          LiteVecFile_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);
extern int          LiteVecFile_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);
extern int          LiteVecFile_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);
extern int          LiteVecFile_Encoder_Flush(LT_Encoder encoder);
extern void         LiteVecFile_Encoder_Done(LT_Encoder encoder);
#endif // #ifdef ENABLE_ENCODER

//=============================================================================
// 轮廓辅助函数声明
//=============================================================================

extern LVF_Outline  LiteVec_Outline_New(LTHANDLE library, LT_UINT16 n_contours, LT_UINT16 n_points);
extern LVF_Outline  LiteVec_Outline_Clone(LTHANDLE library, LVF_Outline source);
extern LT_BYTE*     LiteVec_Outline_GetData(LVF_Outline outline);
extern LT_UINT32    LiteVec_Outline_GetSizeEx(LT_UINT16 n_contours, LT_UINT16 n_points);
extern void         LiteVec_Outline_Done(LTHANDLE library, LVF_Outline outline);
extern int  LiteVec_Outline_NewByLT(LTHANDLE library, LT_Outline source, LT_INT16 fromHeight,
                                      LVF_Outline outOutline, LVF_Metric outMetric);
extern int  LiteType_Outline_NewByLVF(LTHANDLE library, LVF_Outline source, LT_INT16 toFontSize,
                                         LT_Outline outOutline, LT_Metric inMetric);

#ifdef __cplusplus
}
#endif 
#endif
