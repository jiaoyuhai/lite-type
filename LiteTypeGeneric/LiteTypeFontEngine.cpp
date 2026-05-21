/**
 * @file LiteTypeFontEngine.cpp
 * @brief LiteType 字体引擎 C++ 封装实现
 * @author Gemsea
 * @date 2024-01-01
 */

#include "LiteTypeFontEngine.h"
#include "LiteType_Def.h"
#include <tchar.h>

/**
 * @brief 构造函数，初始化 LiteType 库及成员变量
 */
LiteTypeFontEngine::LiteTypeFontEngine(void)
{
    m_Library  = LiteType_Init();
    m_Creator  = NULL;
    m_pFileNamePtr = NULL;
    m_Bitmap = NULL;
    m_Index = 0;
}

/**
 * @brief 析构函数，释放 Creator、Bitmap 及文件名资源，并反初始化 LiteType 库
 */
LiteTypeFontEngine::~LiteTypeFontEngine(void)
{
    if(m_Creator)
    {
        LiteType_Creator_Done( m_Creator );
    }

    if(m_Bitmap)
    {
        LiteType_Bitmap_Done(m_Library, m_Bitmap);
    }
    if (m_pFileNamePtr)
    {
        free(m_pFileNamePtr);
    }
    LiteType_Done(m_Library);
}

/**
 * @brief 设置字体文件路径，创建对应的 Creator 对象
 * @details 将 TCHAR 宽字符路径转换为 UTF-8 编码后，调用 LiteType_Creator_New 创建 Creator。
 *          若文件路径与当前相同则直接返回，否则释放旧资源后重新创建。
 * @param pName 字体文件路径（TCHAR 宽字符字符串）
 * @return true 设置成功，false 设置失败（内存不足或 Creator 创建失败）
 */
bool LiteTypeFontEngine::SetFile(TCHAR *pName)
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

    if(m_Creator)
    {
        LiteType_Creator_Done( m_Creator );
        m_Creator = NULL;
    }
    // UTF-8 string
    char *pTemp;
    int nTxtTotalChar;

    // 将 TCHAR 宽字符路径转换为 UTF-8 编码
    nTxtTotalChar = WideCharToMultiByte(CP_UTF8, 0, (LPCWCH)pName, -1, NULL, 0, NULL, NULL);

    pTemp = new char[nTxtTotalChar];
    if(!pTemp)
    {
        return false;
    }
    nTxtTotalChar = WideCharToMultiByte(CP_UTF8, 0, (LPCWCH)pName, -1, pTemp, nTxtTotalChar, NULL, NULL);
    // 使用 UTF-8 路径创建 Creator
    m_Creator = LiteType_Creator_New( m_Library, pTemp);
    m_Index = 0;
    delete[] pTemp;
    if(m_Creator == NULL)
    {
        return false;
    }

    m_pFileNamePtr = _tcsdup(pName);
    return true;
}

/**
 * @brief 准备创建字体，设置位深和压缩参数并创建临时位图
 * @details 调用 LiteType_Creator_SetParam 设置位深和压缩参数，
 *          然后创建宽度为 2 倍字体高度、高度为字体高度的临时位图。
 * @param nFontHeight 字体高度（像素）
 * @param nBitCount 位深（1 或 8）
 * @param bCompress 是否启用压缩
 * @return 0 成功，-1 失败（Creator 为空或位图创建失败）
 */
int LiteTypeFontEngine::PrepareCreate(int nFontHeight, int nBitCount, bool bCompress)
{
    if(!m_Creator)
    {
        return -1;
    }
    // 设置 Creator 的位深和压缩参数
    LiteType_Creator_SetParam(m_Creator, LT_PARAM_BITCOUNT,  (LT_UINT32)nBitCount);
    LiteType_Creator_SetParam(m_Creator, LT_PARAM_COMPRESS,  (LT_UINT32)bCompress);
    if(m_Bitmap)
    {
        LiteType_Bitmap_Done(m_Library, m_Bitmap);
    }
    // 创建临时位图，宽度为 2 倍字体高度，高度为字体高度
    m_Bitmap = LiteType_Bitmap_New(m_Library, nFontHeight<<1, nFontHeight, nBitCount, NULL);
    if(!m_Bitmap)
    {
        return -1;
    }
    return 0;
}

