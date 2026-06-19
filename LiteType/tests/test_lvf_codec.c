#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "LiteType.h"
#include "LiteType_Def.h"
#include "LiteVecFile.h"
#include "LiteTypeSystem.h"
#include "test_utils.h"

static void buildTempPath(const char* ext, char* outPath, size_t outPathLen)
{
    TEST_ASSERT(testBuildTempPath("gvf_integrity", ext, outPath, outPathLen) == 0);
}

static LT_BYTE* readWholeFile(const char* path, LT_UINT32* outSize)
{
    size_t rawSize = 0;
    LT_BYTE* buffer = testReadWholeFile(path, &rawSize);

    if (outSize) {
        *outSize = (LT_UINT32)rawSize;
    }
    return buffer;
}

static void assertBytesMatch(
    const char* label,
    const LT_BYTE* expected,
    LT_UINT32 expectedSize,
    const LT_BYTE* actual,
    LT_UINT32 actualSize)
{
    assertByteSequenceEqual(
        expected,
        (size_t)expectedSize,
        actual,
        (size_t)actualSize,
        label,
        TEST_STAGE_COMPARE,
        0);
}

typedef struct LVF_GlyphDiskViewRec_
{
    LT_UINT16 sectionIndex;
    LVF_Index sectionOffset;
    LT_UINT16 nActive;
    LT_UINT16 mapIndex;
    LT_UINT32 blockSize;
    LT_UINT32 offsetEntrySize;
    LVF_Offset payloadOffset;
    LT_UINT32 payloadStart;
    LVF_MetricRec metric;
} LVF_GlyphDiskViewRec;

static LT_UINT32 normalizeOutlineToGVFBytes(
    LTHANDLE library, LT_Outline outline, LT_INT16 fromHeight,
    LT_BYTE *buf, LT_UINT32 bufSize)
{
    LVF_Outline gvfOutline;
    LVF_MetricRec metric;
    LT_UINT32 written, needSize;

    if (!outline || !buf || fromHeight <= 0) return 0;

    gvfOutline = LiteVec_Outline_New(library, outline->n_contours, outline->n_points);
    if (!gvfOutline) return 0;

    if (LiteVec_Outline_NewByLT(library, outline, fromHeight, gvfOutline, &metric) != 0) {
        LiteVec_Outline_Done(library, gvfOutline);
        return 0;
    }

    needSize = LiteVec_Outline_GetSizeEx(gvfOutline->n_contours, gvfOutline->n_points);
    if (bufSize < needSize) { LiteVec_Outline_Done(library, gvfOutline); return 0; }

    written = LVF_Outline_Serialize(gvfOutline, buf);
    LiteVec_Outline_Done(library, gvfOutline);
    return written;
}

static int buildExpectedGVFGlyphData(
    LTHANDLE library,
    LT_Outline outline,
    LVF_MetricRec* outMetric,
    LT_BYTE** outPayload,
    LT_UINT32* outPayloadSize)
{
    LVF_Outline gvfOutline;
    LT_UINT32 payloadSize;
    LT_BYTE* payload;

    if (!library || !outline || !outMetric || !outPayload || !outPayloadSize || outline->fontheight <= 0)
    {
        return 0;
    }

    gvfOutline = LiteVec_Outline_New(library, outline->n_contours, outline->n_points);
    if (!gvfOutline)
    {
        return 0;
    }

    if (LiteVec_Outline_NewByLT(library, outline, outline->fontheight, gvfOutline, outMetric) != 0)
    {
        LiteVec_Outline_Done(library, gvfOutline);
        return 0;
    }

    payloadSize = LiteVec_Outline_GetSizeEx(gvfOutline->n_contours, gvfOutline->n_points);
    payload = (LT_BYTE*)malloc(payloadSize + sizeof(LVF_Length));
    if (!payload)
    {
        LiteVec_Outline_Done(library, gvfOutline);
        return 0;
    }

    LiteTypeSerDes_WriteU16(payload, (LT_UINT16)payloadSize);
    LVF_Outline_Serialize(gvfOutline, payload + sizeof(LVF_Length));

    *outPayload = payload;
    *outPayloadSize = payloadSize + sizeof(LVF_Length);
    LiteVec_Outline_Done(library, gvfOutline);
    return 1;
}

static LT_Outline createSampleOutline(LTHANDLE library, LT_UINT16 fontheight)
{
    LT_Outline outline = LiteType_Outline_New(library, 2, 4);
    if (!outline)
    {
        return NULL;
    }

    outline->width = 20 << 6;
    outline->height = 18 << 6;
    outline->xoffset = -2 << 6;
    outline->yoffset = 3 << 6;
    outline->advance = 21 << 6;
    outline->fontheight = fontheight << 6;

    outline->contours[0] = 1;
    outline->contours[1] = 3;

    outline->points[0].x = 64;
    outline->points[0].y = 64;
    outline->tags[0] = 1;
    outline->points[1].x = 256;
    outline->points[1].y = 64;
    outline->tags[1] = 1;
    outline->points[2].x = 256;
    outline->points[2].y = 320;
    outline->tags[2] = 1;
    outline->points[3].x = 64;
    outline->points[3].y = 320;
    outline->tags[3] = 1;

    return outline;
}

static int writeSingleGlyphGVF(const char* path, LT_Outline outline, LT_UINT16 code)
{
    LTHANDLE library = LiteType_Init();
    LTHANDLE creator;
    LT_DataRec data;
    int ret = -1;

    if (!library)
    {
        return -1;
    }

    creator = LiteType_Creator_New(library, path);
    if (!creator)
    {
        LiteType_Done(library);
        return -1;
    }

    data.format = LT_FORMAT_OUTLINE;
    data.data = outline;
    data.length = 0;

    if (LiteType_Creator_SaveChar(creator, code, &data) == 0)
    {
        ret = LiteType_Creator_Flush(creator);
    }

    LiteType_Creator_Done(creator);
    LiteType_Done(library);
    return ret;
}

static int writeTwoGlyphGVF(const char* path, LT_Outline outline1, LT_UINT16 code1, LT_Outline outline2, LT_UINT16 code2)
{
    LTHANDLE library = LiteType_Init();
    LTHANDLE creator;
    LT_DataRec data;
    int ret = -1;

    if (!library)
    {
        return -1;
    }

    creator = LiteType_Creator_New(library, path);
    if (!creator)
    {
        LiteType_Done(library);
        return -1;
    }

    data.format = LT_FORMAT_OUTLINE;
    data.length = 0;

    data.data = outline1;
    if (LiteType_Creator_SaveChar(creator, code1, &data) == 0)
    {
        data.data = outline2;
        if (LiteType_Creator_SaveChar(creator, code2, &data) == 0)
        {
            ret = LiteType_Creator_Flush(creator);
        }
    }

    LiteType_Creator_Done(creator);
    LiteType_Done(library);
    return ret;
}

static int buildExpectedGVFSectionBlock(
    const LT_UINT16* codes,
    const LVF_MetricRec* metrics,
    const LVF_Offset* offsets,
    LT_UINT16 count,
    LT_BYTE** outBlock,
    LT_UINT32* outBlockSize)
{
    LT_UINT32 blockSize = 2;
    LT_UINT16 i;
    LT_BYTE* block;
    LT_BYTE* pWrite;

    if (!codes || !metrics || !offsets || !outBlock || !outBlockSize || count == 0)
    {
        return 0;
    }

    blockSize += (LT_UINT32)count * 2;
    blockSize += (LT_UINT32)count * LVF_METRIC_REC_SIZE;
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
        LVF_Metric_Serialize(&metrics[i], pWrite);
        pWrite += LVF_METRIC_REC_SIZE;
    }

    for (i = 0; i < count; i++)
    {
        pWrite = LiteTypeVarInt_Write(pWrite, offsets[i]);
    }

    *outBlock = block;
    *outBlockSize = blockSize;
    return 1;
}

