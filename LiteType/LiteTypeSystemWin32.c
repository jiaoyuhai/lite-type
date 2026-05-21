/**
 * @brief LiteType Win32 平台实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 Win32 平台的内存分配、文件 I/O 和标准库函数接口。
 *          使用 Windows API 提供底层系统调用支持。
 */

#include "LiteTypeSystem.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "windows.h"
#include "wchar.h"
//-----------------------------------------------------------------------------
/**
 * @brief 分配并清零内存
 * @param size 要分配的内存大小（字节）
 * @return 成功返回分配的内存指针，失败返回 NULL
 */
void *LiteType_Malloc_Sys(LT_UINT32 size)
{
    void *p = malloc(size);
    if (p)
    {
        memset(p, 0, size);
    }
    return p;
}
/**
 * @brief 重新分配内存
 * @param p 原内存指针
 * @param newsize 新内存大小（字节）
 * @return 成功返回重新分配后的内存指针，失败返回 NULL
 */
void *LiteType_Realloc_Sys(void *p, LT_UINT32 newsize)
{
    return realloc(p, newsize);
}
/**
 * @brief 释放内存
 * @param p 要释放的内存指针
 */
void  LiteType_Free_Sys(void *p)
{
    free(p);
}

//-----------------------------------------------------------------------------
typedef struct _LT_SysFileRec {
    FILE *fp;
} LT_SysFileRec, *LT_SysFile;

/**
 * @brief 打开文件
 * @param p 文件路径（UTF-8 编码）
 * @param bcreate TRUE 表示创建/写入，FALSE 表示只读打开
 * @return 成功返回文件句柄，失败返回 NULL
 * @note 路径字符串须为 UTF-8 编码。函数内部将其转为宽字符（UTF-16），
 *       使用 _wfopen 打开文件以支持中文等多字节路径。
 */
LT_IOHandler LiteType_Open_Sys(const LT_CHAR *p, LT_BOOL bcreate)
{
    LT_SysFile handle = (LT_SysFile)LiteType_Malloc_Sys(sizeof(LT_SysFileRec));
    if (handle)
    {
        FILE *fp;
        int nWideLen = MultiByteToWideChar(CP_UTF8, 0, p, -1, NULL, 0);
        if (nWideLen > 0)
        {
            wchar_t *wbuf = (wchar_t *)malloc(nWideLen * sizeof(wchar_t));
            if (wbuf)
            {
                MultiByteToWideChar(CP_UTF8, 0, p, -1, wbuf, nWideLen);
                if (bcreate)
                {
                    fp = _wfopen(wbuf, L"wb");
                }
                else
                {
                    fp = _wfopen(wbuf, L"rb");
                }
                free(wbuf);
            }
            else
            {
                fp = NULL;
            }
        }
        else
        {
            fp = NULL;
        }
        handle->fp = fp;
        if (handle->fp == 0)
        {
            LiteType_Free_Sys(handle);
            handle = 0;
        }
    }
    return handle;
}

/**
 * @brief 从文件读取数据
 * @param f 文件句柄
 * @param p 数据缓冲区
 * @param size 要读取的字节数
 * @return 实际读取的字节数
 */
LT_INT32 LiteType_Read_Sys(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size)
{
    LT_SysFile handle = (LT_SysFile)f;
    return (LT_INT32)fread(p, 1, size, handle->fp);
}

/**
 * @brief 向文件写入数据
 * @param f 文件句柄
 * @param p 数据缓冲区
 * @param size 要写入的字节数
 * @return 实际写入的字节数
 */
LT_INT32 LiteType_Write_Sys(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size)
{
    LT_SysFile handle = (LT_SysFile)f;
    return (LT_INT32)fwrite(p, 1, size, handle->fp);
}

/**
 * @brief 设置文件读取位置
 * @param f 文件句柄
 * @param pos 偏移位置（从文件开头计算）
 * @return 成功返回 0，失败返回 -1
 */
LT_INT32 LiteType_Seek_Sys(LT_IOHandler f, LT_INT32 pos)
{
    LT_SysFile handle = (LT_SysFile)f;
    return fseek(handle->fp, pos, SEEK_SET);
}

/**
 * @brief 获取文件大小
 * @param f 文件句柄
 * @return 文件大小（字节）
 */
LT_INT32 LiteType_GetSize_Sys(LT_IOHandler f)
{
    LT_SysFile handle = (LT_SysFile)f;
    LT_INT32 curpos, length;
    curpos = ftell(handle->fp);
    fseek(handle->fp, 0L, SEEK_END);
    length = ftell(handle->fp);
    fseek(handle->fp, curpos, SEEK_SET);
    return length;
}

