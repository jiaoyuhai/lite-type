/**
 * @file FreeTypeFontEngine.cpp
 * @brief FreeType 字体引擎实现
 * @author Gemsea
 * @date 2024-01-01
 */

#include "windows.h"
#include <tchar.h>
#include "FreeTypeFontEngine.h"
#include "LiteTypeRaster.h"
#include "math.h"
#include "ftbbox.h"
#include "ftoutln.h"

#define  ENABLE_SCALE

/**
 * @brief 构造函数，初始化 FreeType 库及成员变量
 * @note 初始化 FT_Library 和 LiteType 光栅化库，所有指针置空
 */
FreeTypeFontEngine::FreeTypeFontEngine(void)
{
    FT_Error error = FT_Init_FreeType(&m_FTlibrary);
    if (error)
    {
        OutputDebugString(_T("[FreeTypeFontEngine] FT_Init_FreeType failed\n"));
        m_FTlibrary = NULL;
    }
    m_FTface       = NULL;
    m_nSize        = 0;
    m_nScale       = 100;
    m_nFontHeight  = 0;
    m_pFileNamePtr = NULL;
    m_pFileBuf     = NULL;
    m_GBlibrary    = LiteType_Init();
    m_pBitmap      = NULL;
    m_Outline      = NULL;
}

/**
 * @brief 析构函数，释放所有已分配的资源
 * @note 释放顺序：位图 → 轮廓 → FT_Face → 文件缓冲区 → FT_Library → 路径副本 → LiteType 库
 */
FreeTypeFontEngine::~FreeTypeFontEngine(void)
{
    if (m_pBitmap)
    {
        LiteType_Bitmap_Done(m_GBlibrary, m_pBitmap);
    }

    if (m_Outline)
    {
        LiteType_Outline_Done(m_GBlibrary, m_Outline);
    }

    if (m_FTface)
    {
        FT_Done_Face(m_FTface);
    }
    if (m_pFileBuf)
    {
        delete[] m_pFileBuf;
    }
    if (m_FTlibrary)
    {
        FT_Done_FreeType(m_FTlibrary);
    }
    if (m_pFileNamePtr)
    {
        free(m_pFileNamePtr);
    }
    LiteType_Done(m_GBlibrary);
}

/**
 * @brief 设置字体文件路径
 * @param pName 字体文件路径（TCHAR 字符串）
 * @return true 设置成功，false 设置失败
 * @note 使用 CreateFileW + ReadFile + FT_New_Memory_Face 方式加载字体文件，
 *       完全绕过 FT_New_Face 的 ANSI 路径编码问题，支持 Unicode 路径。
 *       文件大小限制为 100MB 以内，避免异常大文件导致内存溢出。
 */
bool FreeTypeFontEngine::SetFile(TCHAR *pName)
{
    // 使用字符串比较替代指针比较
    if (m_pFileNamePtr && pName && _tcscmp(m_pFileNamePtr, pName) == 0)
    {
        return true;
    }

    // 释放旧路径
    if (m_pFileNamePtr)
    {
        free(m_pFileNamePtr);
        m_pFileNamePtr = NULL;
    }

    // 先销毁旧 Face，再释放旧文件缓冲区（FreeType 引用缓冲区，必须先释放 Face）
    byte *pOldFileBuf = m_pFileBuf;
    m_pFileBuf = NULL;
    if (m_FTface)
    {
        FT_Done_Face(m_FTface);
        m_FTface = NULL;
    }
    if (pOldFileBuf)
    {
        delete[] pOldFileBuf;
    }

    // 使用 CreateFileW + ReadFile + FT_New_Memory_Face
    // 完全绕过 ANSI 路径编码问题
    bool bSuccess = false;
    HANDLE hFile = CreateFile(pName, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER fileSize;
        if (GetFileSizeEx(hFile, &fileSize))
        {
            // 限制文件大小在 100MB 以内
            if (fileSize.QuadPart > 0 && fileSize.QuadPart < 100 * 1024 * 1024)
            {
                DWORD nFileSize = (DWORD)fileSize.QuadPart;
                byte *pFileBuf = new byte[nFileSize];
                DWORD nRead = 0;
                if (ReadFile(hFile, pFileBuf, nFileSize, &nRead, NULL) && nRead == nFileSize)
                {
                    FT_Error error = FT_New_Memory_Face(m_FTlibrary, pFileBuf, nFileSize, 0, &m_FTface);
                    if (error == 0 && m_FTface)
                    {
                        m_pFileBuf = pFileBuf;
                        bSuccess = true;
                    }
                    else
                    {
                        TCHAR szDebug[256];
                        _stprintf_s(szDebug, _T("[FreeTypeFontEngine] FT_New_Memory_Face error=%d\n"), error);
                        OutputDebugString(szDebug);
                    }
                }
                else
                {
                    OutputDebugString(_T("[FreeTypeFontEngine] ReadFile failed\n"));
                }

                if (!bSuccess)
                {
                    delete[] pFileBuf;
                }
            }
        }
        CloseHandle(hFile);
    }
    else
    {
        TCHAR szDebug[256];
        _stprintf_s(szDebug, _T("[FreeTypeFontEngine] CreateFile failed, err=%d\n"), GetLastError());
        OutputDebugString(szDebug);
    }

    if (!bSuccess)
    {
        m_FTface = NULL;
        return false;
    }

    // 存储路径副本
    m_pFileNamePtr = _tcsdup(pName);
    return true;
}

