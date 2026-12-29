#include "link.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
State S; void (*link_error)(const char *);
static char host[128]; static int port, fd = -1; static enum { DOWN, DIALING, HELLO, UP } phase; static double next_try, asked, heard;
static char *in; static size_t have, room; static char *whole; static size_t whole_n;
static struct { int id; Answer f; void *arg; double t; } wait_[64]; static int ids;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static struct sockaddr_in where(void) { struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port)}; if (inet_pton(AF_INET, host, &a.sin_addr) != 1) a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); return a; }

static void drop(void) {
    if (fd >= 0) close(fd);
    fd = -1; phase = DOWN; have = 0; free(whole); whole = NULL; whole_n = 0; next_try = now() + 2;
    if (S.online) { S.online = false; S.rev++; }
    for (int i = 0; i < 64; i++) if (wait_[i].f) { Answer f = wait_[i].f; wait_[i].f = NULL; f(NULL, "offline", wait_[i].arg); }
}
static bool put(const char *d, size_t n) { // a few hundred bytes to the same machine: waiting for room is fine
    while (n) { ssize_t k = send(fd, d, n, MSG_NOSIGNAL); if (k > 0) { d += k; n -= k; } else if (errno == EAGAIN) { struct pollfd p = {fd, POLLOUT, 0}; if (poll(&p, 1, 1000) <= 0) return false; } else return false; }
    return true;
}
static void frame(int op, const char *d, size_t n) {
    unsigned char h[14]; int k = 2; h[0] = 0x80 | op;
    if (n < 126) h[1] = 0x80 | n; else if (n < 65536) { h[1] = 0x80 | 126; h[2] = n >> 8; h[3] = n; k = 4; } else { h[1] = 0x80 | 127; for (int i = 0; i < 8; i++) h[2 + i] = (unsigned long long)n >> (56 - 8 * i); k = 10; }
    memset(h + k, 0, 4); k += 4; // the mask key may be zero: nothing between us and Moonraker needs protecting from
    if (!put((char *)h, k) || !put(d, n)) drop();
}
static void said(cJSON *r, const char *e, void *arg);
void rpc(const char *method, cJSON *params, Answer f, void *arg) {
    if (!f) f = said; // no button may fail in silence
    if (phase != UP) { cJSON_Delete(params); if (f) f(NULL, "offline", arg); return; }
    cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "jsonrpc", "2.0"); cJSON_AddStringToObject(o, "method", method); cJSON_AddItemToObject(o, "params", params ? params : cJSON_CreateObject()); cJSON_AddNumberToObject(o, "id", ++ids);
    if (f) { int k = 0; for (int i = 0; i < 64; i++) { if (!wait_[i].f) { k = i; break; } if (wait_[i].t < wait_[k].t) k = i; } wait_[k].id = ids; wait_[k].f = f; wait_[k].arg = arg; wait_[k].t = now(); }
    char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); frame(1, t, strlen(t)); free(t);
}
static void said(cJSON *r, const char *e, void *arg) { (void)r; (void)arg; if (e && link_error) link_error(e); }
void gcode(const char *fmt, ...) { char b[512]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); cJSON *p = cJSON_CreateObject(); cJSON_AddStringToObject(p, "script", b); rpc("printer.gcode.script", p, said, NULL); }