static int locateGVFGlyphDiskView(
    const LT_BYTE* fileData,
    LT_UINT32 fileSize,
    const LiteVecINFOHEADER* hdr,
    LT_UINT16 code,
    LVF_GlyphDiskViewRec* outView)
{
    const LT_UINT32 dataBase = LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE;
    const LT_UINT32 sectionAreaSize = hdr->ltiOffLiteBits - hdr->ltiOffSectionBlocks;
    const LT_UINT16 uniIndex = UnicodeSection_GetIndex(code);
    LVF_Index secOff;
    const LT_BYTE* sectionBase;
    const LT_BYTE* sectionEnd;
    const LT_BYTE* pBlock;
    const LT_BYTE* pRead;
    LT_UINT16 nActive;
    LT_INT16 mapIndex = -1;
    LT_UINT16 i;

    if (!fileData || !hdr || !outView)
    {
        return 0;
    }

    if (fileSize < dataBase || hdr->ltiOffLiteBits < hdr->ltiOffSectionBlocks)
    {
        return 0;
    }

    if (uniIndex >= UNICODE_SECTION_NUM)
    {
        return 0;
    }

    secOff = hdr->ltiSectionOff.ltSectionOff[uniIndex];
    if (secOff == 0 || sectionAreaSize == 0 || secOff > sectionAreaSize)
    {
        return 0;
    }

    sectionBase = fileData + dataBase + hdr->ltiOffSectionBlocks;
    sectionEnd = fileData + dataBase + hdr->ltiOffLiteBits;
    if ((LT_UINT32)(sectionEnd - fileData) > fileSize)
    {
        return 0;
    }

    pBlock = sectionBase + (secOff - 1);
    if ((size_t)(sectionEnd - pBlock) < 2)
    {
        return 0;
    }

    pRead = pBlock;
    nActive = LiteTypeSerDes_ReadU16(pRead);
    pRead += 2;
    if ((size_t)(sectionEnd - pRead) < (size_t)nActive * 2 + (size_t)nActive * LVF_METRIC_REC_SIZE)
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
    LVF_Metric_Deserialize(&outView->metric, pRead + (size_t)mapIndex * LVF_METRIC_REC_SIZE);
    pRead += (size_t)nActive * LVF_METRIC_REC_SIZE;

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
            outView->payloadOffset = (LVF_Offset)offsetValue;
        }

        pRead = pNext;
    }

    outView->sectionIndex = uniIndex;
    outView->sectionOffset = secOff;
    outView->nActive = nActive;
    outView->mapIndex = (LT_UINT16)mapIndex;
    outView->blockSize = (LT_UINT32)(pRead - pBlock);
    outView->payloadStart = dataBase + hdr->ltiOffLiteBits + outView->payloadOffset;

    if (outView->payloadStart > fileSize)
    {
        return 0;
    }

    return 1;
}

static LVF_Offset getGlyphDataOffset(
    const LT_BYTE* fileData,
    LT_UINT32 fileSize,
    const LiteVecINFOHEADER* hdr,
    LT_UINT16 code)
{
    LVF_GlyphDiskViewRec diskView;

    if (!locateGVFGlyphDiskView(fileData, fileSize, hdr, code, &diskView))
    {
        return LVF_INVALID_OFFSET;
    }

    return diskView.payloadOffset;
}

static int verifyGVFHeaderBytes(const char* path)
{
    LT_UINT32 fileSize = 0;
    LT_BYTE* fileData = readWholeFile(path, &fileSize);
    LiteVecFileHEADER fileHeader;
    LiteVecINFOHEADER infoHeader;
    LT_BYTE normalized[LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE];
    int matched = 0;

    if (!fileData || fileSize < sizeof(normalized))
    {
        free(fileData);
        return 0;
    }

    LVF_FileHeader_Deserialize(&fileHeader, fileData);
    LVF_InfoHeader_Deserialize(&infoHeader, fileData + LVF_FILEHEADER_SERIALIZED_SIZE);
    LVF_FileHeader_Serialize(&fileHeader, normalized);
    LVF_InfoHeader_Serialize(&infoHeader, normalized + LVF_FILEHEADER_SERIALIZED_SIZE);
    matched = (memcmp(fileData, normalized, sizeof(normalized)) == 0);

    free(fileData);
    return matched;
}

static int verifySingleGlyphGVFByteLayout(LTHANDLE library, const char* path, LT_Outline outline, LT_UINT16 code)
{
    LT_UINT32 fileSize = 0;
    LT_BYTE* fileData = readWholeFile(path, &fileSize);
    LiteVecFileHEADER fileHeader;
    LiteVecINFOHEADER infoHeader;
    LVF_GlyphDiskViewRec diskView;
    LVF_MetricRec expectedMetric;
    LT_BYTE* expectedPayload = NULL;
    LT_UINT32 expectedPayloadSize = 0;
    LT_BYTE* expectedBlock = NULL;
    LT_UINT32 expectedBlockSize = 0;
    LT_UINT16 codes[1];
    LVF_MetricRec metrics[1];
    LVF_Offset offsets[1];
    int matched = 0;

    if (!fileData || fileSize < (LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE))
    {
        free(fileData);
        return 0;
    }

    if (!buildExpectedGVFGlyphData(library, outline, &expectedMetric, &expectedPayload, &expectedPayloadSize))
    {
        free(fileData);
        return 0;
    }

    codes[0] = code;
    metrics[0] = expectedMetric;
    offsets[0] = 0;
    if (!buildExpectedGVFSectionBlock(codes, metrics, offsets, 1, &expectedBlock, &expectedBlockSize))
    {
        free(expectedPayload);
        free(fileData);
        return 0;
    }

    LVF_FileHeader_Deserialize(&fileHeader, fileData);
    LVF_InfoHeader_Deserialize(&infoHeader, fileData + LVF_FILEHEADER_SERIALIZED_SIZE);
    if (!locateGVFGlyphDiskView(fileData, fileSize, &infoHeader, code, &diskView))
    {
        free(expectedBlock);
        free(expectedPayload);
        free(fileData);
        return 0;
    }

    matched =
        fileHeader.lvfTag[0] == 'l'
        && fileHeader.lvfTag[1] == 'v'
        && fileHeader.lvfTag[2] == 'f'
        && fileHeader.lvfVersion == LVF_FILE_VERSION
        && infoHeader.ltiSize == LVF_INFOHEADER_SERIALIZED_SIZE
        && infoHeader.ltiCount == 1
        && infoHeader.ltiMaxPoints == outline->n_points
        && infoHeader.ltiMaxContours == outline->n_contours
        && infoHeader.ltiMaxWidth == expectedMetric.width
        && infoHeader.ltiFontHeight == LVF_REF_HEIGHT
        && infoHeader.ltiOffSectionBlocks == 0
        && infoHeader.ltiOffLiteBits == expectedBlockSize
        && diskView.sectionIndex == UnicodeSection_GetIndex(code)
        && diskView.sectionOffset == 1
        && diskView.nActive == 1
        && diskView.mapIndex == 0
        && diskView.blockSize == expectedBlockSize
        && diskView.offsetEntrySize == LiteTypeVarInt_EncodedSize(0)
        && diskView.payloadOffset == 0
        && memcmp(&diskView.metric, &expectedMetric, sizeof(expectedMetric)) == 0
        && fileSize == (LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + expectedBlockSize + expectedPayloadSize);

    if (matched)
    {
        matched = assertByteSequenceEqual(
            expectedBlock,
            expectedBlockSize,
            fileData + LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffSectionBlocks,
            expectedBlockSize,
            "gvf_single_glyph_section_block",
            TEST_STAGE_COMPARE,
            LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffSectionBlocks);
    }

    if (matched)
    {
        matched = assertByteSequenceEqual(
            expectedPayload,
            expectedPayloadSize,
            fileData + diskView.payloadStart,
            expectedPayloadSize,
            "gvf_single_glyph_payload",
            TEST_STAGE_COMPARE,
            diskView.payloadStart);
    }

    free(expectedBlock);
    free(expectedPayload);
    free(fileData);
    return matched;
}

