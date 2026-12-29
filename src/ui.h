#pragma once
#include <stdbool.h>
typedef struct { bool ar, dark, ssh; int turn; } Conf;
extern Conf C;
void conf_save(void);
bool ssh_there(void);
void ssh_set(bool on); // Creality's interface is what starts SSH on this printer, so while Tabaqa is in its place this is its job
void ui_start(void);
void ui_poll(void);
void ui_say(const char *text);