// --- state
static void str(cJSON *o, const char *k, char *to, size_t n) { cJSON *v = cJSON_GetObjectItem(o, k); if (cJSON_IsString(v)) snprintf(to, n, "%s", v->valuestring); }
static void num(cJSON *o, const char *k, double *to) { cJSON *v = cJSON_GetObjectItem(o, k); if (cJSON_IsNumber(v)) *to = v->valuedouble; }
static void whole_num(cJSON *o, const char *k, int *to) { cJSON *v = cJSON_GetObjectItem(o, k); if (cJSON_IsNumber(v)) *to = v->valueint; }
static double fan_raw, fan_min; // Creality's M106 lifts 1..100% to fan_min..255 so that the fan always turns: undo that for the number shown
static void update(cJSON *d) {
    for (cJSON *o = d ? d->child : NULL; o; o = o->next) { const char *k = o->string;
        if (!strcmp(k, "webhooks")) { str(o, "state", S.klippy, sizeof S.klippy); str(o, "state_message", S.msg, sizeof S.msg); }
        else if (!strcmp(k, "print_stats")) { str(o, "state", S.state, sizeof S.state); str(o, "filename", S.file, sizeof S.file); num(o, "print_duration", &S.elapsed); num(o, "total_duration", &S.total);
            cJSON *i = cJSON_GetObjectItem(o, "info"); if (i) { whole_num(i, "current_layer", &S.layer); whole_num(i, "total_layer", &S.layers); } }
        else if (!strcmp(k, "virtual_sdcard")) { num(o, "progress", &S.prog); whole_num(o, "layer", &S.layer); whole_num(o, "layer_count", &S.layers); }
        else if (!strcmp(k, "extruder")) { num(o, "temperature", &S.noz); num(o, "target", &S.noz_t); }
        else if (!strcmp(k, "heater_bed")) { num(o, "temperature", &S.bed); num(o, "target", &S.bed_t); }
        else if (!strcmp(k, "gcode_move")) { num(o, "speed_factor", &S.speed); num(o, "extrude_factor", &S.flow); cJSON *a = cJSON_GetArrayItem(cJSON_GetObjectItem(o, "homing_origin"), 2); if (a) S.zoff = a->valuedouble; a = cJSON_GetArrayItem(cJSON_GetObjectItem(o, "gcode_position"), 2); if (a) S.z = a->valuedouble; }
        else if (!strcmp(k, "toolhead")) str(o, "homed_axes", S.homed, sizeof S.homed);
        else if (!strcmp(k, "fan")) { num(o, "speed", &fan_raw); S.has_fan = true; } else if (!strcmp(k, "output_pin fan0")) { num(o, "value", &fan_raw); S.has_fan = true; } else if (!strcmp(k, "gcode_macro PRINTER_PARAM")) num(o, "fan0_min", &fan_min);
        else if (!strncmp(k, "filament_", 9)) { cJSON *v = cJSON_GetObjectItem(o, "filament_detected"); if (v) S.no_filament = cJSON_IsFalse(v); }
        if (strstr(k, "fan") || strstr(k, "PRINTER_PARAM")) { double v = fan_raw * 255; S.fan = v < 1 ? 0 : fan_min > 0 && fan_min < 255 ? (v > fan_min ? (v - fan_min) / (255 - fan_min) : 0) : fan_raw; }
    }
    S.rev++;
}
static void on_state(cJSON *r, const char *e, void *a) { (void)a; if (!e) update(cJSON_GetObjectItem(r, "status")); }
static void on_objects(cJSON *r, const char *e, void *a) { (void)a; if (e) return;
    static const char *want[] = {"webhooks", "print_stats", "virtual_sdcard", "extruder", "heater_bed", "gcode_move", "toolhead", "fan", "output_pin fan0", "gcode_macro PRINTER_PARAM"};
    cJSON *o = cJSON_CreateObject(), *p = cJSON_CreateObject(), *x; S.has_mesh = S.has_g29 = false;
    cJSON_ArrayForEach(x, cJSON_GetObjectItem(r, "objects")) { const char *k = x->valuestring; bool y = !strncmp(k, "filament_", 9); if (!strcmp(k, "bed_mesh")) S.has_mesh = true; if (!strcmp(k, "gcode_macro G29")) S.has_g29 = true; for (unsigned i = 0; i < sizeof want / sizeof *want; i++) y |= !strcmp(k, want[i]); if (y) cJSON_AddNullToObject(o, k); }
    cJSON_AddItemToObject(p, "objects", o); rpc("printer.objects.subscribe", p, on_state, NULL);
}
static void on_info(cJSON *r, const char *e, void *a) { (void)a; if (!e) { str(r, "state_message", S.msg, sizeof S.msg); S.rev++; } }
static void on_server(cJSON *r, const char *e, void *a) { (void)a; if (e) return;
    snprintf(S.klippy, sizeof S.klippy, "disconnected"); str(r, "klippy_state", S.klippy, sizeof S.klippy); S.online = true; S.rev++;
    if (!strcmp(S.klippy, "ready")) rpc("printer.objects.list", NULL, on_objects, NULL); else rpc("printer.info", NULL, on_info, NULL);
}
static void begin(void) { asked = now(); rpc("server.info", NULL, on_server, NULL); }