/**
 * @brief 设置字形位图数据并保存到 Creator
 * @details 处理源数据与目标位图之间的位深转换：
 *          - 位深相同时：逐行拷贝像素数据
 *          - 8bit→1bit：使用阈值 BITMAP8TO1_SWITCH_VALUE 进行二值化转换
 *          - 1bit→8bit：将每个 bit 展开为 0xFF 或 0x00 字节
 * @note BITMAP8TO1_SWITCH_VALUE 为 8bit 转 1bit 的阈值，像素灰度值大于等于该阈值时置 1，否则置 0
 * @param nCode 字符编码
 * @param pBuff 源像素数据缓冲区
 * @param nWidth 字形宽度（像素）
 * @param nHeight 字形高度（像素）
 * @param nBitCount 源数据位深（1 或 8）
 * @param nXOffset X 方向偏移
 * @param nYOffset Y 方向偏移
 * @param nAdvance 字形前进宽度
 * @param nFontHeight 字体高度
 * @return 0 成功，-1 失败
 */
int LiteTypeFontEngine::SetBits(int nCode, byte *pBuff, int nWidth, int nHeight, int nBitCount, int nXOffset, int nYOffset, int nAdvance, int nFontHeight)
{
    if(!pBuff || nWidth <= 0 || nHeight <= 0 || !m_Bitmap)
    {
        return -1;
    }

    // 更新位图尺寸为当前字形的实际尺寸
    m_Bitmap->width = nWidth;
    m_Bitmap->height = nHeight;
    // 与解码侧保持一致，统一使用紧凑字节宽度，不额外做 8 字节对齐
    m_Bitmap->pitch = LiteType_CalcPitch((LT_UINT16)m_Bitmap->width, (LT_UINT16)m_Bitmap->bitcount);

    if(nBitCount == m_Bitmap->bitcount)
    {
        // 逐行拷贝，源行宽=nWidth字节(8bit)或(nWidth+7)/8字节(1bit)，目标行宽=m_Bitmap->pitch
        int nSrcPitch = (nBitCount == 8) ? nWidth : ((nWidth + 7) >> 3);
        for(int i = 0; i < nHeight; i++)
        {
            int nCopyLen = (m_Bitmap->pitch < nSrcPitch) ? m_Bitmap->pitch : nSrcPitch;
            memcpy(m_Bitmap->buffer + i * m_Bitmap->pitch,
                   pBuff + i * nSrcPitch,
                   nCopyLen);
        }
    }
    else
    {
        if(nBitCount == 8) // 8bit源 → 1bit目标：阈值二值化转换
        {
            byte* pbyDst = m_Bitmap->buffer;
            byte* pbySrc = pBuff;
            int nSrcPitch = nWidth; // 8bit源：每像素1字节，行宽=像素宽度

            for(int i = 0; i < nHeight; i++)
            {
                // 清零目标行
                for(int j = 0; j < m_Bitmap->pitch; j++)
                {
                    pbyDst[j] = 0;
                }

                // 逐像素判断：灰度值 >= 阈值则置对应 bit 为 1
                for(int j = 0; j < m_Bitmap->width; j++)
                {
                    if(pbySrc[j] >= BITMAP8TO1_SWITCH_VALUE)
                    {
                        pbyDst[j>>3] |= (0x80)>>(j%8);
                    }
                }
                pbyDst += m_Bitmap->pitch;
                pbySrc += nSrcPitch;
            }
        }
        else if(nBitCount == 1) // 1bit源 → 8bit目标：逐 bit 展开为字节
        {
            byte* pbyDst = m_Bitmap->buffer;
            byte* pbySrc = pBuff;
            int nSrcPitch = (nWidth + 7) >> 3; // 1bit源：每像素1bit，行宽=(像素宽度+7)/8

            for(int i = 0; i < nHeight; i++)
            {
                // 逐像素展开：bit 为 1 则输出 0xFF，为 0 则输出 0x00
                for(int j = 0; j < m_Bitmap->width; j++)
                {
                    byte Mask = 0x80>>(j%8);
                    byte Curr = pbySrc[j>>3];

                    if(Curr & Mask)
                    {
                        pbyDst[j] = 0xFF;
                    }
                    else
                    {
                        pbyDst[j] = 0x0;
                    }
                }
                pbyDst += m_Bitmap->pitch;
                pbySrc += nSrcPitch;
            }
        }
        else
        {
            return -1;
        }
    }
    m_Bitmap->xoffset = nXOffset;
    m_Bitmap->yoffset = nYOffset;
    m_Bitmap->advance = nAdvance;
    m_Bitmap->fontheight = (LT_INT16)nFontHeight;
    LT_DataRec data;
    data.data       = m_Bitmap;
    data.format     = LT_FORMAT_BITMAP;
    data.length     = m_Bitmap->height * m_Bitmap->pitch;
    return LiteType_Creator_SaveChar(m_Creator, nCode, &data);
}


