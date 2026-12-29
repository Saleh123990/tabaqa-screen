// Tabaqa on the printer's own screen: 272x480, Arabic and English.
#include "ui.h"
#define VERSION "0.3.3 beta"
#include "hw.h"
#include "link.h"
#include "lvgl.h"
#include "src/misc/lv_text_ap.h"
#include "wifi.h"
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <math.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
LV_FONT_DECLARE(font_small) LV_FONT_DECLARE(font_body) LV_FONT_DECLARE(font_bold) LV_FONT_DECLARE(font_title) LV_FONT_DECLARE(font_huge) LV_IMAGE_DECLARE(logo_letter); LV_IMAGE_DECLARE(logo_thread);
Conf C = {.ar = true, .dark = true, .ssh = true, .turn = -1};
#define tr(a, e) (C.ar ? a : e)
typedef struct { uint32_t page, card, press, text, soft, main, on_main, gold, sea, red, off; } Pal;
static const Pal DARK = {0x21140D, 0x38241A, 0x553820, 0xFFF1E0, 0xCDB199, 0xFF9F45, 0x2B1608, 0xFFD046, 0xB4CF6E, 0xFF8E80, 0x5A4030}, LIGHT = {0xFBF3E6, 0xFFFFFF, 0xFFE2BF, 0x2E1A0F, 0x74553F, 0x5B3216, 0xFFF6E8, 0xE07A00, 0x5E7F1E, 0xB3261E, 0xE8D5BC};
static const Pal *K = &DARK;
#define COL(x) lv_color_hex(K->x)
#define SIDE (C.ar ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START) // where a column's lines begin: LVGL mirrors rows, not columns
typedef lv_obj_t O;
enum { HOME, FILES, CONTROL, SETTINGS, MOVE, HEAT, FILAMENT, ADJUST, FILE1, WIFI, NET };
static int page, mode, rev = -1; static bool rebuild = true; static O *top, *body, *nav, *toast; static lv_timer_t *toast_t;
static struct { O *dot, *word, *pct, *left, *end, *name, *layer, *noz, *noz_t, *bed, *bed_t, *stack, *thumb, *v[4], *b[4], *msg; } U;

// --- small pieces
static O *box(O *p, int w, int h) { O *o = lv_obj_create(p); lv_obj_remove_style_all(o); lv_obj_set_size(o, w, h); lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE); return o; }
static O *flex(O *p, int w, int h, lv_flex_flow_t f, int gap) { O *o = box(p, w, h); lv_obj_set_flex_flow(o, f); lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, f == LV_FLEX_FLOW_ROW ? LV_FLEX_ALIGN_CENTER : f == LV_FLEX_FLOW_COLUMN ? SIDE : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START); lv_obj_set_style_pad_row(o, gap, 0); lv_obj_set_style_pad_column(o, gap, 0); return o; }
static O *text(O *p, const lv_font_t *f, uint32_t c, const char *t) { O *o = lv_label_create(p); lv_obj_set_style_text_font(o, f, 0); lv_obj_set_style_text_color(o, lv_color_hex(c), 0); lv_label_set_text(o, t); return o; }
static O *ltr(O *o) { lv_obj_set_style_base_dir(o, LV_BASE_DIR_LTR, 0); return o; }
static O *grow(O *o) { lv_obj_set_flex_grow(o, 1); return o; }
static O *one_line(O *o, int w) { lv_obj_set_style_base_dir(o, LV_BASE_DIR_AUTO, 0); lv_obj_set_style_text_align(o, C.ar ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0); lv_label_set_long_mode(o, LV_LABEL_LONG_MODE_DOTS); lv_obj_set_width(o, w); lv_obj_set_height(o, lv_font_get_line_height(lv_obj_get_style_text_font(o, 0))); return o; }
static void put(O *o, const char *t) { if (o && strcmp(lv_label_get_text(o), t)) lv_label_set_text(o, t); }
static void putf(O *o, const char *f, double v) { char b[32]; snprintf(b, sizeof b, f, v); put(o, b); }
static O *press(O *o, uint32_t bg, lv_event_cb_t f, void *arg) { lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0); lv_obj_set_style_bg_color(o, bg == K->main ? lv_color_mix(COL(page), COL(main), 50) : COL(press), LV_STATE_PRESSED); lv_obj_set_style_opa(o, 90, LV_STATE_DISABLED); if (f) lv_obj_add_event_cb(o, f, LV_EVENT_CLICKED, arg); return o; }
static O *card(O *p, int w, int h) { O *o = box(p, w, h); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(o, COL(card), 0); lv_obj_set_style_radius(o, 12, 0); return o; }
/** kind: 0 quiet, 1 main, 2 red outline, 3 chosen */
static O *button(O *p, int w, int h, const char *icon, const char *t, int kind, lv_event_cb_t f, void *arg) {
    O *o = flex(p, w, h, LV_FLEX_FLOW_ROW, 8); lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); lv_obj_set_style_radius(o, 12, 0); press(o, kind == 1 ? K->main : kind == 2 ? K->page : kind == 3 ? K->press : K->card, f, arg);
    uint32_t c = kind == 1 ? K->on_main : kind == 2 ? K->red : K->text; if (kind >= 2) { lv_obj_set_style_border_width(o, kind == 3 ? 2 : 1, 0); lv_obj_set_style_border_color(o, kind == 2 ? COL(red) : COL(gold), 0); }
    if (icon) text(o, &lv_font_montserrat_16, c, icon);
    if (t) text(o, &font_bold, c, t);
    return o; }
static void enable(O *o, bool on) { if (o) { if (on) lv_obj_remove_state(o, LV_STATE_DISABLED); else lv_obj_add_state(o, LV_STATE_DISABLED); } }
static void go(int p) { page = p; rebuild = true; }
static void on_go(lv_event_t *e) { go((intptr_t)lv_event_get_user_data(e)); }
static O *head(const char *t, int back) { O *r = flex(body, LV_PCT(100), 40, LV_FLEX_FLOW_ROW, 6); O *b = button(r, 44, 40, C.ar ? LV_SYMBOL_RIGHT : LV_SYMBOL_LEFT, NULL, 0, on_go, (void *)(intptr_t)back); (void)b; text(r, &font_title, K->text, t); return r; }

static void toast_off(lv_timer_t *t) { (void)t; if (toast) lv_obj_delete(toast); toast = NULL; toast_t = NULL; }
void ui_say(const char *t) { if (!strcmp(t, "offline")) t = tr("لم يصل الأمر، الطابعة غير متصلة", "Not sent: the printer is not connected"); if (toast) lv_obj_delete(toast); if (toast_t) lv_timer_delete(toast_t); toast = card(lv_layer_top(), 248, LV_SIZE_CONTENT); lv_obj_set_style_bg_color(toast, COL(text), 0); lv_obj_set_style_pad_all(toast, 12, 0); lv_obj_align(toast, LV_ALIGN_TOP_MID, 0, 54); lv_obj_set_style_base_dir(toast, C.ar ? LV_BASE_DIR_AUTO : LV_BASE_DIR_LTR, 0); O *l = text(toast, &font_body, K->page, t); lv_obj_set_width(l, 224); toast_t = lv_timer_create(toast_off, 3500, NULL); lv_timer_set_repeat_count(toast_t, 1); }

