/*
 * Filename: 19.c
 * Test thread A blocks after joining thread B, when B finishes A is
 * unblocked and complete its function
 * Expected:: B running\nB done\nA unblockedA finishing\n
 */

#include <stdio.h>
#include "userthread.h"

static int b_tid;

void threadB(void *arg) {
  printf("B running\n");
  printf("B done\n");
}

void threadA(void *arg) {
  // block until b thread is done
  thread_join(b_tid);
  
  printf("A unblocked\n");
  printf("A finishing\n");
}

int main() {
  thread_libinit(FIFO);

  b_tid = thread_create(threadB, NULL, 0);
  int a_tid = thread_create(threadA, NULL, 0);

  thread_join(a_tid);
  thread_libterminate();
  return 0;
}
