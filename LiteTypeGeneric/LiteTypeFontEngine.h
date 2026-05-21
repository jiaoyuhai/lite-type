/**
 * @file LiteTypeFontEngine.h
 * @brief LiteType 字体引擎 C++ 封装头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 提供 LiteType 字体引擎的 C++ 封装类，包括字体创建器（LiteTypeFontEngine）
 *          和字体查看器（LiteTypeViewFontEngine），用于创建和加载 .lbf/.lvf 字体文件。
 */

#pragma once
#include "windows.h"
#include "LiteType.h"
#include "LiteTypeViewer.h"

/**
 * @brief 基于 LiteType 的字形编辑器实现
 * @details 用于创建 .lbf/.lvf 字体文件，提供字形位图写入、轮廓写入及文件合并等功能。
 */
class LiteTypeFontEngine : public LiteTypeEditor
{
private:
    LTHANDLE    m_Library;       // LiteType 库句柄
    LTHANDLE    m_Creator;       // 字体创建器句柄
    TCHAR *     m_pFileNamePtr;  // 当前输出文件路径（拥有内存所有权）
    LT_Bitmap   m_Bitmap;        // 临时位图对象
    int         m_Index;         // 合并文件时的当前索引

public:
    /**
     * @brief 构造函数
     */
    LiteTypeFontEngine(void);

    /**
     * @brief 析构函数
     */
    ~LiteTypeFontEngine(void);

public:
    /**
     * @brief 设置输出字体文件路径
     * @param pName 文件路径字符串指针
     * @return 设置成功返回 true，失败返回 false
     */
    bool SetFile(TCHAR *pName);

    /**
     * @brief 准备创建字体文件
     * @param nFontHeight 字体总高度（像素）
     * @param nBitCount 每像素位数
     * @param bCompress 是否启用压缩
     * @return 成功返回 0，失败返回错误码
     */
    int PrepareCreate(int nFontHeight, int nBitCount, bool bCompress);

    /**
     * @brief 写入字形位图数据
     * @param nCode 字符编码
     * @param pBuff 位图数据缓冲区指针
     * @param nWidth 字形宽度
     * @param nHeight 字形高度
     * @param nBitCount 每像素位数
     * @param nXOffset 水平偏移量
     * @param nYOffset 垂直偏移量
     * @param nAdvance 水平推进量
     * @param nFontHeight 字体总高度
     * @return 成功返回 0，失败返回错误码
     */
    int SetBits(int nCode, byte *pBuff, int nWidth, int nHeight, int nBitCount, int nXOffset, int nYOffset, int nAdvance, int nFontHeight);

    /**
     * @brief 写入字形轮廓数据
     * @param nCode 字符编码
     * @param pBuff 轮廓数据缓冲区指针
     * @param nWidth 字形宽度
     * @param nHeight 字形高度
     * @param nXOffset 水平偏移量
     * @param nYOffset 垂直偏移量
     * @param nAdvance 水平推进量
     * @param nFontHeight 字体总高度
     * @return 成功返回 0，失败返回错误码
     * @note 参数 nWidth、nHeight、nXOffset、nYOffset、nAdvance、nFontHeight 均为 26.6 定点格式
     */
    int SetOutline(int nCode, byte *pBuff, int nWidth, int nHeight, int nXOffset, int nYOffset, int nAdvance, int nFontHeight);

    /**
     * @brief 合并外部字体文件到当前创建的字体中
     * @param pName 待合并的字体文件路径
     * @return 成功返回 0，失败返回错误码
     */
    int CombineFile(TCHAR *pName);

    /**
     * @brief 完成字体文件创建并写入磁盘
     * @return 成功返回 0，失败返回错误码
     */
    int FinishCreate(void);

    /**
     * @brief 销毁当前对象并释放资源
     */
    void Destroy(void)      {delete this;};
};

/**
 * @brief 基于 LiteType 的字形查看器实现
 * @details 用于加载 .lbf/.lvf 字体文件，提供字形查询、加载及位图/轮廓获取等功能。
 */
class LiteTypeViewFontEngine : public LiteTypeViewer
{
private:
    LTHANDLE    m_Library;       // LiteType 库句柄
    LTHANDLE    m_Loader;        // 字体加载器句柄
    LTHANDLE    m_Layout;        // 字形布局句柄
    TCHAR *     m_pFileNamePtr;   // 当前字体文件路径（拥有内存所有权）
    int         m_nSize;         // 字体大小（像素）
    int         m_nScale;        // 缩放比例（百分比）
    int         m_nFontHeight;   // 当前字体总高度
    LT_Bitmap   m_pBitmap;       // 当前字形位图
    LT_Outline  m_Outline;       // 轮廓数据（gvf文件加载时使用）

public:
    /**
     * @brief 构造函数
     */
    LiteTypeViewFontEngine(void);

    /**
     * @brief 析构函数
     */
    ~LiteTypeViewFontEngine(void);

public:
    /**
     * @brief 设置字体大小和缩放比例
     * @param nSize 字体大小（像素）
     * @param nScale 缩放比例（百分比）
     */
    void SetFontSize(int nSize, int nScale);

    /**
     * @brief 设置要加载的字体文件路径
     * @param pName 字体文件路径字符串指针
     * @return 设置成功返回 true，失败返回 false
     */
    bool SetFile(TCHAR *pName);

    /**
     * @brief 检查指定字符编码是否可用
     * @param nCode 字符编码
     * @return 可用返回 true，不可用返回 false
     */
    bool IsCodeAvaliable(int nCode);

    /**
     * @brief 加载指定编码的字形
     * @param nCode 字符编码
     * @param bShowOutline 是否加载轮廓数据，默认为 0（不加载）
     * @return 成功返回 0，失败返回错误码
     */
    int LoadGlyph(int nCode,char bShowOutline = 0);

    /**
     * @brief 获取当前字形位图
     * @return 当前字形的位图结构体
     */
    LT_Bitmap GetBitmap(void)    {return m_pBitmap;};

    /**
     * @brief 获取当前字形轮廓数据
     * @return 轮廓数据的指针
     */
    void *GetOutline(void)  {return m_Outline;};

    /**
     * @brief 销毁当前对象并释放资源
     */
    void Destroy(void)      {delete this;};
};
