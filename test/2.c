/*
 * Filename: 2.c
 * Test thread_create returns a positive thread ID; thread_libinit returns 0
 * Expected:: libinit ok\ntid positive\n
 */

#include <stdio.h>
#include <stdlib.h>

#include "userthread.h"

void nothing(void* arg) {}

int main() {
  int r = thread_libinit(FIFO);

  if (r == 0)
    printf("libinit ok\n");
  else {
    printf("libinit failed\n");
    exit(EXIT_FAILURE);
  }

  int tid = thread_create(nothing, NULL, 0);

  if (tid > 0)
    printf("tid positive\n");
  else {
    printf("tid not positive: %d\n", tid);
    exit(EXIT_FAILURE);
  }

  thread_join(tid);
  thread_libterminate();
  return 0;
}