/**
 * @brief 设置字形轮廓数据并保存到 Creator
 * @note 参数 nWidth、nHeight、nXOffset、nYOffset、nAdvance 均为 26.6 定点格式（1/64 像素精度）
 * @param nCode 字符编码
 * @param pBuff 轮廓数据缓冲区（LT_Outline 结构）
 * @param nWidth 字形宽度（26.6 定点格式）
 * @param nHeight 字形高度（26.6 定点格式）
 * @param nXOffset X 方向偏移（26.6 定点格式）
 * @param nYOffset Y 方向偏移（26.6 定点格式）
 * @param nAdvance 字形前进宽度（26.6 定点格式）
 * @param nFontHeight 字体高度（26.6 定点格式）
 * @return 0 成功，-1 失败
 */
int LiteTypeFontEngine::SetOutline(int nCode, byte *pBuff, int nWidth, int nHeight, int nXOffset, int nYOffset, int nAdvance, int nFontHeight)
{
    if(!pBuff || nWidth <= 0 || nHeight <= 0)
    {
        return -1;
    }

    LT_DataRec data;
    LT_Outline outline = (LT_Outline)pBuff;

    outline->width      = (LT_INT16)(nWidth);
    outline->height     = (LT_INT16)(nHeight);
    outline->xoffset    = (LT_INT16)(nXOffset);
    outline->yoffset    = (LT_INT16)(nYOffset);
    outline->advance    = (LT_INT16)(nAdvance);
    outline->fontheight = (LT_INT16)(nFontHeight);
    data.data       = pBuff;
    data.format     = LT_FORMAT_OUTLINE;
    data.length     = 0;
    return LiteType_Creator_SaveChar(m_Creator, nCode, &data);
}

/**
 * @brief 合并外部字体文件到当前 Creator
 * @details 将指定字体文件加载为 Loader，然后以 LT_FORMAT_STREAM 格式保存到 Creator。
 *          使用 m_Index 作为合并序号，每次成功合并后递增。
 * @note loader 所有权转移给 Creator，Creator 在 Flush/Done 时负责释放 loader；
 *       若保存失败则需手动调用 LiteType_Loader_Done 释放
 * @param pName 要合并的字体文件路径（TCHAR 宽字符字符串）
 * @return 0 成功，-1 失败（内存不足或 Loader 创建失败），其他值表示 Creator 保存失败
 */
int LiteTypeFontEngine::CombineFile(TCHAR *pName)
{
    char *pTemp;
    LTHANDLE loader;
    int nTxtTotalChar;
    int nRet;

    // 将 TCHAR 宽字符路径转换为 UTF-8 编码
    nTxtTotalChar = WideCharToMultiByte(CP_UTF8, 0, (LPCWCH)pName, -1, NULL, 0, NULL, NULL);

    pTemp = new char[nTxtTotalChar];
    if(!pTemp)
    {
        return -1;
    }
    nTxtTotalChar = WideCharToMultiByte(CP_UTF8, 0, (LPCWCH)pName, -1, pTemp, nTxtTotalChar, NULL, NULL);
    loader = LiteType_Loader_New( m_Library, pTemp);

    delete[] pTemp;

    if(!loader)
    {
        return -1;
    }

    // loader 所有权转移给 Creator，Creator 在 Flush/Done 时负责释放
    LT_DataRec data;
    data.data       = loader;
    data.format     = LT_FORMAT_STREAM;
    data.length     = 0;
    nRet = LiteType_Creator_SaveChar(m_Creator, m_Index, &data);
    if(nRet != 0)
    {
        // 保存失败时需手动释放 loader
        LiteType_Loader_Done(loader);
        return nRet;
    }
    m_Index++;
    return nRet;
}

