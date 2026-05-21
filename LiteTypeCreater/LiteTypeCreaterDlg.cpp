/**
 * @file LiteTypeCreaterDlg.cpp
 * @brief CLiteTypeCreaterDlg 对话框实现文件，字体文件创建工具主界面
 * @author Gemsea
 * @date 2024-01-01
 */

#include "stdafx.h"
#include "LiteTypeCreater.h"
#include "LiteTypeCreaterDlg.h"
#include "CDib.h"
#include "SimpleJsonParser.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// 用于应用程序“关于”菜单项的 CAboutDlg 对话框

class CAboutDlg : public CDialog
{
public:
	CAboutDlg();

// 对话框数据
	enum { IDD = IDD_ABOUTBOX };

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

// 实现
protected:
	DECLARE_MESSAGE_MAP()
};

/**
 * @brief CAboutDlg 构造函数
 */
CAboutDlg::CAboutDlg() : CDialog(CAboutDlg::IDD)
{
}

/**
 * @brief 数据交换与验证
 * @param pDX 数据交换对象指针
 */
void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialog)
END_MESSAGE_MAP()


// CLiteTypeCreaterDlg 对话框




/**
 * @brief CLiteTypeCreaterDlg 构造函数
 * @param pParent 父窗口指针，默认为 NULL
 * @details 初始化成员变量，分配字符编码表、偏移量和步进值的内存
 */
CLiteTypeCreaterDlg::CLiteTypeCreaterDlg(CWnd* pParent /*=NULL*/)
	: CDialog(CLiteTypeCreaterDlg::IDD, pParent)
	,m_wAllCode(NULL)
	,m_nCodeXOffset(NULL)
	,m_nCodeYOffset(NULL)
	,m_nCodeAdvance(NULL)
	,m_nFontHeight(0)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
	m_wAllCode     = new byte[MAX_CHAR_CODE + 1]();
	m_nCodeXOffset = new short[MAX_CHAR_CODE + 1]();
	m_nCodeYOffset = new short[MAX_CHAR_CODE + 1]();
	m_nCodeAdvance = new short[MAX_CHAR_CODE + 1]();
}

/**
 * @brief CLiteTypeCreaterDlg 析构函数
 * @details 释放字符编码表、偏移量和步进值的内存
 */
CLiteTypeCreaterDlg::~CLiteTypeCreaterDlg()
{
	delete[] m_wAllCode;
	delete[] m_nCodeXOffset;
	delete[] m_nCodeYOffset;
	delete[] m_nCodeAdvance;
}

/**
 * @brief 数据交换与控件绑定
 * @param pDX 数据交换对象指针
 * @details 将界面控件与对应成员变量进行 DDX 绑定
 */
void CLiteTypeCreaterDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_COMBO_SIZE, m_SizeComboBox);
	DDX_Control(pDX, IDC_LIST_CHARSET, m_CodeListCtrl);
	DDX_Control(pDX, IDC_STATIC_VIEW, m_PreviewStatic);
	DDX_Control(pDX, IDC_STATIC_WIDTH, m_WidthStatic);
	DDX_Control(pDX, IDC_STATIC_HEIGHT, m_HeightStatic);
	DDX_Control(pDX, IDC_EDIT_CODE, m_CodeEdit);
	DDX_Control(pDX, IDC_SLIDER_CODE, m_CodeSlider);
	DDX_Control(pDX, IDC_PROGRESS_ALL, m_ProgressBar);
	DDX_Control(pDX, IDC_STATIC_PROGRESS_PER, m_PercentStatic);
	DDX_Control(pDX, IDC_STATIC_PROGRESS_NUM, m_TotalStatic);
	DDX_Control(pDX, IDC_CHECK_CHARSET_BMP, m_BmpCheck);
	DDX_Control(pDX, IDC_CHECK_CHARSET_TXT, m_TxtCheck);
	DDX_Control(pDX, IDC_CHECK_CHARSET_ALL, m_SelectAllCheck);
	DDX_Control(pDX, IDC_RADIO_GREY, m_GreyRadio);
	DDX_Control(pDX, IDC_RADIO_COMPRESS, m_CompressRadio);
	DDX_Control(pDX, IDC_COMBO_INPUT, m_InputFileCombo);
	DDX_Control(pDX, IDC_COMBO_INPUT_BMP, m_InputBmpCombo);
	DDX_Control(pDX, IDC_COMBO_INPUT_TXT, m_InputTxtCombo);
	DDX_Control(pDX, IDC_COMBO_OUTPUT, m_OutputPathCombo);
	DDX_Control(pDX, IDC_BUILD, m_BuildButton);
	DDX_Control(pDX, IDC_RADIO_VECT, m_VectorRadio);
	DDX_Control(pDX, IDC_RADIO_OUTLINE, m_OutlineRadio);
	DDX_Control(pDX, IDC_RADIO_DRAWBITMAP, m_DrawBitmapRadio);
	DDX_Control(pDX, IDC_EDIT_SCALE, m_ScaleEdit);
	DDX_Control(pDX, IDC_STATIC_HOFF, m_HOffStatic);
	DDX_Control(pDX, IDC_STATIC_ADVANCE, m_AdvStatic);
	DDX_Control(pDX, IDC_STATIC_YOFFSET, m_YOffsetStatic);
	DDX_Control(pDX, IDC_STATIC_FONTHEIGHT, m_FontHeightStatic);
	DDX_Control(pDX, IDC_CHECK_UTF8, m_Utf8Check);
	DDX_Control(pDX, IDC_STATIC_STATUS, m_StatusStatic);
}

BEGIN_MESSAGE_MAP(CLiteTypeCreaterDlg, CDialog)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	//}}AFX_MSG_MAP
    ON_MESSAGE(WM_MY_UPDATEINFO, OnMyUpdateInfo) 
    ON_MESSAGE(WM_MY_SHOWCTRL, OnMyShowCtrl) 
    ON_MESSAGE(WM_ITEM_CHANGED,OnItemChanged)
	ON_BN_CLICKED(IDC_BUTTON_INPUT_OPEN, &CLiteTypeCreaterDlg::OnBnClickedButtonInputOpen)
	ON_BN_CLICKED(IDC_BUTTON_INPUT_TXT, &CLiteTypeCreaterDlg::OnBnClickedButtonInputTxt)
	ON_BN_CLICKED(IDC_BUTTON_INPUT_BMP, &CLiteTypeCreaterDlg::OnBnClickedButtonInputBmp)
	ON_BN_CLICKED(IDC_BUTTON_OUTPUT_OPEN, &CLiteTypeCreaterDlg::OnBnClickedButtonOutputOpen)
	ON_BN_CLICKED(IDC_BUILD, &CLiteTypeCreaterDlg::OnBnClickedBuild)
	ON_BN_CLICKED(IDC_CHECK_CHARSET_ALL, &CLiteTypeCreaterDlg::OnBnClickedCheckCharsetAll)
	ON_CBN_EDITCHANGE(IDC_COMBO_SIZE, &CLiteTypeCreaterDlg::OnCbnEditchangeComboSize)
	ON_EN_CHANGE(IDC_EDIT_CODE, &CLiteTypeCreaterDlg::OnEnChangeEditCode)
	ON_WM_HSCROLL()
	ON_BN_CLICKED(IDC_BUTTON_GOTO, &CLiteTypeCreaterDlg::OnBnClickedButtonGoto)
    ON_CBN_CLOSEUP(IDC_COMBO_INPUT, &CLiteTypeCreaterDlg::OnCbnCloseupComboInput)
    ON_CBN_DROPDOWN(IDC_COMBO_INPUT, &CLiteTypeCreaterDlg::OnCbnDropdownComboInput)
    ON_BN_CLICKED(IDC_RADIO_VECT, &CLiteTypeCreaterDlg::OnBnClickedRadioVect)
    ON_BN_CLICKED(IDC_RADIO_DRAWOUTLINE, &CLiteTypeCreaterDlg::OnBnClickedRadioDrawoutline)
    ON_BN_CLICKED(IDC_RADIO_DRAWBITMAP, &CLiteTypeCreaterDlg::OnBnClickedRadioDrawbitmap)
    ON_BN_CLICKED(IDC_RADIO_BITMAP, &CLiteTypeCreaterDlg::OnBnClickedRadioBitmap)