static int verifyTwoGlyphGVFByteLayout(
    LTHANDLE library,
    const char* path,
    LT_Outline outline1,
    LT_UINT16 code1,
    LT_Outline outline2,
    LT_UINT16 code2)
{
    LT_UINT32 fileSize = 0;
    LT_BYTE* fileData = readWholeFile(path, &fileSize);
    LiteVecFileHEADER fileHeader;
    LiteVecINFOHEADER infoHeader;
    LVF_GlyphDiskViewRec firstView;
    LVF_GlyphDiskViewRec secondView;
    LVF_MetricRec metrics[2];
    LT_BYTE* payloads[2] = { NULL, NULL };
    LT_UINT32 payloadSizes[2] = { 0, 0 };
    LT_BYTE* expectedBlock = NULL;
    LT_UINT32 expectedBlockSize = 0;
    LT_UINT16 codes[2];
    LVF_Offset offsets[2];
    int matched = 0;

    if (!fileData || fileSize < (LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE))
    {
        free(fileData);
        return 0;
    }

    if (!buildExpectedGVFGlyphData(library, outline1, &metrics[0], &payloads[0], &payloadSizes[0])
        || !buildExpectedGVFGlyphData(library, outline2, &metrics[1], &payloads[1], &payloadSizes[1]))
    {
        free(payloads[0]);
        free(payloads[1]);
        free(fileData);
        return 0;
    }

    codes[0] = code1;
    codes[1] = code2;
    offsets[0] = 0;
    offsets[1] = payloadSizes[0];
    if (!buildExpectedGVFSectionBlock(codes, metrics, offsets, 2, &expectedBlock, &expectedBlockSize))
    {
        free(payloads[0]);
        free(payloads[1]);
        free(fileData);
        return 0;
    }

    LVF_FileHeader_Deserialize(&fileHeader, fileData);
    LVF_InfoHeader_Deserialize(&infoHeader, fileData + LVF_FILEHEADER_SERIALIZED_SIZE);
    if (!locateGVFGlyphDiskView(fileData, fileSize, &infoHeader, code1, &firstView)
        || !locateGVFGlyphDiskView(fileData, fileSize, &infoHeader, code2, &secondView))
    {
        free(expectedBlock);
        free(payloads[0]);
        free(payloads[1]);
        free(fileData);
        return 0;
    }

    matched =
        fileHeader.lvfVersion == LVF_FILE_VERSION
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
        && secondView.payloadOffset == payloadSizes[0]
        && secondView.payloadStart == firstView.payloadStart + payloadSizes[0]
        && fileSize == (LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + expectedBlockSize + payloadSizes[0] + payloadSizes[1]);

    if (matched)
    {
        matched = assertByteSequenceEqual(
            expectedBlock,
            expectedBlockSize,
            fileData + LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffSectionBlocks,
            expectedBlockSize,
            "gvf_two_glyph_section_block",
            TEST_STAGE_COMPARE,
            LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffSectionBlocks);
    }

    if (matched)
    {
        matched = assertByteSequenceEqual(
            payloads[0],
            payloadSizes[0],
            fileData + firstView.payloadStart,
            payloadSizes[0],
            "gvf_first_glyph_payload",
            TEST_STAGE_COMPARE,
            firstView.payloadStart);
    }

    if (matched)
    {
        matched = assertByteSequenceEqual(
            payloads[1],
            payloadSizes[1],
            fileData + secondView.payloadStart,
            payloadSizes[1],
            "gvf_second_glyph_payload",
            TEST_STAGE_COMPARE,
            secondView.payloadStart);
    }

    free(expectedBlock);
    free(payloads[0]);
    free(payloads[1]);
    free(fileData);
    return matched;
}

static int rewriteAndCompareGVFFile(
    LTHANDLE library,
    const char* srcPath,
    const char* dstPath,
    LT_UINT16 code,
    LT_INT16 fontHeight)
{
    LTHANDLE loader = LiteType_Loader_New(library, srcPath);
    LT_DataRec decodedData;
    LT_BYTE* srcData = NULL;
    LT_BYTE* dstData = NULL;
    LT_UINT32 srcSize = 0;
    LT_UINT32 dstSize = 0;
    int matched = 0;

    if (!loader)
    {
        return 0;
    }

    LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
    LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, fontHeight);
    if (LiteType_Decoder_Decode(((LT_Loader)loader)->ltDecoder, code, &decodedData) != 0)
    {
        LiteType_Loader_Done(loader);
        return 0;
    }

    if (writeSingleGlyphGVF(dstPath, (LT_Outline)decodedData.data, code) != 0)
    {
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
    LiteType_Loader_Done(loader);
    return matched;
}

