/*
 * Filename: 7.c
 * Test thread_join with an bad tid returns -1
 * Expected:: join(-1) returned: -1\n
 */

#include <stdio.h>
#include <stdlib.h>

#include "userthread.h"

int main() {
  thread_libinit(FIFO);

  int r1 = thread_join(-1);
  if (r1 == -1)
    printf("join(-1) returned: -1\n");
  else {
    printf("FAIL join(-1) returned %d\n", r1);
    exit(EXIT_FAILURE);
  }

  thread_libterminate();
  return 0;
}
