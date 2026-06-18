# 变更日志

## [未发布]

### 修复
- 修复度量缩放除法 round-down 导致窄字符缺像素显示空间的 Bug
  - 根因：度量（width/height/xoffset/yoffset/advance）和轮廓点（X/Y 26.6 定点）缩放使用 C 整数除法截断（round-down），对窄字符（如 `i`、`l`、`I`）的 width/advance 而言，少 1 像素就可能导致光栅化时显示空间不足、字形被裁剪
  - 修复：全部改用 `LT_CEIL_DIV`（向上取整除法），保证像素空间充足
  - 新增 `LT_ScaleMetricValue` / `LT_ScaleOutlinePoint` 两个 `static __inline` 辅助函数，统一向上取整语义
  - 修改 LiteType.h（新增辅助函数）
  - 修改 LiteTypeLayout.c（`LiteType_Layout_GetMetric`）
  - 修改 LiteVecFileDecoder.c（`LiteVecFile_Decoder_GetMetric`）
  - 修改 LiteVecCommon.c（`LiteVec_Outline_NewByLT` 和 `LiteType_Outline_NewByLVF`）
- 修复 LCF 解码器 FindLoader 传入 NULL metric 导致解码永远失败的严重 Bug
  - 根因：Decode 函数调用 FindLoader 时传入 NULL metric，而 LBF/LVF 的 GetMetric 均检查 if (!metric) return -1
  - 修复：Decode 函数在栈上分配临时 GB_MetricRec 传入 FindLoader
  - 修改 LiteCombineFileDecoder.c
- 修复 LCF 解码器缺少位图缩放回退机制的问题
  - 根因：FindLoader 只做位图 exact size 匹配和向量匹配，位图尺寸不匹配时直接跳过
  - 修复：在向量匹配后增加第三轮遍历，匹配任意尺寸的位图 loader（由 Layout 层负责缩放）
  - 优先级策略：位图 exact size > 向量 > 位图缩放回退
  - 修改 LiteCombineFileDecoder.c
- 优化 LCF 解码器 DetectItemType 频繁 Seek 的性能问题
  - 根因：FindLoader 每次调用都重复 Seek+Read 检测 item 类型
  - 修复：在 LCF_DecoderRec 中增加 gbItemType[LCF_ITEM_MAX] 缓存数组，Init 时一次性检测
  - 修改 LiteCombineFile.h、LiteCombineFileDecoder.c

### 新增
- 位图缩放算法升级：从最近邻插值（Nearest Neighbor）升级为双线性插值（Bilinear Interpolation）
  - 8bit→8bit 缩放：双线性插值，4 邻域加权平均，边缘平滑无锯齿
  - 8bit→1bit 缩放：先双线性插值做抗锯齿，再阈值化输出 1bit
  - 1bit→8bit 缩放：将 1bit 视为 0/255，双线性插值得平滑灰度
  - 1bit→1bit 缩放：保持最近邻（1bit 无法做灰度混合）
  - 修改 GreyBitLayout.c：BMP8Scale8 / BMP8Scale1 / BMP1Scale8 三个函数

### 新增
- LiteType_Layout 样式引擎：Bold（粗体）和 Italic（斜体）样式变换支持
  - 新增 ExpandForStyles 函数预扩展 bitmap，避免 Bold/Italic 像素裁剪
  - Layout_New 预计算样式扩展宽度，预分配 bitmap 和 tmpBuf，避免频繁 realloc
  - Bold：右移 nOff=height/32（上限 4）并叠加
  - Italic：每行偏移 nOff=(y>>2)-nHalfOffMax（范围 -nHalfOffMax~nHalfOffMax），行间平滑过渡
  - 支持 8bit 和 1bit 位深
  - 更新 xoffset/advance 度量值
  - 修改 LiteLayout.c

### 修复
- 修复 LBF 解码器在非压缩模式下位图数据读取错误的 Bug
  - 根因：解码器使用缩放后的尺寸计算数据读取大小，但文件中存储的是原始尺寸数据
  - 修改 LiteBitFileDecoder.c：Decode / GetMetric 函数移除度量缩放，直接返回原始值给 Layout 层
  - 修改 LiteLayout.c：ScaleBitmap 函数使用 src->height 作为缩放参考高度
- 修复 Bold/Italic 样式变换导致 bitmap 溢出的 Bug
  - 根因：Bold 右移叠加和 Italic 行偏移导致像素超出紧贴字型的 bitmap 边界
  - 解决方案：Layout_New 预分配满足最大样式扩展的 bitmap 和 tmpBuf；ExpandForStyles 在样式变换前将字形内容右移到正确位置
  - 修改 LiteLayout.c

