// tabaqa-screen [--conf file] [--host 127.0.0.1] [--port 7125] [--fb /dev/fb0] [--test WxHxBITS]
// With --test the picture goes to a plain file and touches come from standard input: "tap x y", "drag x y x y", "wait ms".
#include "hw.h"
#include "link.h"
#include "lvgl.h"
#include "ui.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static const char *conf = "/usr/data/tabaqa-screen/conf.json";
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000u + t.tv_nsec / 1000000; }
void conf_save(void) { char tmp[300]; snprintf(tmp, sizeof tmp, "%s.new", conf); FILE *f = fopen(tmp, "w"); if (!f) return; fprintf(f, "{\"arabic\": %s, \"dark\": %s, \"ssh\": %s, \"turn\": %d}\n", C.ar ? "true" : "false", C.dark ? "true" : "false", C.ssh ? "true" : "false", C.turn); if (!fclose(f)) rename(tmp, conf); }
static void conf_load(void) { char b[512] = ""; FILE *f = fopen(conf, "r"); if (!f) return; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); cJSON *j = cJSON_ParseWithLength(b, n), *x; if ((x = cJSON_GetObjectItem(j, "arabic"))) C.ar = cJSON_IsTrue(x); if ((x = cJSON_GetObjectItem(j, "dark"))) C.dark = cJSON_IsTrue(x); if ((x = cJSON_GetObjectItem(j, "ssh"))) C.ssh = cJSON_IsTrue(x); if (cJSON_IsNumber(x = cJSON_GetObjectItem(j, "turn"))) C.turn = x->valueint & 3; cJSON_Delete(j); }
static const char *ssh_file(void) { const char *p = getenv("TABAQA_SSH"); return p ? p : "/etc/init.d/S50dropbear"; }
bool ssh_there(void) { return !access(ssh_file(), X_OK); }
void ssh_set(bool on) { if (!ssh_there()) return; char c[300]; snprintf(c, sizeof c, "%s %s </dev/null >/dev/null 2>&1 &", ssh_file(), on ? "restart" : "stop"); if (system(c)) {} } // "start" is switched off in Creality's file
static void spin(uint32_t n) { uint32_t end = ms() + n; do { link_poll(); ui_poll(); uint32_t w = lv_timer_handler(); usleep((w > 15 ? 15 : w < 3 ? 3 : w) * 1000); } while ((int32_t)(end - ms()) > 0); }
static void test(void) { char l[200]; int a, b, c, d; while (fgets(l, sizeof l, stdin)) {
        if (sscanf(l, "tap %d %d", &a, &b) == 2) { hw_touch(true, a, b); spin(90); hw_touch(false, a, b); spin(250); }
        else if (sscanf(l, "drag %d %d %d %d", &a, &b, &c, &d) == 4) { for (int i = 0; i <= 12; i++) { hw_touch(true, a + (c - a) * i / 12, b + (d - b) * i / 12); spin(20); } hw_touch(false, c, d); spin(500); }
        else if (sscanf(l, "wait %d", &a) == 1) spin(a);
        printf("ok\n"); fflush(stdout); } }
int main(int n, char **v) {
    const char *host = "127.0.0.1", *fb = "/dev/fb0", *t = NULL; int port = 7125, w = 0, h = 0, bits = 0;
    for (int i = 1; i + 1 < n; i += 2) if (!strcmp(v[i], "--conf")) conf = v[i + 1]; else if (!strcmp(v[i], "--host")) host = v[i + 1]; else if (!strcmp(v[i], "--port")) port = atoi(v[i + 1]); else if (!strcmp(v[i], "--fb")) fb = v[i + 1]; else if (!strcmp(v[i], "--test")) t = v[i + 1];
    signal(SIGPIPE, SIG_IGN); setvbuf(stdout, NULL, _IOLBF, 0); if (t && sscanf(t, "%dx%dx%d", &w, &h, &bits) != 3) return 2;
    lv_init(); lv_tick_set_cb(ms); conf_load();
    if (!hw_start(fb, w, h, bits, C.turn < 0 ? 0 : C.turn)) return 1;
    if (C.turn < 0) { C.turn = lv_display_get_horizontal_resolution(NULL) > lv_display_get_vertical_resolution(NULL) ? 3 : 0; hw_turn(C.turn); } // stand upright on a lying screen; 3 is how the KE is mounted
    if (C.ssh) ssh_set(true);
    link_error = ui_say; link_start(host, port); ui_start();
    if (t) test(); else for (;;) spin(1000);
}