/**
 * @brief 设置字体大小和缩放比例
 * @param nSize 基础字体大小（像素）
 * @param nScale 缩放比例（百分比），范围 [10, 1000]，默认 100 表示无缩放
 * @note 实际渲染像素大小 = nSize * nScale / 100。
 *       字体高度通过 ascender 和 descender 计算得出：
 *       当 descender 为负值时（正常情况），高度 = ascender + |descender|；
 *       否则高度 = ascender。
 *       FT_MulFix 将 26.6 定点格式转换为像素值，加 63 后右移 6 位实现四舍五入。
 */
void FreeTypeFontEngine::SetFontSize(int nSize, int nScale)
{
    if (nScale < 10) nScale = 10;
    if (nScale > 1000) nScale = 1000;

    if ((m_nSize != nSize || m_nScale != nScale) && m_FTface)
    {
        m_nScale = nScale;
        m_nSize = nSize;

        // 实际像素大小 = 基础大小 × 缩放比例 / 100
        FT_Set_Pixel_Sizes(m_FTface, 0, m_nSize * nScale / 100);

        // 通过 FT_MulFix 将 26.6 定点格式的 ascender/descender 转换为像素值
        // 加 63 后右移 6 位实现四舍五入到整数像素
        int ascender_px = (FT_MulFix(m_FTface->ascender,
            m_FTface->size->metrics.y_scale) + 63) >> 6;
        int descender_px = (FT_MulFix(m_FTface->descender,
            m_FTface->size->metrics.y_scale) + 63) >> 6;

        // descender 通常为负值，表示基线以下部分
        if (descender_px < 0)
            m_nFontHeight = ascender_px + (-descender_px);
        else
            m_nFontHeight = ascender_px;

        if (m_pBitmap)
        {
            LiteType_Bitmap_Done(m_GBlibrary, m_pBitmap);
            m_pBitmap = NULL;
        }
    }
}

/**
 * @brief 判断指定字符编码是否在当前字体中可用
 * @param nCode 字符编码（Unicode 码点）
 * @return true 字符可用，false 字符不可用
 * @note 通过 FT_Get_Char_Index 获取 glyph_index，若 glyph_index 为 0
 *       则表示字体中不包含该字符的字形。
 */
bool FreeTypeFontEngine::IsCodeAvaliable(int nCode)
{
    int glyph_index;
    glyph_index = FT_Get_Char_Index( m_FTface, nCode );
    return (glyph_index != 0);
}

/**
 * @brief 渲染轮廓字形到位图
 * @param slot FreeType 字形槽，包含轮廓数据
 * @param pBitmap 目标位图，用于接收渲染结果
 * @return 0 成功，-1 失败
 * @note 轮廓渲染流程：
 *       1. 检查字形格式是否为 FT_GLYPH_FORMAT_OUTLINE
 *       2. 创建 LiteType 轮廓结构并复制轮廓数据
 *       3. 坐标转换：将 FreeType 坐标系转换为屏幕坐标系
 *          - x 方向：减去 horiBearingX 作为水平偏移
 *          - y 方向：y_shift - point.y，实现 y 轴翻转
 *            （FreeType 的 y 轴向上为正，屏幕坐标系 y 轴向下为正）
 *       4. 调用 LiteType 光栅化器渲染轮廓到位图
 */
