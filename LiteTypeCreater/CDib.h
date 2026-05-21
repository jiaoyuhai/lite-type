/**
 * @file CDib.h
 * @brief 设备无关位图（DIB）封装类定义
 * @author Gemsea
 * @date 2026-05-20
 */

#if !defined MYDIB
#define MYDIB

#include "dibapi.h"

#define RGB2GRAY(r,g,b) (((b)*117 + (g)*601 + (r)*306) >> 10)

/**
 * @brief 设备无关位图（DIB）封装类
 * @details 提供 DIB 的创建、加载、保存、绘制和位块传送功能，支持 1/8/24 位色深
 */
class CDib
{
public:
    /**
     * @brief 构造函数
     */
    CDib();

    /**
     * @brief 析构函数
     */
    ~CDib();

protected:
    HDIB m_hDIB;
    CPalette* m_palDIB;
    BITMAPFILEHEADER m_bmfHeader;

public:
    /**
     * @brief 创建指定尺寸和色深的空 DIB
     * @param nWidth 位图宽度（像素）
     * @param nHeight 位图高度（像素）
     * @param nBitCount 每像素位数
     * @param pBits 初始位数据指针，默认为 NULL
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL Create(int nWidth, int nHeight, int nBitCount, LPSTR pBits=NULL);

    /**
     * @brief 从文件加载 DIB
     * @param lpszFileName 位图文件路径
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL Load(LPCTSTR lpszFileName);

    /**
     * @brief 从资源加载 DIB
     * @param nResID 资源 ID
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL Load(UINT nResID);

    /**
     * @brief 将位图数据保存为 BMP 文件
     * @param lpszFileName 目标文件路径
     * @param nWidth 位图宽度（像素）
     * @param nHeight 位图高度（像素）
     * @param nPitch 行字节数（含对齐）
     * @param nBitCount 每像素位数
     * @param pBits 位数据指针
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL Save(LPCTSTR lpszFileName, int nWidth, int nHeight, int nPitch, int nBitCount, LPSTR pBits);

    /**
     * @brief 获取调色板指针
     * @return 调色板对象指针，无调色板时返回 NULL
     */
    CPalette* GetPalette() const { return m_palDIB; }

    /**
     * @brief 绘制 DIB 到设备上下文（支持缩放）
     * @param pDC 目标设备上下文
     * @param x 目标矩形左上角 X 坐标
     * @param y 目标矩形左上角 Y 坐标
     * @param cx 目标宽度，0 表示使用原始宽度
     * @param cy 目标高度，0 表示使用原始高度
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL Draw(CDC *pDC, int x, int y, int cx=0, int cy=0);

    /**
     * @brief 获取位图宽度
     * @return 宽度（像素）
     */
    int Width();

    /**
     * @brief 获取位图高度
     * @return 高度（像素）
     */
    int Height();

    /**
     * @brief 获取每像素位数
     * @return 位深度
     */
    int BitCount();

    /**
     * @brief 获取行字节数
     * @return 行跨距（字节）
     */
    int Pitch();

    /**
     * @brief 获取位数据指针
     * @return 位数据起始地址
     */
    LPSTR Bits();

    /**
     * @brief 获取调色板数据指针
     * @return 调色板条目数组指针
     */
    PPALETTEENTRY PaletteBits();

    /**
     * @brief 删除当前 DIB 并释放资源
     */
    void DeleteDIB();

    // Blt
    /**
     * @brief 缩放位块传送
     * @param x 目标左上角 X 坐标
     * @param y 目标左上角 Y 坐标
     * @param nWidth 目标宽度
     * @param nHeight 目标高度
     * @param dibSrc 源 DIB 对象引用
     * @param xSrc 源左上角 X 坐标
     * @param ySrc 源左上角 Y 坐标
     * @param nSrcWidth 源宽度，-1 表示使用源 DIB 全宽
     * @param nSrcHeight 源高度，-1 表示使用源 DIB 全高
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL StretchBlt(int x, int y, int nWidth, int nHeight, CDib &dibSrc, int xSrc = 0, int ySrc = 0, int nSrcWidth = -1, int nSrcHeight = -1);

    /**
     * @brief 原始尺寸位块传送
     * @param x 目标左上角 X 坐标
     * @param y 目标左上角 Y 坐标
     * @param nWidth 传送宽度
     * @param nHeight 传送高度
     * @param dibSrc 源 DIB 对象引用
     * @param xSrc 源左上角 X 坐标
     * @param ySrc 源左上角 Y 坐标
     * @return 成功返回 TRUE，失败返回 FALSE
     */
    BOOL BitBlt(int x, int y, int nWidth, int nHeight, CDib &dibSrc, int xSrc = 0, int ySrc = 0);
};
#endif
