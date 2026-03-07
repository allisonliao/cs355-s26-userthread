/*
 * Filename: 14.c
 * Test join 2 threads
 * Expected:: t1 done\nt2 done\nmain done\n
 */

#include <stdio.h>
#include "userthread.h"

void t1_func(void *arg) {
  printf("t1 done\n");
}

void t2_func(void *arg) {
  printf("t2 done\n");
}

int main() {
  thread_libinit(FIFO);
  
  int t1 = thread_create(t1_func, NULL, 0);
  int t2 = thread_create(t2_func, NULL, 0);

  thread_join(t1);
  thread_join(t2);

  printf("main done\n");
  thread_libterminate();
  return 0;
}
