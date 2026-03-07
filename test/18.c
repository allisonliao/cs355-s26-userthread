/*
 * Filename: 18.c
 * Test multiple threads all increment a shared counter once (no yielding,
 * so each thread finishes before the next is scheduled)
 * Expected:: counter: 5\n
 */

#include <stdio.h>
#include <stdlib.h>
#include "userthread.h"

static int counter = 0;

void increment(void *arg) {
  counter++;
}

int main() {
  thread_libinit(FIFO);

  int ids[5];
  for (int i = 0; i < 5; i++) {
    ids[i] = thread_create(increment, NULL, 0);
  }
  
  for (int i = 0; i < 5; i++) {
    thread_join(ids[i]);
  }

  if (counter == 5) printf("counter: 5\n");
  else { 
    printf("FAIL counter=%d expected 5\n", counter);
    exit(EXIT_FAILURE);
  }

  thread_libterminate();
  return 0;
}
