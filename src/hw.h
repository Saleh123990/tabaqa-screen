#pragma once
#include <stdbool.h>
// fb: "/dev/fb0", or a plain file with a size for tests. Rotation is 0-3 quarter turns.
bool hw_start(const char *fb, int w, int h, int bits, int turn);
void hw_turn(int turn);
void hw_touch(bool down, int x, int y);   // tests: in screen coordinates
bool hw_can_sleep(void); void hw_light(bool on);
