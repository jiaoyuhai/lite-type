/**
 * @file LiteTypeViewer.h
 * @brief LiteType 字体查看与编辑接口定义
 * @author Gemsea
 * @date 2024-01-01
 */

#pragma once
#include "windows.h"

/**
 * @brief LiteType 字体查看器抽象接口
 * @details 提供字体文件的加载、字形渲染、位图与轮廓获取等只读查看功能，
 *          由具体实现类继承并实现所有纯虚方法。
 */
class LiteTypeViewer
{
public:
    /**
     * @brief 设置字体显示大小
     * @param nSize 字体大小值
     * @param nScale 缩放比例
     */
    virtual void SetFontSize(int nSize, int nScale)= 0;

    /**
     * @brief 设置要查看的字体文件
     * @param pName 字体文件路径
     * @return 设置成功返回 true，否则返回 false
     */
    virtual bool SetFile(TCHAR *pName)= 0;

    /**
     * @brief 判断指定字符编码是否可用
     * @param nCode 字符编码值
     * @return 编码可用返回 true，否则返回 false
     */
    virtual bool IsCodeAvaliable(int nCode) = 0;

    /**
     * @brief 加载指定编码的字形数据
     * @param nCode 字符编码值
     * @param bShowOutline 是否显示轮廓，默认为 0
     * @return 加载结果，成功返回非零值，失败返回 0
     */
    virtual int LoadGlyph(int nCode,char bShowOutline = 0)= 0;

    /**
     * @brief 获取当前字形的位图数据
     * @return LT_Bitmap 位图结构
     */
    virtual LT_Bitmap GetBitmap(void)= 0;

    /**
     * @brief 获取当前字形的轮廓数据
     * @return 轮廓数据指针，无轮廓时返回 nullptr
     */
    virtual void *GetOutline(void) = 0;

    /**
     * @brief 销毁查看器对象并释放资源
     */
    virtual void Destroy(void)= 0;
};

/**
 * @brief LiteType 字体编辑器抽象接口
 * @details 提供字体文件的创建、位图与轮廓字形的写入等编辑功能，
 *          由具体实现类继承并实现所有纯虚方法。
 */
class LiteTypeEditor
{
public:
    /**
     * @brief 设置要编辑的字体文件
     * @param pName 字体文件路径
     * @return 设置成功返回 true，否则返回 false
     */
    virtual bool SetFile(TCHAR *pName)= 0;

    /**
     * @brief 准备创建字体，初始化编辑环境
     * @param nFontHeight 字体高度
     * @param nBitCount 每像素位数
     * @param bCompress 是否启用压缩
     * @return 准备结果，成功返回非零值，失败返回 0
     */
    virtual int PrepareCreate(int nFontHeight, int nBitCount, bool bCompress)=0;

    /**
     * @brief 设置指定位图字形数据
     * @param nCode 字符编码值
     * @param pBuff 位图数据缓冲区指针
     * @param nWidth 位图宽度
     * @param nHeight 位图高度
     * @param nBitCount 每像素位数
     * @param nXOffset X 方向偏移量
     * @param nYOffset Y 方向偏移量
     * @param nAdvance 字符前进宽度
     * @param nFontHeight 字体高度
     * @return 设置结果，成功返回非零值，失败返回 0
     */
    virtual int SetBits(int nCode, byte *pBuff, int nWidth, int nHeight, int nBitCount, int nXOffset, int nYOffset, int nAdvance, int nFontHeight)=0;

    /**
     * @brief 设置指定轮廓字形数据
     * @param nCode 字符编码值
     * @param pBuff 轮廓数据缓冲区指针
     * @param nWidth 宽度
     * @param nHeight 高度
     * @param nXOffset X 方向偏移量
     * @param nYOffset Y 方向偏移量
     * @param nAdvance 字符前进宽度
     * @param nFontHeight 字体高度
     * @return 设置结果，成功返回非零值，失败返回 0
     */
    virtual int SetOutline(int nCode, byte *pBuff, int nWidth, int nHeight, int nXOffset, int nYOffset, int nAdvance, int nFontHeight)=0;

    /**
     * @brief 完成字体创建，结束编辑流程
     * @return 完成结果，成功返回非零值，失败返回 0
     */
    virtual int FinishCreate(void)=0;

    /**
     * @brief 销毁编辑器对象并释放资源
     */
    virtual void Destroy(void)= 0;
};

/**
 * @brief LiteType 工厂类
 * @details 负责创建和销毁 LiteTypeViewer 与 LiteTypeEditor 实例，
 *          为上层提供统一的对象生命周期管理接口。
 */
class LiteTypeFactory
{
public:
    LiteTypeFactory(void);
    ~LiteTypeFactory(void);

public:
    /**
     * @brief 创建字体查看器实例
     * @param pName 字体文件路径
     * @return LiteTypeViewer 指针，创建失败返回 nullptr
     */
    LiteTypeViewer *CreateViewer(TCHAR *pName);

    /**
     * @brief 创建字体编辑器实例
     * @param pName 字体文件路径
     * @return LiteTypeEditor 指针，创建失败返回 nullptr
     */
    LiteTypeEditor *CreateEditor(TCHAR *pName);

    /**
     * @brief 销毁字体查看器实例
     * @param pViewer 待销毁的查看器指针
     */
    void DestroyViewer(LiteTypeViewer *pViewer);

    /**
     * @brief 销毁字体编辑器实例
     * @param pEditor 待销毁的编辑器指针
     */
    void DestroyEditor(LiteTypeEditor *pEditor);
};
