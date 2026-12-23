/* lab.h - the one function the test harness asks your startup code to call. Do not edit. */
#ifndef LAB_H
#define LAB_H

/* Call this from Default_Handler. It reads IPSR to see which exception arrived, reports it and
 * ends the run; it does not return. */
void lab_unhandled(void);

#endif /* LAB_H */
