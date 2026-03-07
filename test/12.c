/*
 * Filename: 12.c
 * Test thread creates child
 * Expected:: parent start\nparent end\nchild\n
 */

#include <stdio.h>
#include "userthread.h"

void child(void *arg) {
  printf("child\n");
}

void parent(void *arg) {
  printf("parent start\n");
  thread_create(child, NULL, 0);
  printf("parent end\n");
}

int main() {
  thread_libinit(FIFO);

  int tp = thread_create(parent, NULL, 0);
  thread_join(tp);

  // yield lets child run
  thread_yield();
  
  thread_libterminate();
  return 0;
}
