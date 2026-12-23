/*
 * neighbour.c - the static object that happens to sit directly below the stack.
 *
 * The linker script places this file's .bss last, so g_control ends where the stack region
 * begins. In a real project you do not choose the victim: it is whichever object the
 * linker put there, and it changes when you add a variable somewhere else.
 */
#include "demo.h"

struct control_state g_control; /* static duration, zero-initialised -> .bss */
