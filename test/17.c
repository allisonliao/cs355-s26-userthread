/*
 * Filename: 17.c
 * Test calls to thread_create return a unique, positive, and increasing thread
 * ID 
 * Expected:: IDs unique and increasing: ok\n
 */

#include <stdio.h>
#include <stdlib.h>

#include "userthread.h"

#define N 5
void nothing(void* arg) {}

int main() {
  thread_libinit(FIFO);

  int ids[N];
  for (int i = 0; i < N; i++) {
    ids[i] = thread_create(nothing, NULL, 0);

    if (ids[i] <= 0) {
      printf("FAIL: non-positive tid %d\n", ids[i]);
      exit(EXIT_FAILURE);
    }

    if (i > 0 && ids[i] <= ids[i - 1]) {
      printf("FAIL: tid not increasing: ids[%d]=%d <= ids[%d]=%d\n", i, ids[i],
             i - 1, ids[i - 1]);
      exit(EXIT_FAILURE);
    }
  }

  for (int i = 0; i < N; i++) thread_join(ids[i]);

  printf("IDs unique and increasing: ok\n");
  thread_libterminate();
  return 0;
}
