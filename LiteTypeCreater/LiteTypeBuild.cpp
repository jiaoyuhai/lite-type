/**
 * @file LiteTypeBuild.cpp
 * @brief LiteType 字体构建核心实现，包含构建线程及字形数据处理
 * @author Gemsea
 * @date 2026-05-20
 */

#include "StdAfx.h"
#include "LiteTypeBuild.h"
#include "CDib.h"

UINT LiteTypeThreadProc(LPVOID lpParam);

/**
 * @brief 构造函数，初始化构建器成员变量及分配编码表内存
 */
LiteTypeBuild::LiteTypeBuild(void)
{
	m_nTotalNum = 0;
	m_nCurrNum  = 0;
	m_nSize     = 0;
	m_bBuilding = false;
	m_pThread   = NULL;
    m_pBuf      = 0;
    m_wAllCode     = new byte[MAX_CHAR_CODE + 1]();
    m_nCodeXOffset = new short[MAX_CHAR_CODE + 1]();
    m_nCodeYOffset = new short[MAX_CHAR_CODE + 1]();
    m_nCodeAdvance = new short[MAX_CHAR_CODE + 1]();
    m_nFontHeight  = 0;
	ResetInput();
}

/**
 * @brief 析构函数，释放编码表、字形缓冲区及线程资源
 */
LiteTypeBuild::~LiteTypeBuild(void)
{
    delete[] m_wAllCode;
    delete[] m_nCodeXOffset;
    delete[] m_nCodeYOffset;
    delete[] m_nCodeAdvance;

    if(m_pBuf)
    {
        delete [] m_pBuf;
    }

	if(NULL != m_pThread)
	{
		delete m_pThread;
		m_pThread = NULL;
	}
}

/**
 * @brief 启动字体构建线程
 * @note 若总字符数为0或字号为0则直接返回；每次启动前会重新分配字形缓冲区
 */
void LiteTypeBuild::Start(void)
{
	if(m_nTotalNum == 0 || m_nSize == 0)
	{
		return;
	}
	m_bBuilding = true;
	if(NULL != m_pThread)
	{
		delete m_pThread;
	}
    
    if(m_pBuf)
    {
        delete m_pBuf;
    }
    m_pBuf = new byte[m_nSize*m_nSize*3];
	m_pThread = AfxBeginThread(LiteTypeThreadProc, this);
	m_pThread->m_bAutoDelete = false;
}

/**
 * @brief 停止字体构建并重置输入状态
 */
void LiteTypeBuild::Stop(void)
{
	m_bBuilding = false;
	ResetInput();
}

/**
 * @brief 检查所有已启用的输入文件是否可用
 * @param pIdx 输出参数，返回不可用文件的索引；若为 NULL 则不返回索引。
 *             值为 -1 表示文件路径为空，其他值表示对应输入项索引
 * @return true 表示所有文件可用，false 表示存在不可用文件
 */
bool LiteTypeBuild::CheckInputFileAvaliable(int *pIdx)
{
	CFile myFile;

	for(int i=0; i<(CODE_ST_IDX+1); i++)
	{
		if(m_bInputSet[i] == true)
		{
			if ( m_InputFile[i].IsEmpty())
			{
				if(pIdx != NULL)
				{
					*pIdx = -1;
				}
				return false;
			}
            else
            {
                if(m_InputFile[i].Find(_T(".lvf")) > 0|| m_InputFile[i].Find(_T(".lbf"))>0)
                {
                    if(pIdx != NULL)
				    {
					    *pIdx = i;
				    }
                    return false;
                }
            }
			CFileStatus Status; 
			if(false == myFile.GetStatus(m_InputFile[i], Status))
			{
				if(pIdx != NULL)
				{
					*pIdx = i;
				}
				return false;
			}
		}
	}
	return true;
}

/**
 * @brief 重置所有输入状态，清空编码偏移表
 */
void LiteTypeBuild::ResetInput(void)
{
	for(int i=0; i<(CODE_ST_IDX+1); i++)
	{
		m_bInputSet[i] = false;
	}
    m_nFontHeight = 0;
    memset(m_nCodeXOffset, 0, (MAX_CHAR_CODE + 1) * sizeof(short));
    memset(m_nCodeYOffset, 0, (MAX_CHAR_CODE + 1) * sizeof(short));
    memset(m_nCodeAdvance, 0, (MAX_CHAR_CODE + 1) * sizeof(short));
}

