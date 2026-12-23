/**
 * @file preheat.h
 * @brief Preheat phase of a batch: soft start plus its line in the batch log.
 */
#ifndef PREHEAT_H
#define PREHEAT_H

#include "heater.h"

/** Run the soft start and print one log line with the start temperature and the outcome. */
heater_result_t preheat(const heater_cfg_t *cfg);

#endif /* PREHEAT_H */