//    ON_NOTIFY(LVN_ITEMCHANGED, IDC_LIST_CHARSET, &CLiteTypeCreaterDlg::OnLvnItemchangedListCharset)
ON_BN_CLICKED(IDC_RADIO_GREY, &CLiteTypeCreaterDlg::OnBnClickedRadioGrey)
ON_BN_CLICKED(IDC_RADIO_MONO, &CLiteTypeCreaterDlg::OnBnClickedRadioMono)
ON_BN_CLICKED(IDC_BUTTON_SAVE, &CLiteTypeCreaterDlg::OnBnClickedButtonSave)
ON_BN_CLICKED(IDC_BUTTON_GCF, &CLiteTypeCreaterDlg::OnBnClickedButtonGcf)
END_MESSAGE_MAP()


// CLiteTypeCreaterDlg 消息处理程序

/**
 * @brief 对话框初始化
 * @return 除非将焦点设置到控件，否则返回 TRUE
 * @details 添加"关于"系统菜单项、设置对话框图标、初始化各功能模块
 */
BOOL CLiteTypeCreaterDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	// 将“关于...”菜单项添加到系统菜单中。

	// IDM_ABOUTBOX 必须在系统命令范围内。
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != NULL)
	{
		CString strAboutMenu;
		strAboutMenu.LoadString(IDS_ABOUTBOX);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}

	// 设置此对话框的图标。当应用程序主窗口不是对话框时，框架将自动
	//  执行此操作
	SetIcon(m_hIcon, TRUE);			// 设置大图标
	SetIcon(m_hIcon, FALSE);		// 设置小图标

	m_GreyRadio.SetCheck(TRUE);
	m_CompressRadio.SetCheck(TRUE);
    m_VectorRadio.SetCheck(TRUE);
	m_OutlineRadio.SetCheck(TRUE);
	
	InitInput();
	InitCharset();
	InitOutput();
	InitPreview();
	InitBuild();
	m_StatusStatic.SetWindowText(_T("Ready"));
	return TRUE;  // 除非将焦点设置到控件，否则返回 TRUE
}

void CLiteTypeCreaterDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	if ((nID & 0xFFF0) == IDM_ABOUTBOX)
	{
		CAboutDlg dlgAbout;
		dlgAbout.DoModal();
	}
	else
	{
		CDialog::OnSysCommand(nID, lParam);
	}
}

/**
 * @brief 处理对话框关闭事件
 * @details 若正在构建则提示用户，否则销毁字体查看器并关闭对话框
 */
void CLiteTypeCreaterDlg::OnCancel()
{
	if(IsBuilding())
	{
		CString szTitle;
		CString szContent;

		szTitle.LoadString(IDS_TITLE_WARNING);
		szContent.LoadString(IDS_MSG_INPROCESSING);
		MessageBox(szContent,szTitle,MB_OK);
		return;
	}

    for(int i=0; i<= CODE_ST_IDX; i++)
    {
        if(m_pViewer[i])
        {
            m_LiteTypeFactory.DestroyViewer(m_pViewer[i]);
        }
    }
        
	CDialog::OnCancel();
}

// 如果向对话框添加最小化按钮，则需要下面的代码
//  来绘制该图标。对于使用文档/视图模型的 MFC 应用程序，
//  这将由框架自动完成。

void CLiteTypeCreaterDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // 用于绘制的设备上下文

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// 使图标在工作区矩形中居中
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// 绘制图标
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialog::OnPaint();
	}
}

// 当用户拖动最小化窗口时系统调用此函数取得光标
// 显示。
HCURSOR CLiteTypeCreaterDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}

/**
 * @brief 初始化输入模块
 * @details 重置输入文件计数、字体查看器指针和编码表
 */
void CLiteTypeCreaterDlg::InitInput(void)
{
    m_InputFileNum = 0;
    for(int i=0; i<= CODE_ST_IDX; i++)
    {
        m_pViewer[i] = NULL;
    }
    memset(m_CodeTable, 0, sizeof(m_CodeTable));
}

/**
 * @brief 初始化字符集模块
 * @details 重置文件索引并初始化字符集列表
 */
void CLiteTypeCreaterDlg::InitCharset(void)
{
    memset(m_FileIndex, 0, sizeof(m_FileIndex));
	InitCharsetList();
}

/**
 * @brief 初始化输出模块
 * @details 初始化字号下拉框并触发输出格式单选按钮更新
 */
void CLiteTypeCreaterDlg::InitOutput(void)
{
	InitSizeCombox();
    OnBnClickedRadioVect();
    OnBnClickedRadioBitmap();
}

/**
 * @brief 初始化预览模块
 * @details 配置预览控件样式、编码滑块范围、缩放输入框，并更新预览
 */
void CLiteTypeCreaterDlg::InitPreview(void)
{
	m_PreviewStatic.ModifyStyle(0xF,SS_BITMAP|SS_CENTERIMAGE);
	m_CodeSlider.SetRange(0,MAX_SLIDER_RANGE);
	m_CodeSlider.SetTicFreq(MAX_SLIDER_RANGE/16);
	m_CodeSlider.SetLineSize(1);
	m_CodeSlider.SetPageSize(MAX_SLIDER_RANGE/16);
	m_CodeEdit.SetLimitText(4);
    m_CodeEdit.SetWindowText(_T("21"));
	m_nCodeStart = 0x21;
    m_nCurrViewer = 0;
    m_ScaleEdit.SetLimitText(3);
    m_ScaleEdit.SetWindowText(_T("100"));
	UpdatePreviewCode();
}

/**
 * @brief 初始化构建模块
 * @details 重置进度条、编码表、偏移量和步进值数组
 */
void CLiteTypeCreaterDlg::InitBuild(void)
{
	m_nPercent = -1;
	m_ProgressBar.SetRange32(0,100);
	UpdatePercent(0);
	UpdateProgressNum(0,0);
	memset(m_wAllCode, 0, (MAX_CHAR_CODE + 1) * sizeof(byte));
    memset(m_nCodeXOffset, 0, (MAX_CHAR_CODE + 1) * sizeof(short));
    memset(m_nCodeYOffset, 0, (MAX_CHAR_CODE + 1) * sizeof(short));
    memset(m_nCodeAdvance, 0, (MAX_CHAR_CODE + 1) * sizeof(short));
	m_nFontHeight = 0;
	m_nTotalNum = 0;
	m_nCurrNum  = 0;
}

/**
 * @brief 初始化字符集列表控件
 * @details 设置列表扩展样式、添加列标题，遍历 Unicode 分段信息填充列表项
 */
void CLiteTypeCreaterDlg::InitCharsetList(void)
{
    int i;
    LT_UINT16 nMin,nMax;
	CString szTemp;
	m_CodeListCtrl.SetExtendedStyle(m_CodeListCtrl.GetExtendedStyle()|LVS_EX_CHECKBOXES|LVS_EX_GRIDLINES|LVS_EX_FULLROWSELECT|LVS_EX_FLATSB);

	szTemp.LoadStringW(IDS_COL_CODERANGE);
	m_CodeListCtrl.InsertColumn(0,szTemp,LVCFMT_LEFT,115);          //添加列标题
    szTemp.LoadStringW(IDS_COL_INPUTSOURCE);
	m_CodeListCtrl.InsertColumn(1,szTemp,LVCFMT_LEFT,100);          //添加列标题
    szTemp.LoadStringW(IDS_COL_CODENUM);
	m_CodeListCtrl.InsertColumn(2,szTemp,LVCFMT_CENTER,50);         //添加列标题
	szTemp.LoadStringW(IDS_COL_COMMENT);
	m_CodeListCtrl.InsertColumn(3,szTemp,LVCFMT_LEFT,500);
    m_CodeListCtrl.DeleteAllItems();
    
	for(i = 0; i < UNICODE_SECTION_NUM; i++)
    {
        UnicodeSection_GetSectionInfo(i, &nMin, &nMax);
        szTemp.Format(_T("0x%04X-0x%04X"),nMin,nMax);
        m_CodeListCtrl.InsertItem(i,szTemp);
        GetFileName(m_InputFile[m_FileIndex[i]], szTemp);
        //szTemp.Format(_T("%s"),m_FileIndex[i]);
        m_CodeListCtrl.SetItemText(i,1,szTemp);
        szTemp.Format(_T("%d"),m_CodeTable[0][i]);
        m_CodeListCtrl.SetItemText(i,2,szTemp);
        szTemp.LoadStringW(i+IDS_0000_007F);
		m_CodeListCtrl.SetItemText(i,3,szTemp);
    }
    m_SelectAllCheck.SetCheck(false);
}

/**
 * @brief 初始化字号下拉框
 * @details 填充 8~60 偶数字号选项，默认选中较小字号
 */
void CLiteTypeCreaterDlg::InitSizeCombox(void)
{
	CString szSize;
	int nSel = 0;
	for(int i=60;i>7;i=i-2)
	{
		szSize.Format(_T("%d"),i);
		m_SizeComboBox.InsertString(0, szSize);
		if(i < 20)
		{
			nSel++;
		}
	}
	m_SizeComboBox.SetCurSel(nSel);
}

