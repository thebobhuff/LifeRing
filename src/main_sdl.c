#include "port.h"
#include "ui.h"

#include "lvgl.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 480
#define H 480

static uint16_t fb[W * H] __attribute__((aligned(64)));
static uint32_t manual_tick;
static int use_manual_tick;
static int mouse_x;
static int mouse_y;
static int mouse_down;
static int enter_down;

static uint32_t tick_cb(void)
{
    if (use_manual_tick) return manual_tick;
    return SDL_GetTicks();
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px)
{
    (void)area;
    (void)px;
    lv_display_flush_ready(disp);
}

static void pointer_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    int dx = mouse_x - W / 2;
    int dy = mouse_y - H / 2;
    int inside = dx * dx + dy * dy <= 234 * 234;
    data->point.x = mouse_x;
    data->point.y = mouse_y;
    data->state = (mouse_down && inside) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static void pixel_rgb(int x, int y, uint8_t *r, uint8_t *g, uint8_t *b)
{
    int dx = x - W / 2;
    int dy = y - H / 2;
    int r2 = dx * dx + dy * dy;
    if (r2 > 234 * 234) {
        *r = *g = *b = 6;
        return;
    }
    uint16_t p = fb[y * W + x];
    *r = (uint8_t)(((p >> 11) & 31) << 3);
    *g = (uint8_t)(((p >> 5) & 63) << 2);
    *b = (uint8_t)((p & 31) << 3);
    *r |= *r >> 5;
    *g |= *g >> 6;
    *b |= *b >> 5;
    if (r2 > 226 * 226) {
        *r = 48;
        *g = 52;
        *b = 68;
    }
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int)(crc & 1));
    }
    return crc;
}

static void be32(FILE *f, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    fwrite(b, 1, 4, f);
}

static void png_chunk(FILE *f, const char *type, const uint8_t *data, size_t n)
{
    be32(f, (uint32_t)n);
    fwrite(type, 1, 4, f);
    if (n) fwrite(data, 1, n, f);
    uint32_t crc = crc32_update(0xFFFFFFFFu, (const uint8_t *)type, 4);
    if (n) crc = crc32_update(crc, data, n);
    be32(f, ~crc);
}