static void test_file_roundtrip_and_normalized_bytes(void)
{
    LTHANDLE library = LiteType_Init();
    LT_Outline source;
    LT_BYTE normalizedSource[128];
    LT_BYTE normalizedDecoded[128];
    LT_UINT32 normalizedSourceSize;
    LT_UINT32 normalizedDecodedSize;
    char path[MAX_PATH];
    char rewritePath[MAX_PATH];
    LT_BYTE* fileData;
    LT_UINT32 fileSize;
    LiteVecFileHEADER fileHeader;
    LiteVecINFOHEADER infoHeader;
    LVF_Offset glyphOffset;
    LT_UINT16 serializedSize;
    LT_DataRec decodedData;
    LTHANDLE loader;
    LT_Outline decodedOutline;

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    source = createSampleOutline(library, LVF_REF_HEIGHT);
    TEST_ASSERT(source != NULL);
    if (!source)
    {
        LiteType_Done(library);
        return;
    }

    normalizedSourceSize = normalizeOutlineToGVFBytes(
        library,
        source,
        source->fontheight,
        normalizedSource,
        sizeof(normalizedSource));
    TEST_ASSERT(normalizedSourceSize > 0);

    buildTempPath("lvf", path, sizeof(path));
    buildTempPath("lvf", rewritePath, sizeof(rewritePath));
    TEST_ASSERT(writeSingleGlyphGVF(path, source, (LT_UINT16)L'G') == 0);
    TEST_ASSERT(verifyGVFHeaderBytes(path) == 1);
    TEST_ASSERT(verifySingleGlyphGVFByteLayout(library, path, source, (LT_UINT16)L'G') == 1);

    fileData = readWholeFile(path, &fileSize);
    TEST_ASSERT(fileData != NULL);
    if (!fileData)
    {
        LiteType_Outline_Done(library, source);
        LiteType_Done(library);
        return;
    }

    TEST_ASSERT(fileSize > LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE);
    LVF_FileHeader_Deserialize(&fileHeader, fileData);
    LVF_InfoHeader_Deserialize(&infoHeader, fileData + LVF_FILEHEADER_SERIALIZED_SIZE);
    TEST_ASSERT(fileHeader.lvfTag[0] == 'l');
    TEST_ASSERT(fileHeader.lvfTag[1] == 'v');
    TEST_ASSERT(fileHeader.lvfTag[2] == 'f');
    TEST_ASSERT(fileHeader.lvfVersion == LVF_FILE_VERSION);

    glyphOffset = getGlyphDataOffset(fileData, fileSize, &infoHeader, (LT_UINT16)L'G');
    TEST_ASSERT(glyphOffset != LVF_INVALID_OFFSET);
    serializedSize = LiteTypeSerDes_ReadU16(
        fileData + LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffLiteBits + glyphOffset);

    TEST_ASSERT(serializedSize == normalizedSourceSize);
    assertBytesMatch(
        "disk_vs_memory",
        normalizedSource,
        normalizedSourceSize,
        fileData + LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffLiteBits + glyphOffset + sizeof(LVF_Length),
        serializedSize);

    loader = LiteType_Loader_New(library, path);
    TEST_ASSERT(loader != NULL);
    if (loader)
    {
        LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
        LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, source->fontheight >> 6);
        if (LiteType_Decoder_Decode(((LT_Loader)loader)->ltDecoder, (LT_UINT16)L'G', &decodedData) == 0)
        {
            decodedOutline = (LT_Outline)decodedData.data;
            normalizedDecodedSize = normalizeOutlineToGVFBytes(
                library,
                decodedOutline,
                source->fontheight,
                normalizedDecoded,
                sizeof(normalizedDecoded));
            TEST_ASSERT(normalizedDecodedSize == normalizedSourceSize);
            assertBytesMatch(
                "decoded_vs_source",
                normalizedSource,
                normalizedSourceSize,
                normalizedDecoded,
                normalizedDecodedSize);
        }
        else
        {
            TEST_ASSERT(0);
        }
        LiteType_Loader_Done(loader);
    }

    TEST_ASSERT(rewriteAndCompareGVFFile(library, path, rewritePath, (LT_UINT16)L'G', source->fontheight >> 6) == 1);
    TEST_ASSERT(verifyGVFHeaderBytes(rewritePath) == 1);
    TEST_ASSERT(verifySingleGlyphGVFByteLayout(library, rewritePath, source, (LT_UINT16)L'G') == 1);

    DeleteFileA(path);
    DeleteFileA(rewritePath);
    free(fileData);
    LiteType_Outline_Done(library, source);
    LiteType_Done(library);
}

static void test_decoded_metrics_match_source(void)
{
    LTHANDLE library = LiteType_Init();
    LT_Outline source;
    char path[MAX_PATH];
    LT_DataRec decodedData;
    LTHANDLE loader;
    LT_Outline decodedOutline;

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    source = createSampleOutline(library, LVF_REF_HEIGHT);
    TEST_ASSERT(source != NULL);
    if (!source)
    {
        LiteType_Done(library);
        return;
    }

    buildTempPath("lvf", path, sizeof(path));
    TEST_ASSERT(writeSingleGlyphGVF(path, source, (LT_UINT16)L'M') == 0);

    loader = LiteType_Loader_New(library, path);
    TEST_ASSERT(loader != NULL);
    if (loader)
    {
        LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
        LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, source->fontheight >> 6);
        if (LiteType_Decoder_Decode(((LT_Loader)loader)->ltDecoder, (LT_UINT16)L'M', &decodedData) == 0)
        {
            decodedOutline = (LT_Outline)decodedData.data;
            TEST_ASSERT(decodedOutline->width == source->width);
            TEST_ASSERT(decodedOutline->height == source->height);
            TEST_ASSERT(decodedOutline->xoffset == source->xoffset);
            TEST_ASSERT(decodedOutline->yoffset == source->yoffset);
            TEST_ASSERT(decodedOutline->advance == source->advance);
            TEST_ASSERT(decodedOutline->fontheight == source->fontheight);
        }
        else
        {
            TEST_ASSERT(0);
        }
        LiteType_Loader_Done(loader);
    }

    DeleteFileA(path);
    LiteType_Outline_Done(library, source);
    LiteType_Done(library);
}

static void test_second_glyph_not_contaminated(void)
{
    LTHANDLE library = LiteType_Init();
    LT_Outline outline1;
    LT_Outline outline2;
    LT_BYTE normalizedExpected[128];
    LT_BYTE normalizedDecoded[128];
    LT_UINT32 expectedSize;
    LT_UINT32 decodedSize;
    char path[MAX_PATH];
    LT_DataRec decodedData;
    LTHANDLE loader;

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    outline1 = createSampleOutline(library, LVF_REF_HEIGHT);
    outline2 = createSampleOutline(library, LVF_REF_HEIGHT);
    TEST_ASSERT(outline1 != NULL);
    TEST_ASSERT(outline2 != NULL);
    if (!outline1 || !outline2)
    {
        if (outline1) LiteType_Outline_Done(library, outline1);
        if (outline2) LiteType_Outline_Done(library, outline2);
        LiteType_Done(library);
        return;
    }

    outline2->points[0].x = 128;
    outline2->points[0].y = 128;
    outline2->points[1].x = 384;
    outline2->points[1].y = 128;
    outline2->points[2].x = 384;
    outline2->points[2].y = 448;
    outline2->points[3].x = 128;
    outline2->points[3].y = 448;

    expectedSize = normalizeOutlineToGVFBytes(
        library,
        outline2,
        outline2->fontheight,
        normalizedExpected,
        sizeof(normalizedExpected));
    TEST_ASSERT(expectedSize > 0);

    buildTempPath("lvf", path, sizeof(path));
    TEST_ASSERT(writeTwoGlyphGVF(path, outline1, (LT_UINT16)L'A', outline2, (LT_UINT16)L'B') == 0);
    TEST_ASSERT(verifyGVFHeaderBytes(path) == 1);
    TEST_ASSERT(verifyTwoGlyphGVFByteLayout(library, path, outline1, (LT_UINT16)L'A', outline2, (LT_UINT16)L'B') == 1);

    loader = LiteType_Loader_New(library, path);
    TEST_ASSERT(loader != NULL);
    if (loader)
    {
        LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
        LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, outline2->fontheight >> 6);
        if (LiteType_Decoder_Decode(((LT_Loader)loader)->ltDecoder, (LT_UINT16)L'B', &decodedData) == 0)
        {
            decodedSize = normalizeOutlineToGVFBytes(
                library,
                (LT_Outline)decodedData.data,
                outline2->fontheight,
                normalizedDecoded,
                sizeof(normalizedDecoded));
            TEST_ASSERT(decodedSize == expectedSize);
            assertBytesMatch(
                "second_glyph_bytes",
                normalizedExpected,
                expectedSize,
                normalizedDecoded,
                decodedSize);
            TEST_ASSERT(((LT_Outline)decodedData.data)->width == outline2->width);
            TEST_ASSERT(((LT_Outline)decodedData.data)->height == outline2->height);
            TEST_ASSERT(((LT_Outline)decodedData.data)->xoffset == outline2->xoffset);
            TEST_ASSERT(((LT_Outline)decodedData.data)->fontheight == outline2->fontheight);
        }
        else
        {
            TEST_ASSERT(0);
        }
        LiteType_Loader_Done(loader);
    }

    DeleteFileA(path);
    LiteType_Outline_Done(library, outline1);
    LiteType_Outline_Done(library, outline2);
    LiteType_Done(library);
}