static O *veil; static void (*yes_do)(void);
static void veil_off(void) { if (veil) lv_obj_delete_async(veil); veil = NULL; }
static void on_no(lv_event_t *e) { (void)e; veil_off(); }
static void on_yes(lv_event_t *e) { (void)e; veil_off(); yes_do(); }
static void ask(const char *t, const char *more, const char *yes, bool red, void (*f)(void)) {
    if (veil) return;
    yes_do = f; veil = box(lv_layer_top(), LV_PCT(100), LV_PCT(100)); lv_obj_add_flag(veil, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_bg_opa(veil, 170, 0); lv_obj_set_style_bg_color(veil, lv_color_black(), 0); lv_obj_set_style_base_dir(veil, C.ar ? LV_BASE_DIR_RTL : LV_BASE_DIR_LTR, 0);
    O *c = card(veil, 248, LV_SIZE_CONTENT); lv_obj_set_style_bg_color(c, COL(page), 0); lv_obj_center(c); lv_obj_set_style_pad_all(c, 16, 0); lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(c, 12, 0);
    lv_obj_set_width(text(c, &font_title, K->text, t), LV_PCT(100)); lv_obj_set_width(text(c, &font_body, K->soft, more), LV_PCT(100));
    O *y = button(c, LV_PCT(100), 54, NULL, yes, 1, on_yes, NULL); if (red) { lv_obj_set_style_bg_color(y, COL(red), 0); lv_obj_set_style_text_color(lv_obj_get_child(y, 0), COL(page), 0); }
    button(c, LV_PCT(100), 48, NULL, tr("تراجع", "Back"), 0, on_no, NULL); }

// --- the mark: the letter of the name, printed by a nozzle
static O *logo(O *p) { O *o = box(p, 120, 109); const lv_image_dsc_t *d[] = {&logo_thread, &logo_letter}; for (int i = 0; i < 2; i++) { O *m = lv_image_create(o); lv_image_set_src(m, d[i]); lv_obj_set_style_image_recolor(m, i ? COL(main) : COL(gold), 0); lv_obj_set_style_image_recolor_opa(m, LV_OPA_COVER, 0); } return o; }
// --- the pile of layers: the progress of the print
static void draw_stack(lv_event_t *e) {
    O *o = lv_event_get_target(e); lv_layer_t *l = lv_event_get_layer(e); lv_area_t a; lv_obj_get_coords(o, &a); int w = lv_area_get_width(&a), h = lv_area_get_height(&a); bool vase = w > 40; int n = h / (vase ? 8 : 6);
    bool busy = mode == 1 || mode == 2; double p = busy ? (S.layers > 0 ? (double)S.layer / S.layers : S.prog) : 1; int full = (int)(p * n);
    for (int i = 0; i < n; i++) { double t = (double)i / (n - 1), k = vase ? .60 + .36 * sin(t * 4.3 + .55) * (1 - t * .25) : 1; if (vase && i < 2) k = .62;
        int half = (int)(w * k / 2), cy = a.y2 - i * h / n; lv_area_t r = {a.x1 + w / 2 - half, cy - (vase ? 5 : 3), a.x1 + w / 2 + half - 1, cy};
        lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d); d.radius = LV_RADIUS_CIRCLE; d.bg_opa = LV_OPA_COVER; d.bg_color = i < full ? COL(main) : i == full && busy ? COL(gold) : COL(off); if (!busy && i == n - 1) d.bg_color = COL(gold); lv_draw_rect(l, &d, &r); } }
static O *stack(O *p, int w, int h) { O *o = box(p, w, h); lv_obj_add_event_cb(o, draw_stack, LV_EVENT_DRAW_MAIN, NULL); return o; }

// --- words
static void span(double s, char *b, size_t n) { int m = (int)(s / 60 + .5); if (s < 0) snprintf(b, n, "-"); else if (m < 60) snprintf(b, n, tr("%d د", "%d min"), m < 1 ? 1 : m); else snprintf(b, n, tr("%d س %d د", "%d h %d min"), m / 60, m % 60); }
static void clock_at(double s, char *b, size_t n) { time_t t = time(NULL) + (time_t)s; struct tm m; localtime_r(&t, &m); if (m.tm_year < 125) { b[0] = 0; return; } int h = m.tm_hour % 12; snprintf(b, n, "%d:%02d %s", h ? h : 12, m.tm_min, m.tm_hour < 12 ? tr("ص", "am") : tr("م", "pm")); }
static void nice_name(const char *f, char *b, size_t n) { const char *s = strrchr(f, '/'); snprintf(b, n, "%s", s ? s + 1 : f); char *d = strrchr(b, '.'); if (d) *d = 0; }
static int mode_now(void) { return !S.online ? 4 : strcmp(S.klippy, "ready") ? 5 : !strcmp(S.state, "printing") ? 1 : !strcmp(S.state, "paused") ? 2 : !strcmp(S.state, "complete") && S.file[0] ? 3 : 0; }
static bool busy(void) { return mode == 1 || mode == 2; }
static const char *word(void) { switch (mode) { case 1: return tr("تطبع", "Printing"); case 2: return tr("متوقفة مؤقتا", "Paused"); case 3: return tr("اكتملت", "Finished"); case 4: return tr("أتصل", "Connecting"); case 5: return tr("غير جاهزة", "Not ready"); default: return tr("جاهزة", "Ready"); } }

// --- thumbnails
static lv_image_dsc_t pic; static char *pic_data, pic_for[320];
static void show_pic(void) { if (U.thumb && pic_data && !strcmp(pic_for, S.thumb)) { lv_image_set_src(U.thumb, &pic); lv_obj_remove_flag(U.thumb, LV_OBJ_FLAG_HIDDEN); if (U.stack && page == HOME) lv_obj_set_size(U.stack, 14, 108); } }
static void got_pic(char *d, size_t n, void *arg) { char *f = arg; if (d && n > 32 && !strcmp(f, S.thumb) && !memcmp(d, "\x89PNG", 4)) { if (U.thumb) lv_image_set_src(U.thumb, NULL); lv_image_cache_drop(&pic); free(pic_data); pic_data = d; snprintf(pic_for, sizeof pic_for, "%s", f); const unsigned char *u = (void *)d; pic = (lv_image_dsc_t){.header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RAW_ALPHA, .w = u[18] << 8 | u[19], .h = u[22] << 8 | u[23]}, .data_size = n, .data = u}; show_pic(); } else free(d); free(f); }
static void need_pic(void) { static char asked[320]; if (!S.thumb[0] || !strcmp(S.thumb, pic_for) || !strcmp(asked, S.thumb)) return; snprintf(asked, sizeof asked, "%s", S.thumb); char e[700], p[768]; snprintf(p, sizeof p, "/server/files/gcodes/%s", url_enc(S.thumb, e, sizeof e, true)); fetch(p, got_pic, strdup(S.thumb)); }
static O *thumb(O *p, int w, int h) { O *o = U.thumb = lv_image_create(p); lv_obj_set_size(o, w, h); lv_image_set_inner_align(o, LV_IMAGE_ALIGN_CONTAIN); lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); return o; }