/**
 * @brief 完成字体创建，刷新 Creator 将数据写入文件
 * @details 重置合并序号并调用 LiteType_Creator_Flush 将所有已保存的字形数据写入字体文件。
 * @return 0 成功，其他值表示刷新失败
 */
int LiteTypeFontEngine::FinishCreate(void)
{
    m_Index = 0;
    return LiteType_Creator_Flush(m_Creator);
}

//-----------------------------------------------------------------------------

/**
 * @brief 构造函数，初始化 LiteType 库及成员变量
 */
LiteTypeViewFontEngine::LiteTypeViewFontEngine(void)
{
    m_Library  = LiteType_Init();
    m_Loader   = NULL;
    m_Layout   = NULL;
    m_nSize    = 0;
    m_nScale   = 100;
    m_nFontHeight = 0;
    m_pFileNamePtr = NULL;
    m_pBitmap  = NULL;
    m_Outline  = NULL;
}

/**
 * @brief 析构函数，释放 Outline、Bitmap、Layout、Loader 及文件名资源，并反初始化 LiteType 库
 */
LiteTypeViewFontEngine::~LiteTypeViewFontEngine(void)
{
    if(m_Outline)
    {
        LiteType_Outline_Done(m_Library, m_Outline);
    }

    if(m_pBitmap)
    {
        LiteType_Bitmap_Done(m_Library, m_pBitmap);
    }

    if(m_Layout)
    {
        LiteType_Layout_Done( m_Layout );
    }
    if(m_Loader)
    {
        LiteType_Loader_Done( m_Loader );
    }
    if (m_pFileNamePtr)
    {
        free(m_pFileNamePtr);
    }
    LiteType_Done(m_Library);
}

/**
 * @brief 设置字体文件路径，创建对应的 Loader 对象
 * @details 将 TCHAR 宽字符路径转换为 UTF-8 编码后，调用 LiteType_Loader_New 创建 Loader。
 *          若文件路径与当前相同则直接返回，否则释放旧资源后重新创建。
 *          创建 Loader 后设置缓存项数为 100，若已有字号则自动重建 Layout。
 * @param pName 字体文件路径（TCHAR 宽字符字符串）
 * @return true 设置成功，false 设置失败（内存不足或 Loader 创建失败）
 */
bool LiteTypeViewFontEngine::SetFile(TCHAR *pName)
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

    if(m_Loader)
    {
        LiteType_Loader_Done( m_Loader );
        m_Loader = NULL;
    }
    // UTF-8 string
    char *pTemp;
    int nTxtTotalChar;

    // 将 TCHAR 宽字符路径转换为 UTF-8 编码
    nTxtTotalChar = WideCharToMultiByte(CP_UTF8, 0, (LPCWCH)pName, -1, NULL, 0, NULL, NULL);

    pTemp = new char[nTxtTotalChar];
    if(!pTemp)
    {
        return false;
    }
    nTxtTotalChar = WideCharToMultiByte(CP_UTF8, 0, (LPCWCH)pName, -1, pTemp, nTxtTotalChar, NULL, NULL);
    // 使用 UTF-8 路径创建 Loader
    m_Loader = LiteType_Loader_New( m_Library, pTemp);

    delete[] pTemp;
    if(m_Loader == NULL)
    {
        return false;
    }

    // 设置 Loader 缓存项数
    LiteType_Loader_SetParam(m_Loader, LT_PARAM_CACHEITEM, 100);

    // 若已有字号设置，则重建 Layout
    if(m_nSize > 0)
    {
        int nNewSize = m_nSize;
        m_nSize = 0;
        SetFontSize(nNewSize, m_nScale);
    }
    m_pFileNamePtr = _tcsdup(pName);
    return true;
}

/**
 * @brief 设置字体大小和缩放比例
 * @details 当字号、缩放比例发生变化或 Layout 为空时，销毁旧 Layout 并重新创建。
 *          Layout 的实际字号为 nSize * nScale / 100，位深固定为 8bit。
 *          同时释放旧的 Bitmap 以便下次 LoadGlyph 时重新创建。
 * @param nSize 字体大小（像素）
 * @param nScale 缩放比例（百分比，范围 10~1000）
 */