static void test_infohdr_roundtrip(void)
{
    LiteVecINFOHEADER hdr, hdr2;
    LT_BYTE buf[LVF_INFOHEADER_SERIALIZED_SIZE + 1024];
    LT_UINT32 size;
    int i;

    LT_MEMSET(&hdr, 0, sizeof(hdr));
    hdr.ltiSize = 0x12345678;
    hdr.ltiCount = 3000;
    hdr.ltiMaxPoints = 200;
    hdr.ltiMaxContours = 10;
    hdr.ltiMaxWidth = 80;
    hdr.ltiFontHeight = 80;
    hdr.ltiOffSectionBlocks = 150;
    hdr.ltiReserved = 0;
    hdr.ltiOffLiteBits = 500;

    for (i = 0; i < UNICODE_SECTION_NUM; i++)
    {
        hdr.ltiSectionOff.ltSectionOff[i] = (LVF_Index)(0x234560 + i);
    }

    size = LVF_InfoHeader_Serialize(&hdr, buf);
    TEST_ASSERT(size > 0);

    size = LVF_InfoHeader_Deserialize(&hdr2, buf);
    TEST_ASSERT(size > 0);

    TEST_ASSERT(hdr2.ltiSize == 0x12345678);
    TEST_ASSERT(hdr2.ltiCount == 3000);
    TEST_ASSERT(hdr2.ltiMaxPoints == 200);
    TEST_ASSERT(hdr2.ltiMaxContours == 10);
    TEST_ASSERT(hdr2.ltiMaxWidth == 80);
    TEST_ASSERT(hdr2.ltiFontHeight == 80);
    TEST_ASSERT(hdr2.ltiOffSectionBlocks == 150);
    TEST_ASSERT(hdr2.ltiReserved == 0);
    TEST_ASSERT(hdr2.ltiOffLiteBits == 500);

    for (i = 0; i < UNICODE_SECTION_NUM; i++)
    {
        TEST_ASSERT(hdr2.ltiSectionOff.ltSectionOff[i] == (LT_UINT32)(0x234560 + i));
    }
}

static void test_filehdr_roundtrip(void)
{
    LiteVecFileHEADER hdr, hdr2;
    LT_BYTE buf[LVF_FILEHEADER_SERIALIZED_SIZE];
    LT_UINT32 size;

    LT_STRNCPY(hdr.lvfTag, "lvf", 3);
    hdr.lvfVersion = LVF_FILE_VERSION;
    size = LVF_FileHeader_Serialize(&hdr, buf);
    TEST_ASSERT(size == LVF_FILEHEADER_SERIALIZED_SIZE);
    TEST_ASSERT(size == 4);

    LVF_FileHeader_Deserialize(&hdr2, buf);
    TEST_ASSERT(hdr2.lvfTag[0] == 'l');
    TEST_ASSERT(hdr2.lvfTag[1] == 'v');
    TEST_ASSERT(hdr2.lvfTag[2] == 'f');
    TEST_ASSERT(hdr2.lvfVersion == LVF_FILE_VERSION);
    TEST_ASSERT(hdr2.lvfVersion == 1);
}

static void test_infohdr_magic_bytes(void)
{
    TEST_ASSERT(LVF_FILEHEADER_SERIALIZED_SIZE == 4);
    TEST_ASSERT(LVF_INFOHEADER_SERIALIZED_SIZE == 612);
}

static int test_fake_getmetric(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric)
{
    (void)decoder;
    (void)nCode;
    metric->width = 11;
    metric->height = 12;
    metric->xoffset = -2;
    metric->yoffset = 3;
    metric->advance = 13;
    return 0;
}

static void test_decoder_getmetric_wrapper(void)
{
    LT_DecoderRec decoder;
    LT_MetricRec metric;

    memset(&decoder, 0, sizeof(decoder));
    memset(&metric, 0, sizeof(metric));
    decoder.getmetric = test_fake_getmetric;

    TEST_ASSERT(LiteType_Decoder_GetMetric(&decoder, (LT_UINT16)L'Q', &metric) == 0);
    TEST_ASSERT(metric.width == 11);
    TEST_ASSERT(metric.height == 12);
    TEST_ASSERT(metric.xoffset == -2);
    TEST_ASSERT(metric.yoffset == 3);
    TEST_ASSERT(metric.advance == 13);
}

static void test_outline_serialize_roundtrip(void)
{
    LTHANDLE library = LiteType_Init();
    LT_UINT16 n_contours = 3;
    LT_UINT16 n_points = 5;
    LT_UINT32 dataSize;
    LVF_Outline outline;
    LVF_Outline decoded;
    LT_BYTE *pData;
    int i;

    TEST_ASSERT(library != NULL);
    if (!library) return;

    outline = LiteVec_Outline_New(library, n_contours, n_points);
    TEST_ASSERT(outline != NULL);
    if (!outline) { LiteType_Done(library); return; }

    outline->contours[0] = 5;
    outline->contours[1] = 10;
    outline->contours[2] = 15;

    for (i = 0; i < n_points; i++)
    {
        outline->points[i].x = (LVF_Pos)(i * 10);
        outline->points[i].y = (LVF_Pos)(i * 20);
        outline->tags[i] = 1;
    }

    dataSize = LiteVec_Outline_GetSizeEx(n_contours, n_points);
    TEST_ASSERT(dataSize > 0);

    pData = (LT_BYTE *)malloc(dataSize);
    TEST_ASSERT(pData != NULL);
    if (!pData) { LiteVec_Outline_Done(library, outline); LiteType_Done(library); return; }

    {
        LT_UINT32 size = LVF_Outline_Serialize(outline, pData);
        TEST_ASSERT(size == dataSize);
    }

    {
        decoded = LiteVec_Outline_New(library, n_contours, n_points);
        TEST_ASSERT(decoded != NULL);
        if (!decoded) { free(pData); LiteVec_Outline_Done(library, outline); LiteType_Done(library); return; }
        LT_UINT32 size = LVF_Outline_Deserialize(decoded, pData, dataSize);
        TEST_ASSERT(size == dataSize);
    }

    TEST_ASSERT(decoded->n_contours == n_contours);
    TEST_ASSERT(decoded->n_points == n_points);
    TEST_ASSERT(decoded->contours[0] == 5);
    TEST_ASSERT(decoded->contours[1] == 10);
    TEST_ASSERT(decoded->contours[2] == 15);

    for (i = 0; i < n_points; i++)
    {
        TEST_ASSERT(decoded->points[i].x == (LVF_Pos)(i * 10));
        TEST_ASSERT(decoded->points[i].y == (LVF_Pos)(i * 20));
    }

    LiteVec_Outline_Done(library, decoded);
    free(pData);
    LiteVec_Outline_Done(library, outline);
    LiteType_Done(library);
}