/**
 * @brief 获取当前字号
 * @return 字号整数值
 */
int CLiteTypeCreaterDlg::GetFontSize(void)
{
	CString szSize;
	
	// 处理文本字符
	m_SizeComboBox.GetWindowText(szSize);
	return _tstoi(szSize);
}

/**
 * @brief 获取当前缩放比例
 * @return 缩放百分比整数值
 */
int CLiteTypeCreaterDlg::GetFontScale(void)
{
	CString szScale;
	
    m_ScaleEdit.GetWindowText(szScale);
	return _tstoi(szScale);
}

/**
 * @brief 根据文件名获取输入文件索引
 * @param szName 文件名
 * @return 匹配的文件索引，未找到返回 0
 */
int CLiteTypeCreaterDlg::GetIndexByName(CString &szName)
{
    CString szTemp;
    for(int i=0; i<m_InputFileNum; i++)
    {
        GetFileName(m_InputFile[i], szTemp);
        if(szName == szTemp)
        {
            return i;
        }
    }
    return 0;
}

/**
 * @brief 从完整路径中提取文件名
 * @param szPath 完整文件路径
 * @param szName 输出文件名
 */
void CLiteTypeCreaterDlg::GetFileName(CString &szPath, CString &szName)
{
    TCHAR *pChar = szPath.GetBuffer();
    for(int i=szPath.GetLength()-1; i>=0; i--)
    {
        if(pChar[i] == _T('\\') || pChar[i] == _T('/'))
        {
            pChar += i+1;
            break;
        }
    }
    
    szName.SetString(pChar);
}

/**
 * @brief 获取输出文件路径
 * @return 输出路径字符串引用
 */
CString &CLiteTypeCreaterDlg::GetOutputName(void)
{
	m_OutputPathCombo.GetWindowText(m_OutputName);
	return m_OutputName;
}

/**
 * @brief 更新字符集列表显示
 * @details 根据输入文件信息刷新列表中的编码数量、勾选状态和文件名列
 */
void CLiteTypeCreaterDlg::UpdateCharsetList(void)
{
    int i;
    CString szTemp;
    
    if(m_InputFileNum > 0)
    {
        for(i = 0; i < UNICODE_SECTION_NUM; i++)
        {
            szTemp.Format(_T("%d"),m_CodeTable[m_FileIndex[i]][i]);
            m_CodeListCtrl.SetItemText(i,2,szTemp);
            if(m_CodeTable[m_FileIndex[i]][i]>0)
            {
                m_CodeListCtrl.SetCheck(i, TRUE);
                GetFileName(m_InputFile[m_FileIndex[i]], szTemp);
                m_CodeListCtrl.SetItemText(i,1,szTemp);
            }
            else
            {
                m_CodeListCtrl.SetCheck(i, FALSE);
                szTemp.SetString(_T(""));
                m_CodeListCtrl.SetItemText(i,1,szTemp);
            }
        }
    }
}

/**
 * @brief 更新进度百分比显示
 * @param nPercent 进度百分比（0~100）
 */
void CLiteTypeCreaterDlg::UpdatePercent(int nPercent)
{
	if(m_nPercent != nPercent)
	{
		CString szTemp;
		szTemp.Format(_T("%d"),nPercent);
		szTemp += _T("%");
		m_PercentStatic.SetWindowText(szTemp);
		m_ProgressBar.SetPos(nPercent);
		m_nPercent = nPercent;
	}
}

/**
 * @brief 更新进度数字显示
 * @param nCurr 当前已完成数量
 * @param nTotal 总数量
 */
void CLiteTypeCreaterDlg::UpdateProgressNum(int nCurr, int nTotal)
{
	CString szTemp;
	szTemp.Format(_T("%d/%d"),nCurr, nTotal);
	m_TotalStatic.SetWindowText(szTemp);
}

/**
 * @brief 更新构建信息
 * @details 从构建引擎获取当前进度并更新百分比和数字显示
 */
void CLiteTypeCreaterDlg::UpdateBuildInfo(void)
{
	m_nCurrNum = m_LiteTypeBuild.GetBuildNum();
	if(m_nTotalNum > 0)
	{
		UpdatePercent((m_nCurrNum*100)/m_nTotalNum);
	}
	UpdateProgressNum(m_nCurrNum, m_nTotalNum);
}

/**
 * @brief 更新预览编码
 * @details 读取编辑框中的编码值，定位所属输入文件，设置字号并刷新字形位图预览
 */
void CLiteTypeCreaterDlg::UpdatePreviewCode(void)
{
	CString szCode, szItem, szScale;
	int nListIdx;
        
	m_CodeEdit.GetWindowText(szCode);
	m_nPreviewCode = _tcstol(szCode, NULL, 16);

    nListIdx = UnicodeSection_GetIndex(m_nPreviewCode);
	szItem = m_CodeListCtrl.GetItemText(nListIdx,1);
    m_nCurrViewer = GetIndexByName(szItem);
    
    if(m_pViewer[m_nCurrViewer])
    {
	    m_pViewer[m_nCurrViewer]->SetFontSize(GetFontSize(), GetFontScale());
    }
	UpdateCodeBitmap(m_nPreviewCode, m_nCurrViewer);
}

/**
 * @brief 更新字形预览位图
 * @param nCode  字符编码值
 * @param nIndex 输入文件索引
 *
 * 绘制三层结构预览（仅通过背景颜色区分，无文本标注）：
 *   - 灰色背景层：整个预览区域 RGB(220,220,220)
 *   - 浅青色字符画布层：advance × fontheight 区域 RGB(200,230,230)
 *   - 白色字形区域层 + 黑色字形像素：width × height 区域
 *
 * 坐标系说明（LCD 屏幕坐标系，Y 轴向下）：
 *   - 字符画布顶部 = ascender 线
 *   - nYOffset = ascender - horiBearingY（画布顶部到字形位图顶部的偏移）
 *   - nGlyphY = cellY + nYOffset
 */
