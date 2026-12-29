// The connection to Moonraker: state in, commands out. Everything runs on the UI thread except file downloads.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "cJSON.h"
typedef struct {
    bool online; int rev;              // rev changes whenever something below does
    char klippy[24], msg[256], state[16], file[256], homed[8];
    double prog, elapsed, total, z, noz, noz_t, bed, bed_t, speed, flow, fan, zoff;
    int layer, layers; bool has_fan, no_filament, has_mesh, has_g29;
    double est, grams; char thumb[320], meta_for[256]; int meta_layers; // from the file's metadata
} State;
extern State S;
typedef void (*Answer)(cJSON *result, const char *error, void *arg);
typedef void (*Got)(char *data, size_t n, void *arg); // data is NULL when it failed; the receiver frees it
void link_start(const char *host, int port);
void link_poll(void);
void rpc(const char *method, cJSON *params, Answer done, void *arg);
void gcode(const char *fmt, ...);
void fetch(const char *path, Got got, void *arg);
void link_meta(const char *file);      // fills est, grams, thumb for this file
double time_left(void);                // seconds, or -1
extern void (*link_error)(const char *text);
char *url_enc(const char *s, char *out, size_t n, bool slash);