int FreeTypeFontEngine::RenderOutline(FT_GlyphSlot slot, LT_Bitmap pBitmap)
{
    if (slot->format != FT_GLYPH_FORMAT_OUTLINE
        || slot->outline.n_contours == 0
        || slot->outline.n_points == 0)
        return -1;

    if (m_Outline)
    {
        LiteType_Outline_Done(m_GBlibrary, m_Outline);
        m_Outline = NULL;
    }

    m_Outline = LiteType_Outline_New(m_GBlibrary,
        slot->outline.n_contours, slot->outline.n_points);
    if (!m_Outline)
        return -1;

    // 填充轮廓元数据（26.6 定点格式，不右移）
    m_Outline->width = (LT_INT16)slot->metrics.width;
    m_Outline->height = (LT_INT16)slot->metrics.height;
    m_Outline->xoffset = (LT_INT16)slot->metrics.horiBearingX;
    // yoffset = ascender - horiBearingY，将 FreeType 基线坐标转换为顶部偏移
    m_Outline->yoffset = (LT_INT16)(m_FTface->size->metrics.ascender - slot->metrics.horiBearingY);
    m_Outline->advance = (LT_INT16)slot->metrics.horiAdvance;
    m_Outline->fontheight = (LT_INT16)(m_FTface->size->metrics.descender<0?
        m_FTface->size->metrics.ascender - m_FTface->size->metrics.descender:m_FTface->size->metrics.ascender);

    // 坐标转换：以字形左上角为原点，y 轴翻转
    int x_shift = (int)slot->metrics.horiBearingX;
    int y_shift = (int)slot->metrics.horiBearingY;
    for (int i = 0; i < (int)m_Outline->n_points; i++)
    {
        // x 方向：减去水平承载偏移，使字形左对齐
        m_Outline->points[i].x = (LT_Pos)(slot->outline.points[i].x - x_shift);
        // y 方向：y_shift - point.y，实现 y 轴从向上为正翻转为向下为正
        m_Outline->points[i].y = (LT_Pos)(y_shift - slot->outline.points[i].y);
        m_Outline->tags[i]     = slot->outline.tags[i];
    }

    for (int i = 0; i < (int)m_Outline->n_contours; i++)
        m_Outline->contours[i] = slot->outline.contours[i];

    // 创建光栅化器并渲染
    LTHANDLE pRaster = LiteType_Raster_New(m_GBlibrary, 0);
    if (!pRaster || !pBitmap || !m_Outline){
        return -1;
    }

    LiteType_Raster_Render(pRaster, pBitmap, m_Outline);
    LiteType_Raster_Done(pRaster);
    return 0;
}

/**
 * @brief 加载指定字符的字形
 * @param nCode 字符编码（Unicode 码点）
 * @param bShowOutline 是否以轮廓模式渲染：0 为位图模式，非 0 为轮廓模式
 * @return 0 成功，-1 字形不可用或参数无效，-2 字形为空，其他值 FreeType 错误码
 */
int FreeTypeFontEngine::LoadGlyph(int nCode, char bShowOutline)
{
    if (!m_FTface || !m_FTface->size)
        return -1;

    int glyph_index = FT_Get_Char_Index(m_FTface, nCode);
    if (glyph_index == 0)
        return -1;

    if (bShowOutline == 0)
        return LoadGlyphBitmap(glyph_index);
    else
        return LoadGlyphOutline(glyph_index);
}

/**
 * @brief 以位图模式加载字形
 * @param glyph_index 字形索引（由 FT_Get_Char_Index 获得）
 * @return 0 成功，-1 失败，-2 字形为空，其他值 FreeType 错误码
 * @note 位图加载流程：
 *       1. 调用 FT_Load_Glyph 加载字形（FT_LOAD_DEFAULT）
 *       2. 调用 FT_Render_Glyph 渲染为灰度位图（FT_RENDER_MODE_NORMAL）
 *       3. 根据像素模式复制位图数据：
 *          - FT_PIXEL_MODE_GRAY：直接逐像素复制灰度值
 *          - FT_PIXEL_MODE_MONO：1bit 展开为 8bit（0xFF/0x00）
 *          - 其他像素模式不支持，返回错误
 *       4. 计算并设置位图偏移量和字体高度
 */
