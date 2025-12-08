#include "logic.h"
#include <stdio.h>

void logic_init(session_stats_t *s) {
  s->count = 0;
  s->avg_ms = 0.0;
  s->best_ms = 0;
  s->false_starts = 0;
  for (int i = 0; i < 10; ++i) s->trial_ms[i] = 0; // Clear stored trial times (max of 10 stored)
}

/*
 * logic_record_trial()
 * -------------------------------------------------------------
 * Records the result of a single reaction-time trial.
 */

void logic_record_trial(session_stats_t *s, int32_t ms_or_neg1_if_false) {
  // Check for false start 
  if (ms_or_neg1_if_false < 0) {
    s->false_starts++;
    return; // Do not count toward reaction-time trials
  }

// Store valid reaction time (limit: only 10 saved times)
  if (s->count < 10) s->trial_ms[s->count] = (uint32_t)ms_or_neg1_if_false;
  s->count++;
  
// Update the best reaction time (lowest value)
  if (s->best_ms == 0 || (uint32_t)ms_or_neg1_if_false < s->best_ms)
    s->best_ms = (uint32_t)ms_or_neg1_if_false;
// Recalculate the average based only on stored valid times
  double sum = 0.0;
  for (uint32_t i = 0; i < s->count && i < 10; ++i) sum += s->trial_ms[i];
  s->avg_ms = (s->count ? sum / s->count : 0.0);
}

void logic_print_summary(const session_stats_t *s) {
  printf("\n--- Session Summary ---\n");
  printf("Trials recorded: %u\n", s->count);
  printf("False starts:    %u\n", s->false_starts);
  if (s->count > 0) {
    printf("Best:            %u ms\n", s->best_ms);
    printf("Average:         %.1f ms\n", s->avg_ms);
    printf("Your times:      ");
    for (uint32_t i = 0; i < s->count && i < 10; ++i)
      printf("%u%s", s->trial_ms[i], (i+1<s->count && i+1<10)?", ":"");
    puts("");
  }
}
