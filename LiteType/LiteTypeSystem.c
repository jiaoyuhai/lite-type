/**
 * @brief LiteType 平台抽象层通用实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现跨平台抽象接口的通用部分，包括内存管理（Memory）、
 *          流 I/O（Stream）和标准库函数（StdLib）的默认实现。
 *          平台相关的具体实现由 LiteTypeSystemWin32.c 和 LiteTypeSystemRTT.c 提供。
 */

#include "LiteType.h"
#include "LiteTypeSystem.h"

/** @brief 创建内存管理器对象，绑定系统默认的内存分配/释放函数 */
//-----------------------------------------------------------------------------
LT_Memory LiteType_Memory_New(void)
{
    LT_Memory mem = (LT_Memory)LiteType_Malloc_Sys(sizeof(LT_MemoryRec));
    if (mem)
    {
        // 初始化内存管理器：挂载系统级 malloc/realloc/free
        mem->malloc  = LiteType_Malloc_Sys;
        mem->realloc = LiteType_Realloc_Sys;
        mem->free    = LiteType_Free_Sys;
    }
    return mem;
}

/** @brief 通过内存管理器分配内存
 *  @param mem 内存管理器对象
 *  @param size 分配大小（字节）
 *  @return 成功返回内存指针，失败返回 NULL */
//-----------------------------------------------------------------------------
void *LiteType_Malloc(LT_Memory mem, LT_UINT32 size)
{
    return mem->malloc(size);
}

/** @brief 通过内存管理器重新分配内存
 *  @param mem 内存管理器对象
 *  @param p 原内存指针
 *  @param newsize 新大小（字节）
 *  @return 成功返回新内存指针，失败返回 NULL */
//-----------------------------------------------------------------------------
void *LiteType_Realloc(LT_Memory mem, void *p, LT_UINT32 newsize)
{
    return mem->realloc(p, newsize);
}

/** @brief 通过内存管理器释放内存
 *  @param mem 内存管理器对象
 *  @param p 待释放的内存指针 */
//-----------------------------------------------------------------------------
void  LiteType_Free(LT_Memory mem, void *p)
{
    mem->free(p);
}

/** @brief 销毁内存管理器对象
 *  @param mem 待销毁的内存管理器对象 */
//-----------------------------------------------------------------------------
void  LiteType_Memory_Done(LT_Memory mem)
{
    LiteType_Free_Sys(mem);
}

///////////////////////////////////////////////////////////////////////////////
// Memory Stream
///////////////////////////////////////////////////////////////////////////////
/** @brief 内存流结构体，将内存块模拟为可读的流对象 */
typedef struct _LT_MemStreamRec{
    const LT_BYTE *pData;   // 内存数据指针
    LT_UINT32       size;   // 数据总大小
    LT_INT32       pos;     // 当前读取位置
}LT_MemStreamRec,*LT_MemStream;

/** @brief 打开内存流，将内存块封装为 IOHandler
 *  @param p 内存数据指针
 *  @param size 数据大小
 *  @return 成功返回 IOHandler，失败返回 NULL */
LT_IOHandler LiteType_Open_Mem(const void *p, LT_UINT32 size)
{
    LT_MemStream memstream = (LT_MemStream)LiteType_Malloc_Sys(sizeof(LT_MemStreamRec));
    if (memstream)
    {  // 初始位置为 0
        memstream->pData = (const LT_BYTE *)p;
        memstream->size  = size;
        memstream->pos   = 0;
    }
    return memstream;
}

/** @brief 从内存流中读取数据
 *  @param f 内存流句柄
 *  @param p 输出缓冲区
 *  @param size 期望读取的字节数
 *  @return 实际读取的字节数，到达末尾返回 0 */
