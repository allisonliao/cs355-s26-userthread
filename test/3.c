/*
 * Filename: 3.c
 * Test thread gets and uses argument
 * Expected:: hello from thread: 42\n
 */

#include <stdio.h>
#include <stdlib.h>

#include "userthread.h"

void print_arg(void* arg) {
  int val = *(int*)arg;
  printf("hello from thread: %d\n", val);
}

int main() {
  thread_libinit(FIFO);
  int val = 42;
  int tid = thread_create(print_arg, &val, 0);
  thread_join(tid);
  thread_libterminate();
  return 0;
}
