#pragma once
#include <stdbool.h>
#include <stddef.h>
// The printer's Wi-Fi, through wpa_supplicant's own control socket.
typedef struct { char name[33]; int dbm, id; enum { OPEN, PASS, OTHER } lock; bool now; } Net; // id: the saved network's number, or -1; OTHER: a kind this program cannot join
typedef struct { bool there; int rev, count; char joining[33]; Net n[32]; } Wifi;
extern Wifi W;
void wifi_scan(void);                                   // the list fills a few seconds later
void wifi_poll(void);
bool wifi_join(const Net *n, const char *pass);         // the answer comes through wifi_done; when it fails the old network is back
void wifi_forget(const Net *n);
extern void (*wifi_done)(const char *name, bool ok);
void tailscale_address(char *b, size_t n);              // "" when Tailscale is not on or not signed in
