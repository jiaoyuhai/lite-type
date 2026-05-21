/**
 * @file FreeTypeFontEngine.h
 * @brief 基于 FreeType 的字体引擎实现
 * @author Gemsea
 * @date 2024-01-01
 */

#pragma once
#include <ft2build.h>
#include FT_FREETYPE_H
#include "LiteType.h"
#include "LiteTypeViewer.h"

/**
 * @brief 基于 FreeType 的字形查看器实现
 * @details 封装 FreeType 库，提供字体文件加载、字形渲染、
 *          位图与轮廓提取等功能，继承自 LiteTypeViewer 接口。
 */
class FreeTypeFontEngine : public LiteTypeViewer
{
private:
	FT_Library  m_FTlibrary;      // FreeType 库句柄
	FT_Face     m_FTface;         // FreeType 字体面句柄
	TCHAR *     m_pFileNamePtr;   // 当前字体文件路径（拥有内存所有权）
	int         m_nSize;          // 字体大小（像素）
    int         m_nScale;         // 缩放比例（百分比）
	int         m_nFontHeight;    // 当前字体高度
    byte       *m_pFileBuf;       // 字体文件内存缓冲区（FT_New_Memory_Face 引用）
    LTHANDLE    m_GBlibrary;      // LiteType 库句柄
    LT_Bitmap   m_pBitmap;        // 当前字形位图
    LT_Outline  m_Outline;        // 轮廓数据

    /**
     * @brief 位图模式加载字形
     * @param glyph_index 字形索引
     * @return 成功返回 0，失败返回错误码
     */
    int  LoadGlyphBitmap(int glyph_index);

    /**
     * @brief 轮廓模式加载字形
     * @param glyph_index 字形索引
     * @return 成功返回 0，失败返回错误码
     */
    int  LoadGlyphOutline(int glyph_index);

    /**
     * @brief 将 FreeType 轮廓渲染到位图
     * @param slot FreeType 字形槽，包含轮廓数据
     * @param pBitmap 目标位图缓冲区
     * @return 成功返回 0，失败返回错误码
     */
    int  RenderOutline(FT_GlyphSlot slot, LT_Bitmap pBitmap);

public:
    /**
     * @brief 构造函数
     */
	FreeTypeFontEngine(void);

    /**
     * @brief 析构函数
     */
	~FreeTypeFontEngine(void);

public:
    /**
     * @brief 设置字体大小和缩放比例
     * @param nSize 字体大小（像素）
     * @param nScale 缩放比例（百分比）
     */
	void SetFontSize(int nSize, int nScale);

    /**
     * @brief 设置字体文件
     * @param pName 字体文件路径
     * @return 成功返回 true，失败返回 false
     */
	bool SetFile(TCHAR *pName);

    /**
     * @brief 判断字符编码是否可用
     * @param nCode 字符编码值
     * @return 可用返回 true，不可用返回 false
     */
	bool IsCodeAvaliable(int nCode);

    /**
     * @brief 加载指定编码的字形
     * @param nCode 字符编码值
     * @param bShowOutline 是否以轮廓模式显示，0 为位图模式，非 0 为轮廓模式
     * @return 成功返回 0，失败返回错误码
     */
	int LoadGlyph(int nCode, char bShowOutline = 0);

    /**
     * @brief 获取当前字形位图
     * @return 当前字形位图指针
     */
    LT_Bitmap GetBitmap(void)    {return m_pBitmap;};

    /**
     * @brief 获取当前字形轮廓数据
     * @return 轮廓数据指针
     */
    void *GetOutline(void)  {return m_Outline;};

    /**
     * @brief 销毁当前对象
     * @note 调用后会执行 delete this，对象将被释放
     */
    void Destroy(void)      {delete this;};
};
