# LBF/LVF/LCF 文件格式技术规范

## 1. 概述

LiteType 字体引擎使用三种自研的字体文件格式，针对嵌入式和资源受限场景优化：

| 格式 | 全称 | 类型 | 特点 |
|------|------|------|------|
| **LBF** | LiteBitFile | 位图字体 | 存储光栅化后的位图数据，渲染速度快，支持 1bit/8bit 位深和 RLE 压缩 |
| **LVF** | LiteVectorFile | 向量字体 | 存储轮廓数据，可无损缩放，文件体积较小 |
| **LCF** | LiteCombineFile | 组合字体 | 将多个 LBF/LVF 字体打包到一个文件中，最多支持 5 个子项 |

## 2. 文件格式整体结构

### 2.1 LBF 和 LVF 通用结构

LBF 和 LVF 共享相似的文件结构，主要分为三个部分：

```
┌─────────────────────────────────────────────────────────────┐
│  文件头 (File Header)                                        │
│  3 字节 Tag + 1 字节版本号 = 4 字节                         │
├─────────────────────────────────────────────────────────────┤
│  信息头 (Info Header)                                        │
│  固定 612 字节（LBF 和 LVF 相同）                            │
├─────────────────────────────────────────────────────────────┤
│  数据区 (Data Section)                                       │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  区段数据块区 (Section Blocks)                      │   │
│  │  包含所有 Unicode 区段的稀疏索引和度量信息          │   │
│  ├─────────────────────────────────────────────────────┤   │
│  │  字形数据区 (Glyph Data)                            │   │
│  │  LBF: 位图数据（支持 RLE 压缩）                      │   │
│  │  LVF: 轮廓数据（支持标签压缩）                       │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

### 2.2 LCF 结构

```
┌─────────────────────────────────────────────────────────────┐
│  文件头 (File Header)                                        │
│  3 字节 Tag + 1 字节版本号 + 5 个子项信息 = 44 字节         │
├─────────────────────────────────────────────────────────────┤
│  子项数据区 (Item Data)                                      │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  子项 0 (LBF/LVF 字体)                             │   │
│  ├─────────────────────────────────────────────────────┤   │
│  │  子项 1 (LBF/LVF 字体)                             │   │
│  ├─────────────────────────────────────────────────────┤   │
│  │  ... (最多 5 个子项)                                │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

## 3. 数据字段定义

### 3.1 LBF 文件头结构

```c
typedef struct tagLiteBitFileHEADER {
    char            lbfTag[3];      // 文件标识 "lbf"
    LT_BYTE         lbfVersion;     // 文件版本号，当前为 1
} LiteBitFileHEADER;
```

| 字段 | 类型 | 大小 | 说明 |
|------|------|------|------|
| `lbfTag` | `char[3]` | 3 字节 | 文件格式标识，固定为 "lbf" |
| `lbfVersion` | `LT_BYTE` | 1 字节 | 版本号，当前值为 1 |

### 3.2 LVF 文件头结构

```c
typedef struct tagLiteVecFileHEADER {
    char            lvfTag[3];    // 文件标识 "lvf"
    LT_BYTE         lvfVersion;   // 文件版本号，当前为 1
} LiteVecFileHEADER;
```

| 字段 | 类型 | 大小 | 说明 |
|------|------|------|------|
| `lvfTag` | `char[3]` | 3 字节 | 文件格式标识，固定为 "lvf" |
| `lvfVersion` | `LT_BYTE` | 1 字节 | 版本号，当前值为 1 |

### 3.3 LCF 文件头结构

```c
typedef struct tagLITECOMBINEITEMINFO {
    LT_UINT32           ltiDataOff;     // 子项数据在文件中的偏移量
    LT_UINT32           ltiDataSize;    // 子项数据的大小
} LITECOMBINEITEMINFO;

typedef struct tagLITECOMBINEFILEHDR {
    char                lcfTag[3];                      // 文件标识 "lcf"
    LT_BYTE             lcfVersion;                     // 文件版本号，当前为 1
    LITECOMBINEITEMINFO lcfInfo[LCF_ITEM_MAX];          // 子项信息数组（最多 5 个）
} LITECOMBINEFILEHDR;
```

