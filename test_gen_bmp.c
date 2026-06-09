/* Generates a small 4x4 test BMP with known colors for verification */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#pragma pack(push, 1)
typedef struct {
    uint16_t type;
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offset;
} BMPFileHeader;

typedef struct {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t planes;
    uint16_t bpp;
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_ppm;
    int32_t  y_ppm;
    uint32_t colors_used;
    uint32_t colors_important;
} BMPInfoHeader;
#pragma pack(pop)

int main(void)
{
    int32_t w = 4, h = 4;
    uint32_t row_size = (uint32_t)(w * 3);
    uint32_t padding  = (4 - (row_size % 4)) % 4;
    uint32_t padded   = row_size + padding;
    uint32_t img_size = padded * h;

    BMPFileHeader fh = {0};
    fh.type     = 0x4D42;
    fh.offset   = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader);
    fh.size     = fh.offset + img_size;

    BMPInfoHeader ih = {0};
    ih.header_size = sizeof(BMPInfoHeader);
    ih.width       = w;
    ih.height      = h;
    ih.planes      = 1;
    ih.bpp         = 24;
    ih.image_size  = img_size;

    /* 4x4 test pattern (BGR order, bottom-to-top in BMP):
       Row 0 (bottom): red, green, blue, white
       Row 1:          black, magenta, cyan, yellow
       Row 2:          dark-gray, mid-gray, light-gray, orange
       Row 3 (top):    all red */
    uint8_t colors[4][4][3] = {
        /* row 0 (bottom row in image, first in file) */
        {{0x00,0x00,0xFF}, {0x00,0xFF,0x00}, {0xFF,0x00,0x00}, {0xFF,0xFF,0xFF}},
        /* row 1 */
        {{0x00,0x00,0x00}, {0xFF,0x00,0xFF}, {0xFF,0xFF,0x00}, {0x00,0xFF,0xFF}},
        /* row 2 */
        {{0x40,0x40,0x40}, {0x80,0x80,0x80}, {0xC0,0xC0,0xC0}, {0x00,0xA5,0xFF}},
        /* row 3 (top row in image, last in file) */
        {{0x00,0x00,0xFF}, {0x00,0x00,0xFF}, {0x00,0x00,0xFF}, {0x00,0x00,0xFF}},
    };

    FILE *fp = fopen("test_sprite.bmp", "wb");
    if (!fp) { perror("fopen"); return 1; }

    fwrite(&fh, sizeof(fh), 1, fp);
    fwrite(&ih, sizeof(ih), 1, fp);

    uint8_t pad[3] = {0};
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++)
            fwrite(colors[y][x], 3, 1, fp);
        if (padding)
            fwrite(pad, padding, 1, fp);
    }

    fclose(fp);
    printf("Generated test_sprite.bmp (%dx%d, 24-bit)\n", w, h);
    return 0;
}
