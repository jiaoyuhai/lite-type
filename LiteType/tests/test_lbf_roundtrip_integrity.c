/**
 * @file test_gbf_roundtrip_integrity.c
 * @brief GBF 编码、落盘、读取、解码完整性测试
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "LiteType.h"
#include "LiteBitFile.h"
#include "UnicodeSection.h"
#include "LiteTypeSerDes.h"
#include "test_utils.h"

/**
 * @brief 生成临时测试文件路径
 * @param ext 文件扩展名
 * @param outPath 输出缓冲区
 * @param outPathLen 输出缓冲区长度
 */
static void buildTempPath(const char* ext, char* outPath, size_t outPathLen)
{
    TEST_ASSERT(testBuildTempPath("gbf_integrity", ext, outPath, outPathLen) == 0);
}

/**
 * @brief 读取整个文件内容
 * @param path 文件路径
 * @param outSize 输出文件大小
 * @return 新分配的字节缓冲区，失败返回 NULL
 */
static LT_BYTE* readWholeFile(const char* path, LT_UINT32* outSize)
{
    size_t rawSize = 0;
    LT_BYTE* buffer = testReadWholeFile(path, &rawSize);

    if (outSize)
    {
        *outSize = (LT_UINT32)rawSize;
    }
    return buffer;
}

/**
 * @brief 比较两段字节流是否完全一致
 * @param label 对比标签
 * @param expected 期望字节流
 * @param expectedSize 期望长度
 * @param actual 实际字节流
 * @param actualSize 实际长度
 * @return 1 一致，0 不一致
 */
static int bytesEqual(
    const char* label,
    const LT_BYTE* expected,
    LT_UINT32 expectedSize,
    const LT_BYTE* actual,
    LT_UINT32 actualSize)
{
    return testCompareByteSequence(
        expected,
        (size_t)expectedSize,
        actual,
        (size_t)actualSize,
        label,
        TEST_STAGE_COMPARE,
        0);
}

/**
 * @brief 创建带有固定图案的测试位图
 * @param library LiteType 库
 * @param width 位图宽
 * @param height 位图高
 * @param bitcount 位深
 * @return 测试位图对象
 */
static LT_Bitmap createPatternBitmap(LTHANDLE library, LT_UINT16 width, LT_UINT16 height, LT_UINT16 bitcount)
{
    LT_Bitmap bitmap = LiteType_Bitmap_New(library, width, height, bitcount, NULL);
    int x;
    int y;

    if (!bitmap)
    {
        return NULL;
    }

    bitmap->xoffset = -1;
    bitmap->yoffset = 2;
    bitmap->advance = (LT_INT16)(width + 1);
    bitmap->fontheight = (LT_INT16)height;

    if (bitcount == 8)
    {
        for (y = 0; y < height; y++)
        {
            for (x = 0; x < width; x++)
            {
                bitmap->buffer[y * bitmap->pitch + x] = (LT_BYTE)(((x * 17) + (y * 29) + (x ^ y)) & 0xFF);
            }
        }
    }
    else
    {
        for (y = 0; y < height; y++)
        {
            for (x = 0; x < width; x++)
            {
                if (((x + y) % 3) != 0)
                {
                    bitmap->buffer[y * bitmap->pitch + (x >> 3)] |= (LT_BYTE)(0x80 >> (x & 7));
                }
            }
        }
    }

    return bitmap;
}

/**
 * @brief 复刻 GBF 8bit 压缩逻辑，构造测试侧期望 payload
 * @param pOutData 输出缓冲区，可为 NULL 仅计算长度
 * @param pnInOutLen 输入为缓冲区容量，输出为压缩后长度
 * @param pInData 输入数据
 * @param nInDataLen 输入长度
 * @return 0 成功，-1 失败
 */
