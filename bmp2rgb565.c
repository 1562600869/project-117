/*
 * bmp2rgb565.c - BMP to RGB565 Sprite Converter
 *
 * Reads a 24-bit BMP file and outputs a C header file (.h)
 * containing pixel data in RGB565 (16-bit) format, suitable
 * for embedding directly into game projects.
 *
 * Usage: ./bmp2rgb565 input.bmp [output.h]
 *        If output.h is omitted, defaults to sprite_data.h
 *
 * Build: gcc -O2 -Wall -o bmp2rgb565 bmp2rgb565.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <libgen.h>

/* ── BMP File Header (14 bytes) ── */
#pragma pack(push, 1)
typedef struct {
    char     bfType[2];       /* "BM"                          */
    uint32_t bfSize;          /* File size in bytes            */
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;       /* Offset to pixel data          */
} BmpFileHeader;

/* ── BMP Info Header (40 bytes, BITMAPINFOHEADER) ── */
typedef struct {
    uint32_t biSize;          /* Header size (40)              */
    int32_t  biWidth;
    int32_t  biHeight;        /* Positive = bottom-up          */
    uint16_t biPlanes;        /* Must be 1                     */
    uint16_t biBitCount;      /* Must be 24                    */
    uint32_t biCompression;   /* 0 = uncompressed              */
    uint32_t biSizeImage;     /* May be 0 for uncompressed     */
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
} BmpInfoHeader;
#pragma pack(pop)

/* ── RGB565 pixel structure ── */
typedef struct {
    uint16_t *data;           /* Pixel array (row-major)       */
    int32_t   width;
    int32_t   height;
} SpriteData;

/* ── Endianness detection ── */
static int is_little_endian(void)
{
    uint16_t v = 0x0001;
    return *((uint8_t *)&v) == 0x01;
}

/* Swap bytes of a 16-bit value */
static uint16_t swap16(uint16_t v)
{
    return (uint16_t)((v >> 8) | (v << 8));
}

/* ── Convert 24-bit BGR to 16-bit RGB565 ── */
static uint16_t bgr888_to_rgb565(uint8_t b, uint8_t g, uint8_t r)
{
    uint16_t r5 = (uint16_t)((r >> 3) & 0x1F);
    uint16_t g6 = (uint16_t)((g >> 2) & 0x3F);
    uint16_t b5 = (uint16_t)((b >> 3) & 0x1F);
    return (uint16_t)((r5 << 11) | (g6 << 5) | b5);
}

/* ── Free sprite data ── */
static void sprite_free(SpriteData *sprite)
{
    free(sprite->data);
    sprite->data = NULL;
}

/*
 * read_bmp - Read a 24-bit BMP file into a SpriteData struct.
 *
 * Handles:
 *   - Bottom-up (positive height) and top-down (negative height) BMPs
 *   - Row padding to 4-byte boundaries
 *   - Validation of header fields
 *
 * Returns 0 on success, non-zero on error.
 */
