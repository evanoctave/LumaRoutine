/* tests/test_header.c - checks two properties of include/ticktime.h. Do not edit.
 *
 * 1. Self-contained: it is the FIRST thing this file includes, so it must itself include
 *    whatever it needs (the fixed-width integer types and bool).
 * 2. Idempotent: including it twice in one translation unit must be harmless, which requires
 *    an include guard (struct tt_duration may be defined only once per translation unit).
 *
 * This file is only compiled, never run.
 */
#include "ticktime.h"
#include "ticktime.h"

struct tt_duration header_check_duration;
bool header_check_flag;
uint32_t header_check_word;