| 字段 | 类型 | 大小 | 说明 |
|------|------|------|------|
| `lcfTag` | `char[3]` | 3 字节 | 文件格式标识，固定为 "lcf" |
| `lcfVersion` | `LT_BYTE` | 1 字节 | 版本号，当前值为 1 |
| `lcfInfo` | `LITECOMBINEITEMINFO[5]` | 40 字节 | 子项信息数组，每项 8 字节 |

### 3.4 LBF 信息头结构

```c
typedef struct tagSECTIONINFO {
    LBF_Index         ltSectionOff[UNICODE_SECTION_NUM];  // 各区段偏移，0 表示不可用
} SECTIONINFO;

typedef struct tagLITEBITINFOHEADER {
    LT_UINT32       ltiSize;               // 结构体大小（612 字节）
    LT_UINT32       ltiCount;              // 包含字符个数
    LT_INT16        ltiBitCount;           // 位深（1 或 8）
    LT_INT16        ltiCompression;        // 是否启用压缩（0 或 1）
    LT_INT16        ltiMaxWidth;           // 最大字形宽度
    LT_INT16        ltiMaxHeight;          // 最大字形高度
    LT_UINT32       ltiOffSectionBlocks;   // 区段数据块区偏移
    LT_UINT32       ltiReserved;           // 保留字段
    LT_UINT32       ltiOffLiteBits;        // 位图数据在数据区的偏移
    SECTIONINFO    ltiSectionOff;         // 各区段块偏移
} LITEBITINFOHEADER;
```

### 3.5 LVF 信息头结构

```c
typedef struct tagSECTIONINFO {
    LVF_Index       ltSectionOff[UNICODE_SECTION_NUM];  // 各区段偏移，0 表示不可用
} SECTIONINFO;

typedef struct tagLiteVecINFOHEADER {
    LT_UINT32       ltiSize;             // 结构体大小（612 字节）
    LT_UINT32       ltiCount;            // 包含文字个数
    LT_INT16        ltiMaxPoints;        // 字型中最大的 Point 数目
    LT_INT16        ltiMaxContours;      // 字型中最大的轮廓数目
    LT_INT16        ltiMaxWidth;         // 最大宽度
    LT_INT16        ltiFontHeight;       // 最大字体高度
    LT_UINT32       ltiOffSectionBlocks; // 区段数据块区偏移
    LT_UINT32       ltiReserved;         // 保留字段
    LT_UINT32       ltiOffLiteBits;      // 轮廓数据在数据区的偏移
    SECTIONINFO    ltiSectionOff;       // 各区段块偏移
} LiteVecINFOHEADER;
```

### 3.6 Unicode 区段信息

Unicode 区段将 0x0000-0xFFFF 划分为 146 个区段，每个区段包含 256 个字符。

```c
#define UNICODE_SECTION_NUM  146  // Unicode 区段总数
```

### 3.7 稀疏区段块结构

每个区段块存储该区段内实际存在的字符信息，采用稀疏存储方式：

```c
typedef struct _LBF_SectionBlock {
    LT_UINT16       nActive;            // 该区段活动字符数
    LT_UINT16      *codepointMap;       // 活动码点数组（升序，大小 nActive）
    LBF_Metric      metrics;            // 度量记录数组（大小 nActive）
    LBF_Offset     *offsets;            // 偏移数组（大小 nActive）
} LBF_SectionBlock;
```

### 3.8 度量记录结构

LBF 和 LVF 使用相同的度量记录结构：