static int read_bmp(const char *path, SpriteData *out)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "Error: Cannot open '%s'\n", path);
        return 1;
    }

    /* ── Read file header ── */
    BmpFileHeader fhdr;
    if (fread(&fhdr, sizeof(fhdr), 1, fp) != 1) {
        fprintf(stderr, "Error: Failed to read BMP file header\n");
        fclose(fp);
        return 1;
    }

    /* Validate magic bytes */
    if (fhdr.bfType[0] != 'B' || fhdr.bfType[1] != 'M') {
        fprintf(stderr, "Error: Not a BMP file (magic: 0x%02X%02X)\n",
                (uint8_t)fhdr.bfType[0], (uint8_t)fhdr.bfType[1]);
        fclose(fp);
        return 1;
    }

    /* ── Read info header ── */
    BmpInfoHeader ihdr;
    if (fread(&ihdr, sizeof(ihdr), 1, fp) != 1) {
        fprintf(stderr, "Error: Failed to read BMP info header\n");
        fclose(fp);
        return 1;
    }

    /* Validate bit depth */
    if (ihdr.biBitCount != 24) {
        fprintf(stderr, "Error: Only 24-bit BMP supported (got %u-bit)\n",
                ihdr.biBitCount);
        fclose(fp);
        return 1;
    }

    /* Validate compression */
    if (ihdr.biCompression != 0) {
        fprintf(stderr, "Error: Compressed BMP not supported\n");
        fclose(fp);
        return 1;
    }

    /* Validate dimensions */
    if (ihdr.biWidth <= 0 || ihdr.biHeight == 0) {
        fprintf(stderr, "Error: Invalid dimensions (%d x %d)\n",
                ihdr.biWidth, ihdr.biHeight);
        fclose(fp);
        return 1;
    }

    int32_t  width       = ihdr.biWidth;
    int32_t  height      = ihdr.biHeight;
    int      bottom_up   = (height > 0);
    int32_t  abs_height  = bottom_up ? height : -height;

    /* Row size with 4-byte alignment padding */
    uint32_t row_bytes   = (uint32_t)((width * 3 + 3) & ~3);
    uint32_t padding     = row_bytes - (uint32_t)(width * 3);

    printf("  Dimensions : %d x %d\n", width, abs_height);
    printf("  Bit depth  : %u\n", ihdr.biBitCount);
    printf("  Row bytes  : %u (padding: %u bytes)\n", row_bytes, padding);
    printf("  Orientation: %s\n", bottom_up ? "bottom-up" : "top-down");

    /* ── Seek to pixel data ── */
    if (fseek(fp, (long)fhdr.bfOffBits, SEEK_SET) != 0) {
        fprintf(stderr, "Error: Cannot seek to pixel data (offset %u)\n",
                fhdr.bfOffBits);
        fclose(fp);
        return 1;
    }

    /* ── Allocate pixel buffer ── */
    uint16_t *pixels = (uint16_t *)malloc(
        (size_t)width * (size_t)abs_height * sizeof(uint16_t));
    if (!pixels) {
        fprintf(stderr, "Error: Memory allocation failed\n");
        fclose(fp);
        return 1;
    }

    /* ── Read and convert pixel data ── */
    uint8_t row_buf[4096];  /* Max row size buffer */
    if (row_bytes > sizeof(row_buf)) {
        fprintf(stderr, "Error: Image too wide (row=%u bytes)\n", row_bytes);
        free(pixels);
        fclose(fp);
        return 1;
    }

    for (int32_t row = 0; row < abs_height; row++) {
        /* BMP stores rows bottom-up by default */
        int32_t src_row = bottom_up ? (abs_height - 1 - row) : row;

        if (fread(row_buf, row_bytes, 1, fp) != 1) {
            fprintf(stderr, "Error: Unexpected EOF at row %d\n", row);
            free(pixels);
            fclose(fp);
            return 1;
        }

        /* Convert BGR888 to RGB565 */
        for (int32_t col = 0; col < width; col++) {
            uint8_t b = row_buf[col * 3 + 0];
            uint8_t g = row_buf[col * 3 + 1];
            uint8_t r = row_buf[col * 3 + 2];
            pixels[src_row * width + col] = bgr888_to_rgb565(b, g, r);
        }
        /* Padding bytes are silently skipped (already read via row_bytes) */
    }

    fclose(fp);

    out->data   = pixels;
    out->width  = width;
    out->height = abs_height;
    return 0;
}

/*
 * write_header - Write sprite data as a C header file.
 *
 * Outputs:
 *   - Width/height macros
 *   - A static const uint16_t array in big-endian byte order
 *     (commonly required by embedded display controllers)
 *   - Optional little-endian output via -le flag
 *
 * Returns 0 on success, non-zero on error.
 */