static int compressBytesForExpected(LT_BYTE* pOutData, LT_INT32* pnInOutLen, const LT_BYTE* pInData, LT_INT32 nInDataLen)
{
    LT_INT32 i = 0;
    LT_INT32 nCompressLen = 0;
    const LT_INT32 nMaxChunkLen = 128;

    if (!pnInOutLen)
    {
        return -1;
    }

    if (!pInData || nInDataLen <= 0)
    {
        *pnInOutLen = 0;
        return 0;
    }

    while (i < nInDataLen)
    {
        LT_INT32 nRunLen = 1;
        while ((i + nRunLen) < nInDataLen
            && pInData[i + nRunLen] == pInData[i]
            && nRunLen < nMaxChunkLen)
        {
            nRunLen++;
        }

        if (nRunLen >= 2)
        {
            if (pOutData)
            {
                pOutData[nCompressLen] = (LT_BYTE)(0x80 | (nRunLen - 1));
                pOutData[nCompressLen + 1] = pInData[i];
            }
            nCompressLen += 2;
            i += nRunLen;
            continue;
        }

        {
            LT_INT32 nLiteralStart = i;
            LT_INT32 nLiteralLen = 1;

            i++;
            while (i < nInDataLen && nLiteralLen < nMaxChunkLen)
            {
                nRunLen = 1;
                while ((i + nRunLen) < nInDataLen
                    && pInData[i + nRunLen] == pInData[i]
                    && nRunLen < nMaxChunkLen)
                {
                    nRunLen++;
                }

                if (nRunLen >= 2)
                {
                    break;
                }

                nLiteralLen++;
                i++;
            }

            if (pOutData)
            {
                pOutData[nCompressLen] = (LT_BYTE)(nLiteralLen - 1);
                memcpy(pOutData + nCompressLen + 1, pInData + nLiteralStart, (size_t)nLiteralLen);
            }
            nCompressLen += (1 + nLiteralLen);
        }
    }

    *pnInOutLen = nCompressLen;
    return 0;
}

/**
 * @brief 按 GBF 真正写盘规则构造单字形 payload
 * @param bitmap 位图对象
 * @param compress 是否压缩
 * @param outPayload 输出 payload 缓冲区
 * @param outPayloadSize 输出 payload 长度
 * @return 1 成功，0 失败
 */
static int buildExpectedPayload(
    LT_Bitmap bitmap,
    LT_BOOL compress,
    LT_BYTE** outPayload,
    LT_UINT32* outPayloadSize)
{
    LT_UINT32 rawSize;
    LT_BYTE* payload;

    if (!bitmap || !outPayload || !outPayloadSize)
    {
        return 0;
    }

    rawSize = LiteType_CalcBitmapBufferSize(bitmap->width, bitmap->height, bitmap->bitcount);
    if (compress && bitmap->bitcount == 8)
    {
        LT_INT32 compressedCapacity = (LT_INT32)(rawSize * 2);
        LT_INT32 compressedSize = compressedCapacity;

        payload = (LT_BYTE*)malloc((size_t)compressedCapacity + sizeof(LBF_Length));
        if (!payload)
        {
            return 0;
        }

        if (compressBytesForExpected(payload + sizeof(LBF_Length), &compressedSize, bitmap->buffer, (LT_INT32)rawSize) != 0)
        {
            free(payload);
            return 0;
        }

        LiteTypeSerDes_WriteU16(payload, (LT_UINT16)compressedSize);
        *outPayload = payload;
        *outPayloadSize = (LT_UINT32)compressedSize + sizeof(LBF_Length);
        return 1;
    }

    payload = (LT_BYTE*)malloc(rawSize);
    if (!payload)
    {
        return 0;
    }

    memcpy(payload, bitmap->buffer, rawSize);
    *outPayload = payload;
    *outPayloadSize = rawSize;
    return 1;
}

/**
 * @brief GBF 磁盘字形定位结果
 */
typedef struct LBF_GlyphDiskViewRec_
{
    LT_UINT16 sectionIndex;
    LBF_Index sectionOffset;
    LT_UINT16 nActive;
    LT_UINT16 mapIndex;
    LT_UINT32 blockSize;
    LT_UINT32 offsetEntrySize;
    LBF_Offset payloadOffset;
    LT_UINT32 payloadStart;
    LBF_MetricRec metric;
} LBF_GlyphDiskViewRec;

/**
 * @brief 按编码器真实布局构造区段块期望字节
 * @param codes 码点数组
 * @param bitmaps 位图数组
 * @param offsets payload 相对偏移数组
 * @param count 字形数量
 * @param outBlock 输出区段块缓冲区
 * @param outBlockSize 输出区段块大小
 * @return 1 成功，0 失败
 */
static int buildExpectedSectionBlock(
    const LT_UINT16* codes,
    LT_Bitmap const* bitmaps,
    const LT_UINT32* offsets,
    LT_UINT16 count,
    LT_BYTE** outBlock,
    LT_UINT32* outBlockSize)
{
    LT_UINT32 blockSize = 2;
    LT_UINT16 i;
    LT_BYTE* block;
    LT_BYTE* pWrite;

    if (!codes || !bitmaps || !offsets || !outBlock || !outBlockSize || count == 0)
    {
        return 0;
    }

    blockSize += (LT_UINT32)count * 2;
    blockSize += (LT_UINT32)count * LBF_METRIC_REC_SIZE;
    for (i = 0; i < count; i++)
    {
        blockSize += LiteTypeVarInt_EncodedSize(offsets[i]);
    }

    block = (LT_BYTE*)malloc(blockSize);
    if (!block)
    {
        return 0;
    }

    pWrite = block;
    LiteTypeSerDes_WriteU16(pWrite, count);
    pWrite += 2;

    for (i = 0; i < count; i++)
    {
        LiteTypeSerDes_WriteU16(pWrite, codes[i]);
        pWrite += 2;
    }

    for (i = 0; i < count; i++)
    {
        LBF_MetricRec metric;
        metric.width = (LBF_Width)bitmaps[i]->width;
        metric.height = (LBF_Height)bitmaps[i]->height;
        metric.xoffset = (LBF_XOffset)bitmaps[i]->xoffset;
        metric.yoffset = (LBF_YOffset)bitmaps[i]->yoffset;
        metric.advance = (LBF_Advance)bitmaps[i]->advance;
        LBF_Metric_Serialize(&metric, pWrite);
        pWrite += LBF_METRIC_REC_SIZE;
    }

    for (i = 0; i < count; i++)
    {
        pWrite = LiteTypeVarInt_Write(pWrite, offsets[i]);
    }

    *outBlock = block;
    *outBlockSize = blockSize;
    return 1;
}