```c
typedef struct _LBF_MetricRec {
    LBF_Width       width;          // 字形宽度
    LBF_Height      height;         // 字形高度
    LBF_XOffset     xoffset;        // 水平偏移
    LBF_YOffset     yoffset;        // 垂直偏移
    LBF_Advance     advance;        // 步进宽度
} LBF_MetricRec;
```

## 4. 数据类型说明

### 4.1 基础数据类型

| 类型 | 定义 | 范围 | 用途 |
|------|------|------|------|
| `LT_BYTE` | `unsigned char` | 0-255 | 字节数据 |
| `LT_INT8` | `signed char` | -128~127 | 有符号字节 |
| `LT_UINT16` | `unsigned short` | 0~65535 | 无符号短整型 |
| `LT_INT16` | `signed short` | -32768~32767 | 有符号短整型 |
| `LT_UINT32` | `unsigned int` | 0~4294967295 | 无符号整型 |
| `LT_INT32` | `signed int` | -2147483648~2147483647 | 有符号整型 |

### 4.2 字形度量类型

| 类型 | 底层类型 | 范围 | 用途 |
|------|----------|------|------|
| `LBF_Width` / `LVF_Width` | `LT_INT8` | -128~127 | 字形宽度 |
| `LBF_Height` / `LVF_Height` | `LT_INT8` | -128~127 | 字形高度 |
| `LBF_XOffset` / `LVF_XOffset` | `LT_INT8` | -128~127 | 水平偏移 |
| `LBF_YOffset` / `LVF_YOffset` | `LT_INT8` | -128~127 | 垂直偏移 |
| `LBF_Advance` / `LVF_Advance` | `LT_INT8` | -128~127 | 步进宽度 |
| `LBF_Offset` / `LVF_Offset` | `LT_UINT32` | 0~4GB | 数据偏移 |
| `LBF_Index` / `LVF_Index` | `LT_UINT32` | 0~4GB | 区段索引 |

### 4.3 LVF 专用类型

| 类型 | 底层类型 | 范围 | 用途 |
|------|----------|------|------|
| `LVF_Pos` | `LT_INT8` | -64~63 | 轮廓坐标 |

## 5. 字段约束条件

### 5.1 通用约束

| 字段 | 约束条件 |
|------|----------|
| Tag | LBF 为 "lbf"，LVF 为 "lvf"，LCF 为 "lcf" |
| 版本号 | 当前为 1 |
| ltiSize | LBF/LVF 为 612 字节 |
| ltiCount | ≤ 65536（MAX_COUNT） |
| ltiMaxWidth | ≥ 0 |
| ltiMaxHeight | > 0 |

### 5.2 LBF 特有约束

| 字段 | 约束条件 |
|------|----------|
| ltiBitCount | 必须为 1 或 8 |
| ltiCompression | 必须为 0（不压缩）或 1（压缩） |

### 5.3 LVF 特有约束

| 字段 | 约束条件 |
|------|----------|
| ltiMaxPoints | 建议 ≤ 511 |
| ltiMaxContours | 建议 ≤ 63 |
| 坐标范围 | 必须在 -64~63 之间 |

### 5.4 LCF 特有约束

| 字段 | 约束条件 |
|------|----------|
| 子项数量 | 最多 5 个 |
| 子项类型 | 必须是 LBF 或 LVF |

### 5.5 RAM 索引约束

```c
#define RAM_MASK        0x80000000
#define IS_INRAM(d)     ((d) & RAM_MASK)     // 判断是否在 RAM 中
#define GET_INDEX(d)    ((d) & (~RAM_MASK))  // 获取实际索引
```

- `LBF_Offset` / `LVF_Offset` 的最高位（bit31）用于标识数据是否已加载到内存
- 若最高位为 1，表示数据在内存中，低 31 位为内存数组索引
- 若最高位为 0，表示数据在文件中，低 31 位为文件偏移

## 6. 数据编码格式

### 6.1 LBF 位图数据编码

LBF 支持两种位图格式：

**1bit 位图：**
- 每个像素 1 位，0 表示背景，1 表示前景
- 每行按字节对齐

