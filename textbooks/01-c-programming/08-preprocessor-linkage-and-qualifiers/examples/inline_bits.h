/* DELIBERATELY WRONG (`make demo-inline`): plain `inline` in a header. */
#ifndef INLINE_BITS_H
#define INLINE_BITS_H

inline unsigned low_byte(unsigned x) { return x & 0xFFu; }

#endif
