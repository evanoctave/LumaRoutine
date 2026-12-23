/**
 * @file threadsafe.h
 * @brief Umbrella header of eos_threadsafe: concurrent data structures built on eos/osal.h and
 *        C11 <stdatomic.h>.
 *
 * | Header                    | Structure                                   | Synchronisation      |
 * |---------------------------|---------------------------------------------|----------------------|
 * | eos/threadsafe_queue.h    | bounded blocking queue, many producers and  | mutex + 2 semaphores |
 * |                           | consumers, timeouts, close()                | (blocking)           |
 * | eos/threadsafe_spsc.h     | single-producer single-consumer ring        | 2 atomics (wait-free)|
 * | eos/threadsafe_stats.h    | set of atomic statistics counters           | atomics (lock-free)  |
 *
 * Each header can also be included on its own.
 */
#ifndef EOS_THREADSAFE_H
#define EOS_THREADSAFE_H

#include "eos/threadsafe_queue.h"
#include "eos/threadsafe_spsc.h"
#include "eos/threadsafe_stats.h"

#endif /* EOS_THREADSAFE_H */
