/*
 * Filename: 5.c
 * Test thread_yield
 * Expected:: A start\nB runs\nA end\n
 */

#include <stdio.h>
#include "userthread.h"

void threadB(void *arg) {
  printf("B runs\n");
}

void threadA(void *arg) {
  printf("A start\n");
  thread_yield();
  printf("A end\n");
}

int main() {
  thread_libinit(FIFO);

  int ta = thread_create(threadA, NULL, 0);
  int tb = thread_create(threadB, NULL, 0);

  thread_join(ta);
  thread_join(tb);

  thread_libterminate();
  return 0;
}