/**
 * @brief 解析文件中的稀疏区段块，定位指定码点的 offset 表项和 payload
 * @param fileData 文件字节
 * @param fileSize 文件大小
 * @param infoHeader 信息头
 * @param code 字符编码
 * @param outView 输出定位结果
 * @return 1 成功，0 失败
 */
static int locateGlyphDiskView(
    const LT_BYTE* fileData,
    LT_UINT32 fileSize,
    const LITEBITINFOHEADER* infoHeader,
    LT_UINT16 code,
    LBF_GlyphDiskViewRec* outView)
{
    const LT_UINT32 dataBase = LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE;
    const LT_UINT32 sectionAreaSize = infoHeader->ltiOffLiteBits - infoHeader->ltiOffSectionBlocks;
    const LT_UINT16 sectionIndex = UnicodeSection_GetIndex(code);
    LBF_Index sectionOffset;
    const LT_BYTE* sectionBase;
    const LT_BYTE* sectionEnd;
    const LT_BYTE* pBlock;
    const LT_BYTE* pRead;
    LT_UINT16 nActive;
    LT_INT16 mapIndex = -1;
    LT_UINT16 i;

    if (!fileData || !infoHeader || !outView)
    {
        return 0;
    }

    if (fileSize < dataBase || infoHeader->ltiOffLiteBits < infoHeader->ltiOffSectionBlocks)
    {
        return 0;
    }

    if (sectionIndex >= UNICODE_SECTION_NUM)
    {
        return 0;
    }

    sectionOffset = infoHeader->ltiSectionOff.ltSectionOff[sectionIndex];
    if (sectionOffset == 0 || sectionAreaSize == 0 || sectionOffset > sectionAreaSize)
    {
        return 0;
    }

    sectionBase = fileData + dataBase + infoHeader->ltiOffSectionBlocks;
    sectionEnd = fileData + dataBase + infoHeader->ltiOffLiteBits;
    if ((LT_UINT32)(sectionEnd - fileData) > fileSize)
    {
        return 0;
    }

    pBlock = sectionBase + (sectionOffset - 1);
    if ((size_t)(sectionEnd - pBlock) < 2)
    {
        return 0;
    }

    pRead = pBlock;
    nActive = LiteTypeSerDes_ReadU16(pRead);
    pRead += 2;
    if ((size_t)(sectionEnd - pRead) < (size_t)nActive * 2 + (size_t)nActive * LBF_METRIC_REC_SIZE)
    {
        return 0;
    }

    for (i = 0; i < nActive; i++)
    {
        if (LiteTypeSerDes_ReadU16(pRead + i * 2) == code)
        {
            mapIndex = (LT_INT16)i;
            break;
        }
    }
    if (mapIndex < 0)
    {
        return 0;
    }

    pRead += (size_t)nActive * 2;
    LBF_Metric_Deserialize(&outView->metric, pRead + (size_t)mapIndex * LBF_METRIC_REC_SIZE);
    pRead += (size_t)nActive * LBF_METRIC_REC_SIZE;

    for (i = 0; i < nActive; i++)
    {
        const LT_BYTE* pNext;
        LT_UINT32 offsetValue = 0;
        const LT_BYTE* pCurrent = pRead;

        pNext = LiteTypeVarInt_ReadSafe(pRead, sectionEnd, &offsetValue);
        if (!pNext)
        {
            return 0;
        }

        if (i == (LT_UINT16)mapIndex)
        {
            outView->offsetEntrySize = (LT_UINT32)(pNext - pCurrent);
            outView->payloadOffset = (LBF_Offset)offsetValue;
        }

        pRead = pNext;
    }

    outView->sectionIndex = sectionIndex;
    outView->sectionOffset = sectionOffset;
    outView->nActive = nActive;
    outView->mapIndex = (LT_UINT16)mapIndex;
    outView->blockSize = (LT_UINT32)(pRead - pBlock);
    outView->payloadStart = dataBase + infoHeader->ltiOffLiteBits + outView->payloadOffset;

    if (outView->payloadStart > fileSize)
    {
        return 0;
    }

    return 1;
}