/**
 * @brief 关闭文件
 * @param f 文件句柄
 */
void LiteType_Close_Sys(LT_IOHandler f)
{
    LT_SysFile handle = (LT_SysFile)f;
    fclose(handle->fp);
    LiteType_Free_Sys(handle);
}

//-----------------------------------------------------------------------------
/**
 * @brief 内存比较
 * @param b1 内存块 1
 * @param b2 内存块 2
 * @param n 比较字节数
 * @return 相等返回 0，b1小于b2 返回负数，b1大于b2 返回正数
 */
int LiteType_Memcmp_Sys(const void *b1, const void *b2, LT_UINT32 n)
{
    return memcmp(b1, b2, n);
}

/**
 * @brief 内存拷贝
 * @param d 目标地址
 * @param s 源地址
 * @param n 拷贝字节数
 * @return 目标地址指针
 */
void *LiteType_Memcpy_Sys(void *d, const void *s, LT_UINT32 n)
{
    return memcpy(d, s, n);
}

/**
 * @brief 内存设置
 * @param s 内存起始地址
 * @param i 设置的值
 * @param n 设置字节数
 * @return 内存起始地址指针
 */
void *LiteType_Memset_Sys(void *s, int i, LT_UINT32 n)
{
    return memset(s, i, n);
}

/**
 * @brief 字符串拼接
 * @param d 目标字符串
 * @param s 源字符串
 * @return 目标字符串指针
 */
char *LiteType_Strcat_Sys(char *d, const char *s)
{
    return strcat(d, s);
}

/**
 * @brief 字符串比较
 * @param s1 字符串 1
 * @param s2 字符串 2
 * @return 相等返回 0，s1小于s2 返回负数，s1大于s2 返回正数
 */
int LiteType_Strcmp_Sys(const char *s1, const char * s2)
{
    return strcmp(s1, s2);
}

/**
 * @brief 字符串拷贝
 * @param dest 目标字符串
 * @param src 源字符串
 * @return 目标字符串指针
 */
char *LiteType_Strcpy_Sys(char *dest, const char *src)
{
    return strcpy(dest, src);
}

/**
 * @brief 获取字符串长度
 * @param s 字符串
 * @return 字符串长度（不含结尾 \\0）
 */
LT_UINT32 LiteType_Strlen_Sys(const char *s)
{
    return (LT_UINT32)strlen(s);
}

/**
 * @brief 字符串比较（指定长度）
 * @param s1 字符串 1
 * @param s2 字符串 2
 * @param n 最大比较字符数
 * @return 相等返回 0，s1小于s2 返回负数，s1大于s2 返回正数
 */
int LiteType_Strncmp_Sys(const char *s1, const char *s2, LT_UINT32 n)
{
    return strncmp(s1, s2, n);
}

/**
 * @brief 字符串拷贝（指定长度）
 * @param d 目标字符串
 * @param s 源字符串
 * @param n 最大拷贝字符数
 * @return 目标字符串指针
 */
char *LiteType_Strncpy_Sys(char *d, const char *s, LT_UINT32 n)
{
    return strncpy(d, s, n);
}

/**
 * @brief 在字符串中查找字符
 * @param s 字符串
 * @param c 要查找的字符
 * @return 成功返回字符首次出现位置的指针，失败返回 NULL
 */
char *LiteType_Strchr_Sys(const char *s, char c)
{
    return strchr(s, c);
}

/**
 * @brief 在字符串中反向查找字符
 * @param s 字符串
 * @param c 要查找的字符
 * @return 成功返回字符最后一次出现位置的指针，失败返回 NULL
 */
char *LiteType_Strrchr_Sys(const char *s, char c)
{
    return strrchr(s, c);
}

/**
 * @brief 在字符串中查找子串
 * @param s1 字符串
 * @param s2 要查找的子串
 * @return 成功返回子串首次出现位置的指针，失败返回 NULL
 */
char *LiteType_Strstr_Sys(const char *s1, const char *s2)
{
    return strstr(s1, s2);
}

/**
 * @brief 将字符串转换为长整数
 * @param s 字符串
 * @return 转换后的长整数值
 */
LT_INT32 LiteType_Atol_Sys(const char *s)
{
    return atol(s);
}

/**
 * @brief 计算整数的绝对值
 * @param i 整数
 * @return 绝对值
 */
LT_INT32 LiteType_Labs_Sys(LT_INT32 i)
{
    return (i > 0 ? i : -i);
}