void CLiteTypeCreaterDlg::UpdateCodeBitmap(int nCode, int nIndex)
{
    if(!m_pViewer[nIndex])
        return;

    m_pViewer[nIndex]->LoadGlyph((int)nCode, m_OutlineRadio.GetCheck());

    LT_Bitmap pBmp = m_pViewer[nIndex]->GetBitmap();
    if (!pBmp || pBmp->width <= 0 || pBmp->height <= 0)
        return;

    int nAdvance   = pBmp->advance;
    int nXOffset   = pBmp->xoffset;
    int nYOffset   = pBmp->yoffset;
    int nGlyphW    = pBmp->width;
    int nGlyphH    = pBmp->height;
    int nFontH     = pBmp->fontheight;

    // ── 预览尺寸 ──
    static const int PREVIEW_SIZE   = 220;

    // ── 背景层颜色 RGB(220,220,220) ──
    static const byte CLR_BG_B      = 220;
    static const byte CLR_BG_G      = 220;
    static const byte CLR_BG_R      = 220;

    // ── 字符画布层颜色 RGB(200,230,230) ──
    static const byte CLR_CELL_B    = 230;
    static const byte CLR_CELL_G    = 230;
    static const byte CLR_CELL_R    = 200;

    // ── 字形区域背景颜色 RGB(255,255,255) ──
    static const byte CLR_GLYPH_B   = 255;
    static const byte CLR_GLYPH_G   = 255;
    static const byte CLR_GLYPH_R   = 255;

    // ── Alpha ──
    static const byte ALPHA_OPAQUE  = 255;

    int nBgW = PREVIEW_SIZE;
    int nBgH = PREVIEW_SIZE;

    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = nBgW;
    bmi.bmiHeader.biHeight      = -nBgH;
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    byte *pBits = NULL;
    CBitmap myCodeBmp;
    HBITMAP hBmp = CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, (void**)&pBits, NULL, 0);
    myCodeBmp.Attach(hBmp);

    if(!pBits)
        return;

    // Step 1: 填充灰色背景层（DIB 像素格式为 BGRA）
    for(int i = 0; i < nBgW * nBgH; i++)
    {
        pBits[i*4+0] = CLR_BG_B;
        pBits[i*4+1] = CLR_BG_G;
        pBits[i*4+2] = CLR_BG_R;
        pBits[i*4+3] = ALPHA_OPAQUE;
    }

    // 计算字符画布位置（居中定位）
    int nCellW = nAdvance;
    int nCellH = nFontH;

    int cellX = max(2, (nBgW - nCellW) / 2);
    int cellY = max(2, (nBgH - nCellH) / 2);

    int cellClipW = min(nCellW, nBgW - cellX);
    int cellClipH = min(nCellH, nBgH - cellY);

    // 计算字形区域位置（nYOffset = 画布顶部到字形顶部的 LCD 坐标偏移）
    int nGlyphX = cellX + nXOffset;
    int nGlyphY = cellY + nYOffset;

    // Step 2: 写入浅青色字符画布层
    for(int y = cellY; y < cellY + cellClipH; y++)
    {
        for(int x = cellX; x < cellX + cellClipW; x++)
        {
            int i = (y * nBgW + x) * 4;
            pBits[i+0] = CLR_CELL_B;
            pBits[i+1] = CLR_CELL_G;
            pBits[i+2] = CLR_CELL_R;
            pBits[i+3] = ALPHA_OPAQUE;
        }
    }

    // Step 3: 写入白色字形区域背景层（与字符画布取交集，防止越界）
    int glyphStartX = max(nGlyphX, cellX);
    int glyphStartY = max(nGlyphY, cellY);
    int glyphEndX   = min(nGlyphX + nGlyphW, cellX + cellClipW);
    int glyphEndY   = min(nGlyphY + nGlyphH, cellY + cellClipH);

    if(glyphStartX < glyphEndX && glyphStartY < glyphEndY)
    {
        for(int y = glyphStartY; y < glyphEndY; y++)
        {
            for(int x = glyphStartX; x < glyphEndX; x++)
            {
                int i = (y * nBgW + x) * 4;
                pBits[i+0] = CLR_GLYPH_B;
                pBits[i+1] = CLR_GLYPH_G;
                pBits[i+2] = CLR_GLYPH_R;
                pBits[i+3] = ALPHA_OPAQUE;
            }
        }

        // Step 4: 写入字形像素（黑色字形在白色背景上）
        byte *pSrc = pBmp->buffer;
        int nSrcPitch = pBmp->pitch;

        for(int y = glyphStartY; y < glyphEndY; y++)
        {
            int srcY = y - nGlyphY;
            byte *pSrcRow = pSrc + srcY * nSrcPitch;
            for(int x = glyphStartX; x < glyphEndX; x++)
            {
                int srcX = x - nGlyphX;
                byte val = 255 - pSrcRow[srcX];
                int i = (y * nBgW + x) * 4;
                pBits[i+0] = val;
                pBits[i+1] = val;
                pBits[i+2] = val;
                pBits[i+3] = ALPHA_OPAQUE;
            }
        }
    }

    UpdateCodeFontInfo(nGlyphW, nGlyphH, nXOffset, nYOffset, nAdvance, nFontH);
    m_PreviewStatic.SetBitmap(myCodeBmp);
}

/**
 * @brief 更新字形字体信息显示
 * @param nWidth 字形宽度
 * @param nHeight 字形高度
 * @param nXOffset X 轴偏移
 * @param nYOffset Y 轴偏移
 * @param nAdvance 步进值
 * @param nFontHeight 字体高度
 */
void CLiteTypeCreaterDlg::UpdateCodeFontInfo(int nWidth, int nHeight, int nXOffset, int nYOffset, int nAdvance, int nFontHeight)
{
	CString szTemp;
	szTemp.Format(_T("%d"),nWidth);
	m_WidthStatic.SetWindowText(szTemp);
	szTemp.Format(_T("%d"),nHeight);
	m_HeightStatic.SetWindowText(szTemp);
    szTemp.Format(_T("%d"),nXOffset);
	m_HOffStatic.SetWindowText(szTemp);
    szTemp.Format(_T("%d"),nYOffset);
	m_YOffsetStatic.SetWindowText(szTemp);
    szTemp.Format(_T("%d"),nAdvance);
	m_AdvStatic.SetWindowText(szTemp);
    szTemp.Format(_T("%d"),nFontHeight);
	m_FontHeightStatic.SetWindowText(szTemp);
}

/**
 * @brief 更新字体查看器
 * @details 销毁旧的字体查看器，重新创建并统计每个输入文件的可用编码数量
 */
void CLiteTypeCreaterDlg::UpdateFontViewer(void)
{
    int i;
    for(i=0; i<= CODE_ST_IDX; i++)
    {
        if(m_pViewer[i])
        {
            m_LiteTypeFactory.DestroyViewer(m_pViewer[i]);
            m_pViewer[i] = 0;
        }
    }
    memset(m_FileIndex, 0, sizeof(m_FileIndex));
    for( i=0; i< m_InputFileNum; i++)
    {
        m_pViewer[i] = m_LiteTypeFactory.CreateViewer(m_InputFile[i].GetBuffer());
        if(m_pViewer[i])
        {
			m_pViewer[i]->SetFontSize(GetFontSize(), GetFontScale());
            for(int j=0; j<UNICODE_SECTION_NUM;j++)
            {
                LT_UINT16 nMin,nMax;
                m_CodeTable[i][j] = 0;
                UnicodeSection_GetSectionInfo(j, &nMin, &nMax);
                for(int nCode = nMin; nCode<= nMax; nCode++)
                {
                    if(m_pViewer[i]->IsCodeAvaliable(nCode))
                    {
                        m_CodeTable[i][j]++;
                    }
                }

                if(m_FileIndex[j] == 0 && m_CodeTable[i][j] > 0)
                {
                    m_FileIndex[j] = i;
                }
            }
        }
    }
}

/**
 * @brief 检查字号输入是否有效
 * @return 有效返回 true，否则返回 false
 * @details 验证字号非空、长度不超过3位、全部为数字字符
 */
bool CLiteTypeCreaterDlg::IsSizeAvaliable(void)
{
	CString szSize;
	
	// 处理文本字符
	m_SizeComboBox.GetWindowText(szSize);

	if(szSize.IsEmpty())
	{
		return false;
	}

	if(szSize.GetLength()>3)
	{
		return false;
	}

	for(int i=0; i<szSize.GetLength(); i++)
	{
		TCHAR c = szSize.GetAt(i);
		if(c>_T('9') || c<_T('0'))
		{
			return false;
		}
	}
	return true;
}

/**
 * @brief 检查编码输入是否有效
 * @return 有效返回 true，否则返回 false
 * @details 验证编码非空、长度不超过4位、全部为十六进制字符
 */
bool CLiteTypeCreaterDlg::IsCodeAvaliable(void)
{
	CString szCode;
	
	// 处理文本字符
	m_CodeEdit.GetWindowText(szCode);

	if(szCode.IsEmpty())
	{
		return false;
	}

	if(szCode.GetLength()>4)
	{
		return false;
	}
	
	for(int i=0; i<szCode.GetLength(); i++)
	{
		TCHAR c = szCode.GetAt(i);
		if((c>_T('9') || c<_T('0'))&&(c>_T('F') || c<_T('A')))
		{
			return false;
		}
	}
	return true;
}

/**
 * @brief 检查指定编码在输入源中是否可用
 * @param nCode 字符编码值
 * @param nIndex 输入文件索引，-1 表示遍历所有输入文件
 * @param pIdxOut 输出参数，返回找到的文件索引，可为 NULL
 * @return 可用返回 true，否则返回 false
 */
bool CLiteTypeCreaterDlg::IsCodeAvaliableInSrc(int nCode, int nIndex, int *pIdxOut)
{
    int i;
    if(nIndex < 0)
    {
        for( i=0; i< m_InputFileNum; i++)
        {
            if(m_pViewer[i])
            {
                if(m_pViewer[i]->IsCodeAvaliable(nCode))
                {
                    if(pIdxOut)
                    {
                        *pIdxOut = i;
                    }
                    return true;
                }
            }
        }
    }
    else
    {
        if(m_pViewer[nIndex])
        {
            if(m_pViewer[nIndex]->IsCodeAvaliable(nCode))
            {
                if(pIdxOut)
                {
                    *pIdxOut = nIndex;
                }
                return true;
            }
        }
    }
	return false;
}

/**
 * @brief 解析所有编码源
 * @return 解析到的编码总数，出错返回 -1
 * @details 依次解析字符集列表、BMP 编码和 TXT 编码
 */
int CLiteTypeCreaterDlg::ParseAllCode(void)
{
	int nNum = 0;
	m_StatusStatic.SetWindowText(_T("Parsing..."));
	InitBuild();
    nNum += ParseCharsetList();
    int nRet = ParseBmpCode();
    if(nRet < 0) return -1;
    nNum += nRet;
    nNum += ParseTxtCode();

    CString szStatus;
    szStatus.Format(_T("Parsed %d chars"), nNum);
    m_StatusStatic.SetWindowText(szStatus);
	return nNum;
}