// --- home
static void do_pause(lv_event_t *e) { (void)e; ui_say(mode == 1 ? tr("تتوقف بعد هذه الحركة", "Pausing after this move") : tr("تكمل الطباعة", "Resuming")); rpc(mode == 1 ? "printer.print.pause" : "printer.print.resume", NULL, NULL, NULL); }
static void yes_cancel(void) { rpc("printer.print.cancel", NULL, NULL, NULL); }
static void do_cancel(lv_event_t *e) { (void)e; ask(tr("إلغاء الطباعة؟", "Cancel the print?"), tr("لا يمكن إكمالها بعد ذلك.", "It cannot be continued."), tr("إلغاء الطباعة", "Cancel print"), true, yes_cancel); }
static void do_restart(lv_event_t *e) { (void)e; ui_say(tr("أعيد التشغيل", "Restarting")); rpc("printer.firmware_restart", NULL, NULL, NULL); }
static O *temp(O *p, const char *n, uint32_t c, O **now, O **goal) { O *o = card(p, 10, 66); grow(o); press(o, K->card, on_go, (void *)(intptr_t)HEAT); lv_obj_set_style_pad_hor(o, 12, 0); lv_obj_set_style_pad_ver(o, 8, 0); lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
    O *r = flex(o, LV_PCT(100), 18, LV_FLEX_FLOW_ROW, 6); O *d = box(r, 8, 8); lv_obj_set_style_radius(d, 4, 0); lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(d, lv_color_hex(c), 0); text(r, &font_small, K->soft, n);
    r = ltr(flex(o, LV_PCT(100), 30, LV_FLEX_FLOW_ROW, 5)); lv_obj_set_flex_align(r, SIDE, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START); *now = ltr(text(r, &font_title, K->text, "")); *goal = ltr(text(r, &font_small, K->soft, "")); return o; }
static void temps(void) { O *r = flex(body, LV_PCT(100), 66, LV_FLEX_FLOW_ROW, 10); temp(r, tr("الفوهة", "Nozzle"), K->gold, &U.noz, &U.noz_t); temp(r, tr("السرير", "Bed"), K->sea, &U.bed, &U.bed_t); }
static void home(void) {
    if (busy()) {
        O *r = flex(body, LV_PCT(100), 112, LV_FLEX_FLOW_ROW, 12); O *g = flex(r, 116, 112, LV_FLEX_FLOW_ROW, 6); lv_obj_set_flex_align(g, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); U.stack = stack(g, 104, 110); thumb(g, 96, 106);
        O *c = grow(flex(r, 10, 112, LV_FLEX_FLOW_COLUMN, 2)); lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, SIDE, LV_FLEX_ALIGN_START);
        O *n = ltr(flex(c, LV_SIZE_CONTENT, 56, LV_FLEX_FLOW_ROW, 3)); U.pct = text(n, &font_huge, K->text, ""); text(n, &font_title, K->soft, "%");
        U.left = text(c, &font_bold, K->text, ""); U.end = text(c, &font_small, K->soft, "");
        U.name = one_line(text(body, &font_bold, K->text, ""), 248); U.layer = text(body, &font_small, K->soft, ""); temps();
        U.b[0] = button(body, LV_PCT(100), 50, mode == 1 ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, mode == 1 ? tr("إيقاف مؤقت", "Pause") : tr("إكمال", "Resume"), 1, do_pause, NULL);
        r = flex(body, LV_PCT(100), 44, LV_FLEX_FLOW_ROW, 10); grow(button(r, 10, 44, NULL, tr("ضبط", "Adjust"), 0, on_go, (void *)ADJUST)); grow(button(r, 10, 44, NULL, tr("إلغاء", "Cancel"), 2, do_cancel, NULL));
        return; }
    O *c = flex(body, LV_PCT(100), mode >= 4 ? 230 : 196, LV_FLEX_FLOW_COLUMN, 10); lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    U.stack = logo(c); if (mode >= 4) lv_obj_set_style_opa(U.stack, 110, 0);
    text(c, &font_title, K->text, mode == 4 ? tr("أتصل بالطابعة", "Connecting") : mode == 5 ? (!strcmp(S.klippy, "startup") ? tr("الطابعة تبدأ", "Starting up") : tr("الطابعة متوقفة", "Printer stopped")) : mode == 3 ? tr("اكتملت الطباعة", "Print finished") : tr("جاهزة للطباعة", "Ready to print"));
    U.msg = text(c, &font_small, K->soft, ""); lv_obj_set_width(U.msg, 240); lv_obj_set_style_text_align(U.msg, LV_TEXT_ALIGN_CENTER, 0); if (mode == 5) { lv_obj_set_style_max_height(U.msg, 64, 0); ltr(U.msg); }
    if (mode == 4) return;
    if (mode == 5) { button(body, LV_PCT(100), 54, LV_SYMBOL_REFRESH, tr("إعادة التشغيل", "Restart"), 1, do_restart, NULL); return; }
    temps(); button(body, LV_PCT(100), 54, NULL, tr("اختيار ملف للطباعة", "Choose a file to print"), 1, on_go, (void *)FILES);
}
static void home_tick(void) { char a[64], b[320];
    if (U.noz) { putf(U.noz, "%.0f°", S.noz); putf(U.bed, "%.0f°", S.bed); if (S.noz_t > 0) putf(U.noz_t, "/ %.0f°", S.noz_t); else put(U.noz_t, ""); if (S.bed_t > 0) putf(U.bed_t, "/ %.0f°", S.bed_t); else put(U.bed_t, ""); }
    if (U.pct) { putf(U.pct, "%.0f", floor(S.prog * 100)); double l = time_left(); span(l, a, sizeof a); snprintf(b, sizeof b, tr("باقي %s", "%s left"), a); bool warm = mode == 2 && S.noz_t >= 170 && S.noz < S.noz_t - 4; /* the printer lets the nozzle cool in a pause and heats it before it goes on */ enable(U.b[0], !warm); put(U.left, warm ? tr("تسخن لتكمل", "Heating up") : mode == 2 ? tr("متوقفة مؤقتا", "Paused") : l < 0 ? tr("أحسب الوقت", "Working out time") : b); if (l >= 0 && mode == 1) clock_at(l, a, sizeof a); else a[0] = 0; snprintf(b, sizeof b, tr("تنتهي %s", "Done at %s"), a); put(U.end, a[0] ? b : ""); nice_name(S.file, b, sizeof b); put(U.name, b);
        if (S.layers > 0) snprintf(b, sizeof b, tr("الطبقة %d من %d، الارتفاع %.1f مم", "Layer %d of %d, height %.1f mm"), S.layer, S.layers, S.z); else snprintf(b, sizeof b, tr("الارتفاع %.1f مم", "Height %.1f mm"), S.z); put(U.layer, b); link_meta(S.file); need_pic(); show_pic(); }
    if (U.msg) { if (mode == 3) { nice_name(S.file, b, 200); span(S.total, a, sizeof a); size_t n = strlen(b); snprintf(b + n, sizeof b - n, tr("، خلال %s", ", in %s"), a); put(U.msg, b); } else put(U.msg, mode == 5 ? S.msg : mode == 0 && S.no_filament ? tr("لا يوجد فتيل في الحساس", "The sensor sees no filament") : ""); }
    if (U.stack) lv_obj_invalidate(U.stack); }

