#include "hw.h"
#include "lvgl.h"
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
static uint8_t *mem; static int W, H, bits, stride, turn, touch = -1, minx, maxx = 1, miny, maxy = 1; static lv_display_t *disp;
static bool down; static int tx, ty; static bool fake; static char light[300]; static int full;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    const uint32_t *s = (void *)px; int w = lv_area_get_width(a);
    for (int y = a->y1; y <= a->y2; y++, s += w) {
        int dx = turn == 0 ? 1 : turn == 2 ? -1 : 0, dy = turn == 1 ? 1 : turn == 3 ? -1 : 0; // where one step to the right goes on the glass
        int X = turn == 0 ? a->x1 : turn == 1 ? W - 1 - y : turn == 2 ? W - 1 - a->x1 : y, Y = turn == 0 ? y : turn == 1 ? a->x1 : turn == 2 ? H - 1 - y : H - 1 - a->x1;
        uint8_t *o = mem + Y * stride + X * bits / 8; int step = dy * stride + dx * bits / 8;
        if (bits == 32) { if (step == 4) memcpy(o, s, w * 4); else for (int i = 0; i < w; i++, o += step) *(uint32_t *)o = s[i]; }
        else for (int i = 0; i < w; i++, o += step) *(uint16_t *)o = (s[i] >> 8 & 0xF800) | (s[i] >> 5 & 0x7E0) | (s[i] >> 3 & 0x1F);
    }
    lv_display_flush_ready(d);
}
static void read_touch(lv_indev_t *i, lv_indev_data_t *d) { (void)i;
    static int rx, ry; struct input_event e;
    if (touch >= 0) { while (read(touch, &e, sizeof e) == sizeof e) {
            if (e.type == EV_ABS) { if (e.code == ABS_X || e.code == ABS_MT_POSITION_X) rx = e.value; else if (e.code == ABS_Y || e.code == ABS_MT_POSITION_Y) ry = e.value; else if (e.code == ABS_MT_TRACKING_ID) down = e.value >= 0; }
            else if (e.type == EV_KEY && e.code == BTN_TOUCH) down = e.value; }
        int x = (long)(rx - minx) * (W - 1) / (maxx - minx), y = (long)(ry - miny) * (H - 1) / (maxy - miny);
        tx = turn == 0 ? x : turn == 1 ? y : turn == 2 ? W - 1 - x : H - 1 - y; ty = turn == 0 ? y : turn == 1 ? W - 1 - x : turn == 2 ? H - 1 - y : x; }
    d->point.x = tx; d->point.y = ty; d->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
void hw_touch(bool d, int x, int y) { down = d; tx = x; ty = y; }
static void find_touch(void) { for (int i = 0; i < 16; i++) { char p[40]; snprintf(p, sizeof p, "/dev/input/event%d", i); int f = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC); if (f < 0) continue;
        struct input_absinfo x, y; int mt = !ioctl(f, EVIOCGABS(ABS_MT_POSITION_X), &x) && x.maximum > 0; int cx = mt ? ABS_MT_POSITION_X : ABS_X, cy = mt ? ABS_MT_POSITION_Y : ABS_Y;
        if (!ioctl(f, EVIOCGABS(cx), &x) && !ioctl(f, EVIOCGABS(cy), &y) && x.maximum > x.minimum && y.maximum > y.minimum) { touch = f; minx = x.minimum; maxx = x.maximum; miny = y.minimum; maxy = y.maximum; printf("touch %s x %d..%d y %d..%d\n", p, minx, maxx, miny, maxy); return; }
        close(f); } }
static void find_light(void) { DIR *d = opendir("/sys/class/backlight"); struct dirent *e; while (d && (e = readdir(d))) if (e->d_name[0] != '.') { snprintf(light, sizeof light, "/sys/class/backlight/%.200s/brightness", e->d_name); FILE *f = fopen(light, "r"); if (!f || fscanf(f, "%d", &full) != 1 || full <= 0) light[0] = 0; if (f) fclose(f); } if (d) closedir(d); }
bool hw_can_sleep(void) { return light[0] != 0; }
void hw_light(bool on) { if (!light[0]) return; FILE *f = fopen(light, "w"); if (f) { fprintf(f, "%d", on ? full : 0); fclose(f); } }
void hw_turn(int t) { turn = t & 3; lv_display_set_resolution(disp, turn & 1 ? H : W, turn & 1 ? W : H); lv_obj_invalidate(lv_screen_active()); }
bool hw_start(const char *fb, int w, int h, int b, int t) {
    int f = open(fb, O_RDWR | (w ? O_CREAT : 0) | O_CLOEXEC, 0644); if (f < 0) { perror(fb); return false; }
    size_t size;
    if (w) { W = w; H = h; bits = b; stride = w * b / 8; size = stride * h; fake = true; if (ftruncate(f, size)) return false; }
    else { struct fb_var_screeninfo v; struct fb_fix_screeninfo x; if (ioctl(f, FBIOGET_VSCREENINFO, &v) || ioctl(f, FBIOGET_FSCREENINFO, &x)) { perror(fb); return false; }
        W = v.xres; H = v.yres; bits = v.bits_per_pixel; stride = x.line_length; size = x.smem_len; v.xoffset = v.yoffset = 0; ioctl(f, FBIOPAN_DISPLAY, &v); printf("screen %dx%d, %d bits, line %d\n", W, H, bits, stride); }
    if (bits != 32 && bits != 16) { fprintf(stderr, "screen with %d bits per pixel is not supported\n", bits); return false; }
    mem = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); if (mem == MAP_FAILED) { perror("mmap"); return false; }
    turn = t & 3; int cw = turn & 1 ? H : W, ch = turn & 1 ? W : H; size_t n = 480 * 60 * 4;
    disp = lv_display_create(cw, ch); lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888); lv_display_set_flush_cb(disp, flush); lv_display_set_buffers(disp, aligned_alloc(64, n), NULL, n, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *i = lv_indev_create(); lv_indev_set_type(i, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(i, read_touch); lv_indev_set_scroll_limit(i, 14);
    if (!fake) { find_touch(); find_light(); }
    return true;
}
