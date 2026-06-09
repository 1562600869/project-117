#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#pragma pack(push, 1)
typedef struct {
    uint16_t type;       /* "BM" magic */
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offset;     /* offset to pixel data */
} BMPFileHeader;

typedef struct {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t planes;
    uint16_t bpp;        /* bits per pixel */
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_ppm;
    int32_t  y_ppm;
    uint32_t colors_used;
    uint32_t colors_important;
} BMPInfoHeader;
#pragma pack(pop)

static uint16_t rgb_to_565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* sanitize a filename into a valid C identifier */
static void make_c_identifier(const char *filename, char *out, size_t out_size)
{
    const char *base = strrchr(filename, '/');
    base = base ? base + 1 : filename;

    size_t i = 0;
    for (; *base && i < out_size - 1; base++) {
        if (*base == '.' || *base == '-' || *base == ' ')
            out[i++] = '_';
        else if ((*base >= 'a' && *base <= 'z') ||
                 (*base >= 'A' && *base <= 'Z') ||
                 (*base >= '0' && *base <= '9') ||
                 *base == '_')
            out[i++] = *base;
    }
    out[i] = '\0';

    /* identifier must not start with a digit */
    if (out[0] >= '0' && out[0] <= '9') {
        memmove(out + 1, out, strlen(out) + 1);
        out[0] = '_';
    }
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <input.bmp> [output.h]\n", argv[0]);
        return 1;
    }

    const char *input_path  = argv[1];
    const char *output_path = argc >= 3 ? argv[2] : NULL;

    /* ---------- read BMP ---------- */
    FILE *fp = fopen(input_path, "rb");
    if (!fp) {
        perror("fopen");
        return 1;
    }

    BMPFileHeader fh;
    BMPInfoHeader ih;

    if (fread(&fh, sizeof(fh), 1, fp) != 1 ||
        fread(&ih, sizeof(ih), 1, fp) != 1) {
        fprintf(stderr, "Error: failed to read BMP headers\n");
        fclose(fp);
        return 1;
    }

    if (fh.type != 0x4D42) {  /* "BM" in little-endian */
        fprintf(stderr, "Error: not a valid BMP file\n");
        fclose(fp);
        return 1;
    }

    if (ih.bpp != 24) {
        fprintf(stderr, "Error: only 24-bit BMP is supported (got %u-bit)\n", ih.bpp);
        fclose(fp);
        return 1;
    }

    if (ih.compression != 0) {
        fprintf(stderr, "Error: compressed BMP is not supported\n");
        fclose(fp);
        return 1;
    }

    int32_t width  = ih.width;
    int32_t height = ih.height;

    /* BMP height can be negative (top-down) */
    int top_down = 0;
    if (height < 0) {
        height   = -height;
        top_down = 1;
    }

    printf("BMP: %dx%d, %u bpp\n", width, height, ih.bpp);

    /* row padding: each row is aligned to 4 bytes */
    uint32_t row_size    = (uint32_t)(width * 3);
    uint32_t row_padding = (4 - (row_size % 4)) % 4;
    uint32_t padded_row  = row_size + row_padding;

    uint8_t *pixels = malloc((size_t)padded_row * height);
    if (!pixels) {
        fprintf(stderr, "Error: out of memory\n");
        fclose(fp);
        return 1;
    }

    fseek(fp, fh.offset, SEEK_SET);
    if (fread(pixels, padded_row, height, fp) != (size_t)height) {
        fprintf(stderr, "Error: failed to read pixel data\n");
        free(pixels);
        fclose(fp);
        return 1;
    }
    fclose(fp);

    /* ---------- convert to RGB565 ---------- */
    uint16_t *rgb565 = malloc((size_t)width * height * sizeof(uint16_t));
    if (!rgb565) {
        fprintf(stderr, "Error: out of memory\n");
        free(pixels);
        return 1;
    }

    for (int32_t y = 0; y < height; y++) {
        /* BMP stores rows bottom-to-top unless top_down */
        int32_t src_y = top_down ? y : (height - 1 - y);
        uint8_t *row  = pixels + (size_t)src_y * padded_row;

        for (int32_t x = 0; x < width; x++) {
            /* BMP pixel order is BGR */
            uint8_t b = row[x * 3 + 0];
            uint8_t g = row[x * 3 + 1];
            uint8_t r = row[x * 3 + 2];
            rgb565[y * width + x] = rgb_to_565(r, g, b);
        }
    }

    free(pixels);

    /* ---------- write .h output ---------- */
    char id[256];
    make_c_identifier(input_path, id, sizeof(id));

    /* build output filename if not provided */
    char auto_path[512];
    if (!output_path) {
        snprintf(auto_path, sizeof(auto_path), "%s.h", id);
        output_path = auto_path;
    }

    FILE *out = fopen(output_path, "w");
    if (!out) {
        perror("fopen output");
        free(rgb565);
        return 1;
    }

    char guard[270];
    snprintf(guard, sizeof(guard), "%s_H", id);
    for (char *p = guard; *p; p++) {
        if (*p >= 'a' && *p <= 'z')
            *p -= 32;  /* toupper */
    }

    fprintf(out, "#ifndef %s\n", guard);
    fprintf(out, "#define %s\n\n", guard);
    fprintf(out, "#include <stdint.h>\n\n");
    fprintf(out, "/* Generated from %s */\n", input_path);
    fprintf(out, "/* Format: RGB565 (16-bit), little-endian */\n\n");
    fprintf(out, "#define %s_WIDTH  %d\n", id, width);
    fprintf(out, "#define %s_HEIGHT %d\n\n", id, height);
    fprintf(out, "static const uint16_t %s_data[%d] = {\n", id, width * height);

    int32_t total = width * height;
    for (int32_t i = 0; i < total; i++) {
        if (i % 8 == 0)
            fprintf(out, "    ");
        fprintf(out, "0x%04X", rgb565[i]);
        if (i < total - 1)
            fprintf(out, ",");
        if (i % 8 == 7 || i == total - 1)
            fprintf(out, "\n");
        else
            fprintf(out, " ");
    }

    fprintf(out, "};\n\n");
    fprintf(out, "#endif /* %s */\n", guard);

    fclose(out);
    free(rgb565);

    printf("Output: %s (%d pixels, %ld bytes)\n",
           output_path, total, (long)total * 2);

    return 0;
}