// --- files
typedef struct { char *path; double at; } F; static F *files; static int nfiles = -1; static char chosen[256];
static int newer(const void *a, const void *b) { double d = ((F *)b)->at - ((F *)a)->at; return d > 0 ? 1 : d < 0 ? -1 : 0; }
static void got_files(char *d, size_t n, void *arg) { (void)arg; cJSON *j = d ? cJSON_ParseWithLength(d, n) : NULL, *r = cJSON_GetObjectItem(j, "result"), *x; for (int i = 0; i < nfiles; i++) free(files[i].path); free(files); files = NULL; nfiles = 0;
    if (!cJSON_IsArray(r)) nfiles = -2; else { files = calloc(cJSON_GetArraySize(r) + 1, sizeof *files); cJSON_ArrayForEach(x, r) { cJSON *p = cJSON_GetObjectItem(x, "path"), *m = cJSON_GetObjectItem(x, "modified"); if (cJSON_IsString(p)) files[nfiles++] = (F){strdup(p->valuestring), cJSON_IsNumber(m) ? m->valuedouble : 0}; } qsort(files, nfiles, sizeof *files, newer); }
    cJSON_Delete(j); free(d); if (page == FILES) rebuild = true; }
static void load_files(void) { nfiles = nfiles > 0 ? nfiles : -1; fetch("/server/files/list?root=gcodes", got_files, NULL); }
static void on_file(lv_event_t *e) { int i = (intptr_t)lv_event_get_user_data(e); if (i >= nfiles) return; snprintf(chosen, sizeof chosen, "%s", files[i].path); go(FILE1); }
static void on_reload(lv_event_t *e) { (void)e; load_files(); }
static void files_page(void) {
    if (nfiles == 0 || nfiles == -2 || nfiles == -1) { O *c = flex(body, LV_PCT(100), 200, LV_FLEX_FLOW_COLUMN, 14); lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); O *t = text(c, &font_body, K->soft, nfiles == -1 ? tr("أقرأ الملفات", "Reading the files") : nfiles ? tr("تعذرت قراءة الملفات", "The files cannot be read") : tr("لا توجد ملفات بعد. أرسل ملفا من تطبيق طبقة أو OrcaSlicer.", "No files yet. Send one from Tabaqa or OrcaSlicer.")); lv_obj_set_width(t, 230); lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0); if (nfiles != -1) button(c, 160, 50, LV_SYMBOL_REFRESH, tr("تحديث", "Refresh"), 0, on_reload, NULL); return; }
    char b[256], d[40]; for (int i = 0; i < nfiles && i < 80; i++) { O *r = card(body, LV_PCT(100), 58); press(r, K->card, on_file, (void *)(intptr_t)i); lv_obj_set_style_pad_hor(r, 14, 0); lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN); lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, SIDE, LV_FLEX_ALIGN_START); nice_name(files[i].path, b, sizeof b); one_line(text(r, &font_bold, K->text, b), 220); time_t t = (time_t)files[i].at; struct tm m; localtime_r(&t, &m); strftime(d, sizeof d, "%d/%m/%Y", &m); ltr(text(r, &font_small, K->soft, d)); } }
static void on_started(cJSON *r, const char *e, void *a) { (void)r; (void)a; if (e) ui_say(e); }
static void do_print(lv_event_t *e) { (void)e; cJSON *p = cJSON_CreateObject(); cJSON_AddStringToObject(p, "filename", chosen); go(HOME); ui_say(tr("تبدأ الطباعة", "Starting the print")); rpc("printer.print.start", p, on_started, NULL); }
static void file_page(void) { char b[256]; head(tr("طباعة", "Print"), FILES); O *c = card(body, LV_PCT(100), 150); lv_obj_center(thumb(c, 140, 140)); U.stack = logo(c); lv_obj_center(U.stack); nice_name(chosen, b, sizeof b); U.name = one_line(text(body, &font_bold, K->text, b), 248); lv_label_set_long_mode(U.name, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR); U.layer = text(body, &font_body, K->text, ""); U.msg = text(body, &font_small, K->soft, ""); lv_obj_set_width(U.msg, 248); U.b[0] = button(body, LV_PCT(100), 58, LV_SYMBOL_PLAY, tr("ابدأ الطباعة", "Start printing"), 1, do_print, NULL); }
static void file_tick(void) { char a[48], b[128]; link_meta(chosen); need_pic(); show_pic(); if (pic_data && S.thumb[0] && !strcmp(pic_for, S.thumb)) lv_obj_add_flag(U.stack, LV_OBJ_FLAG_HIDDEN); if (S.est > 0) { span(S.est, a, sizeof a); snprintf(b, sizeof b, S.grams > 0 ? tr("%s، %.0f جرام", "%s, %.0f g") : "%s", a, S.grams); put(U.layer, b); } bool ok = mode == 0 || mode == 3; enable(U.b[0], ok); put(U.msg, ok ? tr("تأكد أن السرير فارغ ونظيف.", "Make sure the bed is empty.") : tr("الطابعة مشغولة أو غير جاهزة.", "The printer is busy or not ready.")); }