static int write_header(const char *path, const char *name,
                        const SpriteData *sprite, int big_endian_out)
{
    FILE *fp = fopen(path, "w");
    if (!fp) {
        fprintf(stderr, "Error: Cannot create '%s'\n", path);
        return 1;
    }

    int le = is_little_endian();
    int need_swap = (le && big_endian_out) || (!le && !big_endian_out);

    /* ── Guard macro ── */
    fprintf(fp, "/* Auto-generated by bmp2rgb565 — do not edit */\n");
    fprintf(fp, "#ifndef %s_H\n", name);
    fprintf(fp, "#define %s_H\n\n", name);
    fprintf(fp, "#include <stdint.h>\n\n");

    /* ── Dimensions ── */
    fprintf(fp, "#define %s_WIDTH   %d\n", name, sprite->width);
    fprintf(fp, "#define %s_HEIGHT  %d\n", name, sprite->height);
    fprintf(fp, "#define %s_SIZE    (%d * %d)\n\n",
            name, sprite->width, sprite->height);

    /* ── Pixel array ── */
    fprintf(fp, "static const uint16_t %s_pixels[%s_SIZE] = {\n",
            name, name);

    int total = sprite->width * sprite->height;
    for (int i = 0; i < total; i++) {
        uint16_t val = sprite->data[i];
        if (need_swap)
            val = swap16(val);

        /* Newline every 12 values for readability */
        if (i % 12 == 0)
            fprintf(fp, "    ");

        fprintf(fp, "0x%04X", val);

        if (i < total - 1)
            fprintf(fp, ",");

        if ((i + 1) % 12 == 0 || i == total - 1)
            fprintf(fp, "\n");
        else
            fprintf(fp, " ");
    }

    fprintf(fp, "};\n\n");
    fprintf(fp, "#endif /* %s_H */\n", name);

    fclose(fp);
    return 0;
}

/* ── Derive a C-identifier-safe name from a filename ── */
static void make_identifier(const char *filename, char *buf, size_t sz)
{
    char *tmp = strdup(filename);
    const char *base = basename(tmp);

    size_t j = 0;
    for (size_t i = 0; base[i] && j < sz - 1; i++) {
        char c = base[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_') {
            buf[j++] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
        }
    }
    if (j == 0)
        buf[j++] = 'S';
    buf[j] = '\0';
    free(tmp);
}

static void usage(const char *prog)
{
    fprintf(stderr,
        "BMP to RGB565 Sprite Converter\n"
        "Usage: %s input.bmp [output.h] [-be|-le]\n"
        "\n"
        "Options:\n"
        "  -be    Output in big-endian byte order (default)\n"
        "  -le    Output in little-endian byte order\n"
        "\n"
        "If output.h is omitted, defaults to sprite_data.h\n",
        prog);
}

int main(int argc, char *argv[])
{
    const char *input  = NULL;
    const char *output = "sprite_data.h";
    int big_endian_out = 1;  /* Default: big-endian output */

    /* Parse arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-be") == 0) {
            big_endian_out = 1;
        } else if (strcmp(argv[i], "-le") == 0) {
            big_endian_out = 0;
        } else if (strcmp(argv[i], "-h") == 0 ||
                   strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        } else if (!input) {
            input = argv[i];
        } else {
            output = argv[i];
        }
    }

    if (!input) {
        usage(argv[0]);
        return 1;
    }

    printf("BMP to RGB565 Converter\n");
    printf("=======================\n");
    printf("Input : %s\n", input);
    printf("Output: %s\n", output);
    printf("Endian: %s\n\n", big_endian_out ? "big-endian" : "little-endian");

    /* ── Read BMP ── */
    SpriteData sprite;
    if (read_bmp(input, &sprite) != 0)
        return 1;

    printf("\nConverting %d pixels to RGB565...\n",
           sprite.width * sprite.height);

    /* ── Generate identifier from output filename ── */
    char ident[64];
    char *out_copy = strdup(output);
    char *base = basename(out_copy);

    /* Strip extension */
    char *dot = strrchr(base, '.');
    if (dot)
        *dot = '\0';
    make_identifier(base, ident, sizeof(ident));
    free(out_copy);

    /* ── Write header ── */
    if (write_header(output, ident, &sprite, big_endian_out) != 0) {
        sprite_free(&sprite);
        return 1;
    }

    printf("Done! Header written to '%s'\n", output);
    printf("  Array name : %s_pixels[]\n", ident);
    printf("  Dimensions : %s_WIDTH x %s_HEIGHT\n", ident, ident);
    printf("  Total bytes: %zu\n",
           (size_t)sprite.width * sprite.height * sizeof(uint16_t));

    sprite_free(&sprite);
    return 0;
}
