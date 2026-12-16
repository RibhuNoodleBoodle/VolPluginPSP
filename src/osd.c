#include "osd.h"
#include <pspdisplay.h>

#define SCREEN_W 480
#define SCREEN_H 272
#define MAX_VOL  30

/* Minimal 5x7 font covering ASCII 32..90 (' '..'Z') - 5 columns per glyph, LSB at top. */
static const u8 font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */
};

static inline u32 pack_color(int fmt, u32 rgba) {
    u8 r = (u8)(rgba & 0xFF);
    u8 g = (u8)((rgba >> 8) & 0xFF);
    u8 b = (u8)((rgba >> 16) & 0xFF);
    u8 a = (u8)((rgba >> 24) & 0xFF);
    switch (fmt) {
        case PSP_DISPLAY_PIXEL_FORMAT_565:
            return ((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3);
        case PSP_DISPLAY_PIXEL_FORMAT_5551:
            return ((a ? 1 : 0) << 15) | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3);
        case PSP_DISPLAY_PIXEL_FORMAT_4444:
            return ((a >> 4) << 12) | ((b >> 4) << 8) | ((g >> 4) << 4) | (r >> 4);
        default:
            return rgba; /* 8888 ABGR */
    }
}

static void fill_rect(u32 base, int bw, int fmt, int x, int y, int w, int h, u32 rgba) {
    u32 c = pack_color(fmt, rgba);
    int x2 = x + w;
    int y2 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > SCREEN_W) x2 = SCREEN_W;
    if (y2 > SCREEN_H) y2 = SCREEN_H;

    if (fmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
        u32 *fb = (u32 *)base;
        for (int py = y; py < y2; py++) {
            u32 *row = fb + py * bw;
            for (int px = x; px < x2; px++)
                row[px] = c;
        }
    } else {
        u16 *fb = (u16 *)base;
        u16 c16 = (u16)c;
        for (int py = y; py < y2; py++) {
            u16 *row = fb + py * bw;
            for (int px = x; px < x2; px++)
                row[px] = c16;
        }
    }
}

static void draw_text(u32 base, int bw, int fmt, int x, int y, const char *s, u32 rgba) {
    u32 c = pack_color(fmt, rgba);
    while (*s) {
        char ch = *s++;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch >= ' ' && ch <= 'Z') {
            const u8 *glyph = font5x7[ch - ' '];
            for (int col = 0; col < 5; col++) {
                u8 bits = glyph[col];
                int px = x + col;
                if (px < 0 || px >= SCREEN_W) continue;
                for (int row = 0; row < 7; row++) {
                    if (bits & (1 << row)) {
                        int py = y + row;
                        if (py < 0 || py >= SCREEN_H) continue;
                        if (fmt == PSP_DISPLAY_PIXEL_FORMAT_8888)
                            ((u32 *)base)[py * bw + px] = c;
                        else
                            ((u16 *)base)[py * bw + px] = (u16)c;
                    }
                }
            }
        }
        x += 6;
    }
}