void LiteTypeViewFontEngine::SetFontSize(int nSize, int nScale)
{
    // 限制缩放比例范围
    if(nScale < 10) nScale = 10;
    if(nScale > 1000) nScale = 1000;
    // 判断是否需要重建 Layout
    const bool bNeedRebuild = (m_nSize != nSize) || (m_nScale != nScale) || (m_Layout == NULL);
    m_nSize = nSize;
    m_nScale = nScale;

    if(!m_Loader || nSize == 0)
    {
        m_nFontHeight = 0;
        return;
    }

    if(!bNeedRebuild)
    {
        return;
    }

    // 销毁旧 Layout 并重建
    if(m_Layout)
    {
        LiteType_Layout_Done( m_Layout );
        m_Layout = NULL;
    }

    m_Layout = LiteType_Layout_New( m_Loader, m_nSize * m_nScale / 100, 8, 0, 0);
    m_nFontHeight = m_nSize * m_nScale / 100;

    // 释放旧 Bitmap，下次 LoadGlyph 时重新创建
    if(m_pBitmap)
    {
        LiteType_Bitmap_Done(m_Library, m_pBitmap);
        m_pBitmap = NULL;
    }
}

/**
 * @brief 查询指定字符编码在字体中是否可用
 * @details 通过 Loader 查询指定编码的字形是否存在。
 * @param nCode 字符编码
 * @return true 字形存在，false 字形不存在或 Loader 为空
 */
bool LiteTypeViewFontEngine::IsCodeAvaliable(int nCode)
{
    if(!m_Loader)
    {
        return false;
    }
    return (LiteType_Loader_IsExist(m_Loader, nCode, m_nSize) != 0);
}

/**
 * @brief 加载指定字符的字形数据
 * @details 通过 Layout 加载字符的位图数据，创建新的 Bitmap 对象保存结果。
 *          当 bShowOutline 为真时，还会通过 Decoder 获取轮廓数据并克隆保存。
 *          流程：Layout_LoadChar → 创建 Bitmap → (可选) Decoder 解码轮廓 → Outline_Clone
 * @param nCode 字符编码
 * @param bShowOutline 是否同时加载轮廓数据（非 0 时加载）
 * @return 0 成功，-1 失败（Layout 为空、加载失败或 Bitmap 创建失败）
 */
int LiteTypeViewFontEngine::LoadGlyph(int nCode, char bShowOutline)
{
    if(!m_Layout)
    {
        return -1;
    }

    int error = -1;
    LT_Bitmap bitmap;
    // 通过 Layout 加载字符位图
    error = LiteType_Layout_LoadChar(m_Layout, nCode, &bitmap);

    if(error == 0)
    {
        // 先释放旧的位图
        if(m_pBitmap)
        {
            LiteType_Bitmap_Done(m_Library, m_pBitmap);
        }

        // 创建新的位图对象
        m_pBitmap = LiteType_Bitmap_New(m_Library, bitmap->width, bitmap->height, bitmap->bitcount, bitmap->buffer);
        if(m_pBitmap)
        {
            m_pBitmap->xoffset = bitmap->xoffset;
            m_pBitmap->yoffset = bitmap->yoffset;
            m_pBitmap->advance = bitmap->advance;
            m_pBitmap->fontheight = (LT_INT16)m_nFontHeight;
        }
        else
        {
            error = -1;
        }

        // bShowOutline=1 时，尝试通过 Decoder 获取轮廓数据
        if(bShowOutline && m_Loader)
        {
            LT_Loader ltLoader = (LT_Loader)m_Loader;
            if(ltLoader->ltDecoder)
            {
                LT_DataRec data;
                // 设置 Decoder 字号
                int nDecodeRet = LiteType_Decoder_SetFontSize(ltLoader->ltDecoder, m_nSize * m_nScale / 100);
                if(nDecodeRet == 0)
                {
                    // 解码获取轮廓数据
                    nDecodeRet = LiteType_Decoder_Decode(ltLoader->ltDecoder, nCode, &data);
                }
                if(nDecodeRet == 0 && data.format == LT_FORMAT_OUTLINE)
                {
                    LT_Outline srcOutline = (LT_Outline)data.data;
                    if(srcOutline)
                    {
                        // 释放旧轮廓并克隆新轮廓
                        if(m_Outline)
                        {
                            LiteType_Outline_Done(m_Library, m_Outline);
                        }
                        m_Outline = LiteType_Outline_Clone(m_Library, srcOutline);
                    }
                }
            }
        }
    }
    return error;
}