static void test_outline_boundary_zero(void)
{
    LTHANDLE library = LiteType_Init();
    LT_UINT16 n_contours = 0;
    LT_UINT16 n_points = 0;
    LT_UINT32 dataSize;
    LVF_Outline outline;
    LVF_Outline decoded;
    LT_BYTE *pData;

    TEST_ASSERT(library != NULL);
    if (!library) return;

    dataSize = LiteVec_Outline_GetSizeEx(n_contours, n_points);
    TEST_ASSERT(dataSize == 4);

    outline = LiteVec_Outline_New(library, n_contours, n_points);
    TEST_ASSERT(outline != NULL);
    if (!outline) { LiteType_Done(library); return; }

    pData = (LT_BYTE *)malloc(dataSize);
    TEST_ASSERT(pData != NULL);
    if (!pData) { LiteVec_Outline_Done(library, outline); LiteType_Done(library); return; }

    {
        LT_UINT32 size = LVF_Outline_Serialize(outline, pData);
        TEST_ASSERT(size == dataSize);
    }

    {
        decoded = LiteVec_Outline_New(library, n_contours, n_points);
        TEST_ASSERT(decoded != NULL);
        if (!decoded) { free(pData); LiteVec_Outline_Done(library, outline); LiteType_Done(library); return; }
        LT_UINT32 size = LVF_Outline_Deserialize(decoded, pData, dataSize);
        TEST_ASSERT(size == dataSize);
    }

    TEST_ASSERT(decoded->n_contours == 0);
    TEST_ASSERT(decoded->n_points == 0);

    LiteVec_Outline_Done(library, decoded);
    free(pData);
    LiteVec_Outline_Done(library, outline);
    LiteType_Done(library);
}

static void test_outline_boundary_max(void)
{
    LTHANDLE library = LiteType_Init();
    LT_UINT16 n_contours = 100;
    LT_UINT16 n_points = 600;
    LT_UINT32 dataSize;
    LVF_Outline outline;
    LVF_Outline decoded;
    LT_BYTE *pData;
    int i;

    TEST_ASSERT(library != NULL);
    if (!library) return;

    outline = LiteVec_Outline_New(library, n_contours, n_points);
    TEST_ASSERT(outline != NULL);
    if (!outline) { LiteType_Done(library); return; }

    for (i = 0; i < n_contours; i++) outline->contours[i] = (LT_BYTE)i;
    for (i = 0; i < n_points; i++)
    {
        outline->points[i].x = (LVF_Pos)(i & 0xFF);
        outline->points[i].y = (LVF_Pos)((i + 128) & 0xFF);
        outline->tags[i] = (LT_BYTE)(i & 0x03);
    }

    dataSize = LiteVec_Outline_GetSizeEx(n_contours, n_points);
    pData = (LT_BYTE *)malloc(dataSize);
    TEST_ASSERT(pData != NULL);
    if (!pData) { LiteVec_Outline_Done(library, outline); LiteType_Done(library); return; }

    {
        LT_UINT32 size = LVF_Outline_Serialize(outline, pData);
        TEST_ASSERT(size == dataSize);
    }

    {
        decoded = LiteVec_Outline_New(library, n_contours, n_points);
        TEST_ASSERT(decoded != NULL);
        if (!decoded) { free(pData); LiteVec_Outline_Done(library, outline); LiteType_Done(library); return; }
        LT_UINT32 size = LVF_Outline_Deserialize(decoded, pData, dataSize);
        TEST_ASSERT(size == dataSize);
    }

    TEST_ASSERT(decoded->n_contours == n_contours);
    TEST_ASSERT(decoded->n_points == n_points);

    LiteVec_Outline_Done(library, decoded);
    free(pData);
    LiteVec_Outline_Done(library, outline);
    LiteType_Done(library);
}

static void test_outline_deserialize_truncated(void)
{
    LVF_OutlineRec dummy;
    LT_BYTE truncated[4];

    LiteTypeSerDes_WriteU16(truncated, 5);
    LiteTypeSerDes_WriteU16(truncated + 2, 10);

    {
        LT_UINT32 size = LVF_Outline_Deserialize(&dummy, truncated, 4);
        TEST_ASSERT(size == 0);
    }
}

static void test_outline_deserialize_empty_buffer(void)
{
    LVF_OutlineRec dummy;

    {
        LT_UINT32 size = LVF_Outline_Deserialize(&dummy, 0, 0);
        TEST_ASSERT(size == 0);
    }
}

static void test_point_serialize(void)
{
    LVF_PointRec pt, pt2;
    LT_BYTE buf[LVF_POINT_SERIALIZED_SIZE];

    pt.x = 0x55;
    pt.y = 0xAA;
    LVF_Point_Serialize(&pt, buf);
    LVF_Point_Deserialize(&pt2, buf);
    TEST_ASSERT(pt2.x == 0x55);
    TEST_ASSERT(pt2.y == (LVF_Pos)(LT_INT8)0xAA);

    pt.x = 0;
    pt.y = 0;
    LVF_Point_Serialize(&pt, buf);
    LVF_Point_Deserialize(&pt2, buf);
    TEST_ASSERT(pt2.x == 0);
    TEST_ASSERT(pt2.y == 0);

    pt.x = 0xFF;
    pt.y = 0xFF;
    LVF_Point_Serialize(&pt, buf);
    LVF_Point_Deserialize(&pt2, buf);
    TEST_ASSERT(pt2.x == (LVF_Pos)(LT_INT8)0xFF);
    TEST_ASSERT(pt2.y == (LVF_Pos)(LT_INT8)0xFF);
}

static void test_serialized_bytes_view_roundtrip(void)
{
    LTHANDLE library = LiteType_Init();
    LVF_Outline source;
    LT_BYTE serialized[64];
    LVF_Outline decoded;
    LT_UINT32 size;

    TEST_ASSERT(library != NULL);
    if (!library) return;

    source = LiteVec_Outline_New(library, 2, 3);
    TEST_ASSERT(source != NULL);
    if (!source) { LiteType_Done(library); return; }

    source->contours[0] = 1;
    source->contours[1] = 2;

    source->points[0].x = 10;
    source->points[0].y = 20;
    source->points[1].x = 30;
    source->points[1].y = 40;
    source->points[2].x = 50;
    source->points[2].y = 60;

    size = LVF_Outline_Serialize(source, serialized);
    TEST_ASSERT(size == LiteVec_Outline_GetSizeEx(2, 3));

    decoded = LiteVec_Outline_New(library, 2, 3);
    TEST_ASSERT(decoded != NULL);
    if (!decoded) { LiteVec_Outline_Done(library, source); LiteType_Done(library); return; }

    size = LVF_Outline_Deserialize(decoded, serialized, size);
    TEST_ASSERT(size == LiteVec_Outline_GetSizeEx(2, 3));

    TEST_ASSERT(decoded->n_contours == 2);
    TEST_ASSERT(decoded->n_points == 3);
    TEST_ASSERT(decoded->contours[0] == 1);
    TEST_ASSERT(decoded->contours[1] == 2);
    TEST_ASSERT(decoded->points[0].x == 10);
    TEST_ASSERT(decoded->points[0].y == 20);

    LiteVec_Outline_Done(library, decoded);
    LiteVec_Outline_Done(library, source);
    LiteType_Done(library);
}