**8bit 灰度图：**
- 每个像素 1 字节，表示灰度值（0-255）

**RLE 压缩：**
```c
#define LEN_MASK        0x80        // 长度标志位掩码
#define LEN_EXT_MASK    0x40        // 扩展长度标志
#define MAX_LEN_1BYTE() (LEN_MASK-1)        // 单字节最大长度 127
#define MAX_LEN_2BYTE() 0x7FFF              // 双字节最大长度 32767
#define GET_LEN(d)      (((d)&(~LEN_MASK))+1)   // 从编码字节中提取长度
#define SET_LEN(d)      ((d)|LEN_MASK)          // 设置长度标志位
#define IS_LEN(d)       ((d)&LEN_MASK)          // 判断是否为长度字节
```

### 6.2 LVF 轮廓数据编码

LVF 轮廓数据包含：
- n_contours（2 字节）：轮廓数量
- n_points（2 字节）：点数量
- contours 数组：每个轮廓的结束点索引
- points 数组：点坐标（每个点 2 字节）
- tags 数组：点标签（压缩存储，每 4 个标签 1 字节）

**标签压缩：**
```c
#define LVF_TAGS_PER_BYTE   4
#define LVF_TAG_MASK        0x03        // 每个 tag 2bit
```

**坐标归一化：**
LVF 坐标按 `LVF_REF_HEIGHT(60)` 归一化，坐标范围 -64~63。

### 6.3 VarInt 编码

区段块中的偏移使用 VarInt 编码以节省空间。

## 7. 示例数据

### 7.1 文件头示例

**LBF 文件头（十六进制）：**
```
6C 62 66 01   // "lbf" + 版本号 1
```

**LVF 文件头（十六进制）：**
```
6C 76 66 01   // "lvf" + 版本号 1
```

**LCF 文件头（十六进制）：**
```
6C 63 66 01   // "lcf" + 版本号 1
xx xx xx xx   // 子项 0 偏移
xx xx xx xx   // 子项 0 大小
...           // 子项 1-4 信息
```

### 7.2 信息头示例（LBF）

```c
LITEBITINFOHEADER info = {
    .ltiSize = 612,
    .ltiCount = 26,              // 包含 26 个字符
    .ltiBitCount = 8,            // 8bit 灰度图
    .ltiCompression = 1,         // 启用 RLE 压缩
    .ltiMaxWidth = 12,           // 最大宽度 12 像素
    .ltiMaxHeight = 24,          // 字体高度 24 像素
    .ltiOffSectionBlocks = 616,  // 区段块区偏移
    .ltiReserved = 0,
    .ltiOffLiteBits = 1536,      // 位图数据偏移
    .ltiSectionOff = {...}       // 区段偏移表
};
```

## 8. 格式版本历史

| 版本 | 日期 | 变更说明 |
|------|------|----------|
| **版本 1** | 当前 | LBF/LVF/LCF 三种格式，使用稀疏区段索引，Tag 3 字节 |

## 9. 三种格式对比

| 特性 | LBF（位图） | LVF（向量） | LCF（组合） |
|------|-------------|-------------|-------------|
| **数据类型** | 光栅位图 | 轮廓曲线 | 多个 LBF/LVF |
| **缩放特性** | 双线性插值缩放 | 无损缩放 | 取决于子项 |
| **文件体积** | 较大 | 较小 | 中等 |
| **渲染速度** | 最快 | 较慢（需光栅化） | 取决于子项 |
| **内存占用** | 较小 | 较大 | 取决于子项 |
| **适用场景** | 固定字号 UI | 可变字号、打印 | 混合场景 |

## 10. 解析/生成注意事项

### 10.1 解析注意事项

