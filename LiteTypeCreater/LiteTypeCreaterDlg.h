/**
 * @file LiteTypeCreaterDlg.h
 * @brief LiteType字体创建器主对话框头文件
 * @author Gemsea
 * @date 2024-01-01
 */

#pragma once
#include "afxwin.h"
#include "afxcmn.h"
#include "LiteTypeCommon.h"
#include "LiteTypeBuild.h"
#include "LiteTypeViewer.h"
#include "UnicodeSection.h"
#include "CListCtrlEx.h"

/**
 * @class CLiteTypeCreaterDlg
 * @brief LiteType字体创建器主对话框类
 * @details 提供字体创建的完整交互界面，包括输入源选择、字符集配置、
 *          预览显示、构建控制等功能
 */
class CLiteTypeCreaterDlg : public CDialog
{
// 构造
public:
	CLiteTypeCreaterDlg(CWnd* pParent = NULL);	// 标准构造函数
	~CLiteTypeCreaterDlg();					    // 析构函数

// 对话框数据
	enum { IDD = IDD_LITETYPECREATER_DIALOG };

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV 支持


// 实现
private:
	int				m_nCodeStart;
	int				m_nPreviewCode;
	int				m_nPercent;
	byte		   *m_wAllCode;
    short 		   *m_nCodeXOffset;
    short 		   *m_nCodeYOffset;
    short 		   *m_nCodeAdvance;
    short 			m_nFontHeight;
	int				m_nTotalNum;
	int				m_nCurrNum;
    int             m_InputComboSel;
	CString			m_BmpPath;
	CString			m_OutputName;
    LiteTypeViewer  *m_pViewer[CODE_ST_IDX+1];
    int             m_nCurrViewer;
    LT_UINT16       m_CodeTable[CODE_ST_IDX+1][UNICODE_SECTION_NUM];
    byte            m_FileIndex[UNICODE_SECTION_NUM];
	CString			m_InputFile[CODE_ST_IDX+1];
    int             m_InputFileNum;
	LiteTypeBuild	m_LiteTypeBuild;
    LiteTypeFactory  m_LiteTypeFactory;
    CStringArray    m_ArraySrc;

public:
	/**
	 * @brief 初始化输入相关设置
	 */
	void InitInput(void);

	/**
	 * @brief 初始化字符集
	 */
	void InitCharset(void);

	/**
	 * @brief 初始化输出相关设置
	 */
	void InitOutput(void);

	/**
	 * @brief 初始化预览功能
	 */
	void InitPreview(void);

	/**
	 * @brief 初始化构建相关设置
	 */
	void InitBuild(void);

	/**
	 * @brief 初始化字符集列表
	 */
	void InitCharsetList(void);

	/**
	 * @brief 初始化字符大小下拉框
	 */
	void InitSizeCombox(void);

	/**
	 * @brief 获取字体大小
	 * @return 字体大小
	 */
	int GetFontSize(void);

	/**
	 * @brief 获取字体缩放比例
	 * @return 缩放比例
	 */
    int GetFontScale(void);

	/**
	 * @brief 根据名称获取索引
	 * @param szName 名称
	 * @return 索引值
	 */
    int GetIndexByName(CString &szName);

	/**
	 * @brief 获取输出名称
	 * @return 输出名称引用
	 */
	CString &GetOutputName(void);

	/**
	 * @brief 从路径中提取文件名
	 * @param szPath 文件路径
	 * @param szName 输出文件名
	 */
    void GetFileName(CString &szPath, CString &szName);

	/**
	 * @brief 更新百分比显示
	 * @param nPercent 百分比值
	 */
	void UpdatePercent(int nPercent);

	/**
	 * @brief 更新进度数值
	 * @param nCurr 当前值
	 * @param nTotal 总值
	 */
	void UpdateProgressNum(int nCurr, int nTotal);

	/**
	 * @brief 更新构建信息
	 */
	void UpdateBuildInfo(void);

	/**
	 * @brief 更新预览字符编码
	 */
	void UpdatePreviewCode(void);

	/**
	 * @brief 更新字符字体信息
	 * @param nWidth 宽度
	 * @param nHeight 高度
	 * @param nXOffset 水平偏移
	 * @param nYOffset 垂直偏移
	 * @param nAdvance 步进宽度
	 * @param nFontHeight 字体高度
	 */
	void UpdateCodeFontInfo(int nWidth, int nHeight, int nXOffset, int nYOffset, int nAdvance, int nFontHeight);

	/**
	 * @brief 更新字符位图
	 * @param nCode 字符编码
	 * @param nIndex 索引
	 */
	void UpdateCodeBitmap(int nCode, int nIndex);

	/**
	 * @brief 更新字符集列表
	 */
	void UpdateCharsetList(void);

	/**
	 * @brief 更新字体预览
	 */
    void UpdateFontViewer(void);

	/**
	 * @brief 检查字体大小是否可用
	 * @return 可用返回true，否则返回false
	 */
	bool IsSizeAvaliable(void);

	/**
	 * @brief 检查字符编码是否可用
	 * @return 可用返回true，否则返回false
	 */
	bool IsCodeAvaliable(void);

