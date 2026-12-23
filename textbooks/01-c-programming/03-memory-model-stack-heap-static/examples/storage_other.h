/**
 * @file storage_other.h
 * @brief Second translation unit for storage_map: shows external versus internal linkage.
 */
#ifndef STORAGE_OTHER_H
#define STORAGE_OTHER_H

#include <stdint.h>

/** Defined in storage_map.c. This declaration gives the name external linkage here too, so
 *  both translation units refer to the same object. */
extern int g_initialized;

/** Address of the `s_file_counter` that belongs to storage_other.c. It has the same name as
 *  the one in storage_map.c, but internal linkage makes it a different object. */
uintptr_t other_counter_address(void);

/** Address of `g_initialized` as seen from storage_other.c (must equal the one main sees). */
uintptr_t other_view_of_global(void);

#endif /* STORAGE_OTHER_H */