/**
 * @brief 设置字符水平偏移量表
 * @param pXOffset 源偏移量数组指针，长度为 MAX_CHAR_CODE + 1；若为 NULL 则不执行操作
 */
void LiteTypeBuild::SetCodeXOffset(short *pXOffset)
{
    if(pXOffset)
    {
        memcpy(m_nCodeXOffset, pXOffset, (MAX_CHAR_CODE + 1) * sizeof(short));
    }
}

/**
 * @brief 设置字符垂直偏移量表
 * @param pYOffset 源偏移量数组指针，长度为 MAX_CHAR_CODE + 1；若为 NULL 则不执行操作
 */
void LiteTypeBuild::SetCodeYOffset(short *pYOffset)
{
    if(pYOffset)
    {
        memcpy(m_nCodeYOffset, pYOffset, (MAX_CHAR_CODE + 1) * sizeof(short));
    }
}

/**
 * @brief 设置字符步进量表
 * @param pAdvance 源步进量数组指针，长度为 MAX_CHAR_CODE + 1；若为 NULL 则不执行操作
 */
void LiteTypeBuild::SetCodeAdvance(short *pAdvance)
{
    if(pAdvance)
    {
        memcpy(m_nCodeAdvance, pAdvance, (MAX_CHAR_CODE + 1) * sizeof(short));
    }
}

/**
 * @brief 向关联窗口发送更新通知消息
 * @note 通过 PostMessage 异步发送 WM_MY_UPDATEINFO 消息，不阻塞调用线程
 */
void LiteTypeBuild::UpdateInfo(void)
{
	if(m_CurrWnd)
	{
		m_CurrWnd->PostMessage(WM_MY_UPDATEINFO,0,0);
	}
}

#define ENABLE_OUT

/**
 * @brief 字体构建工作线程函数
 * @param lpParam 指向 LiteTypeBuild 对象的指针
 * @return 线程退出码
 * @details 构建流程：
 *   1. 初始化 FreeType 引擎，获取实际字体高度
 *   2. 创建 LiteTypeFontEngine 输出引擎
 *   3. 遍历字符编码表，对每个已启用字符：
 *      - BMP 模式：从 BMP 文件加载字形
 *      - FreeType 模式：从字体文件加载字形（位图或轮廓）
 *   4. 将字形数据写入输出文件
 *   5. 完成构建并通知 UI 更新
 */
