#ifndef LOGIC_H
#define LOGIC_H

#include <stdint.h>

typedef struct {
  uint32_t trial_ms[10];  // simple array to store up to 10 trials
  uint32_t count;
  double   avg_ms;
  uint32_t best_ms;
  uint32_t false_starts;
} session_stats_t;

// High-level application flow (flowchart -> pseudocode -> code)
void logic_init(session_stats_t *s);
void logic_record_trial(session_stats_t *s, int32_t ms_or_neg1_if_false);
void logic_print_summary(const session_stats_t *s);

#endif

