#include <stdlib.h>
#include <string.h>
#include "LiteBitFile.h"

void* LiteType_Malloc(LT_Memory mem, LT_UINT32 size)
{
    (void)mem;
    return malloc(size);
}

void LiteType_Free(LT_Memory mem, void* p)
{
    (void)mem;
    free(p);
}

void* LiteType_Malloc_Sys(LT_UINT32 size)
{
    return malloc(size);
}

void* LiteType_Realloc_Sys(void* p, LT_UINT32 newsize)
{
    return realloc(p, newsize);
}

void LiteType_Free_Sys(void* p)
{
    free(p);
}

void* LiteType_Memset_Sys(void* s, int i, LT_UINT32 n)
{
    return memset(s, i, n);
}

void* LiteType_Memcpy_Sys(void* d, const void* s, LT_UINT32 n)
{
    return memcpy(d, s, n);
}

int LiteType_Memcmp_Sys(const void* b1, const void* b2, LT_UINT32 n)
{
    return memcmp(b1, b2, n);
}

char* LiteType_Strncpy_Sys(char* d, const char* s, LT_UINT32 n)
{
    return strncpy(d, s, n);
}

LT_UINT32 LiteType_Strlen_Sys(const char* s)
{
    return (LT_UINT32)strlen(s);
}

LT_INT32 LiteType_Stream_Read(LT_Stream stream, LT_BYTE* p, LT_UINT32 size)
{
    (void)stream; (void)p; (void)size;
    return 0;
}

LT_INT32 LiteType_Stream_Seek(LT_Stream stream, LT_INT32 pos)
{
    (void)stream; (void)pos;
    return 0;
}

LT_Decoder LiteBitFile_Decoder_New(LT_Loader loader, LT_Stream stream)
{
    (void)loader; (void)stream;
    return 0;
}

LT_Decoder GreyVectorFile_Decoder_New(LT_Loader loader, LT_Stream stream)
{
    (void)loader; (void)stream;
    return 0;
}

LT_Outline LiteType_Outline_New(LTHANDLE library, LT_UINT16 n_contours, LT_UINT16 n_points)
{
    (void)library; (void)n_contours; (void)n_points;
    return 0;
}
