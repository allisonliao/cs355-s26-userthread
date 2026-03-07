/*
 * Filename: 16.c
 * Test thread_yield returns 0 on success
 * Expected:: yield returned 0\n
 */

#include <stdio.h>
#include <stdlib.h>

#include "userthread.h"

void worker(void* arg) {
  int r = thread_yield();

  if (r == 0)
    printf("yield returned 0\n");
  else {
    printf("yield returned %d\n", r);
    exit(EXIT_FAILURE);
  }
}

int main() {
  thread_libinit(FIFO);

  int tid = thread_create(worker, NULL, 0);
  thread_join(tid);

  thread_libterminate();
  return 0;
}
