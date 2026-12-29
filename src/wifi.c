// Nothing is written to the printer's Wi-Fi file until a new network has really answered; a wrong password costs a few seconds, not the connection.
#include "wifi.h"
#include "cJSON.h"
#include <ctype.h>
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
Wifi W; void (*wifi_done)(const char *, bool);
static int fd = -1, want = -1, old = -1; static bool fresh; static double until, next, look[3], renew;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int dial(int kind, const char *path, int ms) { struct sockaddr_un a = {.sun_family = AF_UNIX}; snprintf(a.sun_path, sizeof a.sun_path, "%s", path); int s = socket(AF_UNIX, kind | SOCK_CLOEXEC, 0); if (s < 0) return -1; struct timeval t = {ms / 1000, ms % 1000 * 1000}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
    if (kind == SOCK_DGRAM) { struct sockaddr_un me = {.sun_family = AF_UNIX}; snprintf(me.sun_path, sizeof me.sun_path, "/tmp/tabaqa-wifi-%d", (int)getpid()); unlink(me.sun_path); if (bind(s, (void *)&me, sizeof me)) { close(s); return -1; } }
    if (connect(s, (void *)&a, sizeof a)) { close(s); return -1; } return s; }
static const char *say(const char *cmd) { // one question, one answer; "" when there is none
    static char b[4200]; const char *p = getenv("TABAQA_WPA"); b[0] = 0;
    for (int go = 0; go < 2; go++) {
        if (fd < 0) fd = dial(SOCK_DGRAM, p ? p : "/var/run/wpa_supplicant/wlan0", 700);
        if (fd < 0) break;
        while (recv(fd, b, sizeof b, MSG_DONTWAIT) > 0) {} // an answer that came too late last time
        b[0] = 0; if (send(fd, cmd, strlen(cmd), 0) > 0) { ssize_t n = recv(fd, b, sizeof b - 1, 0); b[n > 0 ? n : 0] = 0; if (n > 0) break; }
        close(fd); fd = -1; } // wpa_supplicant was restarted
    W.there = b[0] != 0; return b; }
static bool ok(const char *cmd) { return !strncmp(say(cmd), "OK", 2); }
static bool okf(const char *f, int id) { char b[64]; snprintf(b, sizeof b, f, id); return ok(b); }
static void plain(const char *s, char *o, size_t n) { size_t k = 0; for (; *s && k + 1 < n; s++) { if (*s != '\\' || !s[1]) { o[k++] = *s; continue; } s++; unsigned x; if (*s == 'x' && isxdigit((unsigned char)s[1]) && isxdigit((unsigned char)s[2])) { sscanf(s + 1, "%2x", &x); s += 2; o[k++] = (char)x; } else o[k++] = *s == 'n' ? '\n' : *s == 'r' ? '\r' : *s == 't' ? '\t' : *s == 'e' ? 27 : *s; } o[k] = 0; }
static char *field(char **p, char end) { char *s = *p, *e = s ? strchr(s, end) : NULL; if (e) *e++ = 0; *p = e; return s ? s : ""; }
static int order(const void *a, const void *b) { const Net *x = a, *y = b; int i = x->now * 1000 + (x->id >= 0) * 500 + x->dbm, j = y->now * 1000 + (y->id >= 0) * 500 + y->dbm; return j - i; }
static void read_list(void) {
    static Net l[32]; char b[4200], *p = b; int n = 0; memset(l, 0, sizeof l); snprintf(b, sizeof b, "%s", say("SCAN_RESULTS")); if (!W.there) { W.count = 0; W.rev++; return; }
    field(&p, '\n'); while (p && *p) { char *r = field(&p, '\n'); field(&r, '\t'); field(&r, '\t'); int dbm = atoi(field(&r, '\t')); char *f = field(&r, '\t'), name[33]; plain(r ? r : "", name, sizeof name); if (!name[0]) continue;
        int i = 0; while (i < n && strcmp(l[i].name, name)) i++;
        if (i == 32) continue;
        if (i < n) { if (dbm > l[i].dbm) l[i].dbm = dbm; continue; }
        n++; strcpy(l[i].name, name); l[i].dbm = dbm; l[i].id = -1; l[i].lock = strstr(f, "PSK") ? PASS : strstr(f, "WPA") || strstr(f, "WEP") || strstr(f, "RSN") || strstr(f, "SAE") || strstr(f, "OWE") ? OTHER : OPEN; }
    snprintf(b, sizeof b, "%s", say("LIST_NETWORKS")); p = b; field(&p, '\n'); while (p && *p) { char *r = field(&p, '\n'), *id = field(&r, '\t'), name[33]; plain(field(&r, '\t'), name, sizeof name); for (int i = 0; i < n; i++) if (!strcmp(l[i].name, name)) { bool cur = r && strstr(r, "[CURRENT]"); if (l[i].id < 0 || cur) l[i].id = atoi(id); l[i].now |= cur; } }
    qsort(l, n, sizeof *l, order); memcpy(W.n, l, sizeof l); W.count = n; W.rev++; }
