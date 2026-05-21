/**
 * @file LiteTypeViewer.cpp
 * @brief LiteType工厂类实现，提供字体查看器和编辑器的创建与销毁
 * @author Gemsea
 * @date 2026-05-20
 */

#include "LiteType.h"
#include "LiteTypeViewer.h"
#include <tchar.h>
#include "FreeTypeFontEngine.h"
#include "LiteTypeFontEngine.h"

/**
 * @brief 构造函数
 */
LiteTypeFactory::LiteTypeFactory(void)
{
}

/**
 * @brief 析构函数
 */
LiteTypeFactory::~LiteTypeFactory(void)
{
}

/**
 * @brief 创建字体查看器
 * @details 先尝试 LiteTypeViewFontEngine（.lbf/.lvf 格式），失败后回退到 FreeTypeFontEngine（.ttf/.otf 等矢量字体格式）
 * @param pName 字体文件路径
 * @return 成功返回 LiteTypeViewer 指针，所有引擎均失败返回 NULL
 */
LiteTypeViewer *LiteTypeFactory::CreateViewer(TCHAR *pName)
{
    LiteTypeViewFontEngine *pLiteTypeViewFontEngine;
    pLiteTypeViewFontEngine = new LiteTypeViewFontEngine();
    if (pLiteTypeViewFontEngine->SetFile(pName))
    {
        TCHAR szDebug[256];
        _stprintf_s(szDebug, _T("[CreateViewer] LiteTypeViewFontEngine SUCCEEDED: %s\n"), pName);
        OutputDebugString(szDebug);
        return pLiteTypeViewFontEngine;
    }
    else
    {
        TCHAR szDebug[256];
        _stprintf_s(szDebug, _T("[CreateViewer] LiteTypeViewFontEngine FAILED: %s\n"), pName);
        OutputDebugString(szDebug);
        delete pLiteTypeViewFontEngine;
    }

    FreeTypeFontEngine *pFreeTypeFontEngine;
    pFreeTypeFontEngine = new FreeTypeFontEngine();
    if (pFreeTypeFontEngine->SetFile(pName))
    {
        TCHAR szDebug[256];
        _stprintf_s(szDebug, _T("[CreateViewer] FreeTypeFontEngine SUCCEEDED: %s\n"), pName);
        OutputDebugString(szDebug);
        return pFreeTypeFontEngine;
    }
    else
    {
        TCHAR szDebug[256];
        _stprintf_s(szDebug, _T("[CreateViewer] FreeTypeFontEngine FAILED: %s\n"), pName);
        OutputDebugString(szDebug);
        delete pFreeTypeFontEngine;
    }
    TCHAR szDebug[256];
    _stprintf_s(szDebug, _T("[CreateViewer] ALL ENGINES FAILED: %s\n"), pName);
    OutputDebugString(szDebug);
    return NULL;
}

/**
 * @brief 创建字体编辑器
 * @param pName 字体文件路径
 * @return 成功返回 LiteTypeEditor 指针，失败返回 NULL
 */
LiteTypeEditor *LiteTypeFactory::CreateEditor(TCHAR *pName)
{
    LiteTypeEditor *pEditor;
    pEditor = new LiteTypeFontEngine();
    if(pEditor->SetFile(pName))
    {
        return pEditor;
    }
    else
    {
        delete pEditor;
    }
    return NULL;
}

/**
 * @brief 销毁字体查看器
 * @param pViewer 待销毁的查看器指针
 */
void LiteTypeFactory::DestroyViewer(LiteTypeViewer *pViewer)
{
    if(pViewer)
    {
        pViewer->Destroy();
    }
}

/**
 * @brief 销毁字体编辑器
 * @param pEditor 待销毁的编辑器指针
 */
void LiteTypeFactory::DestroyEditor(LiteTypeEditor *pEditor)
{
    if(pEditor)
    {
        pEditor->Destroy();
    }
}