UINT LiteTypeThreadProc(LPVOID lpParam)
{
	/* ===== 步骤1：初始化构建状态 ===== */
	LiteTypeBuild *pLiteTypeBuild = (LiteTypeBuild *)lpParam;
	int nUpdateCount = pLiteTypeBuild->m_nTotalNum/256;
	int nIdx;
	int nCode = 0;
	nUpdateCount = nUpdateCount>1?nUpdateCount:1;
	pLiteTypeBuild->m_nCurrNum = 0;
	pLiteTypeBuild->UpdateInfo();

	/* 初始化 FreeType 引擎并设置字号 */
	FreeTypeFontEngine cFreeType;
	cFreeType.SetFontSize(pLiteTypeBuild->m_nSize, pLiteTypeBuild->m_nScale);

	/* 获取实际字体高度：优先使用外部设定值，否则使用字号 */
	int actualH    = pLiteTypeBuild->m_nFontHeight;
	if (actualH <= 0)
	{
		actualH = pLiteTypeBuild->m_nSize;
	}

	/* 查找第一个已启用的字体输入项，加载字体获取真实 fontheight */
	int nFontIdx   = -1;
	for (int i = 0; i <= CODE_ST_IDX; i++)
	{
		if (pLiteTypeBuild->m_bInputSet[i])
		{
			nFontIdx = i;
			break;
		}
	}
	if (nFontIdx >= 0)
	{
		cFreeType.SetFile(pLiteTypeBuild->m_InputFile[nFontIdx].GetBuffer());
		cFreeType.SetFontSize(pLiteTypeBuild->m_nSize, pLiteTypeBuild->m_nScale);
		cFreeType.LoadGlyph(L' ');  // 加载任意字符获取位图
		LT_Bitmap pBmp = cFreeType.GetBitmap();
		if (pBmp && pBmp->fontheight > 0)
		{
			actualH = pBmp->fontheight;
		}
	}

	/* ===== 步骤2：创建输出引擎 ===== */
#ifdef ENABLE_OUT
    LiteTypeFontEngine  cLiteTypeFontEngine;
    cLiteTypeFontEngine.SetFile(pLiteTypeBuild->m_OutputName.GetBuffer());
    cLiteTypeFontEngine.PrepareCreate(actualH, pLiteTypeBuild->m_bGrey?8:1, pLiteTypeBuild->m_bCompress);
#endif

	/* ===== 步骤3：遍历字符编码表，逐字符处理 ===== */
	while(1)
	{
		/* 检查构建是否被用户中止 */
		if(!pLiteTypeBuild->m_bBuilding)
		{
			break;
		}

		/* 检查是否已处理完所有字符编码 */
        if(nCode >= MAX_CHAR_CODE)
        {
            pLiteTypeBuild->UpdateInfo();
            break;
        }

		/* 跳过未启用的字符编码 */
		nIdx = pLiteTypeBuild->m_wAllCode[nCode];
		if(nIdx == 0)
		{
            nCode++;
			continue;
		}
		
		/* 初始化当前字符的字形参数 */
		int   nWidth     = 0;
        int   nXOffset   = 0;
        int   nYOffset   = 0;
        int   nAdvance   = 0;
        int   nGlyphHeight = 0;
		byte *pGlyphData = NULL;
		int   nDataLen   = 0;
        int   nBitCount  = 8;

		/* ----- BMP 模式：从 BMP 文件加载字形 ----- */
		if(CODE_ST_BMP & nIdx)
		{
			// 从BMP文件中提取Glyph
            CFileFind myFileFind;
            CString   szFind;
            BOOL      bFind;

            szFind.Format(_T("%s\\*%x.bmp"), pLiteTypeBuild->m_BmpPath, nCode);
		    bFind = myFileFind.FindFile(szFind);
            if(bFind)
            {
                CDib myDIB;
                CDib newDIB;
                bFind = myFileFind.FindNextFile();
                if(myDIB.Load(myFileFind.GetFilePath()))//GetFileName()))
                {
                    int nTrueHeight = actualH;
                    nBitCount = 8;
                    nWidth = myDIB.Width();
                    
                    /* BMP 高度不超过字体高度时，居中放置 */
                    if(nTrueHeight >= abs(myDIB.Height()))
                    {
                        newDIB.Create(nWidth, -nTrueHeight, nBitCount);
                        newDIB.BitBlt(0,(nTrueHeight-abs(myDIB.Height()))>>1,newDIB.Width(), nTrueHeight, myDIB, 0, 0);
                    }
                    else
                    {
                    	/* BMP 高度超过字体高度时，等比缩放 */
                        nWidth = nWidth*nTrueHeight;
                        nWidth = nWidth/abs(myDIB.Height());
                        
                        newDIB.Create(nWidth, -nTrueHeight, nBitCount);
                        newDIB.StretchBlt(0, 0, newDIB.Width(), nTrueHeight, myDIB, 0, 0);
                    }

                    /* 宽度合规时，将像素数据拷贝到字形缓冲区 */
                    if(nWidth<= 3*nTrueHeight)
                    {
                        // copy to pLiteTypeBuild->m_pBuf
                        int nPitch = newDIB.Pitch();
                        byte *pSrc = (byte *)newDIB.Bits();
                        byte *pDst = pLiteTypeBuild->m_pBuf;
                        
                        /* 处理自底向上的 DIB 数据，翻转行序 */
                        if(newDIB.Height() > 0)
                        {
                            pSrc += (nTrueHeight-1)*nPitch;
                            nPitch = -nPitch;
                        }
                        for(int i=0; i<nTrueHeight; i++)
                        {
                            memcpy(pDst, pSrc, nWidth);
                            pDst += nWidth;
                            pSrc += nPitch;
                        }
                        pGlyphData = pLiteTypeBuild->m_pBuf;
                        nGlyphHeight = nTrueHeight;
                        /* 读取外部设定的偏移量和步进量 */
                        nXOffset = pLiteTypeBuild->m_nCodeXOffset ? pLiteTypeBuild->m_nCodeXOffset[nCode] : 0;
                        nYOffset = pLiteTypeBuild->m_nCodeYOffset ? pLiteTypeBuild->m_nCodeYOffset[nCode] : 0;
                        if(pLiteTypeBuild->m_nCodeAdvance && pLiteTypeBuild->m_nCodeAdvance[nCode] != 0)
                        {
                            nAdvance = pLiteTypeBuild->m_nCodeAdvance[nCode];
                        }
                        else
                        {
                            nAdvance = nWidth;
                        }
                    }
                }
            }
		}
		/* ----- FreeType 模式：从字体文件加载字形 ----- */
		else
		{
			// FreeType Glyph
            int nFontIdx = CODE_ST_IDX & nIdx;
            cFreeType.SetFile(pLiteTypeBuild->m_InputFile[nFontIdx].GetBuffer());
            cFreeType.SetFontSize(pLiteTypeBuild->m_nSize, pLiteTypeBuild->m_nScale);

            if(cFreeType.IsCodeAvaliable(nCode))
            {
            	/* 根据矢量/位图模式分别加载字形 */
                cFreeType.LoadGlyph(nCode, pLiteTypeBuild->m_bVector);
                if(pLiteTypeBuild->m_bVector)
                {
                	/* 矢量轮廓模式：获取轮廓数据及度量信息 */
                    pGlyphData = (byte *)cFreeType.GetOutline();
                    LT_Outline pOutline = (LT_Outline)pGlyphData;
                    if(pOutline)
                    {
                        nWidth       = pOutline->width;
                        nGlyphHeight = pOutline->height;
                        nXOffset     = pOutline->xoffset;
                        nYOffset     = pOutline->yoffset;
                        nAdvance     = pOutline->advance;
                        actualH      = pOutline->fontheight;
                    }
                }
                else
                {
                	/* 位图模式：获取位图数据及度量信息 */
                    LT_Bitmap pBmp = cFreeType.GetBitmap();
                    if(pBmp)
                    {
                        nWidth       = pBmp->width;
                        nGlyphHeight = pBmp->height;
                        nXOffset     = pBmp->xoffset;
                        nYOffset     = pBmp->yoffset;
                        nAdvance     = pBmp->advance;
                        actualH      = pBmp->fontheight;
                        pGlyphData   = pBmp->buffer;
                        nDataLen     = pBmp->height * pBmp->pitch;
                    }
                }
                nBitCount  = 8;
            }
		}

		/* ===== 步骤4：将字形数据写入输出文件 ===== */
		if(nWidth && pGlyphData)
		{
#ifdef ENABLE_OUT
            if(pLiteTypeBuild->m_bVector)
            {
                cLiteTypeFontEngine.SetOutline(nCode, pGlyphData, nWidth, nGlyphHeight, nXOffset, nYOffset, nAdvance, actualH);
            }
            else
            {
			    // 保存位图数据
                cLiteTypeFontEngine.SetBits(nCode, pGlyphData, nWidth, nGlyphHeight, nBitCount, nXOffset, nYOffset, nAdvance, actualH);
            }
#endif
		}
        else
        {
        	/* 字形加载失败时输出调试信息 */
            printf("nCode = 0x%04X, nWidth = %d, nHeight = %d, nAdvance = %d, actualH = %d\n", nCode, nWidth, nGlyphHeight, nAdvance, actualH);
        }

		/* 更新进度并通知 UI */
        pLiteTypeBuild->m_nCurrNum++;
        if(pLiteTypeBuild->m_nCurrNum >= pLiteTypeBuild->m_nTotalNum)
		{
			pLiteTypeBuild->UpdateInfo();
			break;
		}
		if(pLiteTypeBuild->m_nCurrNum > 0 && pLiteTypeBuild->m_nCurrNum%nUpdateCount == 0)
		{
			pLiteTypeBuild->UpdateInfo();
		}
        nCode++;
	}

	/* ===== 步骤5：完成构建并通知 UI 更新 ===== */
#ifdef ENABLE_OUT
    cLiteTypeFontEngine.FinishCreate();
#endif
	pLiteTypeBuild->Stop();
	pLiteTypeBuild->UpdateInfo();
	return 0;
}
