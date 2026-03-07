/*
 * Filename: 20.c
 * Test thread_libterminate frees all memory, run with valgrind
 * Expected:: t0 ran\nt1 ran\nt2 ran\nterminate ok\n
 */

#include <stdio.h>
#include "userthread.h"

void worker(void *arg) {
  int n = *(int *)arg;
  printf("t%d ran\n", n);
}

int main() {
  thread_libinit(FIFO);

  int args[3] = {0, 1, 2};
  int ids[3];

  for (int i = 0; i < 3; i++) {
    ids[i] = thread_create(worker, &args[i], 0);
  }
  
  for (int i = 0; i < 3; i++) {
    thread_join(ids[i]);
  }

  printf("terminate ok\n");
  thread_libterminate();
  return 0;
}
