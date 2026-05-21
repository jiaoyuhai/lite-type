/**
 * @brief LiteType 平台抽象层头文件
 * @author Gemsea
 * @date 2024-01-01
 * @details 定义跨平台抽象接口，包括内存管理（Memory）、流 I/O（Stream）
 *          和标准库函数（StdLib）三个部分。
 *          所有平台相关代码通过此抽象层隔离，核心编解码逻辑不直接使用平台 API。
 */
#ifndef LITETYPESYSTEM_H_
#define LITETYPESYSTEM_H_
#include "LiteType.h"

#ifdef __cplusplus
extern "C" {
#endif

//=============================================================================
// 内存管理 — 可插拔的内存分配器接口
//=============================================================================
typedef void *(*LT_MALLOC)(LT_UINT32 size);         // 内存分配函数指针
typedef void *(*LT_REALLOC)(void *p, LT_UINT32 newsize);  // 内存重分配函数指针
typedef void  (*LT_FREE)(void *p);                  // 内存释放函数指针

/**
 * @brief 内存分配器记录 — 封装 malloc/realloc/free 三件套
 */
typedef struct _LT_MemoryRec {
    LT_MALLOC  malloc;      // 分配函数
    LT_REALLOC realloc;     // 重分配函数
    LT_FREE    free;        // 释放函数
} LT_MemoryRec, *LT_Memory;

extern LT_Memory    LiteType_Memory_New(void);               // 创建默认内存分配器
extern void *       LiteType_Malloc(LT_Memory mem, LT_UINT32 size);   // 分配内存
extern void *       LiteType_Realloc(LT_Memory mem, void *p, LT_UINT32 newsize);  // 重分配内存
extern void         LiteType_Free(LT_Memory mem, void *p);   // 释放内存
extern void         LiteType_Memory_Done(LT_Memory mem);     // 销毁内存分配器

//=============================================================================
// 流 I/O — 抽象数据流接口（支持文件流、内存流、子流）
//=============================================================================
typedef void *LT_IOHandler;     // 底层 I/O 句柄

typedef LT_INT32    (*LT_READ)(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size);   // 读函数指针
typedef LT_INT32    (*LT_WRITE)(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size);  // 写函数指针
typedef LT_INT32    (*LT_SEEK)(LT_IOHandler f, LT_INT32 pos);                 // 定位函数指针
typedef void        (*LT_CLOSE)(LT_IOHandler f);                              // 关闭函数指针

typedef struct _LT_StreamRec LT_StreamRec,*LT_Stream;

/**
 * @brief 流记录 — 支持嵌套（子流）和引用计数的抽象数据流
 */
struct _LT_StreamRec{
    LT_Stream    parent;     // 父流（用于子流嵌套）
    LT_IOHandler handler;   // 底层 I/O 句柄
    LT_READ      read;      // 读函数
    LT_WRITE     write;     // 写函数
    LT_SEEK      seek;      // 定位函数
    LT_CLOSE     close;     // 关闭函数
    LT_UINT32    size;      // 流总大小
    LT_INT32     offset;    // 当前读写偏移
    LT_UINT32    refcnt;    // 引用计数
#ifdef ENABLE_ENCODER
    char        *pfilename; // 文件名（编码器使用）
#endif
};

#ifdef ENABLE_STREAMIO
extern LT_Stream    LiteType_Stream_New(const char* filepathname, LT_BOOL bcreate);  // 从文件创建流
#endif
extern LT_Stream    LiteType_Stream_New_Child(LT_Stream parent);     // 创建子流
extern LT_Stream    LiteType_Stream_New_Memory(const void *pBuf, LT_UINT32 nBufSize);  // 从内存创建流
extern LT_INT32     LiteType_Stream_Read(LT_Stream stream, LT_BYTE *p, LT_UINT32 size);  // 读数据
extern LT_INT32     LiteType_Stream_Write(LT_Stream stream, LT_BYTE *p, LT_UINT32 size);  // 写数据
extern LT_INT32     LiteType_Stream_Seek(LT_Stream stream, LT_INT32 pos);  // 定位
extern LT_INT32     LiteType_Stream_Offset(LT_Stream stream, LT_INT32 offset);  // 相对偏移
extern void         LiteType_Stream_Done(LT_Stream stream);  // 销毁流

//=============================================================================
// 标准库函数宏 — 跨平台统一封装
//=============================================================================
#define LT_MEMCMP(b1,b2,n)  LiteType_Memcmp_Sys(b1,b2,n)     // 内存比较
#define LT_MEMCPY(d,s,n)    LiteType_Memcpy_Sys(d,s,n)       // 内存拷贝
#define LT_MEMSET(d,i,n)    LiteType_Memset_Sys(d,i,n)       // 内存设置
#define LT_STRCAT(d,s)      LiteType_Strcat_Sys(d,s)         // 字符串拼接
#define LT_STRCMP(s1,s2)    LiteType_Strcmp_Sys(s1,s2)       // 字符串比较
#define LT_STRCPY(d,s)      LiteType_Strcpy_Sys(d,s)         // 字符串拷贝
#define LT_STRLEN(s)        LiteType_Strlen_Sys(s)           // 字符串长度
#define LT_STRNCMP(s1,s2,n) LiteType_Strncmp_Sys(s1,s2,n)    // 字符串比较（限长）
#define LT_STRNCPY(s1,s2,n) LiteType_Strncpy_Sys(s1,s2,n)    // 字符串拷贝（限长）
#define LT_STRCHR(s,c)      LiteType_Strchr_Sys(s,c)         // 查找字符
#define LT_STRRCHR(s,c)     LiteType_Strrchr_Sys(s,c)        // 反向查找字符
#define LT_STRSTR(s1,s2)    LiteType_Strstr_Sys(s1,s2)       // 查找子串
#define LT_ATOL(s)          LiteType_Atol_Sys(s)             // 字符串转整数
#define LT_LABS(i)          LiteType_Labs_Sys(i)             // 绝对值

//=============================================================================
// 标准库函数声明 — 各平台需实现这些函数
//=============================================================================
extern int      LiteType_Memcmp_Sys(const void *b1, const void *b2, LT_UINT32 n);
extern void *   LiteType_Memcpy_Sys(void *d, const void *s, LT_UINT32 n);
extern void *   LiteType_Memset_Sys(void *s, int i, LT_UINT32 n);
extern char *   LiteType_Strcat_Sys(char *d, const char *s);
extern int      LiteType_Strcmp_Sys(const char *s1, const char * s2);
extern char *   LiteType_Strcpy_Sys(char *d,const char *s);
extern LT_UINT32 LiteType_Strlen_Sys(const char *s);
extern int      LiteType_Strncmp_Sys(const char *s1, const char *s2, LT_UINT32 n);
extern char *   LiteType_Strncpy_Sys(char *d, const char *s, LT_UINT32 n);
extern char *   LiteType_Strchr_Sys(const char *s, char c);
extern char *   LiteType_Strrchr_Sys(const char *s, char c);
extern char *   LiteType_Strstr_Sys(const char *s1, const char *s2);
extern LT_INT32 LiteType_Atol_Sys(const char *s);
extern LT_INT32 LiteType_Labs_Sys(LT_INT32 i);
extern void *LiteType_Malloc_Sys(LT_UINT32 size);
extern void *LiteType_Realloc_Sys(void *p, LT_UINT32 newsize);
extern void  LiteType_Free_Sys(void *p);
#ifdef __cplusplus
}
#endif 
#endif //LITETYPESYSTEM_H_