static void test_file_roundtrip_with_different_fontheight(LT_UINT16 testFontHeight)
{
    LTHANDLE library = LiteType_Init();
    LT_Outline source;
    LT_BYTE normalizedSource[128];
    LT_BYTE normalizedDecoded[128];
    LT_UINT32 normalizedSourceSize;
    LT_UINT32 normalizedDecodedSize;
    char path[MAX_PATH];
    LT_BYTE* fileData;
    LT_UINT32 fileSize;
    LiteVecFileHEADER fileHeader;
    LiteVecINFOHEADER infoHeader;
    LVF_Offset glyphOffset;
    LT_UINT16 serializedSize;
    LT_DataRec decodedData;
    LTHANDLE loader;
    LT_Outline decodedOutline;

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    source = createSampleOutline(library, testFontHeight);
    TEST_ASSERT(source != NULL);
    if (!source)
    {
        LiteType_Done(library);
        return;
    }

    normalizedSourceSize = normalizeOutlineToGVFBytes(
        library,
        source,
        source->fontheight,
        normalizedSource,
        sizeof(normalizedSource));
    TEST_ASSERT(normalizedSourceSize > 0);

    buildTempPath("lvf", path, sizeof(path));
    TEST_ASSERT(writeSingleGlyphGVF(path, source, (LT_UINT16)L'G') == 0);

    fileData = readWholeFile(path, &fileSize);
    TEST_ASSERT(fileData != NULL);
    if (!fileData)
    {
        LiteType_Outline_Done(library, source);
        LiteType_Done(library);
        return;
    }

    LVF_FileHeader_Deserialize(&fileHeader, fileData);
    LVF_InfoHeader_Deserialize(&infoHeader, fileData + LVF_FILEHEADER_SERIALIZED_SIZE);
    TEST_ASSERT(fileHeader.lvfTag[0] == 'l');
    TEST_ASSERT(fileHeader.lvfTag[1] == 'v');
    TEST_ASSERT(fileHeader.lvfTag[2] == 'f');
    TEST_ASSERT(fileHeader.lvfVersion == LVF_FILE_VERSION);

    glyphOffset = getGlyphDataOffset(fileData, fileSize, &infoHeader, (LT_UINT16)L'G');
    TEST_ASSERT(glyphOffset != LVF_INVALID_OFFSET);
    serializedSize = LiteTypeSerDes_ReadU16(
        fileData + LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffLiteBits + glyphOffset);

    TEST_ASSERT(serializedSize == normalizedSourceSize);
    assertBytesMatch(
        "disk_vs_memory",
        normalizedSource,
        normalizedSourceSize,
        fileData + LVF_FILEHEADER_SERIALIZED_SIZE + LVF_INFOHEADER_SERIALIZED_SIZE + infoHeader.ltiOffLiteBits + glyphOffset + sizeof(LVF_Length),
        serializedSize);

    loader = LiteType_Loader_New(library, path);
    TEST_ASSERT(loader != NULL);
    if (loader)
    {
        LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
        LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, testFontHeight);
        if (LiteType_Decoder_Decode(((LT_Loader)loader)->ltDecoder, (LT_UINT16)L'G', &decodedData) == 0)
        {
            decodedOutline = (LT_Outline)decodedData.data;
            TEST_ASSERT(decodedOutline->fontheight == source->fontheight);
            
            normalizedDecodedSize = normalizeOutlineToGVFBytes(
                library,
                decodedOutline,
                decodedOutline->fontheight,
                normalizedDecoded,
                sizeof(normalizedDecoded));
            TEST_ASSERT(normalizedDecodedSize > 0);
        }
        else
        {
            TEST_ASSERT(0);
        }
        LiteType_Loader_Done(loader);
    }

    DeleteFileA(path);
    free(fileData);
    LiteType_Outline_Done(library, source);
    LiteType_Done(library);
}

static void test_decoded_metrics_with_different_fontheight(LT_UINT16 testFontHeight)
{
    LTHANDLE library = LiteType_Init();
    LT_Outline source;
    char path[MAX_PATH];
    LT_DataRec decodedData;
    LTHANDLE loader;
    LT_Outline decodedOutline;

    TEST_ASSERT(library != NULL);
    if (!library)
    {
        return;
    }

    source = createSampleOutline(library, testFontHeight);
    TEST_ASSERT(source != NULL);
    if (!source)
    {
        LiteType_Done(library);
        return;
    }

    buildTempPath("lvf", path, sizeof(path));
    TEST_ASSERT(writeSingleGlyphGVF(path, source, (LT_UINT16)L'M') == 0);

    loader = LiteType_Loader_New(library, path);
    TEST_ASSERT(loader != NULL);
    if (loader)
    {
        LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 8);
        LiteType_Decoder_SetFontSize(((LT_Loader)loader)->ltDecoder, testFontHeight);
        if (LiteType_Decoder_Decode(((LT_Loader)loader)->ltDecoder, (LT_UINT16)L'M', &decodedData) == 0)
        {
            decodedOutline = (LT_Outline)decodedData.data;
            TEST_ASSERT(decodedOutline->fontheight == source->fontheight);
            TEST_ASSERT(decodedOutline->width == source->width);
            TEST_ASSERT(decodedOutline->height == source->height);
            TEST_ASSERT(decodedOutline->xoffset == source->xoffset);
            TEST_ASSERT(abs(decodedOutline->yoffset - source->yoffset) <= (1 << 6));
            TEST_ASSERT(abs(decodedOutline->advance - source->advance) <= (1 << 6));
        }
        else
        {
            TEST_ASSERT(0);
        }
        LiteType_Loader_Done(loader);
    }

    DeleteFileA(path);
    LiteType_Outline_Done(library, source);
    LiteType_Done(library);
}

//-----------------------------------------------------------------------------
// TC-PROD-NF-03: 度量缩放 round-up — 验证窄字符 width/advance 不会因 round-down 缺像素
//-----------------------------------------------------------------------------
static int test_fake_getmetric_narrow(LT_Decoder decoder, LT_UINT16 nCode, LT_Metric metric)
{
    (void)decoder;
    (void)nCode;
    /* 模拟窄字符 'i'/'l'/'I' 的原始度量（@ 参考高度 60） */
    metric->width   = 5;   /* 5 像素原始宽度 */
    metric->height  = 48;
    metric->xoffset = -2;
    metric->yoffset = 4;
    metric->advance = 6;   /* 6 像素原始步进 */
    return 0;
}

static void test_getmetric_roundup_narrow_char(void)
{
    LT_DecoderRec decoder;
    LT_MetricRec metric;
    LT_INT16 nSize = 12;             /* 目标字号 12px */
    LT_INT16 nRef  = 60;             /* 参考高度 60px */
    /* 期望 round-up：(raw * nSize + nRef - 1) / nRef */
    /* width:   ceil(5 * 12 / 60) = ceil(1)   = 1 (整除，结果一致) */
    /* advance: ceil(6 * 12 / 60) = ceil(1.2) = 2 (关键 case，round-down 会得 1) */

    memset(&decoder, 0, sizeof(decoder));
    memset(&metric, 0, sizeof(metric));
    decoder.getmetric = test_fake_getmetric_narrow;
    decoder.getmaxheight = NULL;
    decoder.setfontsize = NULL;

    /* 直接调用缩放辅助函数验证 round-up 行为 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)5, nSize, nRef) == 1);   /* 5*12/60 = 1 整除 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)6, nSize, nRef) == 2);   /* ceil(6*12/60)=2 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)7, nSize, nRef) == 2);   /* ceil(7*12/60)=2 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)9, nSize, nRef) == 2);   /* ceil(9*12/60)=2 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)11, nSize, nRef) == 3);  /* ceil(11*12/60)=3 */

    /* 验证负向 offset 的 round-up 行为（C 截断对负数等价于 ceil） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)-2, nSize, nRef) == 0);  /* ceil(-24/60)=ceil(-0.4)=0 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)-3, nSize, nRef) == 0);  /* ceil(-36/60)=ceil(-0.6)=0 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)-6, nSize, nRef) == -1); /* ceil(-72/60)=ceil(-1.2)=-1 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)4, nSize, nRef) == 1);   /* ceil(48/60)=ceil(0.8)=1 */

    (void)metric;
    (void)decoder;
}

