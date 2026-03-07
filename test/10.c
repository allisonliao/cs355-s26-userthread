/*
 * Filename: 10.c
 * Test main thread creates worker and immediately joins it, blocking
 * until worker finishes. 
 * Expected:: worker running\nafter join\n
 */

#include <stdio.h>
#include "userthread.h"

void worker(void *arg) {
  printf("worker running\n");
}

int main() {
  thread_libinit(FIFO);

  int tid = thread_create(worker, NULL, 0);

  thread_join(tid);
  printf("after join\n");
  
  thread_libterminate();
  return 0;
}
