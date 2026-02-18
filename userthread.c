#include "userthread.h"
#include "valgrind.h"

int thread_libinit(int policy)
{
    return 0;
}

int thread_libterminate(void)
{
    return 0;
}

int thread_create(void (*func)(void *), void *arg, int priority)
{
    return 0; 
}

int thread_yield(void)
{
    return 0;
}

int thread_join(int tid)
{
    return 0;
}