//-----------------------------------------------------------------------------
// TC-PROD-NF-04: 轮廓点 26.6 定点 round-up — 验证 1 像素精度提升
//-----------------------------------------------------------------------------
static void test_outline_point_roundup_26_6(void)
{
    /* 源点 5.0 像素 = 5 << 6 = 320（26.6 定点）
     * ref = 60, toFontSize = 12
     * round-down: (320 * 12) / 60 = 64     (= 1.0 像素)
     * round-up:   ceil((320 * 12) / 60) = 64  (整除，无差)
     *
     * 使用非整除 case：源点 5*64 = 320, toFontSize = 13, ref = 60
     * round-down: (320 * 13) / 60 = 69  (1.078125)
     * round-up:   ceil((320 * 13) / 60) = 70  (1.09375)
     */
    LT_Pos src = (LT_Pos)(5 << 6);

    TEST_ASSERT(LT_ScaleOutlinePoint(src, 12, 60) == 64);
    TEST_ASSERT(LT_ScaleOutlinePoint(src, 13, 60) == 70);
    /* 零值保持 */
    TEST_ASSERT(LT_ScaleOutlinePoint((LT_Pos)0, 13, 60) == 0);
    /* 负向坐标：-5 像素 = -320, 缩放 12/60 → -64 */
    TEST_ASSERT(LT_ScaleOutlinePoint((LT_Pos)(-5 << 6), 12, 60) == (LT_Pos)(-64));
}

//-----------------------------------------------------------------------------
// TC-PROD-NF-05: 辅助函数边界 case — raw=0/极值/整除
//-----------------------------------------------------------------------------
static void test_scalemetric_helper_edge(void)
{
    /* raw = 0 → 0（任何比例） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)0, 12, 60) == 0);
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)0, 100, 1) == 0);

    /* 整除 case：raw=10, nSize=6, nRef=60 → 10*6/60 = 1（round-up 与 round-down 一致） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)10, 6, 60) == 1);

    /* 关键的"差一像素"case：raw=1, nSize=1, nRef=2 → round-down=0, round-up=1 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)1, 1, 2) == 1);

    /* 缩放因子 1:1 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)42, 60, 60) == 42);

    /* 大数值：raw=100, nSize=2, nRef=1 → 200（未溢出 LT_INT16 上限 32767） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)100, 2, 1) == 200);

    /* 负数边界 case — 验证 LT_CEIL_DIV 对负数的正确性 */
    /* 负数能整除：-6*12/60 = -72/60 = -1.2 → ceil = -1（C 截断对负数等价于 ceil） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)-6, 12, 60) == -1);
    /* 负数不能整除：-5*12/60 = -60/60 = -1 → ceil = -1（整除） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)-5, 12, 60) == -1);
    /* 负数小数：-1*1/2 = -0.5 → ceil = 0（C 截断） */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)-1, 1, 2) == 0);
    /* 负数能整除的关键 case：-4/2 = -2 → ceil = -2（不是 -1） */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)-4, 2) == -2);
    /* 负数不能整除：-5/2 = -2.5 → ceil = -2（C 截断） */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)-5, 2) == -2);

    /* 分母为负的异号 case（Issue1 补充验证） */
    /* 5 / -2 = -2.5 → ceil = -2 */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)5, (LT_INT32)-2) == -2);
    /* -5 / -2 = 2.5 → ceil = 3（双负同号，必须修正） */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)-5, (LT_INT32)-2) == 3);
    /* 7 / -3 = -2.33 → ceil = -2 */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)7, (LT_INT32)-3) == -2);
    /* -7 / -3 = 2.33 → ceil = 3 */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)-7, (LT_INT32)-3) == 3);
    /* 整除 case：6 / -3 = -2 → ceil = -2（余数=0 无需修正） */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)6, (LT_INT32)-3) == -2);
    /* 整除 case：-6 / -3 = 2 → ceil = 2 */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)-6, (LT_INT32)-3) == 2);

    /* 除零保护 case — b=0 时不触发 UB，返回 0 */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)5, (LT_INT32)0) == 0);
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)-5, (LT_INT32)0) == 0);
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)0, (LT_INT32)0) == 0);
    /* 公共接口层除零保护 */
    TEST_ASSERT(LT_ScaleMetricValue((LT_INT16)100, 12, 0) == 0);
    TEST_ASSERT(LT_ScaleOutlinePoint((LT_Pos)(5 << 6), 12, 0) == 0);

    /* 副作用约束 case：当前宏约定 a/b 必须是"无副作用表达式"（多次求值结果一致）
     * 以下 3 个 case 验证 b 是简单变量时，多次访问结果一致 → 数学上仍然正确 */
    {
        LT_INT32 b_simple = 60;
        TEST_ASSERT(LT_CEIL_DIV((LT_INT32)5, b_simple) == 1);                  /* ceil(5/60)=1 */
        TEST_ASSERT(LT_CEIL_DIV((LT_INT32)6, b_simple) == 1);                  /* ceil(6/60)=1 */
        TEST_ASSERT(LT_CEIL_DIV((LT_INT32)7, b_simple) == 1);                  /* ceil(7/60)=1 */
    }
    /* 综合 case：宏展开 3 次访问 a 和 b，但所有调用方都是无副作用的简单表达式 */
    TEST_ASSERT(LT_CEIL_DIV((LT_INT32)((LT_INT32)6 * 12), (LT_INT32)60) == 2); /* ceil(72/60)=2 */
}

int main(void)
{
    TestTimer timer;

    testResetCounts();
    testTimerStart(&timer);
    printf("=== GVF Codec Unit Tests ===\n\n");

    printf("  test_decoder_getmetric_wrapper...\n");
    test_decoder_getmetric_wrapper();

    printf("  test_infohdr_roundtrip...\n");
    test_infohdr_roundtrip();

    printf("  test_filehdr_roundtrip...\n");
    test_filehdr_roundtrip();

    printf("  test_infohdr_magic_bytes...\n");
    test_infohdr_magic_bytes();

    printf("  test_file_roundtrip_and_normalized_bytes...\n");
    test_file_roundtrip_and_normalized_bytes();

    printf("  test_decoded_metrics_match_source...\n");
    test_decoded_metrics_match_source();

    printf("  test_second_glyph_not_contaminated...\n");
    test_second_glyph_not_contaminated();

    printf("  test_outline_serialize_roundtrip...\n");
    test_outline_serialize_roundtrip();

    printf("  test_outline_boundary_zero...\n");
    test_outline_boundary_zero();

    printf("  test_outline_boundary_max...\n");
    test_outline_boundary_max();

    printf("  test_outline_deserialize_truncated...\n");
    test_outline_deserialize_truncated();

    printf("  test_outline_deserialize_empty_buffer...\n");
    test_outline_deserialize_empty_buffer();

    printf("  test_point_serialize...\n");
    test_point_serialize();

    printf("  test_serialized_bytes_view_roundtrip...\n");
    test_serialized_bytes_view_roundtrip();

    printf("  test_file_roundtrip_with_different_fontheight...\n");
    test_file_roundtrip_with_different_fontheight(40);

    printf("  test_decoded_metrics_with_different_fontheight...\n");
    test_decoded_metrics_with_different_fontheight(40);

    printf("  test_getmetric_roundup_narrow_char...\n");
    test_getmetric_roundup_narrow_char();

    printf("  test_outline_point_roundup_26_6...\n");
    test_outline_point_roundup_26_6();

    printf("  test_scalemetric_helper_edge...\n");
    test_scalemetric_helper_edge();

    printTestSummaryTimed("GVF Codec Unit Tests", &timer);
    return g_nFailed > 0 ? 1 : 0;
}