/**
 * @brief 断言单字形 GBF 文件的头部、区段块、offset 表与 payload 都与期望完全一致
 * @param path 文件路径
 * @param code 字符编码
 * @param bitmap 位图对象
 * @param compress 是否压缩
 * @return 1 一致，0 不一致
 */
static int verifySingleGlyphByteLayout(const char* path, LT_UINT16 code, LT_Bitmap bitmap, LT_BOOL compress)
{
    LT_UINT32 fileSize = 0;
    LT_BYTE* fileData = readWholeFile(path, &fileSize);
    LiteBitFileHEADER fileHeader;
    LITEBITINFOHEADER infoHeader;
    LBF_GlyphDiskViewRec diskView;
    LT_BYTE* expectedPayload = NULL;
    LT_UINT32 expectedPayloadSize = 0;
    LT_BYTE* expectedBlock = NULL;
    LT_UINT32 expectedBlockSize = 0;
    LT_UINT16 codes[1];
    LT_Bitmap bitmaps[1];
    LT_UINT32 offsets[1];
    int matched = 0;

    if (!fileData || fileSize < (LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE))
    {
        free(fileData);
        return 0;
    }

    LBF_FileHeader_Deserialize(&fileHeader, fileData);
    LBF_InfoHeader_Deserialize(&infoHeader, fileData + LBF_FILEHEADER_SERIALIZED_SIZE);
    if (!buildExpectedPayload(bitmap, compress, &expectedPayload, &expectedPayloadSize))
    {
        free(fileData);
        return 0;
    }

    codes[0] = code;
    bitmaps[0] = bitmap;
    offsets[0] = 0;
    if (!buildExpectedSectionBlock(codes, bitmaps, offsets, 1, &expectedBlock, &expectedBlockSize))
    {
        free(expectedPayload);
        free(fileData);
        return 0;
    }

    if (!locateGlyphDiskView(fileData, fileSize, &infoHeader, code, &diskView))
    {
        free(expectedBlock);
        free(expectedPayload);
        free(fileData);
        return 0;
    }

    matched =
        fileHeader.lbfTag[0] == 'l'
        && fileHeader.lbfTag[1] == 'b'
        && fileHeader.lbfTag[2] == 'f'
        && fileHeader.lbfVersion == LBF_FILE_VERSION
        && infoHeader.ltiSize == LBF_INFOHEADER_SERIALIZED_SIZE
        && infoHeader.ltiCount == 1
        && infoHeader.ltiBitCount == bitmap->bitcount
        && infoHeader.ltiCompression == ((compress && bitmap->bitcount == 8) ? 1 : 0)
        && infoHeader.ltiMaxWidth == bitmap->width
        && infoHeader.ltiMaxHeight == bitmap->fontheight
        && infoHeader.ltiOffSectionBlocks == 0
        && infoHeader.ltiOffLiteBits == expectedBlockSize
        && diskView.sectionIndex == UnicodeSection_GetIndex(code)
        && diskView.sectionOffset == 1
        && diskView.nActive == 1
        && diskView.mapIndex == 0
        && diskView.blockSize == expectedBlockSize
        && diskView.offsetEntrySize == LiteTypeVarInt_EncodedSize(0)
        && diskView.payloadOffset == 0
        && diskView.metric.width == (LBF_Width)bitmap->width
        && diskView.metric.height == (LBF_Height)bitmap->height
        && diskView.metric.xoffset == (LBF_XOffset)bitmap->xoffset
        && diskView.metric.yoffset == (LBF_YOffset)bitmap->yoffset
        && diskView.metric.advance == (LBF_Advance)bitmap->advance
        && fileSize == (LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE + expectedBlockSize + expectedPayloadSize);

    if (matched)
    {
        matched = bytesEqual(
            "single_glyph_section_block",
            expectedBlock,
            expectedBlockSize,
            fileData + LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffSectionBlocks,
            expectedBlockSize);
    }

    if (matched && diskView.payloadStart + expectedPayloadSize <= fileSize)
    {
        matched = bytesEqual(
            "single_glyph_payload",
            expectedPayload,
            expectedPayloadSize,
            fileData + diskView.payloadStart,
            expectedPayloadSize);
    }

    free(expectedBlock);
    free(expectedPayload);
    free(fileData);
    return matched;
}