// --- control
static void do_level(void) { gcode(S.has_g29 ? "G29" : "G28\nBED_MESH_CALIBRATE"); /* the printer's own way also saves the result */ ui_say(tr("تقيس السرير، تأخذ عدة دقائق", "Measuring the bed, this takes a few minutes")); }
static void ask_level(lv_event_t *e) { (void)e; ask(tr("قياس السرير؟", "Measure the bed?"), tr("تسخن الطابعة وتتحرك الفوهة فوق السرير كله. تأكد أنه فارغ ونظيف.", "The printer heats and the nozzle moves over the whole bed. Make sure it is empty."), tr("ابدأ القياس", "Start"), false, do_level); }
static void do_motors(lv_event_t *e) { (void)e; gcode("M84"); ui_say(tr("المحركات حرة الآن", "The motors are free")); }
static O *tile(O *p, const char *ic, const char *t, lv_event_cb_t f, void *arg) { O *o = card(p, 119, 92); press(o, K->card, f, arg); lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN); lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); lv_obj_set_style_pad_row(o, 10, 0); text(o, &lv_font_montserrat_28, K->main, ic); text(o, &font_bold, K->text, t); return o; }
static void control(void) { O *g = flex(body, LV_PCT(100), LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW_WRAP, 10); lv_obj_set_flex_align(g, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    U.b[0] = tile(g, LV_SYMBOL_HOME, tr("تحريك", "Move"), on_go, (void *)MOVE); tile(g, LV_SYMBOL_CHARGE, tr("حرارة", "Heat"), on_go, (void *)HEAT); U.b[1] = tile(g, LV_SYMBOL_LOOP, tr("فتيل", "Filament"), on_go, (void *)FILAMENT); tile(g, LV_SYMBOL_SETTINGS, tr("ضبط", "Adjust"), on_go, (void *)ADJUST); U.b[2] = tile(g, LV_SYMBOL_LIST, tr("قياس السرير", "Level bed"), ask_level, NULL); U.b[3] = tile(g, LV_SYMBOL_POWER, tr("تحرير المحركات", "Motors off"), do_motors, NULL); }
static void control_tick(void) { bool ok = mode == 0 || mode == 3; for (int i = 0; i < 4; i++) enable(U.b[i], ok && (i != 2 || S.has_mesh)); }

static double step = 10; static void on_step(lv_event_t *e) { static const double v[] = {1, 10, 50}; step = v[(intptr_t)lv_event_get_user_data(e)]; rebuild = true; }
static void on_move(lv_event_t *e) { const char *d = lv_event_get_user_data(e); if (*d == 'H') gcode("G28"); else gcode("SAVE_GCODE_STATE NAME=tabaqa_ui\nG91\nG1 %c%s%g F%d\nRESTORE_GCODE_STATE NAME=tabaqa_ui", *d, d[1] == '-' ? "-" : "", step, *d == 'Z' ? 600 : 6000); }
static O *pad(O *p, const char *ic, const char *d, int kind) { O *o = button(p, 58, 58, ic, NULL, kind, on_move, (void *)d); return o; }
static void move_page(void) { head(tr("تحريك", "Move"), CONTROL); O *r = flex(body, LV_PCT(100), 44, LV_FLEX_FLOW_ROW, 8); static const char *n[][2] = {{"1 مم", "1 mm"}, {"10 مم", "10 mm"}, {"50 مم", "50 mm"}}; static const double v[] = {1, 10, 50}; for (int i = 0; i < 3; i++) grow(button(r, 10, 44, NULL, n[i][!C.ar], step == v[i] ? 3 : 0, on_step, (void *)(intptr_t)i));
    O *a = ltr(box(body, 248, 190)); O *x; U.v[0] = a; x = pad(a, LV_SYMBOL_UP, "Y+", 0); lv_obj_set_pos(x, 61, 2); x = pad(a, LV_SYMBOL_LEFT, "X-", 0); lv_obj_set_pos(x, 0, 64); x = pad(a, LV_SYMBOL_HOME, "H", 1); lv_obj_set_pos(x, 61, 64); x = pad(a, LV_SYMBOL_RIGHT, "X+", 0); lv_obj_set_pos(x, 122, 64); x = pad(a, LV_SYMBOL_DOWN, "Y-", 0); lv_obj_set_pos(x, 61, 126);
    x = pad(a, LV_SYMBOL_UP, "Z+", 0); lv_obj_set_pos(x, 190, 2); x = pad(a, LV_SYMBOL_DOWN, "Z-", 0); lv_obj_set_pos(x, 190, 126); x = text(a, &font_title, K->soft, "Z"); lv_obj_set_pos(x, 211, 80); U.msg = text(body, &font_small, K->soft, ""); lv_obj_set_width(U.msg, 248); }
static void move_tick(void) { bool ok = mode == 0 || mode == 3, h = strchr(S.homed, 'x') && strchr(S.homed, 'y') && strchr(S.homed, 'z'); for (int i = 0; i < 7; i++) enable(lv_obj_get_child(U.v[0], i), ok && (h || i == 2)); put(U.msg, !ok ? tr("لا يمكن التحريك الآن.", "Moving is not possible now.") : h ? "" : tr("اضغط زر البيت أولا حتى تعرف الطابعة مكان الفوهة.", "Press home first, so the printer knows where the nozzle is.")); }

static void heat(double n, double b) { if (n >= 0) S.noz_t = n; if (b >= 0) S.bed_t = b; S.rev++; if (n >= 0) gcode("SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%.0f", n); if (b >= 0) gcode("SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%.0f", b); }
static const struct { const char *n; int noz, bed; } MAT[] = {{"PLA", 220, 60}, {"PETG", 240, 75}, {"TPU", 220, 50}};
static void on_mat(lv_event_t *e) { int i = (intptr_t)lv_event_get_user_data(e); if (i < 0) heat(0, busy() ? -1 : 0); else heat(MAT[i].noz, page == HEAT ? MAT[i].bed : -1); }
/** A row to change a value: name and value, minus, plus. The number moves with the tap, so quick taps add up; the printer's answer then settles it. */
static O *stepper(const char *n, int i, lv_event_cb_t f) { O *r = card(body, LV_PCT(100), 66); lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW); lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); lv_obj_set_style_pad_hor(r, 8, 0); lv_obj_set_style_pad_column(r, 8, 0); O *c = grow(flex(r, 10, 54, LV_FLEX_FLOW_COLUMN, 0)); lv_obj_set_style_pad_hor(c, 6, 0); text(c, &font_small, K->soft, n); U.v[i] = ltr(text(c, &font_title, K->text, ""));
    for (int k = 0; k < 2; k++) { O *b = button(r, 48, 50, k ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, NULL, 0, f, (void *)(intptr_t)(i * 2 + k)); lv_obj_set_style_bg_color(b, COL(page), 0); } return r; }
static void on_heat(lv_event_t *e) { int k = (intptr_t)lv_event_get_user_data(e); double t = k < 2 ? S.noz_t : S.bed_t, max = k < 2 ? 300 : 100; if (k & 1) t = t < 30 ? (k < 2 ? 200 : 50) : t + 5; else t = t <= (k < 2 ? 150 : 35) ? 0 : t - 5; if (t > max) t = max; heat(k < 2 ? t : -1, k < 2 ? -1 : t); }
static void mats(bool off) { O *r = flex(body, LV_PCT(100), 50, LV_FLEX_FLOW_ROW, 8); for (int i = 0; i < 3; i++) grow(button(r, 10, 50, NULL, MAT[i].n, 0, on_mat, (void *)(intptr_t)i)); if (off) button(body, LV_PCT(100), 50, NULL, tr("برد كل شيء", "Cool everything"), 0, on_mat, (void *)-1); }
static void heat_page(void) { head(tr("حرارة", "Heat"), busy() ? HOME : CONTROL); stepper(tr("الفوهة", "Nozzle"), 0, on_heat); stepper(tr("السرير", "Bed"), 1, on_heat); if (!busy()) { text(body, &font_small, K->soft, tr("سخن لنوع الفتيل", "Heat for a filament")); mats(true); } }
static void heat_tick(void) { char b[48]; double v[][2] = {{S.noz, S.noz_t}, {S.bed, S.bed_t}}; for (int i = 0; i < 2; i++) { if (v[i][1] > 0) snprintf(b, sizeof b, "%.0f / %.0f°", v[i][0], v[i][1]); else snprintf(b, sizeof b, "%.0f°", v[i][0]); put(U.v[i], b); } }

static void on_feed(lv_event_t *e) { if (lv_event_get_user_data(e)) { gcode("SAVE_GCODE_STATE NAME=tabaqa_ui\nM83\nG1 E25 F240\nG1 E25 F240\nG1 E20 F180\nRESTORE_GCODE_STATE NAME=tabaqa_ui"); ui_say(tr("أدخل الفتيل، تسحبه الطابعة", "Push the filament in; the printer pulls it")); } else { gcode("SAVE_GCODE_STATE NAME=tabaqa_ui\nM83\nG1 E8 F240\nG1 E-25 F1800\nG1 E-25 F1200\nG1 E-25 F1200\nRESTORE_GCODE_STATE NAME=tabaqa_ui"); ui_say(tr("اسحب الفتيل برفق عندما يتوقف", "Pull the filament out gently when it stops")); } }
static void filament(void) { head(tr("فتيل", "Filament"), CONTROL); text(body, &font_small, K->soft, tr("1. اختر الفتيل الذي في الطابعة", "1. Choose the filament in the printer")); mats(false); stepper(tr("الفوهة", "Nozzle"), 0, on_heat); U.msg = text(body, &font_small, K->soft, ""); O *r = flex(body, LV_PCT(100), 58, LV_FLEX_FLOW_ROW, 10); U.b[0] = grow(button(r, 10, 58, LV_SYMBOL_DOWN, tr("تحميل", "Load"), 1, on_feed, (void *)1)); U.b[1] = grow(button(r, 10, 58, LV_SYMBOL_UP, tr("إخراج", "Unload"), 0, on_feed, NULL)); }
static void filament_tick(void) { char b[48]; snprintf(b, sizeof b, S.noz_t > 0 ? "%.0f / %.0f°" : "%.0f°", S.noz, S.noz_t); put(U.v[0], b); bool hot = S.noz_t >= 180 && S.noz > S.noz_t - 8, ok = (mode == 0 || mode == 3) && hot; enable(U.b[0], ok); enable(U.b[1], ok); put(U.msg, hot ? tr("2. الفوهة جاهزة", "2. The nozzle is ready") : tr("2. انتظر حتى تسخن الفوهة", "2. Wait until the nozzle is hot")); }

