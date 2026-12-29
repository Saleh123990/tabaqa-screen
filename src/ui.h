#pragma once
#include <stdbool.h>
typedef struct { bool ar, dark; int turn; } Conf;
extern Conf C;
void conf_save(void);
void ui_start(void);
void ui_poll(void);
void ui_say(const char *text);