/**
 * @brief 把单字形写入 gbf 文件
 * @param library LiteType 库
 * @param path 输出路径
 * @param code 字符编码
 * @param bitmap 字形位图
 * @param compress 是否启用压缩
 * @return 0 成功，-1 失败
 */
static int writeSingleGlyphFile(LTHANDLE library, const char* path, LT_UINT16 code, LT_Bitmap bitmap, LT_BOOL compress)
{
    LTHANDLE creator = LiteType_Creator_New(library, path);
    LT_DataRec data;
    int ret = -1;

    if (!creator)
    {
        return -1;
    }

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, (LT_UINT32)bitmap->bitcount);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, (LT_UINT32)compress);

    data.format = LT_FORMAT_BITMAP;
    data.data = bitmap;
    data.length = LiteType_CalcBitmapBufferSize(bitmap->width, bitmap->height, bitmap->bitcount);

    if (LiteType_Creator_SaveChar(creator, code, &data) == 0)
    {
        ret = LiteType_Creator_Flush(creator);
    }

    LiteType_Creator_Done(creator);
    return ret;
}

/**
 * @brief 把两个字形写入同一个 gbf 文件
 * @param library LiteType 库
 * @param path 输出路径
 * @param code1 第一个字符编码
 * @param bitmap1 第一个字形位图
 * @param code2 第二个字符编码
 * @param bitmap2 第二个字形位图
 * @param compress 是否启用压缩
 * @return 0 成功，-1 失败
 */
static int writeTwoGlyphFile(
    LTHANDLE library,
    const char* path,
    LT_UINT16 code1,
    LT_Bitmap bitmap1,
    LT_UINT16 code2,
    LT_Bitmap bitmap2,
    LT_BOOL compress)
{
    LTHANDLE creator = LiteType_Creator_New(library, path);
    LT_DataRec data;
    int ret = -1;

    if (!creator)
    {
        return -1;
    }

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, (LT_UINT32)bitmap1->bitcount);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, (LT_UINT32)compress);

    data.format = LT_FORMAT_BITMAP;
    data.length = LiteType_CalcBitmapBufferSize(bitmap1->width, bitmap1->height, bitmap1->bitcount);
    data.data = bitmap1;
    if (LiteType_Creator_SaveChar(creator, code1, &data) == 0)
    {
        data.length = LiteType_CalcBitmapBufferSize(bitmap2->width, bitmap2->height, bitmap2->bitcount);
        data.data = bitmap2;
        if (LiteType_Creator_SaveChar(creator, code2, &data) == 0)
        {
            ret = LiteType_Creator_Flush(creator);
        }
    }

    LiteType_Creator_Done(creator);
    return ret;
}

/**
 * @brief 读取单字形并返回布局后的位图
 * @param library LiteType 库
 * @param path 文件路径
 * @param code 字符编码
 * @param size 字号
 * @param bitcount 输出位深
 * @param outLoader 输出 loader
 * @param outLayout 输出 layout
 * @param outBitmap 输出位图
 * @return 0 成功，-1 失败
 */
static int loadSingleGlyphBitmap(
    LTHANDLE library,
    const char* path,
    LT_UINT16 code,
    LT_INT16 size,
    LT_INT16 bitcount,
    LTHANDLE* outLoader,
    LTHANDLE* outLayout,
    LT_Bitmap* outBitmap)
{
    LTHANDLE loader = LiteType_Loader_New(library, path);
    LTHANDLE layout;
    LT_Bitmap bitmap = NULL;

    if (!loader)
    {
        return -1;
    }

    LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
    layout = LiteType_Layout_New(loader, size, bitcount, 0, 0);
    if (!layout)
    {
        LiteType_Loader_Done(loader);
        return -1;
    }

    if (LiteType_Layout_LoadChar(layout, code, &bitmap) != 0 || !bitmap)
    {
        LiteType_Layout_Done(layout);
        LiteType_Loader_Done(loader);
        return -1;
    }

    *outLoader = loader;
    *outLayout = layout;
    *outBitmap = bitmap;
    return 0;
}

/**
 * @brief 校验磁盘头部字节与规范化序列化结果一致
 * @param path 文件路径
 * @return 1 一致，0 不一致
 */
static int verifyHeaderBytes(const char* path)
{
    LT_UINT32 fileSize = 0;
    LT_BYTE* fileData = readWholeFile(path, &fileSize);
    LiteBitFileHEADER fileHeader;
    LITEBITINFOHEADER infoHeader;
    LT_BYTE normalized[LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE];
    int matched = 0;

    if (!fileData || fileSize < sizeof(normalized))
    {
        free(fileData);
        return 0;
    }

    LBF_FileHeader_Deserialize(&fileHeader, fileData);
    LBF_InfoHeader_Deserialize(&infoHeader, fileData + LBF_FILEHEADER_SERIALIZED_SIZE);
    LBF_FileHeader_Serialize(&fileHeader, normalized);
    LBF_InfoHeader_Serialize(&infoHeader, normalized + LBF_FILEHEADER_SERIALIZED_SIZE);

    matched = (memcmp(fileData, normalized, sizeof(normalized)) == 0);
    free(fileData);
    return matched;
}

