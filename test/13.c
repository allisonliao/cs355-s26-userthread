/*
 * Filename: 13.c
 * Test yield does nothing when there is no other thread
 * Expected:: before yield\nafter yield\n
 */

#include <stdio.h>
#include "userthread.h"

void solo(void *arg) {
  printf("before yield\n");
  thread_yield();
  printf("after yield\n");
}

int main() {
  thread_libinit(FIFO);

  int tid = thread_create(solo, NULL, 0);
  thread_join(tid);
  
  thread_libterminate();
  return 0;
}