static void on_adjust(lv_event_t *e) { int k = (intptr_t)lv_event_get_user_data(e), up = k & 1 ? 1 : -1; double v;
    if (k < 2) { v = round(S.speed * 100) + 10 * up; v = v < 10 ? 10 : v > 300 ? 300 : v; S.speed = v / 100; gcode("M220 S%.0f", v); } else if (k < 4) { v = round(S.fan * 100) + 10 * up; v = v < 0 ? 0 : v > 100 ? 100 : v; S.fan = v / 100; gcode("M106 S%.0f", v * 2.55); } else if (k < 6) { v = round(S.flow * 100) + 2 * up; v = v < 70 ? 70 : v > 130 ? 130 : v; S.flow = v / 100; gcode("M221 S%.0f", v); } else { S.zoff += .02 * up; gcode("SET_GCODE_OFFSET Z_ADJUST=%s0.02 MOVE=%d", up > 0 ? "" : "-", busy()); } S.rev++; }
static void adjust(void) { head(tr("ضبط", "Adjust"), busy() ? HOME : CONTROL); stepper(tr("السرعة", "Speed"), 0, on_adjust); if (S.has_fan) stepper(tr("مروحة القطعة", "Part fan"), 1, on_adjust); stepper(tr("كمية البلاستيك", "Flow"), 2, on_adjust); stepper(tr("ارتفاع الفوهة", "Nozzle height"), 3, on_adjust); }
static void adjust_tick(void) { putf(U.v[0], "%.0f%%", S.speed * 100); putf(U.v[1], "%.0f%%", S.fan * 100); putf(U.v[2], "%.0f%%", S.flow * 100); char b[32]; snprintf(b, sizeof b, "%+.2f", fabs(S.zoff) < .005 ? 0 : S.zoff); put(U.v[3], b); }

// --- settings
static void on_set(lv_event_t *e) { int k = (intptr_t)lv_event_get_user_data(e); if (k < 2) C.ar = !k; else if (k < 4) C.dark = k == 2; else if (k == 4) { C.turn = (C.turn + 1) & 3; hw_turn(C.turn); } else { C.ssh = k == 5; ssh_set(C.ssh); } conf_save(); ui_start(); }
static void pair(const char *t, const char *a, const char *b, bool first, int k) { text(body, &font_small, K->soft, t); O *r = flex(body, LV_PCT(100), 50, LV_FLEX_FLOW_ROW, 10); grow(button(r, 10, 50, NULL, a, first ? 3 : 0, on_set, (void *)(intptr_t)k)); grow(button(r, 10, 50, NULL, b, first ? 0 : 3, on_set, (void *)(intptr_t)(k + 1))); }
static void address(char *b, size_t n) { struct ifaddrs *a, *i; snprintf(b, n, "%s", tr("غير متصلة بالشبكة", "Not on the network")); if (getifaddrs(&a)) return; for (i = a; i; i = i->ifa_next) if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !(i->ifa_flags & IFF_LOOPBACK) && (i->ifa_flags & IFF_RUNNING) && strncmp(i->ifa_name, "tailscale", 9)) { inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, b, n); break; } freeifaddrs(a); }
static void ask_restart(lv_event_t *e) { (void)e; if (busy()) { ui_say(tr("لا يمكن أثناء الطباعة", "Not while printing")); return; } do_restart(e); }
static void yes_stock(void) { conf_save(); _exit(10); } // boot/run.sh answers 10 with Creality's interface
static void ask_stock(lv_event_t *e) { (void)e; if (busy()) { ui_say(tr("لا يمكن أثناء الطباعة", "Not while printing")); return; } ask(tr("فتح واجهة Creality؟", "Open Creality's interface?"), tr("ترجع طبقة عندما تطفئ الطابعة وتشغلها.", "Tabaqa is back after you switch the printer off and on."), tr("افتحها", "Open it"), false, yes_stock); }

static Net net; static char pass[72];
static void on_net(lv_event_t *e) { int i = (intptr_t)lv_event_get_user_data(e); if (i >= W.count || W.joining[0]) return; net = W.n[i]; pass[0] = 0; if (net.lock == OTHER) ui_say(tr("نوع حماية هذه الشبكة غير مدعوم", "This network's kind of security is not supported")); else go(NET); }
static void on_scan(lv_event_t *e) { (void)e; wifi_scan(); ui_say(tr("أبحث عن الشبكات", "Looking for networks")); }
static void bars(O *p, int dbm) { O *r = ltr(flex(p, 22, 20, LV_FLEX_FLOW_ROW, 2)); lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END); for (int i = 0; i < 4; i++) { O *b = box(r, 4, 5 + i * 5); lv_obj_set_style_radius(b, 2, 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(b, dbm > -85 + i * 10 || !i ? COL(main) : COL(off), 0); } }
static void wifi_page(void) { head(tr("الواي فاي", "Wi-Fi"), SETTINGS);
    if (W.joining[0] || !W.count) { char b[128]; snprintf(b, sizeof b, tr("أتصل بشبكة\n%s", "Connecting to\n%s"), W.joining); O *t = text(body, &font_body, K->soft, W.joining[0] ? b : W.there ? tr("أبحث عن الشبكات", "Looking for networks") : tr("لا يمكن الوصول إلى الواي فاي في هذه الطابعة", "This printer's Wi-Fi cannot be reached")); lv_obj_set_width(t, 248); lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_style_pad_ver(t, 60, 0); }
    else for (int i = 0; i < W.count; i++) { const Net *n = &W.n[i]; O *r = card(body, LV_PCT(100), 58); press(r, K->card, on_net, (void *)(intptr_t)i); lv_obj_set_style_pad_hor(r, 14, 0); lv_obj_set_style_pad_column(r, 10, 0); lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW); lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); if (n->now) { lv_obj_set_style_border_width(r, 2, 0); lv_obj_set_style_border_color(r, COL(gold), 0); }
        O *c = grow(flex(r, 10, 44, LV_FLEX_FLOW_COLUMN, 2)); lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, SIDE, LV_FLEX_ALIGN_START); one_line(text(c, &font_bold, K->text, n->name), 180); text(c, &font_small, n->now ? K->gold : K->soft, n->now ? tr("متصلة", "Connected") : n->id >= 0 ? tr("محفوظة", "Saved") : n->lock == OPEN ? tr("مفتوحة بلا كلمة مرور", "Open, no password") : n->lock == PASS ? tr("تحتاج كلمة مرور", "Needs a password") : tr("غير مدعومة", "Not supported")); bars(r, n->dbm); }
    if (!W.joining[0]) button(body, LV_PCT(100), 50, LV_SYMBOL_REFRESH, tr("ابحث مرة أخرى", "Search again"), 0, on_scan, NULL); }