void wifi_scan(void) { say("SCAN"); double t = now(); look[0] = t + .1; look[1] = t + 3; look[2] = t + 7; } // what it already knows, then what it finds
static int top(void) { char b[4200], *p = b, q[48]; int m = 0; snprintf(b, sizeof b, "%s", say("LIST_NETWORKS")); field(&p, '\n'); while (p && *p) { snprintf(q, sizeof q, "GET_NETWORK %d priority", atoi(field(&p, '\n'))); int v = atoi(say(q)); if (v > m) m = v; } return m; }
static int status(const char *key, char *o, size_t n) { char b[4200], *p = b; size_t k = strlen(key); o[0] = 0; snprintf(b, sizeof b, "%s", say("STATUS")); while (p && *p) { char *r = field(&p, '\n'); if (!strncmp(r, key, k) && r[k] == '=') { snprintf(o, n, "%s", r + k + 1); return 1; } } return 0; }
bool wifi_join(const Net *n, const char *pass) {
    char c[256], v[16]; if (want >= 0 || n->lock == OTHER) return false;
    old = status("id", v, sizeof v) ? atoi(v) : -1; fresh = n->id < 0; int id = n->id, best = top();
    if (fresh) { const char *a = say("ADD_NETWORK"); if (!isdigit((unsigned char)a[0])) return false; id = atoi(a); int k = snprintf(c, sizeof c, "SET_NETWORK %d ssid ", id); for (const char *s = n->name; *s; s++) k += snprintf(c + k, sizeof c - k, "%02x", (unsigned char)*s); bool good = ok(c);
        if (n->lock == OPEN) good &= okf("SET_NETWORK %d key_mgmt NONE", id); else { size_t l = strlen(pass); snprintf(c, sizeof c, l == 64 ? "SET_NETWORK %d psk %s" : "SET_NETWORK %d psk \"%s\"", id, pass); good &= l >= 8 && l <= 64 && ok(c); memset(c, 0, sizeof c); }
        if (!good) { okf("REMOVE_NETWORK %d", id); return false; } }
    snprintf(c, sizeof c, "SET_NETWORK %d priority %d", id, best + 1); ok(c); // the one chosen last wins from now on
    if (!okf("SELECT_NETWORK %d", id)) { if (fresh) okf("REMOVE_NETWORK %d", id); ok("ENABLE_NETWORK all"); return false; }
    want = id; until = now() + 25; next = now() + 1; snprintf(W.joining, sizeof W.joining, "%s", n->name); W.rev++; return true; }
static void dhcp(int sig) { if (getenv("TABAQA_WPA")) return; DIR *d = opendir("/proc"); struct dirent *e; if (!d) return; while ((e = readdir(d))) { int pid = atoi(e->d_name); char p[64], b[32] = ""; if (pid < 2) continue; snprintf(p, sizeof p, "/proc/%d/comm", pid); FILE *f = fopen(p, "r"); if (!f) continue; if (fgets(b, sizeof b, f) && !strcmp(b, "udhcpc\n")) kill(pid, sig); fclose(f); } closedir(d); }
static void finish(bool good) {
    char name[33]; strcpy(name, W.joining); int id = want; want = -1; W.joining[0] = 0;
    if (!good) { if (fresh) okf("REMOVE_NETWORK %d", id); if (old >= 0 && old != id) okf("SELECT_NETWORK %d", old); }
    ok("ENABLE_NETWORK all"); // choosing one had switched the others off
    if (good) { ok("SAVE_CONFIG"); if (old != id) { dhcp(SIGUSR2); renew = now() + 1; } } else if (old < 0 || old == id) ok("REASSOCIATE");
    wifi_scan(); W.rev++; if (wifi_done) wifi_done(name, good); }
void wifi_poll(void) {
    double t = now(); if (renew && t > renew) { renew = 0; dhcp(SIGUSR1); }
    for (int i = 0; i < 3; i++) if (look[i] && t > look[i] && want < 0) { look[i] = 0; read_list(); }
    if (want < 0 || t < next) return;
    next = t + 1; char st[32], id[16], b[4200], *p = b; status("wpa_state", st, sizeof st); status("id", id, sizeof id);
    if (!strcmp(st, "COMPLETED") && atoi(id) == want) { finish(true); return; }
    snprintf(b, sizeof b, "%s", say("LIST_NETWORKS")); field(&p, '\n'); while (p && *p) { char *r = field(&p, '\n'); if (atoi(r) == want && strstr(r, "[TEMP-DISABLED]")) { finish(false); return; } } // refused: the password
    if (t > until) finish(false); }
void wifi_forget(const Net *n) { if (n->id >= 0 && want < 0 && okf("REMOVE_NETWORK %d", n->id)) ok("SAVE_CONFIG"); wifi_scan(); }
void tailscale_address(char *b, size_t n) { // asked at most every few seconds; the page only shows it
    static char last[48]; static double at; double t = now(); if (!at || t - at > 5) { at = t; last[0] = 0; const char *p = getenv("TABAQA_TAILSCALE"); int s = dial(SOCK_STREAM, p ? p : "/var/run/tailscaled.sock", 600);
        if (s >= 0) { static const char q[] = "GET /localapi/v0/status?peers=false HTTP/1.0\r\nHost: local-tailscaled.sock\r\n\r\n"; char d[8192]; size_t k = 0; ssize_t g; if (send(s, q, sizeof q - 1, MSG_NOSIGNAL) > 0) while (k < sizeof d - 1 && (g = recv(s, d + k, sizeof d - 1 - k, 0)) > 0) k += g;
            d[k] = 0; close(s); char *j = strstr(d, "\r\n\r\n"); cJSON *r = j ? cJSON_Parse(j + 4) : NULL, *st = cJSON_GetObjectItem(r, "BackendState"), *ip = cJSON_GetArrayItem(cJSON_GetObjectItem(r, "TailscaleIPs"), 0); if (cJSON_IsString(st) && !strcmp(st->valuestring, "Running") && cJSON_IsString(ip)) snprintf(last, sizeof last, "%s", ip->valuestring); cJSON_Delete(r); } }
    snprintf(b, n, "%s", last); }
