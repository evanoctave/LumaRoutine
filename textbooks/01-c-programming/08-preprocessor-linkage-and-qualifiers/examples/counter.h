#ifndef COUNTER_H
#define COUNTER_H

extern unsigned counter_total;    /* declaration: the object lives elsewhere */
unsigned counter_next_id(void);   /* functions are extern by default         */
void counter_add(unsigned amount);

#endif