LT_INT32 LiteType_Read_Mem(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size)
{
    LT_MemStream memstream = (LT_MemStream)f;
    LT_UINT32 i,j; 

    // 已到达末尾，返回 0
    if ((LT_UINT32)memstream->pos >= memstream->size)
    {
        return 0;
    }
    // 截断：防止读取超出缓冲区范围
    if (memstream->pos + size > memstream->size)
    {
        size = memstream->size - memstream->pos;
    }
    // 逐字节拷贝数据
    for (i = 0, j = memstream->pos; i < size; i++, j++)
    {
        p[i] = memstream->pData[j];
    }
    memstream->pos = j;  // 更新读取位置
    return size;
}

/** @brief 设置内存流的读取位置
 *  @param f 内存流句柄
 *  @param pos 目标位置偏移
 *  @return 成功返回新位置，失败返回 -1 */
LT_INT32 LiteType_Seek_Mem(LT_IOHandler f, LT_INT32 pos)
{
    // 检查位置是否在有效范围内
    LT_MemStream memstream = (LT_MemStream)f;
    if (pos >= 0 && (LT_UINT32)pos < memstream->size)
    {
        memstream->pos = pos;
        return 0;
    }
    return -1;
}

/** @brief 关闭内存流，释放资源
 *  @param f 内存流句柄 */
void LiteType_Close_Mem(LT_IOHandler f)
{
    LT_MemStream memstream = (LT_MemStream)f;
    LiteType_Free_Sys(memstream);
}

///////////////////////////////////////////////////////////////////////////////
// Stream IO
///////////////////////////////////////////////////////////////////////////////
#ifdef ENABLE_STREAMIO
extern LT_IOHandler LiteType_Open_Sys(const LT_CHAR *p, LT_BOOL bcreate);
extern LT_INT32 LiteType_Read_Sys(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size);
extern LT_INT32 LiteType_Write_Sys(LT_IOHandler f, LT_BYTE *p, LT_UINT32 size);
extern LT_INT32 LiteType_Seek_Sys(LT_IOHandler f, LT_INT32 pos);
extern LT_INT32 LiteType_GetSize_Sys(LT_IOHandler f);
extern void     LiteType_Close_Sys(LT_IOHandler f);
/** @brief 打开文件流，创建文件流对象
 *  @param filepathname 文件路径
 *  @param bcreate 是否创建（LT_TRUE 创建，LT_FALSE 打开）
 *  @return 成功返回文件流对象，失败返回 NULL */
LT_Stream LiteType_Stream_New(const LT_CHAR* filepathname, LT_BOOL bcreate)
{
    LT_IOHandler f = LiteType_Open_Sys(filepathname, bcreate);
    if (f != 0)
    {
        LT_Stream stream = (LT_Stream)LiteType_Malloc_Sys(sizeof(LT_StreamRec));
        if (stream)
        {
            stream->parent  = 0;
            stream->read    = LiteType_Read_Sys;
            stream->write   = LiteType_Write_Sys;
            stream->seek    = LiteType_Seek_Sys;
            stream->close   = LiteType_Close_Sys;
            stream->handler = f;
            stream->size    = LiteType_GetSize_Sys(stream->handler);
            stream->offset  = 0;
            stream->refcnt  = 1;
#ifdef ENABLE_ENCODER
            stream->pfilename = (char *)LiteType_Malloc_Sys(LiteType_Strlen_Sys(filepathname)+1);
            LiteType_Strcpy_Sys(stream->pfilename, filepathname);
#endif
        }
        return stream;
    }
    return 0;
}
#endif

/** @brief 从父流创建子流，共享同一个文件句柄
 *  @param parent 父流对象
 *  @return 成功返回子流对象，失败返回 NULL */
LT_Stream LiteType_Stream_New_Child(LT_Stream parent)
{
    if (parent)
    {
        LT_Stream stream = (LT_Stream)LiteType_Malloc_Sys(sizeof(LT_StreamRec));
        if (stream)
        {
            parent->refcnt++;
            stream->parent  = parent;
            stream->read    = parent->read;
            stream->write   = parent->write;
            stream->seek    = parent->seek;
            stream->close   = parent->close;
            stream->handler = parent->handler;
            stream->size    = parent->size;
            stream->offset  = parent->offset;
            stream->refcnt  = 1;
#ifdef ENABLE_ENCODER
            stream->pfilename = (char *)LiteType_Malloc_Sys(LiteType_Strlen_Sys(parent->pfilename)+1);
            LiteType_Strcpy_Sys(stream->pfilename, parent->pfilename);
#endif
        }
        return stream;
    }
    return 0;
}