/**
 * @brief 断言双字形 GBF 文件的区段块、offset 递增关系与 payload 字节都稳定
 * @param path 文件路径
 * @param code1 第一个码点
 * @param bitmap1 第一个位图
 * @param code2 第二个码点
 * @param bitmap2 第二个位图
 * @param compress 是否压缩
 * @return 1 一致，0 不一致
 */
static int verifyTwoGlyphByteLayout(
    const char* path,
    LT_UINT16 code1,
    LT_Bitmap bitmap1,
    LT_UINT16 code2,
    LT_Bitmap bitmap2,
    LT_BOOL compress)
{
    LT_UINT32 fileSize = 0;
    LT_BYTE* fileData = readWholeFile(path, &fileSize);
    LiteBitFileHEADER fileHeader;
    LITEBITINFOHEADER infoHeader;
    LBF_GlyphDiskViewRec firstView;
    LBF_GlyphDiskViewRec secondView;
    LT_BYTE* expectedPayload1 = NULL;
    LT_BYTE* expectedPayload2 = NULL;
    LT_UINT32 expectedPayloadSize1 = 0;
    LT_UINT32 expectedPayloadSize2 = 0;
    LT_BYTE* expectedBlock = NULL;
    LT_UINT32 expectedBlockSize = 0;
    LT_UINT16 codes[2];
    LT_Bitmap bitmaps[2];
    LT_UINT32 offsets[2];
    int matched = 0;

    if (!fileData || fileSize < (LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE))
    {
        free(fileData);
        return 0;
    }

    if (!buildExpectedPayload(bitmap1, compress, &expectedPayload1, &expectedPayloadSize1)
        || !buildExpectedPayload(bitmap2, compress, &expectedPayload2, &expectedPayloadSize2))
    {
        free(expectedPayload1);
        free(expectedPayload2);
        free(fileData);
        return 0;
    }

    codes[0] = code1;
    codes[1] = code2;
    bitmaps[0] = bitmap1;
    bitmaps[1] = bitmap2;
    offsets[0] = 0;
    offsets[1] = expectedPayloadSize1;
    if (!buildExpectedSectionBlock(codes, bitmaps, offsets, 2, &expectedBlock, &expectedBlockSize))
    {
        free(expectedPayload1);
        free(expectedPayload2);
        free(fileData);
        return 0;
    }

    LBF_FileHeader_Deserialize(&fileHeader, fileData);
    LBF_InfoHeader_Deserialize(&infoHeader, fileData + LBF_FILEHEADER_SERIALIZED_SIZE);
    if (!locateGlyphDiskView(fileData, fileSize, &infoHeader, code1, &firstView)
        || !locateGlyphDiskView(fileData, fileSize, &infoHeader, code2, &secondView))
    {
        free(expectedBlock);
        free(expectedPayload1);
        free(expectedPayload2);
        free(fileData);
        return 0;
    }

    matched =
        fileHeader.lbfTag[0] == 'l'
        && fileHeader.lbfTag[1] == 'b'
        && fileHeader.lbfTag[2] == 'f'
        && fileHeader.lbfVersion == LBF_FILE_VERSION
        && infoHeader.ltiCount == 2
        && infoHeader.ltiOffSectionBlocks == 0
        && infoHeader.ltiOffLiteBits == expectedBlockSize
        && firstView.sectionIndex == secondView.sectionIndex
        && firstView.sectionOffset == 1
        && secondView.sectionOffset == 1
        && firstView.nActive == 2
        && secondView.nActive == 2
        && firstView.mapIndex == 0
        && secondView.mapIndex == 1
        && firstView.payloadOffset == 0
        && secondView.payloadOffset == expectedPayloadSize1
        && secondView.payloadStart == firstView.payloadStart + expectedPayloadSize1
        && fileSize == (LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE + expectedBlockSize + expectedPayloadSize1 + expectedPayloadSize2);

    if (matched)
    {
        matched = bytesEqual(
            "two_glyph_section_block",
            expectedBlock,
            expectedBlockSize,
            fileData + LBF_FILEHEADER_SERIALIZED_SIZE + LBF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffSectionBlocks,
            expectedBlockSize);
    }

    if (matched)
    {
        matched = bytesEqual(
            "first_glyph_payload",
            expectedPayload1,
            expectedPayloadSize1,
            fileData + firstView.payloadStart,
            expectedPayloadSize1);
    }

    if (matched)
    {
        matched = bytesEqual(
            "second_glyph_payload",
            expectedPayload2,
            expectedPayloadSize2,
            fileData + secondView.payloadStart,
            expectedPayloadSize2);
    }

    free(expectedBlock);
    free(expectedPayload1);
    free(expectedPayload2);
    free(fileData);
    return matched;
}

