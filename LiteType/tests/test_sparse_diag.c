#include "LiteType.h"
#include "LiteTypeSystem.h"
#include "LiteType_Def.h"
#include "LiteBitFile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main()
{
    LTHANDLE library;
    LT_Bitmap bitmap;
    LTHANDLE creator;
    LT_DataRec ltData;
    int ret;
    FILE *f;
    long fsize;
    unsigned char *fdata;
    int i;

    library = LiteType_Init();
    if (!library) { printf("FAIL: Init\n"); return 1; }

    bitmap = LiteType_Bitmap_New(library, 16, 20, 8, 0);
    if (!bitmap) { printf("FAIL: Bitmap_New\n"); return 1; }
    memset(bitmap->buffer, 0xCD, 16 * 20);
    bitmap->xoffset = 0;
    bitmap->yoffset = 20;
    bitmap->advance = 16;
    bitmap->fontheight = 20;

    creator = LiteType_Creator_New(library, "test_diag.lbf");
    if (!creator) { printf("FAIL: Creator_New\n"); return 1; }

    LiteType_Creator_SetParam(creator, LT_PARAM_BITCOUNT, 8);
    LiteType_Creator_SetParam(creator, LT_PARAM_COMPRESS, 0);

    memset(&ltData, 0, sizeof(ltData));
    ltData.format = LT_FORMAT_BITMAP;
    ltData.data = bitmap;

    ret = LiteType_Creator_SaveChar(creator, (LT_UINT16)L'A', &ltData);
    printf("SaveChar ret=%d\n", ret);

    ret = LiteType_Creator_Flush(creator);
    printf("Flush ret=%d\n", ret);
    LiteType_Creator_Done(creator);

    /* hex dump the file */
    f = fopen("test_diag.lbf", "rb");
    if (!f) { printf("FAIL: fopen\n"); return 1; }
    fseek(f, 0, SEEK_END);
    fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    fdata = (unsigned char*)malloc(fsize);
    fread(fdata, 1, fsize, f);
    fclose(f);

    printf("File size: %ld bytes\n", fsize);
    printf("First 40 bytes (hex):\n  ");
    for (i = 0; i < 40 && i < fsize; i++) printf("%02X ", fdata[i]);
    printf("\n");

    /* Check the section block area */
    if (fsize >= 345) {
        printf("\nSection block area (offset 325):\n");
        printf("  nActive at 325: %02X %02X = %u\n", fdata[325], fdata[326],
               (unsigned)(fdata[325] | (fdata[326] << 8)));
        printf("  codepointMap at 327: %02X %02X = U+%04X\n", fdata[327], fdata[328],
               (unsigned)(fdata[327] | (fdata[328] << 8)));
        printf("  Metrics at 329-333: ");
        for (i = 329; i <= 333; i++) printf("%02X ", fdata[i]);
        printf("\n  = w=%d h=%d xoff=%d yoff=%d adv=%d\n",
               (signed char)fdata[329], (signed char)fdata[330],
               (signed char)fdata[331], (signed char)fdata[332],
               (signed char)fdata[333]);
        printf("  VarInt offset at 334: %02X\n", fdata[334]);
        if (fsize > 340) {
            printf("  Glyph data first 10 bytes at 335: ");
            for (i = 335; i < 345 && i < fsize; i++) printf("%02X ", fdata[i]);
            printf("\n");
        }
    } else {
        printf("File too small for detailed dump\n");
    }

    /* Now try to load it back */
    LTHANDLE loader = LiteType_Loader_New(library, "test_diag.lbf");
    printf("\nLoader=%p\n", (void*)loader);
    if (!loader) { printf("FAIL: Loader\n"); free(fdata); return 1; }
    LiteType_Loader_SetParam(loader, LT_PARAM_CACHEITEM, 4);

    LTHANDLE layout = LiteType_Layout_New(loader, 20, 8, 0, 0);
    printf("Layout=%p\n", (void*)layout);
    if (!layout) { printf("FAIL: Layout\n"); free(fdata); return 1; }

    LT_Bitmap decoded = NULL;
    ret = LiteType_Layout_LoadChar(layout, (LT_UINT16)L'A', &decoded);
    printf("LoadChar ret=%d decoded=%p\n", ret, (void*)decoded);
    if (ret == 0 && decoded) {
        printf("decoded: %dx%d pitch=%d\n", decoded->width, decoded->height, decoded->pitch);
        printf("PASS\n");
    } else {
        printf("FAIL\n");
    }

    LiteType_Layout_Done(layout);
    LiteType_Loader_Done(loader);
    LiteType_Bitmap_Done(library, bitmap);
    LiteType_Done(library);
    free(fdata);
    remove("test_diag.lbf");
    return 0;
}
