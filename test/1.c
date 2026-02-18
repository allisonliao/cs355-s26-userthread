/*
 Filename: 1.c
 Test create/run a single thread
 Expected:: I am func1\nMain exiting\n
*/

#include <stdio.h>
#include "userthread.h"

void func1(void *arg) {
  printf("I am func1\n");
}

int main() {
  thread_libinit(FIFO);
  int ret = thread_create(func1, NULL, 0);
  ret = thread_join(ret);
  printf("Main exiting\n");
  thread_libterminate();
  return 0;
}
