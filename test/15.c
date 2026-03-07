/*
 * Filename: 15.c
 * Test SJF scheduling: thread with lower job_length should be scheduled
 * before the one with higher job_length
 *
 * Uses two rounds so global values can update after round 1
 *
 * Expected:: burner_short done\nburner_long done\nsecond_short
 * done\nsecond_long done\ndone\n
 */

#include <stdio.h>
#include <time.h>

#include "userthread.h"

#define SPIN_ITERS 2000000  // for long

// round 1 to make a burst history

void burner_short(void* arg) {
  (void)arg;
  printf("burner_short done\n");
}

void burner_long(void* arg) {
  (void)arg;
  volatile int x = 0;

  // spin
  for (int i = 0; i < SPIN_ITERS; i++) x++;
  (void)x;

  printf("burner_long done\n");
}

// round 2 to test sjf

void second_short(void* arg) {
  (void)arg;
  printf("second_short done\n");
}

void second_long(void* arg) {
  (void)arg;
  volatile int x = 0;

  // spin
  for (int i = 0; i < SPIN_ITERS; i++) x++;
  (void)x;

  printf("second_long done\n");
}

int main(void) {
  thread_libinit(SJF);

  // round 1
  int t_short1 = thread_create(burner_short, NULL, 0);
  int t_long1 = thread_create(burner_long, NULL, 0);
  thread_join(t_short1);
  thread_join(t_long1);

  // round 2: yield after creating long so the burst is recorded before the
  // short, long_job -> job_length is raised, short_job gets global avg (lower)
  // so it should be scheduled first
  int t_long2 = thread_create(second_long, NULL, 0);
  thread_yield();
  int t_short2 = thread_create(second_short, NULL, 0);

  thread_join(t_short2);
  thread_join(t_long2);

  printf("done\n");
  thread_libterminate();
  return 0;
}