	/**
	 * @brief 检查字符是否来自BMP编码
	 * @param nCode 字符编码
	 * @return 来自BMP编码返回true，否则返回false
	 */
	bool IsFromBmpCode(TCHAR nCode)		{return ((m_wAllCode[nCode]&CODE_ST_BMP)!=0);};

	/**
	 * @brief 检查字符是否来自构建编码
	 * @param nCode 字符编码
	 * @return 来自构建编码返回true，否则返回false
	 */
	bool IsFromBuildCode(TCHAR nCode)	{return (m_wAllCode[nCode]!=0);};

	/**
	 * @brief 检查字符在源中是否可用
	 * @param nCode 字符编码
	 * @param nIndex 索引，默认为-1表示不限制
	 * @param pIdxOut 输出索引指针，默认为NULL
	 * @return 可用返回true，否则返回false
	 */
	bool IsCodeAvaliableInSrc(int nCode, int nIndex = -1, int *pIdxOut = NULL);

	/**
	 * @brief 检查是否正在构建
	 * @return 正在构建返回true，否则返回false
	 */
	bool IsBuilding(void)				{return m_LiteTypeBuild.IsBuilding();};

	/**
	 * @brief 解析全部字符编码
	 * @return 解析结果
	 */
	int ParseAllCode(void);

	/**
	 * @brief 解析字符集列表
	 * @return 解析结果
	 */
	int ParseCharsetList(void);

	/**
	 * @brief 解析BMP字符编码
	 * @return 解析结果
	 */
	int ParseBmpCode(void);

	/**
	 * @brief 解析TXT字符编码
	 * @return 解析结果
	 */
	int ParseTxtCode(void);

	/**
	 * @brief 开始构建
	 */
	void StartBuild(void);

	/**
	 * @brief 停止构建
	 */
	void StopBuild(void);

protected:
	HICON m_hIcon;

	// 生成的消息映射函数
	virtual BOOL OnInitDialog();
	virtual void OnCancel();
	afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	DECLARE_MESSAGE_MAP()
public:
	// 字符大小控件
	CComboBox m_SizeComboBox;
	// 字符编码列表列表控件
	CListCtrlEx m_CodeListCtrl;
	// 预览区域
	CStatic m_PreviewStatic;
	// 字符宽度
	CStatic m_WidthStatic;
	// 字符高度
	CStatic m_HeightStatic;
    // 水平偏移
    CStatic m_HOffStatic;
	//步进宽度
    CStatic m_AdvStatic;
    // 垂直偏移
    CStatic m_YOffsetStatic;
    // 字体高度
    CStatic m_FontHeightStatic;
	// 当前CODE
	CEdit m_CodeEdit;
	// 字符编码滑动条
	CSliderCtrl m_CodeSlider;
	// 进度条
	CProgressCtrl m_ProgressBar;
	// 百分比
	CStatic m_PercentStatic;
	// 全部进度指示
	CStatic m_TotalStatic;
	// 使用BMP文件
	CButton m_BmpCheck;
	// 使用TXT文件
	CButton m_TxtCheck;
	// 全选
	CButton m_SelectAllCheck;
	// 灰度类型
	CButton m_GreyRadio;
	// 压缩选项
	CButton m_CompressRadio;
	// 输入文件
	CComboBox m_InputFileCombo;
	// BMP文件路径
	CComboBox m_InputBmpCombo;
	// TXT文件路径
	CComboBox m_InputTxtCombo;
	// 输出路径
	CComboBox m_OutputPathCombo;
	// 构建按钮
	CButton m_BuildButton;
    // 输出格式
    CButton m_VectorRadio;
    // 显示矢量坐标
    CButton m_OutlineRadio;
    // 显示位图坐标
    CButton m_DrawBitmapRadio;
	// 输入文件UTF-8格式解析
	CButton m_Utf8Check;
	// 输出大小调节比例
	CEdit m_ScaleEdit;
	// 状态信息描述
	CStatic m_StatusStatic;


    afx_msg LRESULT OnMyUpdateInfo(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnMyShowCtrl(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnItemChanged(WPARAM wParam, LPARAM lParam);
	afx_msg void OnBnClickedButtonInputOpen();
	afx_msg void OnBnClickedButtonInputTxt();
	afx_msg void OnBnClickedButtonInputBmp();
	afx_msg void OnBnClickedButtonOutputOpen();
	afx_msg void OnBnClickedBuild();
	afx_msg void OnBnClickedCheckCharsetAll();
	afx_msg void OnCbnEditchangeComboSize();
	afx_msg void OnEnChangeEditCode();
	afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
	afx_msg void OnBnClickedButtonGoto();
    afx_msg void OnCbnCloseupComboInput();
    afx_msg void OnCbnDropdownComboInput();
    afx_msg void OnBnClickedRadioVect();
    afx_msg void OnBnClickedRadioDrawoutline();
    afx_msg void OnBnClickedRadioDrawbitmap();
    afx_msg void OnBnClickedRadioBitmap();
    afx_msg void OnBnClickedRadioGrey();
    afx_msg void OnBnClickedRadioMono();
    afx_msg void OnBnClickedButtonSave();
    afx_msg void OnBnClickedButtonGcf();
};