/**
 * @brief 解析字符集列表中勾选项的编码
 * @return 新增编码数量
 * @details 遍历列表中已勾选的 Unicode 分段，标记可用编码
 */
int CLiteTypeCreaterDlg::ParseCharsetList(void)
{
	int nNum = 0;
	LT_UINT16 nMin,nMax;
	int nCodeSrcIdx;
	CString szItem;
    
	for(int i = 0;i < m_CodeListCtrl.GetItemCount();i++)
	{
		if(m_CodeListCtrl.GetCheck(i))
		{
			szItem = m_CodeListCtrl.GetItemText(i,1);
			nCodeSrcIdx = GetIndexByName(szItem);
            UnicodeSection_GetSectionInfo(i, &nMin, &nMax);
			for(int j=nMin; j<=nMax; j++)
			{
				if(IsCodeAvaliableInSrc(j, nCodeSrcIdx))
				{
					if(m_wAllCode[j] == 0)
					{
						nNum++;
                        m_wAllCode[j] |= (nCodeSrcIdx&CODE_ST_IDX)|CODE_ST_ON;
					}
				}
			}
		}
	}
	return nNum;
}

/**
 * @brief 解析 BMP 图片编码
 * @return 新增编码数量，FontHeight 不匹配返回 -1
 * @details 扫描 BMP 目录下的图片文件，从文件名解析编码值，从 .info 文件读取偏移和步进信息
 */
int CLiteTypeCreaterDlg::ParseBmpCode(void)
{
	int nNum = 0;

    if(!m_BmpCheck.GetCheck() || m_VectorRadio.GetCheck())
	{
		return nNum;
	}

	while(1)
	{
		CFileFind myFileFind;
		CString   szName;
        CString   szInfo;
        CString   szFind;
		BOOL      bFind;
		int       nCode;
        CFile     myFile;

		m_InputBmpCombo.GetWindowText(m_BmpPath);
		if(m_BmpPath.IsEmpty())
		{
			break;
		}
		
		szFind.Format(_T("%s\\*.bmp"), m_BmpPath);
		bFind = myFileFind.FindFile(szFind);
	    while(bFind)
	    {
            bFind = myFileFind.FindNextFile();
		    szName = myFileFind.GetFileName();
		    szName.Replace(_T('.'),_T('\0'));
		    nCode  = _tcstol(szName, NULL, 16);
		    if(m_wAllCode[nCode] == 0)
		    {
			    nNum++;
		    }
		    m_wAllCode[nCode] |= CODE_ST_BMP|CODE_ST_ON;

            CDib myDIB;
            int  nBmpWidth = 0;
            if(myDIB.Load(myFileFind.GetFilePath()))
            {
                nBmpWidth = myDIB.Width();
            }

            szInfo = myFileFind.GetFilePath();
            szInfo.Replace(_T(".bmp"),_T(".info"));
            
		    if (myFile.Open(szInfo, CFile::modeRead))
		    {
                int   nFileLen;
                char *pTxtBuffer;
                
		        nFileLen = (int)myFile.GetLength();
                if(nFileLen > 0)
                {
		            pTxtBuffer = new char[nFileLen+1];
		            myFile.Read(pTxtBuffer, nFileLen);
                    pTxtBuffer[nFileLen] = '\0';

                    m_nCodeXOffset[nCode] = (short)SimpleJsonParser::GetInt(pTxtBuffer, "xoffset", 0);
                    m_nCodeYOffset[nCode] = (short)SimpleJsonParser::GetInt(pTxtBuffer, "yoffset", 0);
                    m_nCodeAdvance[nCode] = (short)SimpleJsonParser::GetInt(pTxtBuffer, "advance", nBmpWidth);

                    {
                        short nNewFontHeight = (short)SimpleJsonParser::GetInt(pTxtBuffer, "fontheight", GetFontSize());
                        if(m_nFontHeight == 0)
                            m_nFontHeight = nNewFontHeight;
                        else if(m_nFontHeight != nNewFontHeight)
                        {
                            CString szMsg;
                            szMsg.Format(_T("FontHeight mismatch: first=%d, current(code=0x%X)=%d"),
                                         m_nFontHeight, nCode, nNewFontHeight);
                            m_StatusStatic.SetWindowText(_T("Error: FontHeight mismatch"));
                            MessageBox(szMsg, _T("Error"), MB_OK);
                            delete[] pTxtBuffer;
                            return -1;
                        }
                    }

                    delete[] pTxtBuffer;
                }
                else
                {
                    m_nCodeXOffset[nCode] = 0;
                    m_nCodeYOffset[nCode] = 0;
                    m_nCodeAdvance[nCode] = (short)nBmpWidth;

                    {
                        short nNewFontHeight = (short)GetFontSize();
                        if(m_nFontHeight == 0)
                            m_nFontHeight = nNewFontHeight;
                        else if(m_nFontHeight != nNewFontHeight)
                        {
                            CString szMsg;
                            szMsg.Format(_T("FontHeight mismatch: first=%d, current(code=0x%X)=%d"),
                                         m_nFontHeight, nCode, nNewFontHeight);
                            m_StatusStatic.SetWindowText(_T("Error: FontHeight mismatch"));
                            MessageBox(szMsg, _T("Error"), MB_OK);
                            return -1;
                        }
                    }
                }
		        myFile.Close();
		    }
            else
            {
                m_nCodeXOffset[nCode] = 0;
                m_nCodeYOffset[nCode] = 0;
                m_nCodeAdvance[nCode] = (short)nBmpWidth;

                {
                    short nNewFontHeight = (short)GetFontSize();
                    if(m_nFontHeight == 0)
                        m_nFontHeight = nNewFontHeight;
                    else if(m_nFontHeight != nNewFontHeight)
                    {
                        CString szMsg;
                        szMsg.Format(_T("FontHeight mismatch: first=%d, current(code=0x%X)=%d"),
                                     m_nFontHeight, nCode, nNewFontHeight);
                        m_StatusStatic.SetWindowText(_T("Error: FontHeight mismatch"));
                        MessageBox(szMsg, _T("Error"), MB_OK);
                        return -1;
                    }
                }
            }
	    }
		break;
	}
	return nNum;
}

/**
 * @brief 解析 TXT 文本编码
 * @return 新增编码数量
 * @details 读取文本文件，自动识别 UTF-16 LE/BE 和 DBCS/UTF-8 编码，标记可用编码
 */
int CLiteTypeCreaterDlg::ParseTxtCode(void)
{
	int nNum = 0;
	byte *pTxtBuffer;
	byte *pCurrPtr;
	int nTxtTotalChar = 0;

	if(m_TxtCheck.GetCheck() == false)
	{
		return nNum;
	}
	
	while(1)
	{
		CString sFileName;

		// 处理文本字符
		m_InputTxtCombo.GetWindowText(sFileName);

		if(true == sFileName.IsEmpty())
		{
			break;
		}
		
		// 打开文件
		CFile myFile;
		int   nFileLen;

		if ( false == myFile.Open(sFileName, CFile::modeRead))
		{
			break;
		}
		
		// 读取数据到内存
		nFileLen = (int)myFile.GetLength();
		pTxtBuffer = new byte[nFileLen];
		myFile.Read(pTxtBuffer, nFileLen);
		myFile.Close();
		
		if(nFileLen == 0)
		{
			break;
		}

		// 判断数据流的头，获取转换的基本信息
		if(pTxtBuffer[0] == 0xFF 
			&& pTxtBuffer[1] == 0xFE)
		{
			// Little Endian string
			pCurrPtr = &pTxtBuffer[2];
			nTxtTotalChar = (nFileLen-2)/2;
		}
		else if(pTxtBuffer[0] == 0xFE 
			&& pTxtBuffer[1] == 0xFF)
		{
			// Big Endian string
			int i,idx;
			byte temp;

			pCurrPtr = &pTxtBuffer[2];
			nTxtTotalChar = (nFileLen-2)/2;
            
			// 转换成 Little Endian 形式
			for(i=0; i<nTxtTotalChar; i++)
			{
				idx = i*2;
				temp = pCurrPtr[idx];
				pCurrPtr[idx] = pCurrPtr[idx+1];
				pCurrPtr[idx+1] = temp;
			}
		}
		else
		{
			// DBCS string
			wchar_t *pTempW;
			UINT codePage = m_Utf8Check.GetCheck() ? CP_UTF8 : CP_ACP;

			nTxtTotalChar = MultiByteToWideChar(codePage, 0, (LPCSTR)pTxtBuffer, nFileLen, NULL, 0);
			
			pTempW = new wchar_t[nTxtTotalChar];
			nTxtTotalChar = MultiByteToWideChar(codePage, 0, (LPCSTR)pTxtBuffer, nFileLen, pTempW, nTxtTotalChar);
			delete pTxtBuffer;
			pTxtBuffer = (byte *)pTempW;
			pCurrPtr = &pTxtBuffer[0];
		}
		break;
	}
	
	wchar_t *pCode = (wchar_t *)pCurrPtr;
	int nCode;
	int nCodeSrcIdx;
    byte bTempCode[MAX_CHAR_CODE+1];
    memset(bTempCode, 0, sizeof(bTempCode));
	for(int i=0;i<nTxtTotalChar;i++)
	{
		nCode = (int)pCode[i];
        bTempCode[nCode] = CODE_ST_ON;

		if(IsCodeAvaliableInSrc(nCode, -1, &nCodeSrcIdx))
		{
			if(m_wAllCode[nCode] == 0)
			{
				nNum++;
                m_wAllCode[nCode] |= (nCodeSrcIdx&CODE_ST_IDX)|CODE_ST_ON;
			}
		}
	}

    for(int i=0;i<=MAX_CHAR_CODE;i++)
	{
		if(m_wAllCode[i] & CODE_ST_BMP)
		{
			if(!bTempCode[i])
            {
                m_wAllCode[i] = m_wAllCode[i]&(~CODE_ST_BMP);
                nNum--;
            }
		}
	}

	// 释放资源
	if(NULL != pTxtBuffer)
	{
		delete pTxtBuffer;
	}
	return nNum;
}