1. **字节序：** 所有多字节字段使用**小端序（Little Endian）**
2. **序列化：** 使用显式序列化函数，不依赖编译器内存对齐
3. **区段块解析：** 正确解析稀疏区段块结构
4. **VarInt 解码：** 正确处理变长整数编码
5. **压缩处理：** LBF 支持 RLE 压缩，需要正确解压
6. **标签解包：** LVF 标签需要正确解包

### 10.2 生成注意事项

1. **Unicode 区段划分：** 正确处理 146 个 Unicode 区段
2. **数据完整性：** 所有偏移必须正确计算
3. **归一化：** LVF 生成时必须将坐标缩放到 LVF_REF_HEIGHT
4. **压缩选择：** 根据数据特征选择是否启用压缩
5. **版本一致性：** 确保版本号与实现兼容

### 10.3 常见陷阱

1. **字节序错误：** 忘记使用小端序
2. **偏移计算错误：** 各区段偏移必须按顺序累加
3. **内存/文件偏移混用：** 未正确处理 RAM_MASK 标志
4. **坐标范围溢出：** LVF 坐标必须在 -64~63 范围内
5. **LCF 子项顺序：** LCF 解码时按优先级选择子项

## 11. API 参考

### 11.1 LBF 解码器

```c
// 创建解码器
LT_Decoder LiteBitFile_Decoder_New(LT_Loader loader, LT_Stream stream);

// 设置参数
int LiteBitFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);

// 获取字符总数
LT_UINT32 LiteBitFile_Decoder_GetCount(LT_Decoder decoder);

// 获取最大高度
LT_INT16 LiteBitFile_Decoder_GetMaxHeight(LT_Decoder decoder);

// 获取最大宽度
LT_INT16 LiteBitFile_Decoder_GetMaxWidth(LT_Decoder decoder);

// 设置字体大小
int LiteBitFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);

// 获取字符度量
int LiteBitFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);

// 解码字符位图
int LiteBitFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);

// 销毁解码器
void LiteBitFile_Decoder_Done(LT_Decoder decoder);
```

### 11.2 LBF 编码器

```c
// 创建编码器
LT_Encoder LiteBitFile_Encoder_New(LT_Creator creator, LT_Stream stream);

// 获取字符总数
LT_UINT32 LiteBitFile_Encoder_GetCount(LT_Encoder encoder);

// 设置参数
int LiteBitFile_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);

// 删除字符
int LiteBitFile_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);

// 编码字符
int LiteBitFile_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);

// 刷新到文件
int LiteBitFile_Encoder_Flush(LT_Encoder encoder);

// 销毁编码器
void LiteBitFile_Encoder_Done(LT_Encoder encoder);
```

### 11.3 LVF 解码器

```c
// 创建解码器
LT_Decoder LiteVecFile_Decoder_New(LT_Loader loader, LT_Stream stream);

// 设置参数
int LiteVecFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);

// 获取字符总数
LT_UINT32 LiteVecFile_Decoder_GetCount(LT_Decoder decoder);

// 获取最大高度
LT_INT16 LiteVecFile_Decoder_GetMaxHeight(LT_Decoder decoder);

// 获取最大宽度
LT_INT16 LiteVecFile_Decoder_GetMaxWidth(LT_Decoder decoder);

// 设置字体大小
int LiteVecFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);

// 获取字符度量
int LiteVecFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);

// 解码字符轮廓
LT_INT32 LiteVecFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);

// 销毁解码器
void LiteVecFile_Decoder_Done(LT_Decoder decoder);
```

### 11.4 LVF 编码器

```c
// 创建编码器
LT_Encoder LiteVecFile_Encoder_New(LT_Creator creator, LT_Stream stream);

// 获取字符总数
LT_UINT32 LiteVecFile_Encoder_GetCount(LT_Encoder encoder);

// 设置参数
int LiteVecFile_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);

// 删除字符
int LiteVecFile_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);

// 编码字符
int LiteVecFile_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);

// 刷新到文件
int LiteVecFile_Encoder_Flush(LT_Encoder encoder);

// 销毁编码器
void LiteVecFile_Encoder_Done(LT_Encoder encoder);
```

