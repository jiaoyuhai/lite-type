/**
 * @brief  LiteType 组合文件类型定义头文件
 * @author Gemsea
 * @date   2024-01-01
 * @details 定义组合文件(Combine File)的数据结构、编解码器接口及相关宏。
 *          组合文件将多个子项(Item)打包到一个文件中，每个子项可以是不同的字体/图形数据。
 *          文件头部包含 LITECOMBINEFILEHDR 结构，记录每个子项的偏移和大小。
 *          支持 Decoder(解码/读取)和 Encoder(编码/写入)两种操作模式。
 */

#ifndef LITECOMBINEFILE_H_
#define LITECOMBINEFILE_H_

//=============================================================================
// 头文件包含
//=============================================================================
#include "LiteType.h"        // LiteType 基础类型定义
#include "UnicodeSection.h"     // Unicode 区间定义
#include "LiteType_Def.h"    // LiteType 类型常量定义
#include "LiteTypeSerDes.h"          // 序列化/反序列化接口

//=============================================================================
// C++ 兼容性声明
//=============================================================================
#ifdef __cplusplus
extern "C" {
#endif

//=============================================================================
// 组合文件常量宏定义
//=============================================================================
#define LCF_ITEM_MAX       5      ///< 组合文件中最大子项数量
#define LCF_BUFF_SIZE   1024      ///< 编码器内部缓冲区大小(字节)
#define LCF_FILE_VERSION   1      ///< 组合文件版本号

//=============================================================================
// 组合文件子项信息结构体
//=============================================================================
/**
 * @brief 组合文件子项信息结构体
 * @details 描述组合文件中一个子项的数据偏移和大小，用于快速定位子项数据。
 */
typedef struct tagLITECOMBINEITEMINFO {
    LT_UINT32           ltiDataOff;     ///< 子项数据在文件中的偏移量(字节)
    LT_UINT32           ltiDataSize;    ///< 子项数据的大小(字节)
} LITECOMBINEITEMINFO, *PLITECOMBINEITEMINFO;

//=============================================================================
// 组合文件头部结构体
//=============================================================================
/**
 * @brief 组合文件头部结构体
 * @details 文件头部包含标识标签、版本号以及所有子项的位置信息。
 *          序列化时采用显式方式，不依赖编译器内存对齐。
 */
typedef struct tagLITECOMBINEFILEHDR {
    char                lcfTag[3];                      ///< 文件标识标签(3字节魔数字)
    LT_BYTE             lcfVersion;                     ///< 文件版本号
    LITECOMBINEITEMINFO lcfInfo[LCF_ITEM_MAX];          ///< 子项信息数组，每个元素描述一个子项的偏移和大小
} LITECOMBINEFILEHDR, *PLITECOMBINEFILEHDR;

//=============================================================================
// 文件头部序列化大小宏
//=============================================================================
/**
 * @brief 文件头部序列化后的固定大小(字节)
 * @details 计算公式：标签(4) + 版本(1) + 子项信息数组(LCF_ITEM_MAX * 8)
 *          每个 LITECOMBINEITEMINFO 序列化后占 8 字节(偏移4字节 + 大小4字节)
 */
#define LCF_FILEHEADER_SERIALIZED_SIZE  (3 + 1 + LCF_ITEM_MAX * 8)

//=============================================================================
// 文件头部显式序列化/反序列化函数声明
//=============================================================================
/**
 * @brief 序列化组合文件头部结构体到字节缓冲区
 * @details 采用显式序列化方式，不依赖编译器内存对齐，确保跨平台兼容性。
 * @param hdr 待序列化的文件头部结构体指针
 * @param buf 目标字节缓冲区指针
 * @return 序列化后的字节数，通常为 LCF_FILEHEADER_SERIALIZED_SIZE
 */
extern LT_UINT32 LCF_FileHeader_Serialize  (const LITECOMBINEFILEHDR *hdr, LT_BYTE *buf);

/**
 * @brief 从字节缓冲区反序列化组合文件头部结构体
 * @details 从字节流中还原文件头部结构体，不依赖编译器内存对齐。
 * @param hdr 接收反序列化结果的文件头部结构体指针
 * @param buf 源字节缓冲区指针
 * @return 反序列化消耗的字节数，通常为 LCF_FILEHEADER_SERIALIZED_SIZE
 */
extern LT_UINT32 LCF_FileHeader_Deserialize(LITECOMBINEFILEHDR *hdr, const LT_BYTE *buf);

//=============================================================================
// 组合文件解码器(Decoder)结构体与函数声明
//=============================================================================
/**
 * @brief 组合文件解码器记录结构体
 * @details 用于从组合文件中解码(读取)子项数据。包含解码器基类、库句柄、
 *          内存管理器、流对象、文件头部信息以及各子项的解码器句柄。
 */
typedef struct _LCF_DecoderRec {
    LT_DecoderRec       ltDecoder;                          ///< 解码器基类记录
    LT_Library          ltLibrary;                          ///< LiteType 库句柄
    LT_Memory           ltMem;                              ///< 内存管理器
    LT_Stream           ltStream;                           ///< 数据流对象
    LT_INT16            nFontSize;                          ///< 字体大小
    LITECOMBINEFILEHDR  ltFileHeader;                       ///< 组合文件头部信息
    LTHANDLE            ltLoader[LCF_ITEM_MAX];             ///< 各子项的解码器加载句柄
    LT_FileType         ltItemType[LCF_ITEM_MAX];           ///< 缓存子项类型，避免重复 Seek
} LCF_DecoderRec, *LCF_Decoder;

/**
 * @brief 创建新的组合文件解码器
 * @param loader 加载器对象
 * @param stream 数据流对象
 * @return 成功返回解码器句柄，失败返回 NULL
 */
extern LT_Decoder   LiteCombineFile_Decoder_New(LT_Loader loader, LT_Stream stream);

/**
 * @brief 设置解码器参数
 * @param decoder 解码器句柄
 * @param nParam 参数标识符
 * @param dwParam 参数值
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);

/**
 * @brief 获取解码器中子项总数
 * @param decoder 解码器句柄
 * @return 子项数量
 */
extern LT_UINT32    LiteCombineFile_Decoder_GetCount(LT_Decoder decoder);

/**
 * @brief 获取解码器中所有子项的最大高度
 * @param decoder 解码器句柄
 * @return 最大高度值(像素或点)
 */
extern LT_UINT16    LiteCombineFile_Decoder_GetMaxHeight(LT_Decoder decoder);

/**
 * @brief 获取解码器中所有子项的最大宽度
 * @param decoder 解码器句柄
 * @return 最大宽度值(像素或点)
 */
extern LT_UINT16    LiteCombineFile_Decoder_GetMaxWidth(LT_Decoder decoder);

/**
 * @brief 设置解码器字体大小
 * @param decoder 解码器句柄
 * @param nFontSize 字体大小值
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);

/**
 * @brief 获取指定字符的度量信息
 * @param decoder 解码器句柄
 * @param nCode 字符编码
 * @param metric 度量信息输出结构体指针
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);

/**
 * @brief 解码指定字符的数据
 * @param decoder 解码器句柄
 * @param nCode 字符编码
 * @param pData 解码数据输出结构体指针
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);

/**
 * @brief 销毁解码器，释放所有资源
 * @param decoder 待销毁的解码器句柄
 */
extern void         LiteCombineFile_Decoder_Done(LT_Decoder decoder);

//=============================================================================
// 组合文件编码器(Encoder)结构体与函数声明(仅在启用编码器时编译)
//=============================================================================
#ifdef ENABLE_ENCODER

/**
 * @brief 组合文件编码器记录结构体
 * @details 用于将多个子项编码(写入)到组合文件中。包含编码器基类、库句柄、
 *          内存管理器、流对象、文件头部信息、各子项的加载器以及内部缓冲区。
 */
typedef struct _LCF_EncoderRec {
    LT_EncoderRec       ltEncoder;                          ///< 编码器基类记录
    LT_Library          ltLibrary;                          ///< LiteType 库句柄
    LT_Memory           ltMem;                              ///< 内存管理器
    LT_Stream           ltStream;                           ///< 数据流对象
    LITECOMBINEFILEHDR  ltFileHeader;                       ///< 组合文件头部信息
    LT_Loader           ltItemLoader[LCF_ITEM_MAX];         ///< 各子项的加载器句柄
    LT_BYTE             ltBuffer[LCF_BUFF_SIZE];            ///< 编码器内部缓冲区
} LCF_EncoderRec, *LCF_Encoder;

/**
 * @brief 创建新的组合文件编码器
 * @param creator 创建器对象
 * @param stream 数据流对象
 * @return 成功返回编码器句柄，失败返回 NULL
 */
extern LT_Encoder   LiteCombineFile_Encoder_New(LT_Creator creator, LT_Stream stream);

/**
 * @brief 获取编码器中子项总数
 * @param encoder 编码器句柄
 * @return 子项数量
 */
extern LT_UINT32    LiteCombineFile_Encoder_GetCount(LT_Encoder encoder);

/**
 * @brief 设置编码器参数
 * @param encoder 编码器句柄
 * @param nParam 参数标识符
 * @param dwParam 参数值
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);

/**
 * @brief 删除编码器中指定编码的子项
 * @param encoder 编码器句柄
 * @param nCode 待删除子项的编码
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);

/**
 * @brief 编码指定字符的数据到组合文件中
 * @param encoder 编码器句柄
 * @param nCode 字符编码
 * @param pData 待编码的数据结构体指针
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);

/**
 * @brief 刷新编码器缓冲区，将所有数据写入流
 * @param encoder 编码器句柄
 * @return 成功返回 0，失败返回错误码
 */
extern int          LiteCombineFile_Encoder_Flush(LT_Encoder encoder);

/**
 * @brief 销毁编码器，释放所有资源
 * @param encoder 待销毁的编码器句柄
 */
extern void         LiteCombineFile_Encoder_Done(LT_Encoder encoder);

#endif /* ENABLE_ENCODER */

//=============================================================================
// C++ 兼容性结束声明
//=============================================================================
#ifdef __cplusplus
}
#endif

#endif /* LITECOMBINEFILE_H_ */