static void joined(const char *name, bool good) { char b[160]; snprintf(b, sizeof b, good ? tr("اتصلت بشبكة %s", "Connected to %s") : tr("لم تتصل بشبكة %s. تأكد من كلمة المرور. رجعت الطابعة إلى شبكتها السابقة.", "Could not connect to %s. Check the password. The printer is going back to its last network."), name); ui_say(b); }
static void do_join(void) { if (busy()) { ui_say(tr("لا يمكن أثناء الطباعة", "Not while printing")); return; } if (net.id < 0 && net.lock == PASS && strlen(pass) < 8) { ui_say(tr("كلمة المرور 8 أحرف على الأقل", "The password has at least 8 characters")); return; } if (wifi_join(&net, pass)) { pass[0] = 0; if (toast_t) lv_timer_ready(toast_t); go(WIFI); } else ui_say(tr("لم يقبل الواي فاي هذه الشبكة", "The Wi-Fi did not accept this network")); }
static void on_join(lv_event_t *e) { (void)e; do_join(); }
static void on_pass(lv_event_t *e) { snprintf(pass, sizeof pass, "%s", lv_textarea_get_text(lv_event_get_target(e))); }
static void yes_forget(void) { wifi_forget(&net); go(WIFI); }
static void ask_forget(lv_event_t *e) { (void)e; if (busy()) { ui_say(tr("لا يمكن أثناء الطباعة", "Not while printing")); return; } ask(tr("نسيان الشبكة؟", "Forget this network?"), net.now ? tr("الطابعة متصلة بها الآن، وستنقطع عنها.", "The printer is on it now and will lose the connection.") : tr("ستحتاج كلمة المرور للاتصال بها مرة أخرى.", "You will need its password to connect again."), tr("انسها", "Forget"), true, yes_forget); }
#define DIGITS "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n"
#define LAST LV_SYMBOL_OK, ""
static const char *const LOW[] = {DIGITS, "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n", "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n", "ABC", "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n", "1#", "-", " ", ".", LAST}, *const UP[] = {DIGITS, "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n", "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n", "abc", "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n", "1#", "-", " ", ".", LAST},
    *const SIGNS[] = {DIGITS, "@", "#", "$", "_", "&", "-", "+", "(", ")", "/", "\n", "*", "\"", "'", ":", ";", "!", "?", "=", "%", ",", "\n", "~", "`", "|", "^", "\\", "<", ">", ".", LV_SYMBOL_BACKSPACE, "\n", "abc", "[", "]", " ", "{", "}", LAST};
#define T(n) ((lv_buttonmatrix_ctrl_t)(n))
#define X(n) ((lv_buttonmatrix_ctrl_t)(LV_BUTTONMATRIX_CTRL_CHECKED | LV_BUTTONMATRIX_CTRL_NO_REPEAT | (n))) // keys that do something other than type
#define TEN T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(2)
#define NINE T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(2)
static const lv_buttonmatrix_ctrl_t LETTERS[] = {TEN, TEN, NINE, X(3), T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(3), X(3), T(2), T(8), T(2), X(5)}, MARKS[] = {TEN, TEN, TEN, T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(2), T(4), X(3), T(2), T(2), T(4), T(2), T(2), X(5)};
static void net_page(void) { O *h = head("", WIFI); O *t = lv_obj_get_child(h, 1); lv_label_set_text(t, net.name); one_line(t, 196);
    if (net.id >= 0 || net.lock == OPEN) { t = text(body, &font_body, K->soft, net.now ? tr("الطابعة متصلة بهذه الشبكة الآن.", "The printer is on this network now.") : net.id >= 0 ? tr("كلمة مرورها محفوظة في الطابعة.", "Its password is saved in the printer.") : tr("شبكة مفتوحة: يستطيع من حولك رؤية ما يمر فيها.", "An open network: people nearby can see what passes over it.")); lv_obj_set_width(t, 248); if (!net.now) button(body, LV_PCT(100), 54, LV_SYMBOL_WIFI, tr("اتصال", "Connect"), 1, on_join, NULL); if (net.id >= 0) button(body, LV_PCT(100), 50, NULL, tr("نسيان الشبكة", "Forget network"), 2, ask_forget, NULL); return; }
    O *a = lv_textarea_create(body); lv_obj_remove_style_all(a); ltr(a); lv_textarea_set_one_line(a, true); lv_obj_set_size(a, LV_PCT(100), 46); lv_obj_set_style_text_font(a, &font_body, 0); lv_obj_set_style_text_color(a, COL(text), 0); lv_obj_set_style_text_color(a, COL(soft), LV_PART_TEXTAREA_PLACEHOLDER); lv_obj_set_style_bg_opa(a, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(a, COL(card), 0); lv_obj_set_style_radius(a, 12, 0); lv_obj_set_style_border_width(a, 2, 0); lv_obj_set_style_border_color(a, COL(gold), 0); lv_obj_set_style_pad_hor(a, 12, 0); lv_obj_set_style_pad_ver(a, 8, 0); lv_obj_set_style_border_side(a, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR); lv_obj_set_style_border_width(a, 2, LV_PART_CURSOR); lv_obj_set_style_border_color(a, COL(main), LV_PART_CURSOR);
    lv_textarea_set_max_length(a, 64); char hint[64]; lv_text_ap_proc(tr("كلمة المرور", "Password"), hint); lv_textarea_set_placeholder_text(a, hint); /* the text area does not join Arabic letters itself */ lv_textarea_set_text(a, pass); lv_obj_add_state(a, LV_STATE_FOCUSED); lv_obj_add_event_cb(a, on_pass, LV_EVENT_VALUE_CHANGED, NULL); lv_obj_add_event_cb(a, on_join, LV_EVENT_READY, NULL);
    O *k = lv_keyboard_create(body); lv_obj_remove_style_all(k); ltr(k); lv_obj_set_size(k, 268, 256); lv_obj_set_style_translate_x(k, C.ar ? 10 : -10, 0); lv_obj_set_style_pad_gap(k, 4, 0); lv_keyboard_set_map(k, LV_KEYBOARD_MODE_TEXT_LOWER, LOW, LETTERS); lv_keyboard_set_map(k, LV_KEYBOARD_MODE_TEXT_UPPER, UP, LETTERS); lv_keyboard_set_map(k, LV_KEYBOARD_MODE_SPECIAL, SIGNS, MARKS); lv_keyboard_set_mode(k, LV_KEYBOARD_MODE_TEXT_LOWER); lv_keyboard_set_textarea(k, a);
    lv_obj_set_style_text_font(k, &font_body, LV_PART_ITEMS); lv_obj_set_style_text_color(k, COL(text), LV_PART_ITEMS); lv_obj_set_style_bg_opa(k, LV_OPA_COVER, LV_PART_ITEMS); lv_obj_set_style_bg_color(k, COL(card), LV_PART_ITEMS); lv_obj_set_style_radius(k, 7, LV_PART_ITEMS); lv_obj_set_style_bg_color(k, COL(off), LV_PART_ITEMS | LV_STATE_CHECKED); lv_obj_set_style_bg_color(k, COL(main), LV_PART_ITEMS | LV_STATE_PRESSED); lv_obj_set_style_text_color(k, COL(on_main), LV_PART_ITEMS | LV_STATE_PRESSED); }
static void on_wifi(lv_event_t *e) { (void)e; wifi_done = joined; wifi_scan(); go(WIFI); }
static void number(const char *n, const char *v) { text(body, &font_small, K->soft, n); O *c = card(body, LV_PCT(100), 50), *t = text(c, &font_bold, K->text, v); if (v[0] >= '0' && v[0] <= '9') ltr(t); lv_obj_center(t); }
static void settings(void) { char b[64]; button(body, LV_PCT(100), 50, LV_SYMBOL_WIFI, tr("شبكة الواي فاي", "Wi-Fi network"), 0, on_wifi, NULL); pair("اللغة / Language", "العربية", "English", C.ar, 0); pair(tr("السمة", "Theme"), tr("داكنة", "Dark"), tr("فاتحة", "Light"), C.dark, 2);
    address(b, sizeof b); number(tr("عنوان الطابعة في البيت", "Address at home"), b); tailscale_address(b, sizeof b); if (b[0]) number(tr("عنوانها من أي مكان (Tailscale)", "Address from anywhere (Tailscale)"), b);
    button(body, LV_PCT(100), 50, LV_SYMBOL_LOOP, tr("تدوير الشاشة", "Turn the screen"), 0, on_set, (void *)4); button(body, LV_PCT(100), 50, LV_SYMBOL_REFRESH, tr("إعادة تشغيل Klipper", "Restart Klipper"), 0, ask_restart, NULL); button(body, LV_PCT(100), 50, LV_SYMBOL_IMAGE, tr("واجهة Creality", "Creality's interface"), 0, ask_stock, NULL);
    if (ssh_there()) pair(tr("الإدارة من الكمبيوتر (SSH)", "Manage from a computer (SSH)"), tr("مسموحة", "Allowed"), tr("مغلقة", "Off"), C.ssh, 5);
    O *t = text(body, &font_small, K->soft, tr("طبقة للشاشة " VERSION "\nمبنية بمكتبة LVGL وخط Alexandria", "Tabaqa Screen " VERSION "\nMade with LVGL and the Alexandria font")); lv_obj_set_width(t, 248); }

// --- frame
static void yes_halt(void) { rpc("printer.emergency_stop", NULL, NULL, NULL); }
static void on_halt(lv_event_t *e) { (void)e; ask(tr("إيقاف طوارئ؟", "Emergency stop?"), tr("تنطفئ السخانات والمحركات فورا وتفشل الطباعة الجارية.", "Heaters and motors switch off at once, and a running print fails."), tr("أوقف الآن", "Stop now"), true, yes_halt); }
static void build(void) {
    static void (*const make[])(void) = {home, files_page, control, settings, move_page, heat_page, filament, adjust, file_page, wifi_page, net_page}; static const char *ic[] = {LV_SYMBOL_HOME, LV_SYMBOL_DIRECTORY, LV_SYMBOL_BARS, LV_SYMBOL_SETTINGS}; static int before = -1; int keep = page == before && page != HOME ? lv_obj_get_scroll_y(body) : 0;
    if (page == FILES && before != FILES && before != FILE1) load_files();
    before = page; O *dot = U.dot, *w = U.word; memset(&U, 0, sizeof U); U.dot = dot; U.word = w; lv_obj_clean(body); lv_obj_clean(nav); make[page]();
    lv_obj_update_layout(body); lv_obj_scroll_to_y(body, keep, LV_ANIM_OFF);
    const char *n[] = {tr("الرئيسية", "Home"), tr("الملفات", "Files"), tr("تحكم", "Control"), tr("إعدادات", "Settings")}; int now = page == FILE1 ? FILES : page >= WIFI ? SETTINGS : page > SETTINGS ? (busy() && page != MOVE && page != FILAMENT ? HOME : CONTROL) : page;
    for (int i = 0; i < 4; i++) { O *o = grow(flex(nav, 10, LV_PCT(100), LV_FLEX_FLOW_COLUMN, 3)); lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); press(o, K->card, on_go, (void *)(intptr_t)i); if (i == now) { lv_obj_set_style_border_width(o, 3, 0); lv_obj_set_style_border_side(o, LV_BORDER_SIDE_TOP, 0); lv_obj_set_style_border_color(o, COL(gold), 0); } text(o, &lv_font_montserrat_16, i == now ? K->text : K->soft, ic[i]); text(o, &font_small, i == now ? K->text : K->soft, n[i]); } }