static void message(const char *t, size_t n) {
    cJSON *j = cJSON_ParseWithLength(t, n); if (!j) return;
    cJSON *id = cJSON_GetObjectItem(j, "id"), *m = cJSON_GetObjectItem(j, "method");
    if (cJSON_IsNumber(id)) { for (int i = 0; i < 64; i++) if (wait_[i].f && wait_[i].id == id->valueint) { Answer f = wait_[i].f; wait_[i].f = NULL; cJSON *e = cJSON_GetObjectItem(j, "error"), *em = cJSON_GetObjectItem(e, "message"); f(cJSON_GetObjectItem(j, "result"), e ? (cJSON_IsString(em) ? em->valuestring : "error") : NULL, wait_[i].arg); break; } }
    else if (cJSON_IsString(m)) { cJSON *a = cJSON_GetArrayItem(cJSON_GetObjectItem(j, "params"), 0);
        if (!strcmp(m->valuestring, "notify_status_update")) update(a);
        else if (!strncmp(m->valuestring, "notify_klippy", 13)) begin();
        else if (!strcmp(m->valuestring, "notify_gcode_response") && cJSON_IsString(a) && !strncmp(a->valuestring, "!!", 2) && link_error) link_error(a->valuestring + 2); }
    cJSON_Delete(j);
}
static void parse(void) {
    size_t at = 0;
    if (phase == HELLO) { if (have < 12) return; in[have] = 0; char *e = strstr(in, "\r\n\r\n"); if (!e) return; if (strncmp(in + 9, "101", 3)) { drop(); return; } at = e + 4 - in; phase = UP; begin(); }
    while (phase == UP && have - at >= 2) {
        unsigned char *h = (unsigned char *)in + at; size_t n = h[1] & 127, k = 2;
        if (n == 126) { if (have - at < 4) break; n = h[2] << 8 | h[3]; k = 4; } else if (n == 127) { if (have - at < 10) break; n = 0; for (int i = 2; i < 10; i++) n = n << 8 | h[i]; k = 10; }
        if (n > 16u << 20) { drop(); return; }
        if (have - at < k + n) break;
        char *d = in + at + k; int op = h[0] & 15; at += k + n;
        if (op == 8) { drop(); return; } else if (op == 9) frame(10, d, n);
        else if (op <= 2) { if ((h[0] & 128) && !whole) message(d, n); else { whole = realloc(whole, whole_n + n + 1); memcpy(whole + whole_n, d, n); whole_n += n; if (h[0] & 128) { message(whole, whole_n); free(whole); whole = NULL; whole_n = 0; } } }
    }
    if (phase >= HELLO) { memmove(in, in + at, have - at); have -= at; }
}

// --- downloads, on a thread each: a slow file must not freeze the screen
typedef struct Job { char path[768]; Got got; void *arg; char *data; size_t n; struct Job *next; } Job;
static Job *ready; static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void *work(void *v) { Job *j = v; struct sockaddr_in a = where(); int s = socket(AF_INET, SOCK_STREAM, 0); struct timeval t = {12, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
    char *b = NULL; size_t n = 0, r = 0;
    if (!connect(s, (void *)&a, sizeof a)) { char q[1024]; int k = snprintf(q, sizeof q, "GET %s HTTP/1.0\r\nHost: %s:%d\r\nConnection: close\r\n\r\n", j->path, host, port);
        if (send(s, q, k, MSG_NOSIGNAL) == k) for (;;) { if (r - n < 16384) b = realloc(b, (r = r * 2 + 32768) + 1); ssize_t g = recv(s, b + n, r - n, 0); if (g <= 0) break; n += g; if (n > 8u << 20) break; } }
    close(s);
    if (b) { b[n] = 0; char *e = strstr(b, "\r\n\r\n"); if (e && n > 12 && !strncmp(b + 9, "200", 3)) { e += 4; j->n = n - (e - b); memmove(b, e, j->n + 1); j->data = b; } else free(b); }
    pthread_mutex_lock(&lock); j->next = ready; ready = j; pthread_mutex_unlock(&lock); return NULL; }
void fetch(const char *path, Got got, void *arg) { Job *j = calloc(1, sizeof *j); snprintf(j->path, sizeof j->path, "%s", path); j->got = got; j->arg = arg; pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 * 1024); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); if (pthread_create(&t, &a, work, j)) { got(NULL, 0, arg); free(j); } pthread_attr_destroy(&a); }
char *url_enc(const char *s, char *out, size_t n, bool slash) { size_t k = 0; for (; *s && k + 4 < n; s++) { unsigned char c = *s; if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || strchr("-_.~", c) || (slash && c == '/')) out[k++] = c; else k += snprintf(out + k, 4, "%%%02X", c); } out[k] = 0; return out; }

