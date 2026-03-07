/*
 * Filename: 11.c
 * Test library has many threads
 * Expected:: thread 0\nthread 1\n ... \nthread 9\nall done\n
 */

#include <stdio.h>
#include "userthread.h"

#define N 10

void worker(void *arg) {
  int i = *(int *)arg;

  printf("thread %d\n", i);
}

int main() {
  thread_libinit(FIFO);

  int ids[N];
  int args[N];

  for (int i = 0; i < N; i++) {
    args[i] = i;
    ids[i] = thread_create(worker, &args[i], 0);
  }

  for (int i = 0; i < N; i++) {
    thread_join(ids[i]);
  }
  
  printf("all done\n");
  thread_libterminate();
  return 0;
}