/**
 * @brief 启动字体文件构建
 * @details 配置构建引擎参数（路径、编码表、偏移量、字号、压缩等），校验输入输出文件后启动构建线程
 */
void CLiteTypeCreaterDlg::StartBuild(void)
{
    CString szTemp;
    int Idx;

    m_StatusStatic.SetWindowText(_T("Building..."));
	m_LiteTypeBuild.SetBmpPath(m_BmpPath);
	m_LiteTypeBuild.SetCodeTable(m_wAllCode,m_nTotalNum);
    m_LiteTypeBuild.SetCodeXOffset(m_nCodeXOffset);
    m_LiteTypeBuild.SetCodeYOffset(m_nCodeYOffset);
    m_LiteTypeBuild.SetCodeAdvance(m_nCodeAdvance);

    int nFontHeight = GetFontSize();
    for(int i = 0; i <= CODE_ST_IDX; i++)
    {
        if(m_pViewer[i])
        {
            m_pViewer[i]->LoadGlyph(L' ');  // 加载任意可用字符
            LT_Bitmap pBmp = m_pViewer[i]->GetBitmap();
            if(pBmp && pBmp->fontheight > 0)
            {
                nFontHeight = pBmp->fontheight;
                break;
            }
        }
    }
    if(m_nFontHeight > 0)
        nFontHeight = m_nFontHeight;
    m_LiteTypeBuild.SetFontHeight(nFontHeight);
	m_LiteTypeBuild.SetCompress(m_CompressRadio.GetCheck()!=0);
	m_LiteTypeBuild.SetGrey(m_GreyRadio.GetCheck()!=0);
    m_LiteTypeBuild.SetVector(m_VectorRadio.GetCheck()!=0);
	m_LiteTypeBuild.SetSize(GetFontSize());
    m_LiteTypeBuild.SetScale(GetFontScale());
    for(int i=0; i<m_InputFileNum; i++)
    {
	    m_LiteTypeBuild.SetInputFile(m_InputFile[i], i);
    }
    
	if(!m_LiteTypeBuild.CheckInputFileAvaliable(&Idx) && m_VectorRadio.GetCheck())
	{
		CString szTitle;
		CString szContent;

		szTitle.LoadString(IDS_TITLE_ERROR);
		if(Idx < 0)
		{
			szContent.LoadString(IDS_MSG_NOINPUTFILE);
		}
		else
		{
			szContent.Format(IDS_MSG_FILENOTOPEN,m_InputFile[Idx]);
		}
		MessageBox(szContent,szTitle,MB_OK);
		m_StatusStatic.SetWindowText(_T("Ready"));
		return;
	}

    szTemp = GetOutputName();
    if(szTemp.IsEmpty())
    {
        CString szTitle;
		CString szContent;

		szTitle.LoadString(IDS_TITLE_ERROR);
	    szContent.LoadString(IDS_MSG_NOOUTPUTFILE);
		MessageBox(szContent,szTitle,MB_OK);
		m_StatusStatic.SetWindowText(_T("Ready"));
		return;
    }
    
	m_LiteTypeBuild.SetOutputName(szTemp);
	m_LiteTypeBuild.SetCWnd(this);
	m_LiteTypeBuild.Start();

    szTemp.LoadStringW(IDS_BUILD_STOP);
	m_BuildButton.SetWindowText(szTemp);
}

/**
 * @brief 停止字体文件构建
 * @details 停止构建线程并更新按钮文本和状态栏
 */
void CLiteTypeCreaterDlg::StopBuild(void)
{
	m_LiteTypeBuild.Stop();

	CString szTemp;
	szTemp.LoadStringW(IDS_BUILD_START);
	m_BuildButton.SetWindowText(szTemp);
    m_StatusStatic.SetWindowText(_T("Build complete"));
}

// Message Proccess

LRESULT CLiteTypeCreaterDlg::OnMyUpdateInfo(WPARAM wParam, LPARAM lParam)
{
	UpdateBuildInfo();
	if(!IsBuilding())
	{
		StopBuild();
	}
	return 0;
}

LRESULT CLiteTypeCreaterDlg::OnMyShowCtrl(WPARAM wParam, LPARAM lParam)
{
    int nItem = (int)wParam;
    int nSubItem = (int)lParam;
    
    if(nSubItem == 1 && m_InputFileNum > 0)
    {
        CString szName;
        m_ArraySrc.RemoveAll();
        for(int i=0; i<m_InputFileNum; i++)
        {
            if(m_CodeTable[i][nItem] > 0)
            {
                GetFileName(m_InputFile[i],szName);
                m_ArraySrc.Add(szName);
            }
        }
        m_CodeListCtrl.UpdateColumn(1, COLUMN_STYLE_COMBOBOX, &m_ArraySrc);
    }
    return 0;
}

LRESULT CLiteTypeCreaterDlg::OnItemChanged(WPARAM wParam, LPARAM lParam)
{
    int nItem = (int)wParam;
    int nSubItem = (int)lParam;
    
    if(nSubItem == 1 && m_InputFileNum > 0)
    {
        CString szTemp;
        
        m_FileIndex[nItem] = GetIndexByName(m_CodeListCtrl.GetItemText(nItem, nSubItem));
        szTemp.Format(_T("%d"),m_CodeTable[m_FileIndex[nItem]][nItem]);
        m_CodeListCtrl.SetItemText(nItem,2,szTemp);
    }
    return 0;
}

void CLiteTypeCreaterDlg::OnBnClickedButtonInputOpen()
{
	CString     szFileName;
	CString     szFilter;
	CString     szFilterTemp;
	
    szFilterTemp.LoadStringW(IDS_FILTER_VECTOR);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_VECTOR_EXT);
	szFilter += szFilterTemp;
    szFilter += _T("|");
	szFilterTemp.LoadStringW(IDS_FILTER_BITMAP);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_BITMAP_EXT);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_ALL);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_ALL_EXT);
	szFilter += szFilterTemp;
    szFilter += _T("|");

    //no more so append final pipe
	szFilter += _T("|");

    TCHAR sBuffer[6000];
    sBuffer[0] = 0; 
	//myFileDlg.m_ofn.lpstrFilter = szFilter;
    CFileDialog myFileDlg( true, 
		                   NULL, 
						   NULL, 
						   OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_NOCHANGEDIR,
						   szFilter,
						   NULL);
    myFileDlg.m_ofn.lpstrFile   =   sBuffer;   
    myFileDlg.m_ofn.nMaxFile    =   6000; 
    if(myFileDlg.DoModal() == IDOK)
    {
		int nIndex;
		
        // 复制文件名
        POSITION mPos = myFileDlg.GetStartPosition();
        m_InputFileNum = 0;
        
        while(mPos!=NULL)
        {
            if(m_InputFileNum > 0)
            {
                szFileName += _T(";");
            }
            m_InputFile[m_InputFileNum] = myFileDlg.GetNextPathName(mPos);
            szFileName += m_InputFile[m_InputFileNum];
            m_InputFileNum++;
            if(m_InputFileNum >= CODE_ST_IDX)
            {
                break;
            }
        }
        
	    nIndex = m_InputFileCombo.SelectString(0, szFileName);
        if(nIndex == CB_ERR)
        {
            m_InputFileCombo.InsertString(0, szFileName);
            m_InputFileCombo.SetCurSel(0);
        }
        UpdateFontViewer();
		UpdateCharsetList();
    }
}

