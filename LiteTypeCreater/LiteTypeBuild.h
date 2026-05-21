/**
 * @file LiteTypeBuild.h
 * @brief LiteType字体构建类定义，负责字体文件的构建与输出
 * @author Gemsea
 * @date 2026-05-20
 */

#pragma once
#include "LiteTypeCommon.h"
#include "FreeTypeFontEngine.h"
#include "LiteTypeFontEngine.h"

/**
 * @class LiteTypeBuild
 * @brief 字体构建管理类
 * @details 负责字体文件的加载、字符渲染、数据构建及输出等核心流程，
 *          支持多输入源、矢量/位图模式、灰度/二值输出及压缩选项。
 * @note 构建过程在独立工作线程中执行，通过CWnd通知主窗口进度。
 */
class LiteTypeBuild
{
public:
	/**
	 * @brief 构造函数
	 */
	LiteTypeBuild(void);

	/**
	 * @brief 析构函数
	 */
	~LiteTypeBuild(void);

public:
	/**
	 * @brief 启动字体构建流程
	 */
	void Start(void);

	/**
	 * @brief 停止字体构建流程
	 */
	void Stop(void);

	/**
	 * @brief 设置BMP文件搜索路径
	 * @param szPath BMP文件搜索路径
	 */
	void SetBmpPath(CString &szPath)				{m_BmpPath = szPath;};

	/**
	 * @brief 设置输出文件名
	 * @param szPath 输出文件名
	 */
	void SetOutputName(CString &szPath)				{m_OutputName = szPath;};

	/**
	 * @brief 设置字符大小
	 * @param nSize 字符大小（像素）
	 */
	void SetSize(int nSize)							{m_nSize = nSize;};

	/**
	 * @brief 设置缩放比例
	 * @param nScale 缩放比例（百分比，100=原始大小）
	 */
    void SetScale(int nScale)						{m_nScale = nScale;};

	/**
	 * @brief 设置字符编码状态表
	 * @param pTable 编码状态表指针
	 * @param nTotal 总字符数
	 */
	void SetCodeTable(byte *pTable, int nTotal)		{memcpy(m_wAllCode, pTable, (MAX_CHAR_CODE + 1) * sizeof(byte)); m_nTotalNum = nTotal;};

	/**
	 * @brief 设置字符X偏移表
	 * @param pXOffset X偏移表指针
	 */
    void SetCodeXOffset(short *pXOffset);

	/**
	 * @brief 设置字符Y偏移表
	 * @param pYOffset Y偏移表指针
	 */
    void SetCodeYOffset(short *pYOffset);

	/**
	 * @brief 设置字符步进宽度表
	 * @param pAdvance 步进宽度表指针
	 */
    void SetCodeAdvance(short *pAdvance);

	/**
	 * @brief 设置字体高度
	 * @param nFontHeight 字体高度（像素）
	 */
    void SetFontHeight(int nFontHeight)             {m_nFontHeight = nFontHeight;};

	/**
	 * @brief 设置输入字体文件路径
	 * @param szPath 字体文件路径
	 * @param nIdx 输入源索引
	 */
	void SetInputFile(CString &szPath, int nIdx)	{m_InputFile[nIdx] = szPath; m_bInputSet[nIdx] = true;};

	/**
	 * @brief 设置是否启用压缩
	 * @param bCompress 是否启用压缩
	 */
	void SetCompress(bool bCompress)				{m_bCompress = bCompress;};

	/**
	 * @brief 设置是否使用灰度模式
	 * @param bGrey true为8bit灰度，false为1bit二值
	 */
	void SetGrey(bool bGrey)						{m_bGrey = bGrey;};

	/**
	 * @brief 设置是否使用矢量模式
	 * @param bVector 是否使用矢量模式
	 */
    void SetVector(bool bVector)					{m_bVector = bVector;};

	/**
	 * @brief 设置通知窗口句柄
	 * @param pCWnd 通知窗口指针
	 */
	void SetCWnd(CWnd *pCWnd)						{m_CurrWnd = pCWnd;};

	/**
	 * @brief 获取当前已构建字符数
	 * @return 当前已构建字符数
	 */
	int  GetBuildNum(void)							{return m_nCurrNum;};

	/**
	 * @brief 查询是否正在构建中
	 * @return true表示正在构建，false表示未构建
	 */
	bool IsBuilding(void)							{return m_bBuilding;};

	/**
	 * @brief 检查输入字体文件是否可用
	 * @param pIdx 输出不可用文件的索引，可为nullptr
	 * @return true表示所有输入文件可用，false表示存在不可用文件
	 */
	bool CheckInputFileAvaliable(int *pIdx);

public:
	/**
	 * @brief 根据字符编码获取输入源索引
	 * @param nCode 字符编码
	 * @return 输入源索引
	 */
	int GetCodeInputIdx(TCHAR nCode)				{return (m_wAllCode[nCode]&CODE_ST_IDX);};

	/**
	 * @brief 根据索引获取输入字体文件路径
	 * @param nIdx 输入源索引
	 * @return 字体文件路径引用
	 */
	CString &GetInputFileByIdx(int nIdx)			{return m_InputFile[nIdx];};

	/**
	 * @brief 根据字符编码获取输入字体文件路径
	 * @param nCode 字符编码
	 * @return 字体文件路径引用
	 */
	CString &GetInputFileByCode(TCHAR nCode)		{return GetInputFileByIdx(GetCodeInputIdx(nCode));};

	/**
	 * @brief 重置所有输入文件设置
	 */
	void ResetInput(void);

	/**
	 * @brief 更新构建进度信息
	 */
	void UpdateInfo(void);

public:
	int				m_nSize;                        // 字符大小（像素）
    int             m_nScale;                       // 缩放比例（百分比，100=原始大小）
	byte		   *m_wAllCode;                    // 字符编码状态表
    short 		   *m_nCodeXOffset;                 // 字符X偏移表
    short 		   *m_nCodeYOffset;                 // 字符Y偏移表
    short 		   *m_nCodeAdvance;                 // 字符步进宽度表
    int             m_nFontHeight;                   // 字体高度
	int				m_nTotalNum;                    // 总构建字符数
	int				m_nCurrNum;                     // 当前已构建字符数
    bool            m_bVector;                      // 是否使用矢量模式
	bool			m_bCompress;                    // 是否启用压缩
	bool			m_bGrey;                        // 是否使用灰度（8bit），否则1bit
	bool			m_bBuilding;                    // 是否正在构建中
	CString			m_BmpPath;                      // BMP文件搜索路径
	CString			m_OutputName;                   // 输出文件名
	CString			m_InputFile[CODE_ST_IDX+1];     // 输入字体文件路径列表
	bool			m_bInputSet[CODE_ST_IDX+1];     // 输入文件是否已设置
	CWinThread	   *m_pThread;                      // 构建工作线程
	CWnd           *m_CurrWnd;                      // 通知窗口句柄
    byte           *m_pBuf;                         // 临时数据缓冲区
};