/**
 * @brief 复用解码结果重新编码，并比较两个文件是否完全一致
 * @param library LiteType 库
 * @param srcPath 原始文件
 * @param dstPath 重新编码输出文件
 * @param code 字符编码
 * @param size 字号
 * @param bitcount 位深
 * @param compress 是否压缩
 * @return 1 一致，0 不一致
 */
static int rewriteAndCompareFile(
    LTHANDLE library,
    const char* srcPath,
    const char* dstPath,
    LT_UINT16 code,
    LT_INT16 size,
    LT_INT16 bitcount,
    LT_BOOL compress)
{
    LTHANDLE loader = NULL;
    LTHANDLE layout = NULL;
    LT_Bitmap bitmap = NULL;
    LT_UINT32 srcSize = 0;
    LT_UINT32 dstSize = 0;
    LT_BYTE* srcData = NULL;
    LT_BYTE* dstData = NULL;
    int matched = 0;

    if (loadSingleGlyphBitmap(library, srcPath, code, size, bitcount, &loader, &layout, &bitmap) != 0)
    {
        return 0;
    }

    if (writeSingleGlyphFile(library, dstPath, code, bitmap, compress) != 0)
    {
        LiteType_Layout_Done(layout);
        LiteType_Loader_Done(loader);
        return 0;
    }

    srcData = readWholeFile(srcPath, &srcSize);
    dstData = readWholeFile(dstPath, &dstSize);
    if (srcData && dstData && srcSize == dstSize && memcmp(srcData, dstData, srcSize) == 0)
    {
        matched = 1;
    }

    free(srcData);
    free(dstData);
    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    return matched;
}

/**
 * @brief 执行一次完整 round-trip 完整性测试
 * @param width 字形宽度
 * @param height 字形高度
 * @param bitcount 位深
 * @param compress 是否压缩
 * @param code 字符编码
 */
static void runRoundtripCase(LT_UINT16 width, LT_UINT16 height, LT_UINT16 bitcount, LT_BOOL compress, LT_UINT16 code)
{
    LTHANDLE library = LiteType_Init();
    LT_Bitmap srcBitmap;
    LTHANDLE loader = NULL;
    LTHANDLE layout = NULL;
    LT_Bitmap decodedBitmap = NULL;
    char srcPath[MAX_PATH];
    char dstPath[MAX_PATH];
    LT_UINT32 srcBytes;

    printf(
        "Roundtrip case: code=0x%04X width=%u height=%u bitcount=%u compress=%u\n",
        code,
        width,
        height,
        bitcount,
        compress);

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    srcBitmap = createPatternBitmap(library, width, height, bitcount);
    TEST_ASSERT(srcBitmap != NULL);
    if (!srcBitmap)
    {
        LiteType_Done(library);
        return;
    }

    buildTempPath("lbf", srcPath, sizeof(srcPath));
    buildTempPath("lbf", dstPath, sizeof(dstPath));

    TEST_ASSERT(writeSingleGlyphFile(library, srcPath, code, srcBitmap, compress) == 0);
    TEST_ASSERT(verifyHeaderBytes(srcPath) == 1);
    TEST_ASSERT(verifySingleGlyphByteLayout(srcPath, code, srcBitmap, compress) == 1);

    if (loadSingleGlyphBitmap(library, srcPath, code, srcBitmap->fontheight, bitcount, &loader, &layout, &decodedBitmap) == 0)
    {
        srcBytes = LiteType_CalcBitmapBufferSize(srcBitmap->width, srcBitmap->height, srcBitmap->bitcount);

        TEST_ASSERT(decodedBitmap->width == srcBitmap->width);
        TEST_ASSERT(decodedBitmap->height == srcBitmap->height);
        TEST_ASSERT(decodedBitmap->pitch == srcBitmap->pitch);
        TEST_ASSERT(decodedBitmap->xoffset == srcBitmap->xoffset);
        TEST_ASSERT(decodedBitmap->yoffset == srcBitmap->yoffset);
        TEST_ASSERT(decodedBitmap->advance == srcBitmap->advance);
        TEST_ASSERT(memcmp(decodedBitmap->buffer, srcBitmap->buffer, srcBytes) == 0);
        TEST_ASSERT(verifySingleGlyphByteLayout(srcPath, code, decodedBitmap, compress) == 1);

        LiteType_Layout_Done(layout);
        LiteType_Loader_Done(loader);
    }
    else
    {
        printf("Load failed: %s\n", srcPath);
        TEST_ASSERT(0);
    }

    TEST_ASSERT(rewriteAndCompareFile(library, srcPath, dstPath, code, srcBitmap->fontheight, bitcount, compress) == 1);
    TEST_ASSERT(verifyHeaderBytes(dstPath) == 1);
    TEST_ASSERT(verifySingleGlyphByteLayout(dstPath, code, srcBitmap, compress) == 1);

    DeleteFileA(srcPath);
    DeleteFileA(dstPath);
    LiteType_Bitmap_Done(library, srcBitmap);
    LiteType_Done(library);
}