/** @brief 从内存块创建内存流对象
 *  @param pBuf 内存数据指针
 *  @param nBufSize 数据大小
 *  @return 成功返回内存流对象，失败返回 NULL */
//-----------------------------------------------------------------------------
LT_Stream LiteType_Stream_New_Memory(const void *pBuf, LT_UINT32 nBufSize)
{
    LT_IOHandler f = LiteType_Open_Mem(pBuf, nBufSize);
    if (f != 0)
    {
        LT_Stream stream = (LT_Stream)LiteType_Malloc_Sys(sizeof(LT_StreamRec));
        if (stream)
        {
            stream->parent  = 0;
            stream->read    = LiteType_Read_Mem;
            stream->write   = 0;
            stream->seek    = LiteType_Seek_Mem;
            stream->close   = LiteType_Close_Mem;
            stream->handler = f;
            stream->size    = nBufSize;
            stream->offset  = 0;
            stream->refcnt  = 1;
#ifdef ENABLE_ENCODER
            stream->pfilename = 0;
#endif
        }
        return stream;
    }
    return 0;
}

/** @brief 从流中读取数据
 *  @param stream 流对象
 *  @param p 输出缓冲区
 *  @param size 期望读取的字节数
 *  @return 实际读取的字节数，失败返回 0 */
//-----------------------------------------------------------------------------
LT_INT32 LiteType_Stream_Read(LT_Stream stream, LT_BYTE *p, LT_UINT32 size)
{
    if (stream->read)
    {
        return stream->read(stream->handler, p, size);
    }
    return 0;
}

/** @brief 向流中写入数据
 *  @param stream 流对象
 *  @param p 输入数据缓冲区
 *  @param size 写入的字节数
 *  @return 实际写入的字节数，失败返回 0 */
//-----------------------------------------------------------------------------
LT_INT32 LiteType_Stream_Write(LT_Stream stream, LT_BYTE *p, LT_UINT32 size)
{
    if (stream->write)
    {
        return stream->write(stream->handler, p, size);
    }
    return 0;
}

/** @brief 设置流的读写位置
 *  @param stream 流对象
 *  @param pos 目标位置偏移
 *  @return 成功返回新位置，失败返回 0 */
//-----------------------------------------------------------------------------
LT_INT32 LiteType_Stream_Seek(LT_Stream stream, LT_INT32 pos)
{
    if (stream->seek)
    {
        return stream->seek(stream->handler, stream->offset+pos);
    }
    return 0;
}

/** @brief 设置流的偏移量，并将读写位置设为偏移量
 *  @param stream 流对象
 *  @param offset 偏移量
 *  @return 成功返回新位置，失败返回 0 */
LT_INT32 LiteType_Stream_Offset(LT_Stream stream, LT_INT32 offset)
{
    stream->offset = offset;
    if (stream->seek)
    {
        return stream->seek(stream->handler, stream->offset);
    }
    return 0;
}

/** @brief 销毁流对象，释放资源
 *  @param stream 待销毁的流对象 */
//-----------------------------------------------------------------------------
void LiteType_Stream_Done(LT_Stream stream)
{
    stream->refcnt--;
    if (stream->refcnt > 0)
    {
        return;
    }
    
    if (!stream->parent)
    {
        if (stream->close)
        {
            stream->close(stream->handler);
        }
    }
    else
    {
        LiteType_Stream_Done(stream->parent);
    }
    
#ifdef ENABLE_ENCODER
    if (stream->pfilename)
    {
        LiteType_Free_Sys(stream->pfilename);
    }
#endif
    LiteType_Free_Sys(stream);
}

