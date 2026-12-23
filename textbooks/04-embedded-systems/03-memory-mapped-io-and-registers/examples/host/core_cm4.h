/* host/core_cm4.h -- HOST-ONLY stand-in for the Arm core header.
 *
 * stm32f446xx.h does `#include "core_cm4.h"`. The real one (third_party/cmsis/core) contains
 * Arm inline assembly and cannot be compiled for a PC. The device header itself, however, is
 * only typedefs and macros, and the only things it needs from the core header are the access
 * qualifier macros below. Putting this directory first on the include path of the HOST build
 * lets host tests use the vendor's real register structs and bit names.
 *
 * The definitions are the C-language ones from core_cm4.h ("IO Type Qualifiers").
 * Never put this directory on the include path of a target build.
 */
#ifndef ENGOS_TB403_HOST_CORE_CM4_STUB_H
#define ENGOS_TB403_HOST_CORE_CM4_STUB_H

#if defined(__arm__) && !defined(__linux__) && !defined(__APPLE__)
#error "host/core_cm4.h is a host-test stub; a target build must use third_party/cmsis/core"
#endif

#include <stdint.h>

#define __I  volatile const /* read only  */
#define __O  volatile       /* write only */
#define __IO volatile       /* read/write */

#define __IM  volatile const
#define __OM  volatile
#define __IOM volatile

#endif /* ENGOS_TB403_HOST_CORE_CM4_STUB_H */