void osd_draw_volume(void *topaddr, int bufferwidth, int pixelformat,
                     int vol, int muted, int brightness,
                     int hold_dir, int hold_pct) {
    if (!topaddr || bufferwidth <= 0)
        return;

    /* Write through uncached VRAM alias so no dcache flush is needed. */
    u32 raw = (u32)topaddr;
    u32 phys = raw & 0x0FFFFFFF;
    if (phys < 0x04000000 || phys >= 0x04200000)
        return;
    u32 base = phys | 0x40000000;

    if (vol < 0) vol = 0;
    if (vol > MAX_VOL) vol = MAX_VOL;
    if (brightness < 0) brightness = 0;
    if (brightness > 100) brightness = 100;

    const int bx = 100;
    const int by = 204;
    const int bw = 280;
    const int bh = 56;

    /* Panel background + border (ABGR little-endian: 0xAABBGGRR) */
    fill_rect(base, bufferwidth, pixelformat, bx, by, bw, bh, 0xFF1E1A18);
    fill_rect(base, bufferwidth, pixelformat, bx, by, bw, 1, 0xFFCCCCCC);
    fill_rect(base, bufferwidth, pixelformat, bx, by + bh - 1, bw, 1, 0xFFCCCCCC);
    fill_rect(base, bufferwidth, pixelformat, bx, by, 1, bh, 0xFFCCCCCC);
    fill_rect(base, bufferwidth, pixelformat, bx + bw - 1, by, 1, bh, 0xFFCCCCCC);

    /* Header line */
    draw_text(base, bufferwidth, pixelformat, bx + 8, by + 6, "VOLUME CONTROL MODE", 0xFFFFFFFF);

    char val_str[8];
    if (muted || vol == 0) {
        val_str[0] = 'M'; val_str[1] = 'U'; val_str[2] = 'T'; val_str[3] = 'E'; val_str[4] = '\0';
        draw_text(base, bufferwidth, pixelformat, bx + bw - 32, by + 6, val_str, 0xFF4040FF);
    } else {
        val_str[0] = (char)('0' + (vol / 10));
        val_str[1] = (char)('0' + (vol % 10));
        val_str[2] = '/';
        val_str[3] = '3';
        val_str[4] = '0';
        val_str[5] = '\0';
        draw_text(base, bufferwidth, pixelformat, bx + bw - 38, by + 6, val_str, 0xFF60E060);
    }

    /* 30-segment volume bar */
    const int bar_x = bx + 20;
    const int bar_y = by + 17;
    const int seg_w = 6;
    const int seg_step = 8; /* 30 * 8 = 240px */
    const int seg_h = 10;
    for (int i = 0; i < MAX_VOL; i++) {
        u32 col = 0xFF444444;
        if (!muted && i < vol)
            col = (i >= 24) ? 0xFF40B0FF : 0xFF50E050;
        fill_rect(base, bufferwidth, pixelformat,
                  bar_x + i * seg_step, bar_y, seg_w, seg_h, col);
    }

    /* Optional 5-second hold progress bar */
    if (hold_dir != 0 && hold_pct > 0) {
        int fill_w = ((bw - 20) * hold_pct) / 100;
        u32 hcol = (hold_dir < 0) ? 0xFF4040FF : 0xFF40D0FF;
        fill_rect(base, bufferwidth, pixelformat, bx + 10, by + 29, bw - 20, 2, 0xFF333333);
        fill_rect(base, bufferwidth, pixelformat, bx + 10, by + 29, fill_w, 2, hcol);
    }

    /* Brightness row */
    char brt_str[10];
    brt_str[0] = 'B'; brt_str[1] = 'R'; brt_str[2] = 'T'; brt_str[3] = ':';
    brt_str[4] = (brightness >= 100) ? '1' : ' ';
    brt_str[5] = (brightness >= 10) ? (char)('0' + ((brightness / 10) % 10)) : ' ';
    brt_str[6] = (char)('0' + (brightness % 10));
    brt_str[7] = '%';
    brt_str[8] = '\0';
    draw_text(base, bufferwidth, pixelformat, bx + 8, by + 35, brt_str, 0xFF60E0FF);

    const int bbar_x = bx + 68;
    const int bbar_w = bw - 78;
    int bfill = (bbar_w * brightness) / 100;
    fill_rect(base, bufferwidth, pixelformat, bbar_x, by + 36, bbar_w, 5, 0xFF444444);
    fill_rect(base, bufferwidth, pixelformat, bbar_x, by + 36, bfill, 5, 0xFF50D8FF);

    draw_text(base, bufferwidth, pixelformat, bx + 8, by + 45,
              "</>:VOL  U/D:BRT  HOLD 5S:MUTE/MAX  HOME:EXIT", 0xFFB0B0B0);
}
