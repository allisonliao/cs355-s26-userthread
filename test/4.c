/*
 * Filename: 4.c
 * Test FIFO scheduling (threads run in order they were created)
 * Expected:: thread 1\nthread 2\nthread 3\ndone\n
 */

#include <stdio.h>
#include "userthread.h"

void print_num(void *arg) {
  int n = *(int *)arg;
  printf("thread %d\n", n);
}

int main() {
  thread_libinit(FIFO);
  int a = 1; 
  int b = 2;
  int c = 3;
  
  int t1 = thread_create(print_num, &a, 0);
  int t2 = thread_create(print_num, &b, 0);
  int t3 = thread_create(print_num, &c, 0);
  
  thread_join(t1);
  thread_join(t2);
  thread_join(t3);
  
  printf("done\n");
  
  thread_libterminate();
  return 0;
}