void ui_start(void) {
    lv_bidi_set_custom_neutrals_static(" \t\n\r.,;'\"`!?%/\\-=()[]{}<>@#&$|"); // no colon: 12:59 must not turn into 59:12
    K = C.dark ? &DARK : &LIGHT; O *s = lv_screen_active(); lv_obj_clean(s); if (veil) { lv_obj_delete(veil); veil = NULL; } memset(&U, 0, sizeof U); lv_obj_set_style_bg_color(s, COL(page), 0); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0); lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_style_base_dir(s, C.ar ? LV_BASE_DIR_RTL : LV_BASE_DIR_LTR, 0); lv_obj_set_flex_flow(s, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(s, 0, 0);
    top = flex(s, LV_PCT(100), 50, LV_FLEX_FLOW_ROW, 8); lv_obj_set_style_pad_hor(top, 12, 0); lv_obj_set_style_pad_top(top, 6, 0); U.dot = box(top, 10, 10); lv_obj_set_style_radius(U.dot, 5, 0); lv_obj_set_style_bg_opa(U.dot, LV_OPA_COVER, 0); U.word = grow(text(top, &font_bold, K->text, "")); O *h = button(top, 44, 38, LV_SYMBOL_WARNING, NULL, 0, on_halt, NULL); lv_obj_set_style_text_color(lv_obj_get_child(h, 0), COL(red), 0);
    body = flex(s, LV_PCT(100), 10, LV_FLEX_FLOW_COLUMN, 8); grow(body); lv_obj_set_style_pad_hor(body, 12, 0); lv_obj_set_style_pad_ver(body, 6, 0); lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE); lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLL_ELASTIC); lv_obj_set_scroll_dir(body, LV_DIR_VER); lv_obj_set_scrollbar_mode(body, LV_SCROLLBAR_MODE_ACTIVE);
    nav = flex(s, LV_PCT(100), 56, LV_FLEX_FLOW_ROW, 0); lv_obj_set_style_bg_opa(nav, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(nav, COL(card), 0); rebuild = true; }
void ui_poll(void) {
    static O *sleep; if (hw_can_sleep()) { bool quiet = lv_display_get_inactive_time(NULL) > 600000 && !busy(); if (quiet && !sleep) { hw_light(false); sleep = box(lv_layer_sys(), LV_PCT(100), LV_PCT(100)); lv_obj_add_flag(sleep, LV_OBJ_FLAG_CLICKABLE); } else if (!quiet && sleep && lv_indev_get_state(lv_indev_get_next(NULL)) == LV_INDEV_STATE_RELEASED) { hw_light(true); lv_obj_delete(sleep); sleep = NULL; } else if (!quiet && sleep) hw_light(true); }
    static int seen; wifi_poll(); if (seen != W.rev) { seen = W.rev; if (page == WIFI) rebuild = true; }
    if (S.rev != rev || rebuild) { rev = S.rev; int m = mode_now(); bool was = busy();
        if (m != mode) { int o = mode; mode = m; if ((busy() && !was) || m == 5) page = HOME; if (page == HOME || busy() != was || o >= 4) rebuild = true; }
        if (rebuild) { rebuild = false; build(); }
        put(U.word, word()); lv_obj_set_style_bg_color(U.dot, mode == 4 || mode == 2 ? COL(gold) : mode == 5 ? COL(red) : COL(sea), 0);
        static void (*const tick[])(void) = {home_tick, NULL, control_tick, NULL, move_tick, heat_tick, filament_tick, adjust_tick, file_tick, NULL, NULL}; if (tick[page]) tick[page](); } }