void CLiteTypeCreaterDlg::OnBnClickedButtonInputTxt()
{
	CString     szFileName;
	CString     szFilter;
	CString     szFilterTemp;
	
    szFilterTemp.LoadStringW(IDS_FILTER_TXT);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_TXT_EXT);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_ALL);
	szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_ALL_EXT);
	szFilter += szFilterTemp;
    szFilter += _T("|");

    //no more so append final pipe
	szFilter += _T("|");

	//myFileDlg.m_ofn.lpstrFilter = szFilter;
    CFileDialog myFileDlg( true, 
		                   NULL, 
						   NULL, 
						   OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR,
						   szFilter,
						   NULL);
    if(myFileDlg.DoModal() == IDOK)
    {
		int nIndex;
		
        // 复制文件名
        szFileName = myFileDlg.GetPathName();
		
		nIndex = m_InputTxtCombo.SelectString(0, szFileName);
        if(nIndex == CB_ERR)
        {
            m_InputTxtCombo.InsertString(0, szFileName);
            m_InputTxtCombo.SetCurSel(0);
        }
    }
}

void CLiteTypeCreaterDlg::OnBnClickedButtonInputBmp()
{
	CString myPath;//当前打开目录路径
	BROWSEINFO  bf;
	LPITEMIDLIST pidlbf;
	CString     szFilterTemp;

	ZeroMemory((LPVOID)&bf,sizeof(BROWSEINFO));
	bf.hwndOwner=this->m_hWnd;
	bf.pszDisplayName = myPath.GetBuffer(MAX_PATH);
	szFilterTemp.LoadString(IDS_TITLE_BMPPATH);
	bf.lpszTitle = szFilterTemp;
	bf.ulFlags=BIF_RETURNFSANCESTORS | BIF_RETURNONLYFSDIRS;
	bf.lpfn=NULL;
	bf.lParam=0;
	if((pidlbf=::SHBrowseForFolder(&bf))==NULL) 
	{
		return;
	}

	WCHAR temp[MAX_PATH];
	if(::SHGetPathFromIDList(pidlbf,temp)==NULL)
	{
		GlobalFree(pidlbf);
		return;
	}
	GlobalFree(pidlbf);
	myPath.Format(temp);
	
    m_InputBmpCombo.InsertString(0, myPath);
    m_InputBmpCombo.SetCurSel(0);
}

void CLiteTypeCreaterDlg::OnBnClickedButtonOutputOpen()
{
    CString     szFileName;
	CString     szFilter;
	CString     szFilterTemp;
	
    if(m_VectorRadio.GetCheck())
    {
        (void)szFilterTemp.LoadStringW(IDS_FILTER_GVF);
	    szFilter += szFilterTemp;
        szFilter += _T("|");
		(void)szFilterTemp.LoadStringW(IDS_FILTER_LVF_EXT);
	    szFilter += szFilterTemp;
        szFilter += _T("|");
    }
    else
    {
		(void)szFilterTemp.LoadStringW(IDS_FILTER_GBF);
	    szFilter += szFilterTemp;
        szFilter += _T("|");
		(void)szFilterTemp.LoadStringW(IDS_FILTER_LBF_EXT);
	    szFilter += szFilterTemp;
        szFilter += _T("|");
    }

    //no more so append final pipe
	szFilter += _T("|");

	//myFileDlg.m_ofn.lpstrFilter = szFilter;
    CFileDialog myFileDlg( true, 
		                   NULL, 
						   NULL, 
						   OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
						   szFilter,
						   NULL);
    if(myFileDlg.DoModal() == IDOK)
    {
		int nIndex;
		
        // 复制文件名
        szFileName = myFileDlg.GetPathName();
        
        bool bFind = false;
        // 检查扩展名是否正确
        for(int i=szFileName.GetLength()-1;i>=0;i--)
        {
            if(szFileName[i] == _T('.'))
            {
                bFind = true;
                break;
            }
        }

        if(!bFind)
        {
            if(m_VectorRadio.GetCheck())
            {
                szFileName.Append(_T(".lvf"));
            }
            else
            {
                szFileName.Append(_T(".lbf"));
            }
        }
		
		nIndex = m_OutputPathCombo.SelectString(0, szFileName);
        if(nIndex == CB_ERR)
        {
            m_OutputPathCombo.InsertString(0, szFileName);
            m_OutputPathCombo.SetCurSel(0);
        }
    }
}

/**
 * @brief "构建"按钮点击事件
 * @details 若正在构建则停止，否则解析编码后启动构建
 */
void CLiteTypeCreaterDlg::OnBnClickedBuild()
{
	if(IsBuilding())
	{
		StopBuild();
		m_StatusStatic.SetWindowText(_T("Stopped"));
	}
	else
	{
		m_nTotalNum = ParseAllCode();
		UpdateBuildInfo();
		if(m_nTotalNum <= 0)
		{
			if(m_nTotalNum == 0)
			{
				m_StatusStatic.SetWindowText(_T("No char to build"));
				CString szTitle;
				CString szContent;

				szTitle.LoadString(IDS_TITLE_ERROR);
				szContent.LoadString(IDS_MSG_NOTHING);
				MessageBox(szContent,szTitle,MB_OK);
			}
			return;
		}
		StartBuild();
	}
}

/**
 * @brief "保存"按钮点击事件
 * @details 将当前预览字形保存为 BMP 文件，并同步输出 .info 元数据文件
 */
void CLiteTypeCreaterDlg::OnBnClickedButtonSave()
{
    CString     szFileName;
	CString     szFilter;
	CString     szFilterTemp;
	
    szFilterTemp.LoadStringW(IDS_FILTER_BMP);
    szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_BMP_EXT);
    szFilter += szFilterTemp;
    szFilter += _T("|");

    //no more so append final pipe
	szFilter += _T("|");

    if(m_pViewer[m_nCurrViewer])
    {
        szFileName.Format(_T("0x%04X.bmp"), m_nPreviewCode);
    }
    else
    {
        CString szTitle;
		CString szContent;

		szTitle.LoadString(IDS_TITLE_WARNING);
		szContent.LoadString(IDS_MSG_NOIMAGE);
		MessageBox(szContent,szTitle,MB_OK);
        return;
    }
	//myFileDlg.m_ofn.lpstrFilter = szFilter;
    CFileDialog myFileDlg( false, 
		                   NULL, 
						   szFileName, 
						   OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
						   szFilter,
						   NULL);
    if(myFileDlg.DoModal() == IDOK)
    {
        CDib myDIB;
        // 复制文件名
        szFileName = myFileDlg.GetPathName();
        
        bool bFind = false;
        // 检查扩展名是否正确
        for(int i=szFileName.GetLength()-1;i>=0;i--)
        {
            if(szFileName[i] == _T('.'))
            {
                bFind = true;
                break;
            }
        }

        if(!bFind)
        {
            szFileName.Append(_T(".bmp"));
        }
        
        if(m_pViewer[m_nCurrViewer])
        {
            LT_Bitmap pBmp = m_pViewer[m_nCurrViewer]->GetBitmap();
            if(pBmp)
            {
                myDIB.Save( myFileDlg.GetPathName(), 
                            pBmp->width, 
                            -(int)pBmp->height, 
                            pBmp->pitch,
                            8, 
                            (LPSTR)pBmp->buffer);

                // 同步输出 .info 文件
                {
                    CString szInfoFile = szFileName;
                    int nDotPos = szInfoFile.ReverseFind(_T('.'));
                    if(nDotPos > 0)
                    {
                        szInfoFile = szInfoFile.Left(nDotPos) + _T(".info");
                    }
                    else
                    {
                        szInfoFile.Append(_T(".info"));
                    }

                    CFile infoFile;
                    if(infoFile.Open(szInfoFile, CFile::modeCreate | CFile::modeWrite))
                    {
                        CStringA szContent;
                        szContent.Format(
                            "{\n    \"xoffset\": %d,\n    \"yoffset\": %d,\n    \"advance\": %d,\n    \"fontheight\": %d\n}",
                            pBmp->xoffset,
                            pBmp->yoffset,
                            pBmp->advance,
                            pBmp->fontheight
                        );
                        infoFile.Write(szContent, szContent.GetLength());
                        infoFile.Close();
                    }
                }
            }
        }
    }
}

