/*
 * Filename: 8.c
 * Test that two threads each yield multiple times: output should have
 * round-robin interleaving under FIFO 
 * Expected:: A0\nB0\nA1\nB1\nA2\nB2\n
 */

#include <stdio.h>

#include "userthread.h"

void threadA(void* arg) {
  for (int i = 0; i < 3; i++) {
    printf("A%d\n", i);
    thread_yield();
  }
}

void threadB(void* arg) {
  for (int i = 0; i < 3; i++) {
    printf("B%d\n", i);
    thread_yield();
  }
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