static void test_roundtrip_8bit_uncompressed(void)
{
    runRoundtripCase(11, 9, 8, LT_FALSE, (LT_UINT16)L'R');
}

static void test_roundtrip_8bit_compressed(void)
{
    runRoundtripCase(13, 10, 8, LT_TRUE, (LT_UINT16)L'S');
}

static void test_roundtrip_1bit_non_aligned_width(void)
{
    runRoundtripCase(13, 7, 1, LT_FALSE, (LT_UINT16)L'T');
}

static void test_second_glyph_large_offset_roundtrip(void)
{
    LTHANDLE library = LiteType_Init();
    LT_Bitmap firstBitmap;
    LT_Bitmap secondBitmap;
    LTHANDLE loader = NULL;
    LTHANDLE layout = NULL;
    LT_Bitmap decodedBitmap = NULL;
    char path[MAX_PATH];
    LT_UINT32 secondBytes;

    printf("Roundtrip case: second glyph large relative offset\n");

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    firstBitmap = createPatternBitmap(library, 80, 80, 8);
    secondBitmap = createPatternBitmap(library, 17, 11, 8);
    TEST_ASSERT(firstBitmap != NULL);
    TEST_ASSERT(secondBitmap != NULL);
    if (!firstBitmap || !secondBitmap)
    {
        if (firstBitmap) LiteType_Bitmap_Done(library, firstBitmap);
        if (secondBitmap) LiteType_Bitmap_Done(library, secondBitmap);
        LiteType_Done(library);
        return;
    }
    secondBitmap->fontheight = firstBitmap->fontheight;

    buildTempPath("lbf", path, sizeof(path));
    TEST_ASSERT(writeTwoGlyphFile(library, path, (LT_UINT16)L'A', firstBitmap, (LT_UINT16)L'B', secondBitmap, LT_FALSE) == 0);
    TEST_ASSERT(verifyHeaderBytes(path) == 1);
    TEST_ASSERT(verifyTwoGlyphByteLayout(path, (LT_UINT16)L'A', firstBitmap, (LT_UINT16)L'B', secondBitmap, LT_FALSE) == 1);

    if (loadSingleGlyphBitmap(library, path, (LT_UINT16)L'B', firstBitmap->fontheight, secondBitmap->bitcount, &loader, &layout, &decodedBitmap) == 0)
    {
        secondBytes = LiteType_CalcBitmapBufferSize(decodedBitmap->width, decodedBitmap->height, decodedBitmap->bitcount);
        TEST_ASSERT(decodedBitmap != NULL);
        TEST_ASSERT(secondBytes > 0);
        TEST_ASSERT(decodedBitmap->width == secondBitmap->width);
        TEST_ASSERT(decodedBitmap->height == secondBitmap->height);
        TEST_ASSERT(decodedBitmap->pitch == secondBitmap->pitch);
        TEST_ASSERT(decodedBitmap->xoffset == secondBitmap->xoffset);
        TEST_ASSERT(decodedBitmap->yoffset == secondBitmap->yoffset);
        TEST_ASSERT(decodedBitmap->advance == secondBitmap->advance);
        TEST_ASSERT(memcmp(decodedBitmap->buffer, secondBitmap->buffer, secondBytes) == 0);
        LiteType_Layout_Done(layout);
        LiteType_Loader_Done(loader);
    }
    else
    {
        printf("Load second glyph failed: %s\n", path);
        TEST_ASSERT(0);
    }

    DeleteFileA(path);
    LiteType_Bitmap_Done(library, firstBitmap);
    LiteType_Bitmap_Done(library, secondBitmap);
    LiteType_Done(library);
}

int main(void)
{
    TestTimer timer;

    testResetCounts();
    testTimerStart(&timer);
    printf("=== GBF Roundtrip Integrity Tests ===\n\n");

    test_roundtrip_8bit_uncompressed();
    test_roundtrip_8bit_compressed();
    test_roundtrip_1bit_non_aligned_width();
    test_second_glyph_large_offset_roundtrip();

    printTestSummaryTimed("GBF Roundtrip Integrity Tests", &timer);
    return g_nFailed > 0 ? 1 : 0;
}
