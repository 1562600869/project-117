/*
 * test_gen.c - Generate a small 24-bit BMP for testing bmp2rgb565
 *
 * Creates a 4x4 BMP with known color values to verify the converter.
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#pragma pack(push, 1)
typedef struct {
    char     bfType[2];
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
} FileHdr;

typedef struct {
    uint32_t biSize;
    int32_t  biWidth;
    int32_t  biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompression;
    uint32_t biSizeImage;
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
} InfoHdr;
#pragma pack(pop)

int main(int argc, char *argv[])
{
    const char *path = (argc > 1) ? argv[1] : "test.bmp";
    const int W = 4, H = 4;
    const uint32_t row_bytes = (uint32_t)((W * 3 + 3) & ~3);
    const uint32_t pixel_size = row_bytes * H;
    const uint32_t hdr_size = sizeof(FileHdr) + sizeof(InfoHdr);

    FileHdr fh;
    memset(&fh, 0, sizeof(fh));
    fh.bfType[0] = 'B';
    fh.bfType[1] = 'M';
    fh.bfSize    = hdr_size + pixel_size;
    fh.bfOffBits = hdr_size;

    InfoHdr ih;
    memset(&ih, 0, sizeof(ih));
    ih.biSize       = sizeof(InfoHdr);
    ih.biWidth      = W;
    ih.biHeight     = H;      /* bottom-up */
    ih.biPlanes     = 1;
    ih.biBitCount   = 24;
    ih.biSizeImage  = pixel_size;

    /* Test pixels: a 4x4 gradient pattern
     * Row 0 (bottom): Red    gradient  (R=0x00..0xFF)
     * Row 1:          Green  gradient
     * Row 2:          Blue   gradient
     * Row 3 (top):    White  gradient
     */
    uint8_t pixels[4][4][3];  /* [row][col][BGR] - bottom-up storage */

    /* Row 0 (bottom) = Red */
    for (int c = 0; c < 4; c++) {
        pixels[0][c][2] = (uint8_t)(c * 85); /* R */
        pixels[0][c][1] = 0;                  /* G */
        pixels[0][c][0] = 0;                  /* B */
    }
    /* Row 1 = Green */
    for (int c = 0; c < 4; c++) {
        pixels[1][c][2] = 0;
        pixels[1][c][1] = (uint8_t)(c * 85);
        pixels[1][c][0] = 0;
    }
    /* Row 2 = Blue */
    for (int c = 0; c < 4; c++) {
        pixels[2][c][2] = 0;
        pixels[2][c][1] = 0;
        pixels[2][c][0] = (uint8_t)(c * 85);
    }
    /* Row 3 (top) = White */
    for (int c = 0; c < 4; c++) {
        pixels[3][c][2] = (uint8_t)(c * 85);
        pixels[3][c][1] = (uint8_t)(c * 85);
        pixels[3][c][0] = (uint8_t)(c * 85);
    }

    /* BMP stores bottom-up: row 0 in file = bottom row of image */
    uint8_t file_rows[4][16]; /* max 12 bytes + 4 padding per row */
    memset(file_rows, 0, sizeof(file_rows));
    for (int r = 0; r < H; r++) {
        for (int c = 0; c < W; c++) {
            file_rows[r][c * 3 + 0] = pixels[r][c][0]; /* B */
            file_rows[r][c * 3 + 1] = pixels[r][c][1]; /* G */
            file_rows[r][c * 3 + 2] = pixels[r][c][2]; /* R */
        }
    }

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        fprintf(stderr, "Cannot create %s\n", path);
        return 1;
    }

    fwrite(&fh, sizeof(fh), 1, fp);
    fwrite(&ih, sizeof(ih), 1, fp);
    for (int r = 0; r < H; r++)
        fwrite(file_rows[r], row_bytes, 1, fp);

    fclose(fp);
    printf("Created test BMP: %s (%dx%d, %u bytes)\n",
           path, W, H, fh.bfSize);
    return 0;
}