static void on_meta(char *d, size_t n, void *arg) { char *file = arg; cJSON *j = d ? cJSON_ParseWithLength(d, n) : NULL, *r = cJSON_GetObjectItem(j, "result");
    if (r && !strcmp(file, S.meta_for)) { num(r, "estimated_time", &S.est); num(r, "filament_weight_total", &S.grams); whole_num(r, "layer_count", &S.meta_layers); int best = 0; cJSON *t;
        cJSON_ArrayForEach(t, cJSON_GetObjectItem(r, "thumbnails")) { int w = 0; whole_num(t, "width", &w); cJSON *p = cJSON_GetObjectItem(t, "relative_path"); if (cJSON_IsString(p) && w > best && w <= 400) { best = w; char *s = strrchr(file, '/'); snprintf(S.thumb, sizeof S.thumb, "%.*s%s", s ? (int)(s - file + 1) : 0, file, p->valuestring); } }
        S.rev++; }
    cJSON_Delete(j); free(d); free(file); }
void link_meta(const char *file) { if (!strcmp(file, S.meta_for)) return; snprintf(S.meta_for, sizeof S.meta_for, "%s", file); S.est = S.grams = 0; S.meta_layers = 0; S.thumb[0] = 0; if (!*file) return; char e[600], p[700]; snprintf(p, sizeof p, "/server/files/metadata?filename=%s", url_enc(file, e, sizeof e, false)); fetch(p, on_meta, strdup(file)); }
double time_left(void) { double e = !strcmp(S.meta_for, S.file) ? S.est : 0, f = S.prog > .02 && S.elapsed > 60 ? S.elapsed / S.prog - S.elapsed : -1, s = e > 0 ? (e > S.elapsed ? e - S.elapsed : 0) : -1; return f < 0 ? s : s < 0 ? f : f * S.prog + s * (1 - S.prog); }

void link_start(const char *h, int p) { snprintf(host, sizeof host, "%s", h); port = p; S.speed = S.flow = 1; }
void link_poll(void) {
    double t = now();
    pthread_mutex_lock(&lock); Job *j = ready; ready = NULL; pthread_mutex_unlock(&lock);
    while (j) { Job *n = j->next; j->got(j->data, j->n, j->arg); free(j); j = n; }
    if (phase == DOWN) { if (t < next_try) return; struct sockaddr_in a = where(); fd = socket(AF_INET, SOCK_STREAM, 0); fcntl(fd, F_SETFL, O_NONBLOCK); int one = 1; setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); if (connect(fd, (void *)&a, sizeof a) && errno != EINPROGRESS) { drop(); return; } phase = DIALING; heard = t; }
    if (phase == DIALING) { struct pollfd p = {fd, POLLOUT, 0}; int e = 0; socklen_t l = sizeof e; if (poll(&p, 1, 0) <= 0) { if (t - heard > 5) drop(); return; } getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &l); if (e) { drop(); return; }
        char q[400]; int k = snprintf(q, sizeof q, "GET /websocket HTTP/1.1\r\nHost: %s:%d\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGFiYWEtc2NyZWVuLTAwMQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", host, port); if (!put(q, k)) { drop(); return; } phase = HELLO; heard = t; }
    for (;;) { if (room - have < 32768) in = realloc(in, (room = room * 2 + 65536) + 1); ssize_t n = recv(fd, in + have, room - have, 0); if (n > 0) { have += n; heard = t; } else if (n < 0 && errno == EAGAIN) break; else { drop(); return; } if (have > 1u << 19) break; }
    parse();
    if (phase == HELLO && t - heard > 10) drop();
    if (phase == UP && strcmp(S.klippy, "ready") && t - asked > 4) begin();          // Klipper is starting: ask again
    if (phase == UP && t - heard > 20 && t - asked > 20) begin();                     // quiet: is anyone there?
    if (phase == UP && t - heard > 45) drop();
}