int FreeTypeFontEngine::LoadGlyphBitmap(int glyph_index)
{
    int error = FT_Load_Glyph(m_FTface, glyph_index, FT_LOAD_DEFAULT);
    if (error)
        return error;

    // 渲染为灰度位图
    error = FT_Render_Glyph(m_FTface->glyph, FT_RENDER_MODE_NORMAL);
    if (error)
        return error;

    FT_GlyphSlot slot = m_FTface->glyph;

    if (slot->bitmap.rows == 0 || slot->bitmap.width == 0)
        return -2;

    LT_UINT16 nWidth = slot->bitmap.width;
    LT_UINT16 nHeight = slot->bitmap.rows;
    if (nWidth <= 0 || nHeight <= 0)
    {
        return -2;
    }

    // 先释放旧位图
    if (m_pBitmap)
    {
        LiteType_Bitmap_Done(m_GBlibrary, m_pBitmap);
        m_pBitmap = NULL;
    }

    // 创建新位图（8bit 灰度）
    m_pBitmap = LiteType_Bitmap_New(m_GBlibrary, nWidth, nHeight, 8, NULL);
    if (!m_pBitmap)
        return -1;

    // 填充位图数据
    byte *pDst = m_pBitmap->buffer;
    byte *pSrc = slot->bitmap.buffer;
    switch (slot->bitmap.pixel_mode)
    {
    case FT_PIXEL_MODE_GRAY:
        {
            // 灰度模式：直接逐像素复制
            for (int row = 0; row < nHeight; row++)
            {
                for (int col = 0; col < nWidth; col++)
                    pDst[col] = pSrc[col];
                pSrc += slot->bitmap.pitch;
                pDst += m_pBitmap->pitch;
            }
        }
        break;
    case FT_PIXEL_MODE_MONO:
        {
            // 单色模式：将 1bit 展开为 8bit（最高位对应最左像素）
            for (int row = 0; row < nHeight; row++)
            {
                for (int col = 0; col < nWidth; col++)
                {
                    int byteIdx = col >> 3;
                    int bitIdx  = 7 - (col & 7);
                    pDst[col] = ((pSrc[byteIdx] >> bitIdx) & 1) ? 0xFF : 0x00;
                }
                pSrc += slot->bitmap.pitch;
                pDst += m_pBitmap->pitch;
            }
        }
        break;
    default:
        // 不支持的像素模式，释放位图并返回错误
        LiteType_Bitmap_Done(m_GBlibrary, m_pBitmap);
        m_pBitmap = NULL;
        return -1;
    }

    // 设置位图偏移量（26.6 定点格式右移 6 位转换为整数像素）
    m_pBitmap->xoffset = (LT_INT16)(slot->metrics.horiBearingX >> 6);
    // yoffset = ascender - horiBearingY，将基线坐标转换为顶部偏移
    m_pBitmap->yoffset = (LT_INT16)((m_FTface->size->metrics.ascender - slot->metrics.horiBearingY )>> 6);
    m_pBitmap->advance = (LT_INT16)(slot->metrics.horiAdvance >> 6);
    m_pBitmap->fontheight = (LT_INT16)m_nFontHeight;

    return 0;
}

/**
 * @brief 以轮廓模式加载字形
 * @param glyph_index 字形索引（由 FT_Get_Char_Index 获得）
 * @return 0 成功，-1 失败，-2 字形为空，其他值 FreeType 错误码
 * @note 轮廓加载流程：
 *       1. 调用 FT_Load_Glyph 加载字形（FT_LOAD_NO_BITMAP，禁止加载内嵌位图）
 *       2. 检查字形格式是否为 FT_GLYPH_FORMAT_OUTLINE
 *       3. 创建目标位图并设置偏移量
 *       4. 调用 RenderOutline 进行轮廓光栅化
 */
int FreeTypeFontEngine::LoadGlyphOutline(int glyph_index)
{
    // 使用 FT_LOAD_NO_BITMAP 避免加载内嵌位图，强制使用轮廓
    int error = FT_Load_Glyph(m_FTface, glyph_index, FT_LOAD_NO_BITMAP);
    if (error)
        return error;

    FT_GlyphSlot slot = m_FTface->glyph;

    if (slot->format != FT_GLYPH_FORMAT_OUTLINE
        || slot->outline.n_contours == 0
        || slot->outline.n_points == 0)
        return -2;

    // 轮廓尺寸从 26.6 定点格式转换为整数像素
    LT_UINT16 nWidth = (LT_UINT16)(slot->metrics.width>>6);
    LT_UINT16 nHeight = (LT_UINT16)(slot->metrics.height >> 6);
    if (nWidth <= 0 || nHeight <= 0)
    {
        return -2;
    }

    // 先释放旧位图
    if (m_pBitmap)
    {
        LiteType_Bitmap_Done(m_GBlibrary, m_pBitmap);
        m_pBitmap = NULL;
    }

    // 创建新位图（8bit 灰度）
    m_pBitmap = LiteType_Bitmap_New(m_GBlibrary, nWidth, nHeight, 8, NULL);
    if (!m_pBitmap)
        return -1;

    // 设置位图偏移量（26.6 定点格式右移 6 位转换为整数像素）
    m_pBitmap->xoffset = (LT_INT16)(slot->metrics.horiBearingX >> 6);
    // yoffset = ascender - horiBearingY，将基线坐标转换为顶部偏移
    m_pBitmap->yoffset = (LT_INT16)((m_FTface->size->metrics.ascender - slot->metrics.horiBearingY) >> 6);
    m_pBitmap->advance = (LT_INT16)(slot->metrics.horiAdvance >> 6);
    m_pBitmap->fontheight = (LT_INT16)m_nFontHeight;

    return RenderOutline(slot, m_pBitmap);
}