static int write_png(const char *path)
{
    size_t raw_n = (size_t)H * (1 + W * 3);
    uint8_t *raw = malloc(raw_n);
    if (!raw) return 0;
    for (int y = 0; y < H; y++) {
        uint8_t *row = raw + (size_t)y * (1 + W * 3);
        row[0] = 0;
        for (int x = 0; x < W; x++) {
            uint8_t r, g, b;
            pixel_rgb(x, y, &r, &g, &b);
            row[1 + x * 3] = r;
            row[2 + x * 3] = g;
            row[3 + x * 3] = b;
        }
    }
    size_t cap = raw_n + raw_n / 65535 * 5 + 64;
    uint8_t *z = malloc(cap);
    if (!z) {
        free(raw);
        return 0;
    }
    size_t o = 0;
    z[o++] = 0x78;
    z[o++] = 0x01;
    size_t left = raw_n;
    size_t at = 0;
    while (left) {
        size_t n = left > 65535 ? 65535 : left;
        z[o++] = (left == n) ? 1 : 0;
        z[o++] = (uint8_t)(n & 255);
        z[o++] = (uint8_t)((n >> 8) & 255);
        uint16_t nlen = (uint16_t)~(uint16_t)n;
        z[o++] = (uint8_t)(nlen & 255);
        z[o++] = (uint8_t)((nlen >> 8) & 255);
        memcpy(z + o, raw + at, n);
        o += n;
        at += n;
        left -= n;
    }
    uint32_t s1 = 1, s2 = 0;
    for (size_t i = 0; i < raw_n; i++) {
        s1 = (s1 + raw[i]) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    uint32_t ad = (s2 << 16) | s1;
    z[o++] = (uint8_t)(ad >> 24);
    z[o++] = (uint8_t)(ad >> 16);
    z[o++] = (uint8_t)(ad >> 8);
    z[o++] = (uint8_t)ad;
    free(raw);

    FILE *f = fopen(path, "wb");
    if (!f) {
        free(z);
        return 0;
    }
    const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    uint8_t ihdr[13] = {0, 0, 1, 224, 0, 0, 1, 224, 8, 2, 0, 0, 0};
    png_chunk(f, "IHDR", ihdr, 13);
    png_chunk(f, "IDAT", z, o);
    png_chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(z);
    return 1;
}

static void present(SDL_Renderer *ren, SDL_Texture *tex)
{
    uint16_t *pix = NULL;
    int pitch = 0;
    if (SDL_LockTexture(tex, NULL, (void **)&pix, &pitch) != 0) return;
    for (int y = 0; y < H; y++) {
        uint16_t *row = (uint16_t *)((uint8_t *)pix + y * pitch);
        for (int x = 0; x < W; x++) {
            uint8_t r, g, b;
            pixel_rgb(x, y, &r, &g, &b);
            row[x] = rgb565(r, g, b);
        }
    }
    SDL_UnlockTexture(tex);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

static void pump_frame(void)
{
    lv_timer_handler();
}

static int run_headless(const char *shot, const char *gif)
{
    use_manual_tick = 1;
    int frames = gif ? 120 : 36;
    char frame_path[256];
    for (int f = 0; f < frames; f++) {
        manual_tick += 16;
        if (gif && f > 16 && f < 78) {
            if (f < 42) {
                if (f % 5 == 0) lr_port_add_detents(-1);
            } else {
                lr_port_add_detents(-1);
            }
        }
        pump_frame();
        if (gif && f % 2 == 0) {
            snprintf(frame_path, sizeof frame_path, "/tmp/lifering-frames/f%03d.png", f / 2);
            write_png(frame_path);
        }
    }
    if (shot) {
        if (!write_png(shot)) {
            fprintf(stderr, "LifeRing: could not write %s\n", shot);
            return 1;
        }
        printf("wrote %s\n", shot);
    }
    return 0;
}

static int run_window(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *win = SDL_CreateWindow("LifeRing", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, 0);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, W, H);
    fprintf(stderr,
            "LifeRing  wheel or left/right: knob    enter: press    hold enter: back\n"
            "         click and drag: touch        u: undo    n: next turn    m: menu\n");
    int quit = 0;
    while (!quit) {
        lr_port_set_knob_down(enter_down, SDL_GetTicks());
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) quit = 1;
            else if (e.type == SDL_MOUSEMOTION) {
                mouse_x = e.motion.x;
                mouse_y = e.motion.y;
            } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                mouse_down = 1;
                mouse_x = e.button.x;
                mouse_y = e.button.y;
            } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
                mouse_down = 0;
            } else if (e.type == SDL_MOUSEWHEEL) {
                int d = e.wheel.y;
                if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) d = -d;
                if (d > 3) d = 3;
                if (d < -3) d = -3;
                lr_port_add_detents(d);
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_RETURN || k == SDLK_SPACE) enter_down = 1;
                else if (k == SDLK_LEFT || k == SDLK_DOWN) lr_port_add_detents(-1);
                else if (k == SDLK_RIGHT || k == SDLK_UP) lr_port_add_detents(1);
                else if (k == SDLK_ESCAPE) ui_shortcut(27);
                else if (k == SDLK_BACKSPACE) ui_shortcut(8);
                else if (k >= SDLK_a && k <= SDLK_z) ui_shortcut((int)k);
                else if (k >= SDLK_1 && k <= SDLK_6) ui_shortcut((int)k);
            } else if (e.type == SDL_KEYDOWN && e.key.repeat) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_LEFT || k == SDLK_DOWN) lr_port_add_detents(-1);
                else if (k == SDLK_RIGHT || k == SDLK_UP) lr_port_add_detents(1);
            } else if (e.type == SDL_KEYUP) {
                if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_SPACE) enter_down = 0;
            }
        }
        pump_frame();
        present(ren, tex);
        SDL_Delay(16);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

int main(int argc, char **argv)
{
    const char *demo = NULL;
    const char *shot = NULL;
    const char *gif = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--demo") == 0 && i + 1 < argc) demo = argv[++i];
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot = argv[++i];
        else if (strcmp(argv[i], "--gif") == 0 && i + 1 < argc) gif = argv[++i];
        else if (strcmp(argv[i], "--help") == 0) {
            printf("LifeRing\n  --demo standard2|commander4|damage|menu|spin\n  --shot file.png\n  --gif file.gif\n");
            return 0;
        }
    }
    if (shot || gif) setenv("LIFERING_NO_SAVE", "1", 1);

    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *disp = lv_display_create(W, H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, pointer_read);

    if (demo) ui_set_demo(demo);
    else if (gif) ui_set_demo("spin");
    ui_init();

    if (shot || gif) return run_headless(shot, gif);
    return run_window();
}
