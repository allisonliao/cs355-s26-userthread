/*
 * Filename: 6.c
 * Test thread_join on an already-finished thread returns 0
 * Expected:: thread done\njoin returned: 0\n
 */

#include <stdio.h>
#include <stdlib.h>

#include "userthread.h"

void worker(void* arg) {
  // nothing
}

int main() {
  thread_libinit(FIFO);
  int tid = thread_create(worker, NULL, 0);

  // yield so worker runs before join
  thread_yield();

  printf("thread done\n");

  int r = thread_join(tid);

  if (r == 0)
    printf("join returned: 0\n");
  else {
    printf("join returned: %d (expected 0)\n", r);
    exit(EXIT_FAILURE);
  }

  thread_libterminate();
  return 0;
}