void CLiteTypeCreaterDlg::OnBnClickedCheckCharsetAll()
{
	int bSelectAll = m_SelectAllCheck.GetCheck();
	for(int i=0; i<m_CodeListCtrl.GetItemCount();i++)
	{
		m_CodeListCtrl.SetCheck(i,bSelectAll);
	}
}

void CLiteTypeCreaterDlg::OnCbnEditchangeComboSize()
{
	if(!IsSizeAvaliable())
	{
		CString szSize;
		
		m_SizeComboBox.GetWindowText(szSize);
		if(szSize.GetLength()>0)
		{
			szSize.Delete(szSize.GetLength()-1);
			m_SizeComboBox.SetWindowText(szSize);
			m_SizeComboBox.SetEditSel(szSize.GetLength(),szSize.GetLength());
		}
	}
}

void CLiteTypeCreaterDlg::OnEnChangeEditCode()
{
	// TODO:  如果该控件是 RICHEDIT 控件，则它将不会
	// 发送该通知，除非重写 CDialog::OnInitDialog()
	// 函数并调用 CRichEditCtrl().SetEventMask()，
	// 同时将 ENM_CHANGE 标志“或”运算到掩码中。
	if(!IsCodeAvaliable())
	{
		CString szCode;
		
		m_CodeEdit.GetWindowText(szCode);

		if(szCode.GetLength()>0)
		{
			szCode.Delete(szCode.GetLength()-1);
			m_CodeEdit.SetWindowText(szCode);
			m_CodeEdit.SetSel(szCode.GetLength(),szCode.GetLength());
		}
	}
}

void CLiteTypeCreaterDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
	CWnd *pSlider = GetDlgItem(IDC_SLIDER_CODE); 
	if(pSlider == pScrollBar)
	{
		CString szCode;
		int nCode = m_nCodeStart+m_CodeSlider.GetPos();
		if(nCode <= MAX_CHAR_CODE)
		{
			szCode.Format(_T("%X"),nCode);
			m_CodeEdit.SetWindowText(szCode);
			UpdatePreviewCode();
		}
	}

	CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
}

void CLiteTypeCreaterDlg::OnBnClickedButtonGoto()
{
	UpdatePreviewCode();
	m_nCodeStart = m_nPreviewCode;
	m_CodeSlider.SetPos(0);
}

void CLiteTypeCreaterDlg::OnCbnCloseupComboInput()
{
    if(m_InputComboSel != m_InputFileCombo.GetCurSel())
    {
        // 分解文件名
        CString szFileNames;
        TCHAR *pStr;
        TCHAR *pStrEnd;
        

        m_InputFileCombo.GetWindowTextW(szFileNames);
        szFileNames.Replace(_T(';'),_T('\0'));
        pStr = szFileNames.GetBuffer();
        pStrEnd = pStr+szFileNames.GetLength();
        m_InputFileNum = 0;
        while(pStr < pStrEnd)
        {
            m_InputFile[m_InputFileNum].SetString(pStr);
            pStr += m_InputFile[m_InputFileNum].GetLength()+1;
            m_InputFileNum++;
            if(m_InputFileNum >= CODE_ST_IDX)
            {
                break;
            }
        }
        UpdateFontViewer();
        UpdateCharsetList();
    }
}

void CLiteTypeCreaterDlg::OnCbnDropdownComboInput()
{
    m_InputComboSel = m_InputFileCombo.GetCurSel();
}

void CLiteTypeCreaterDlg::OnBnClickedRadioVect()
{
    if(m_VectorRadio.GetCheck())
    {
        CButton* pButton;
        m_GreyRadio.EnableWindow(FALSE);
        pButton = (CButton*)GetDlgItem(IDC_RADIO_MONO);
        pButton->EnableWindow(FALSE);
        m_CompressRadio.EnableWindow(FALSE);
        pButton = (CButton*)GetDlgItem(IDC_RADIO_UNCOMPRESS);
        pButton->EnableWindow(FALSE);
        m_InputBmpCombo.EnableWindow(FALSE);
        m_BmpCheck.EnableWindow(FALSE);

        CString     szFileName;
        m_OutputPathCombo.GetWindowText(szFileName);
        szFileName.Replace(_T(".lbf"),_T(".lvf"));
        m_OutputPathCombo.SetWindowText(szFileName);
    }
}

void CLiteTypeCreaterDlg::OnBnClickedRadioBitmap()
{
    if(!m_VectorRadio.GetCheck())
    {
        CButton* pButton;
        m_GreyRadio.EnableWindow();
        pButton = (CButton*)GetDlgItem(IDC_RADIO_MONO);
        pButton->EnableWindow();
        if(m_GreyRadio.GetCheck())
        {
            m_CompressRadio.EnableWindow();
            pButton = (CButton*)GetDlgItem(IDC_RADIO_UNCOMPRESS);
            pButton->EnableWindow();
        }
        else
        {
            m_CompressRadio.EnableWindow(FALSE);
            pButton = (CButton*)GetDlgItem(IDC_RADIO_UNCOMPRESS);
            pButton->EnableWindow(FALSE);
        }
        m_InputBmpCombo.EnableWindow();
        m_BmpCheck.EnableWindow();

        CString     szFileName;
        m_OutputPathCombo.GetWindowText(szFileName);
        szFileName.Replace(_T(".lvf"),_T(".lbf"));
        m_OutputPathCombo.SetWindowText(szFileName);
    }
}

//void CLiteTypeCreaterDlg::OnLvnItemchangedListCharset(NMHDR *pNMHDR, LRESULT *pResult)
//{
//    LPNMLISTVIEW pNMLV = reinterpret_cast<LPNMLISTVIEW>(pNMHDR);
//    // TODO: 在此添加控件通知处理程序代码
//    *pResult = 0;
//}

void CLiteTypeCreaterDlg::OnBnClickedRadioGrey()
{
    if(m_GreyRadio.GetCheck())
    {
        CButton* pButton;
        m_CompressRadio.EnableWindow();
        pButton = (CButton*)GetDlgItem(IDC_RADIO_UNCOMPRESS);
        pButton->EnableWindow();
    }
}

void CLiteTypeCreaterDlg::OnBnClickedRadioMono()
{
    if(!m_GreyRadio.GetCheck())
    {
        CButton* pButton;
        m_CompressRadio.EnableWindow(FALSE);
        pButton = (CButton*)GetDlgItem(IDC_RADIO_UNCOMPRESS);
        pButton->EnableWindow(FALSE);
    }
}

/**
 * @brief "合并字体"按钮点击事件
 * @details 将多个输入字体文件合并为一个 .lcf 字体集合文件
 */
void CLiteTypeCreaterDlg::OnBnClickedButtonGcf()
{
    CString     szFileName;
	CString     szFilter;
	CString     szFilterTemp;
	
    if(m_InputFileNum < 1)
    {
        CString szTitle;
		CString szContent;

		szTitle.LoadString(IDS_TITLE_WARNING);
		szContent.LoadString(IDS_MSG_NOINPUTFILE);
		MessageBox(szContent,szTitle,MB_OK);
        return;
    }

    szFilterTemp.LoadStringW(IDS_FILTER_GCF);
    szFilter += szFilterTemp;
    szFilter += _T("|");
    szFilterTemp.LoadStringW(IDS_FILTER_GCF_EXT);
    szFilter += szFilterTemp;
    szFilter += _T("|");

    //no more so append final pipe
	szFilter += _T("|");

	//myFileDlg.m_ofn.lpstrFilter = szFilter;
    CFileDialog myFileDlg( false, 
		                   NULL, 
						   szFileName, 
						   OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
						   szFilter,
						   NULL);
    if(myFileDlg.DoModal() == IDOK)
    {
        CDib myDIB;
        // 复制文件名
        szFileName = myFileDlg.GetPathName();
        
        bool bFind = false;
        // 检查扩展名是否正确
        for(int i=szFileName.GetLength()-1;i>=0;i--)
        {
            if(szFileName[i] == _T('.'))
            {
                bFind = true;
                break;
            }
        }

        if(!bFind)
        {
            szFileName.Append(_T(".lcf"));
        }
        
        LiteTypeFontEngine  cLiteTypeFontEngine;
        cLiteTypeFontEngine.SetFile(szFileName.GetBuffer());
        for(int i=0; i<m_InputFileNum; i++)
        {
            cLiteTypeFontEngine.CombineFile(m_InputFile[i].GetBuffer());
        }
        cLiteTypeFontEngine.FinishCreate();

    }
}



void CLiteTypeCreaterDlg::OnBnClickedRadioDrawoutline()
{
	UpdatePreviewCode();
}

void CLiteTypeCreaterDlg::OnBnClickedRadioDrawbitmap()
{
	UpdatePreviewCode();
}