### 11.5 LCF 解码器

```c
// 创建解码器
LT_Decoder LiteCombineFile_Decoder_New(LT_Loader loader, LT_Stream stream);

// 设置参数
int LiteCombineFile_Decoder_SetParam(LT_Decoder decoder, LT_Param nParam, LT_UINT32 dwParam);

// 获取字符总数
LT_UINT32 LiteCombineFile_Decoder_GetCount(LT_Decoder decoder);

// 获取最大高度
LT_UINT16 LiteCombineFile_Decoder_GetMaxHeight(LT_Decoder decoder);

// 获取最大宽度
LT_UINT16 LiteCombineFile_Decoder_GetMaxWidth(LT_Decoder decoder);

// 设置字体大小
int LiteCombineFile_Decoder_SetFontSize(LT_Decoder decoder, LT_INT16 nFontSize);

// 获取字符度量
int LiteCombineFile_Decoder_GetMetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric);

// 解码字符
int LiteCombineFile_Decoder_Decode(LT_Decoder decoder, LT_UINT16 nCode, LT_Data pData);

// 销毁解码器
void LiteCombineFile_Decoder_Done(LT_Decoder decoder);
```

### 11.6 LCF 编码器

```c
// 创建编码器
LT_Encoder LiteCombineFile_Encoder_New(LT_Creator creator, LT_Stream stream);

// 获取字符总数
LT_UINT32 LiteCombineFile_Encoder_GetCount(LT_Encoder encoder);

// 设置参数
int LiteCombineFile_Encoder_SetParam(LT_Encoder encoder, LT_Param nParam, LT_UINT32 dwParam);

// 删除字符
int LiteCombineFile_Encoder_Delete(LT_Encoder encoder, LT_UINT16 nCode);

// 编码字符
int LiteCombineFile_Encoder_Encode(LT_Encoder encoder, LT_UINT16 nCode, LT_Data pData);

// 刷新到文件
int LiteCombineFile_Encoder_Flush(LT_Encoder encoder);

// 销毁编码器
void LiteCombineFile_Encoder_Done(LT_Encoder encoder);
```

## 12. 附录

### 12.1 序列化大小常量

| 常量 | 值 | 说明 |
|------|-----|------|
| LBF_FILE_VERSION | 1 | LBF 文件格式版本 |
| LBF_FILEHEADER_SERIALIZED_SIZE | 4 | LBF 文件头大小 |
| LBF_INFOHEADER_SERIALIZED_SIZE | 612 | LBF 信息头大小 |
| LBF_METRIC_REC_SIZE | 5 | LBF 度量记录大小 |
| LVF_FILE_VERSION | 1 | LVF 文件格式版本 |
| LVF_FILEHEADER_SERIALIZED_SIZE | 4 | LVF 文件头大小 |
| LVF_INFOHEADER_SERIALIZED_SIZE | 612 | LVF 信息头大小 |
| LVF_METRIC_REC_SIZE | 5 | LVF 度量记录大小 |
| LVF_POINT_SERIALIZED_SIZE | 2 | LVF 点大小 |
| LCF_FILE_VERSION | 1 | LCF 文件格式版本 |
| LCF_FILEHEADER_SERIALIZED_SIZE | 44 | LCF 文件头大小 |
| LCF_ITEM_MAX | 5 | LCF 最大子项数量 |

### 12.2 其他常量

```c
#define MAX_COUNT           0x10000      // 最大字符数（65536）
#define UNICODE_SECTION_NUM 146          // Unicode 区段数
#define LVF_REF_HEIGHT      60           // LVF 归一化参考高度
#define RAM_MASK            0x80000000   // RAM 索引标志
```

---

**文档版本：** 2.0
**最后更新：** 2026 年 5 月
**适用版本：** LBF/LVF/LCF 格式版本 1
**所属项目：** LiteType 字体引擎
