/**
 * @brief LiteType RT-Thread 平台实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现 RT-Thread 实时操作系统的内存分配、文件 I/O 和标准库函数接口。
 *          使用 RT-Thread API 提供嵌入式平台系统调用支持。
 */
//#include "windows.h"
#include "LiteTypeSystem.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
//-----------------------------------------------------------------------------
/**
 * @brief 分配并清零内存
 * @param size 分配大小（字节）
 * @return 成功返回内存指针，失败返回 NULL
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
 * @param newsize 新大小（字节）
 * @return 成功返回新内存指针，失败返回 NULL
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
#ifdef ENABLE_STREAMIO
//-----------------------------------------------------------------------------
typedef struct _LT_SysFileRec {
    FILE *fp;
} LT_SysFileRec, *LT_SysFile;

/**
 * @brief 打开文件
 * @param p 文件路径
 * @param bcreate 是否创建新文件（LT_TRUE=写入，LT_FALSE=读取）
 * @return 成功返回文件句柄，失败返回 NULL
 */
LT_IOHandler LiteType_Open_Sys(const LT_CHAR *p, LT_BOOL bcreate)
{
    LT_SysFile handle = (LT_SysFile)LiteType_Malloc_Sys(sizeof(LT_SysFileRec));
    if (handle)
    {
        FILE *fp;
        if (bcreate)
        {
            fp = fopen(p, "wb");
        }
        else
        {
            fp = fopen(p, "rb");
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
 * @param size 读取大小（字节）
 * @return 实际读取的字节数
 */
LT_INT32 LiteType_Read_Sys(LT_IOHandler f, LT_BYTE *p, LT_INT32 size)
{
    LT_SysFile handle = (LT_SysFile)f;
    return fread(p, 1, size, handle->fp);
}

/**
 * @brief 向文件写入数据
 * @param f 文件句柄
 * @param p 数据缓冲区
 * @param size 写入大小（字节）
 * @return 实际写入的字节数
 */
LT_INT32 LiteType_Write_Sys(LT_IOHandler f, LT_BYTE *p, LT_INT32 size)
{
    LT_SysFile handle = (LT_SysFile)f;
    return fwrite(p, 1, size, handle->fp);
}

/**
 * @brief 设置文件读写位置
 * @param f 文件句柄
 * @param pos 偏移位置（从文件开头）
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
#endif
//-----------------------------------------------------------------------------
/**
 * @brief 比较两块内存
 * @param b1 内存块1
 * @param b2 内存块2
 * @param n 比较长度（字节）
 * @return 相等返回0，b1<b2返回负数，b1>b2返回正数
 */
int LiteType_Memcmp_Sys(const void *b1, const void *b2, LT_UINT32 n)
{
    return memcmp(b1, b2, n);
}

/**
 * @brief 复制内存
 * @param d 目标地址
 * @param s 源地址
 * @param n 复制长度（字节）
 * @return 目标地址指针
 */
void *LiteType_Memcpy_Sys(void *d, const void *s, LT_UINT32 n)
{
    return memcpy(d, s, n);
}

/**
 * @brief 设置内存值
 * @param s 内存地址
 * @param i 设置的值
 * @param n 设置长度（字节）
 * @return 内存地址指针
 */
void *LiteType_Memset_Sys(void *s, int i, LT_UINT32 n)
{
    return memset(s,i,n);
}

/**
 * @brief 拼接字符串
 * @param d 目标字符串
 * @param s 源字符串
 * @return 目标字符串指针
 */
char *LiteType_Strcat_Sys(char *d, const char *s)
{
    return strcat(d, s);
}

/**
 * @brief 比较两个字符串
 * @param s1 字符串1
 * @param s2 字符串2
 * @return 相等返回0，s1<s2返回负数，s1>s2返回正数
 */
int LiteType_Strcmp_Sys(const char *s1, const char * s2)
{
    return strcmp(s1, s2);
}

/**
 * @brief 复制字符串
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
 * @return 字符串长度
 */
LT_UINT32 LiteType_Strlen_Sys(const char *s)
{
    return strlen(s);
}

/**
 * @brief 比较两个字符串（指定长度）
 * @param s1 字符串1
 * @param s2 字符串2
 * @param n 比较长度
 * @return 相等返回0，否则返回非零值
 */
int LiteType_Strncmp_Sys(const char *s1, const char *s2, LT_UINT32 n)
{
    return strncmp(s1, s2, n);
}

/**
 * @brief 复制字符串（指定长度）
 * @param d 目标字符串
 * @param s 源字符串
 * @param n 复制长度
 * @return 目标字符串指针
 */
char *LiteType_Strncpy_Sys(char *d, const char *s, LT_UINT32 n)
{
    return strncpy(d, s, n);
}

/**
 * @brief 查找字符在字符串中的第一次出现位置
 * @param s 字符串
 * @param c 要查找的字符
 * @return 字符在字符串中的指针，未找到返回 NULL
 */
char *LiteType_Strchr_Sys(const char *s, char c)
{
    return strchr(s, c);
}

/**
 * @brief 查找字符在字符串中的最后一次出现位置
 * @param s 字符串
 * @param c 要查找的字符
 * @return 字符在字符串中的指针，未找到返回 NULL
 */
char *LiteType_Strrchr_Sys(const char *s, char c)
{
    return strrchr(s, c);
}

/**
 * @brief 查找子串在字符串中的第一次出现位置
 * @param s1 母串
 * @param s2 子串
 * @return 子串在母串中的指针，未找到返回 NULL
 */
char *LiteType_Strstr_Sys(const char *s1, const char *s2)
{
    return strstr(s1, s2);
}

/**
 * @brief 将字符串转换为长整型
 * @param s 字符串
 * @return 长整型值
 */
LT_INT32 LiteType_Atol_Sys(const char *s)
{
    return atol(s);
}

/**
 * @brief 计算整数的绝对值
 * @param i 整数值
 * @return 绝对值
 */
LT_INT32 LiteType_Labs_Sys(LT_INT32 i)
{
    return (i > 0 ? i : -i);
}

