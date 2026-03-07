/*
 * Filename: 9.c
 * Test PRIORITY scheduling: thread with higher priority value runs before
 * thread with lower priority value when both are on the ready queue
 * Expected:: high priority\nlow priority\ndone\n
 */

#include <stdio.h>
#include "userthread.h"

void high(void *arg) {
  printf("high priority\n");
}

void low(void *arg) {
  printf("low priority\n");
}

int main() {
  thread_libinit(PRIORITY);

  // create low priority
  int tl = thread_create(low,  NULL, 1);

  // create high priority
  int th = thread_create(high, NULL, 10);

  thread_join(th);
  thread_join(tl);

  printf("done\n");
  
  thread_libterminate();
  return 0;
}
