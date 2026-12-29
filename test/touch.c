// The KE's touch glass without the KE: raw samples through a pipe, with its real calibration. Built and run by test/touch.sh
#include "../src/hw.c"
#include <assert.h>
static int out; static uint32_t clk; static uint32_t tick(void) { return clk; } static void ev(int t, int c, int v) { struct input_event e = {.type = t, .code = c, .value = v}; e.input_event_sec = clk / 1000; e.input_event_usec = clk % 1000 * 1000; if (write(out, &e, sizeof e) != sizeof e) abort(); }
static void raw(double x, double y, int *a, int *b) { double p = x * cal[6] - cal[2], q = y * cal[6] - cal[5], k = cal[0] * cal[4] - cal[1] * cal[3]; *a = (p * cal[4] - q * cal[1]) / k; *b = (q * cal[0] - p * cal[3]) / k; }
static void sample(double X, double Y, bool d) { int a, b; raw(X, Y, &a, &b); ev(EV_ABS, ABS_X, a); ev(EV_ABS, ABS_Y, b); ev(EV_KEY, BTN_TOUCH, d); ev(EV_SYN, SYN_REPORT, 0); }
static int look(int *x, int *y) { int pressed = 0; lv_indev_data_t d; do { memset(&d, 0, sizeof d); read_touch(NULL, &d); if (d.state == LV_INDEV_STATE_PRESSED) { pressed++; *x = d.point.x; *y = d.point.y; } } while (d.continue_reading); return d.state == LV_INDEV_STATE_PRESSED ? 100 + pressed : pressed; }
int main(void) {
    lv_tick_set_cb(tick); int p[2]; if (pipe(p)) return 1; fcntl(p[0], F_SETFL, O_NONBLOCK); touch = p[0]; out = p[1]; W = 480; H = 272; turn = 3; FILE *f = fopen("/tmp/pc", "w"); fputs("8398 -55 -965528 -153 4911 -1284688 65536 480 272 0", f); fclose(f); find_cal("/tmp/pc"); assert(calibrated);
    int x = -1, y = -1; double at[][2] = {{40, 30}, {136, 450}, {250, 240}, {10, 470}};
    for (int i = 0; i < 4; i++) { double X = at[i][1], Y = H - 1 - at[i][0]; // where that place of the upright page is on the glass
        sample(X + 60, Y - 50, 1); for (int k = 0; k < 4; k++) sample(X, Y, 1); sample(X - 70, Y + 40, 1); sample(X, Y, 0); // wild first and last, all inside one look
        int r = look(&x, &y); printf("short tap at %.0f,%.0f -> %d,%d presses %d\n", at[i][0], at[i][1], x, y, r); assert(r == 1 && abs(x - (int) at[i][0]) <= 3 && abs(y - (int) at[i][1]) <= 3); assert(look(&x, &y) == 0); }
    sample(100, 100, 1); sample(100, 100, 1); sample(100, 100, 1); assert(look(&x, &y) == 101); assert(look(&x, &y) == 101); for (int i = 0; i < 20; i++) sample(100 + i * 10, 100, 1); assert(look(&x, &y) == 101); printf("drag %d,%d\n", x, y); assert(y > 270 && x == H - 1 - 100); sample(300, 100, 0); int r = look(&x, &y); assert(r < 100 && look(&x, &y) == 0);
    sample(100, 100, 1); sample(100, 100, 0); assert(look(&x, &y) == 0); 
    // the same spot again: the kernel sends the press and the release, and no place in between
    sample(200, 90, 1); ev(EV_KEY, BTN_TOUCH, 1); assert(look(&x, &y) == 0); clk += 70; r = look(&x, &y); assert(r == 101 && abs(y - 200) <= 3 && abs(x - (H - 1 - 90)) <= 3); clk += 30; ev(EV_KEY, BTN_TOUCH, 0); ev(EV_SYN, SYN_REPORT, 0); r = look(&x, &y); assert(r < 100); assert(look(&x, &y) == 0); // held
    for (int i = 0; i < 3; i++) { clk += 200; ev(EV_KEY, BTN_TOUCH, 1); ev(EV_SYN, SYN_REPORT, 0); clk += 50; ev(EV_KEY, BTN_TOUCH, 0); ev(EV_SYN, SYN_REPORT, 0); assert(look(&x, &y) == 1); assert(abs(y - 200) <= 3); assert(look(&x, &y) == 0); } // short, seen only when it is over
    clk += 200; sample(100, 100, 1); clk += 10; sample(300, 100, 0); assert(look(&x, &y) == 0); // a spark, not a finger
    puts("touch ok"); return 0; }
