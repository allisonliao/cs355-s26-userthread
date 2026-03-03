#define _XOPEN_SOURCE 700
#include "userthread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <ucontext.h>
#include <valgrind/valgrind.h>

#include "valgrind.h"

typedef enum { RUNNING, READY, BLOCKED, FINISHED } thread_state;

typedef struct thread {
  int thread_id;
  int valgrind_id;

  thread_state state;  // running, ready, blocked, finished
  ucontext_t context;  // registers, stack pointer, etc

  char* stack;  // pointer to allocated stack

  struct thread* next;
  struct thread* all_next;  // all_threads list linkage
  struct thread* prev;      // double linked-list?

  void (*func)(void*);
  void* arg;

  int join_waiting_on;  // id of thread blocked on (-1 if not blocked)

  // for PRIORITY
  int priority;

  // for SJF
  unsigned int job_length;

} thread_t;

typedef struct {
  thread_t* r_head;  // head of ready queue
  thread_t* r_tail;  // tail of ready queue

  thread_t* all_threads;  // linked-list all threads
  thread_t* current;      // currently running thread

  int policy;             // fifo, sjf, or priority
  unsigned int next_tid;  // counter for assigning ids

  ucontext_t scheduler_context;
  int scheduler_valgrind_id;

} thread_lib_t;

static thread_lib_t lib;

// function to add thread to tail
static void append(thread_t* t) {
  t->next = NULL;
  t->prev = lib.r_tail;
  if (lib.r_tail == NULL) {
    lib.r_head = t;
  } else {
    lib.r_tail->next = t;
  }

  lib.r_tail = t;
}

/* --------------------------------- LOGGING -------------------------------- */

static FILE* log_fp = NULL;

static void log_init(void) {
  log_fp = fopen("userthread_log.txt", "w");
  if (!log_fp) {
    fprintf(stderr, "Warning: could not open userthread_log.txt for writing\n");
  }
}

static void log_event(const char* op, int tid, int priority) {
  if (!log_fp) return;
  clock_t ticks = clock();
  fprintf(log_fp, "[%lu]\t%s\t%d\t%d\n", (unsigned long)ticks, op, tid,
          priority);
  fflush(log_fp);
}

static void log_close(void) {
  if (log_fp) {
    fclose(log_fp);
    log_fp = NULL;
  }
}

// return last thread from head
static thread_t* pop() {
  if (lib.r_head == NULL) return NULL;
  thread_t* popped = lib.r_head;
  lib.r_head = lib.r_head->next;
  if (lib.r_head == NULL) {
    lib.r_tail = NULL;
  } else {
    lib.r_head->prev = NULL;
  }
  popped->next = NULL;
  popped->prev = NULL;

  return popped;
}

// helper for scheduler
static int all_done(void) {
  for (thread_t* t = lib.all_threads; t; t = t->all_next) {
    if (t->state != FINISHED) return 0;
  }
  return 1;
}

// scheduler runs next thread in scheduler_context
static void scheduler(void) {
  while (1) {
    thread_t* next = pop();
    if (!next) {
      if (all_done()) exit(0);
      continue;
    }

    next->state = RUNNING;
    lib.current = next;

    // TODO: SJF record time here

    log_event("SCHEDULED", next->thread_id, next->priority);

    swapcontext(&lib.scheduler_context, &next->context);
  }
}

// thread wrapper (makecontext)
static void thread_wrapper(void) {
  lib.current->func(lib.current->arg);  // run function

  lib.current->state = FINISHED;  // update state

  log_event("FINISHED", lib.current->thread_id, lib.current->priority);

  for (thread_t* t = lib.all_threads; t != NULL; t = t->all_next) {
    if (t->join_waiting_on == lib.current->thread_id && t->state == BLOCKED) {
      t->state = READY;
      append(t);
    }
  }

  swapcontext(&lib.current->context, &lib.scheduler_context);
}

/**
 * initialize the thread library. policy is one of the following enum ints:
 * FIFO, SJF, or PRIORITY Upon success, thread_libinit returns 0. Upon failure,
 * it will return -1.
 */
int thread_libinit(int policy) {
  memset(&lib, 0, sizeof(lib));

  lib.policy = policy;
  lib.next_tid = 1;  // 0 is no threads
  lib.all_threads = NULL;
  lib.r_head = NULL;
  lib.r_tail = NULL;
  lib.current = NULL;

  log_init();

  if (getcontext(&lib.scheduler_context) == -1) {
    return -1;
  }

  lib.scheduler_context.uc_stack.ss_sp = malloc(STACKSIZE);
  lib.scheduler_context.uc_stack.ss_size = STACKSIZE;
  lib.scheduler_context.uc_stack.ss_flags = 0;
  lib.scheduler_context.uc_link = NULL;

  if (lib.scheduler_context.uc_stack.ss_sp == NULL) return -1;

  makecontext(&lib.scheduler_context, scheduler, 0);

  // valgrind register scheduler
  lib.scheduler_valgrind_id = VALGRIND_STACK_REGISTER(
      lib.scheduler_context.uc_stack.ss_sp,
      (char*)lib.scheduler_context.uc_stack.ss_sp + STACKSIZE);

  thread_t* main_thread = (thread_t*)malloc(sizeof(thread_t));
  if (!main_thread) return -1;

  memset(main_thread, 0, sizeof(thread_t));

  main_thread->thread_id = 0;
  main_thread->state = RUNNING;
  main_thread->join_waiting_on = -1;

  getcontext(&main_thread->context);

  lib.current = main_thread;

  // add to all_threads list
  main_thread->all_next = lib.all_threads;
  lib.all_threads = main_thread;

  log_event("SCHEDULED", main_thread->thread_id, main_thread->priority);

  return 0;
}

/**
 * called to shut down the thread library and do all necessary clean ups.
 */
int thread_libterminate(void) {
  thread_t* t = lib.all_threads;
  while (t != NULL) {
    thread_t* next = t->all_next;
    if (t->stack != NULL) {
      VALGRIND_STACK_DEREGISTER(t->valgrind_id);
      free(t->stack);
    }

    free(t);
    t = next;
  }

  // valgrind deregister scheduler
  VALGRIND_STACK_DEREGISTER(lib.scheduler_valgrind_id);

  free(lib.scheduler_context.uc_stack.ss_sp);
  log_close();
  return 0;
}

/**
 * create a new thread. The last argument priority specifies the priority level
 * if priority scheduling is selected. When a newly created thread starts, it
 * will call the function pointed to by func and pass it the single argument
 * arg. When a thread calls thread_create, the caller does not yield the CPU.
 * The newly created thread is put on the ready queue but is not executed right
 * away.
 *
 * returns a positive integer thread ID that can be used later to call
 * thread_join and thus wait for a given thread to terminate. Upon failure, it
 * will return -1.
 */
int thread_create(void (*func)(void*), void* arg, int priority) {
  thread_t* t = (thread_t*)malloc(sizeof(thread_t));
  if (!t) return -1;
  memset(t, 0, sizeof(thread_t));
  t->thread_id = lib.next_tid++;

  t->priority = priority;
  t->state = READY;
  t->join_waiting_on = -1;
  t->func = func;
  t->arg = arg;

  t->stack = (char*)malloc(STACKSIZE);
  if (t->stack == NULL) {
    free(t);
    return -1;
  }
  t->valgrind_id = VALGRIND_STACK_REGISTER(t->stack, t->stack + STACKSIZE);

  getcontext(&t->context);

  t->context.uc_stack.ss_sp = t->stack;
  t->context.uc_stack.ss_size = STACKSIZE;
  t->context.uc_link = NULL;
  t->context.uc_stack.ss_flags = 0;

  makecontext(&t->context, thread_wrapper, 0);

  t->all_next = lib.all_threads;
  lib.all_threads = t;

  log_event("CREATED", t->thread_id, t->priority);

  // call func with arg
  append(t);
  return t->thread_id;
}

/**
 * causes the current/calling thread to yield the CPU to the next runnable
 * thread. The yielding thread should be put at the tail of the ready queue. If
 * the caller is the only runnable thread, it will be selected to run again, in
 * other words, the yield will have no effect.
 *
 * Upon success, thread_yield should return 0. You may assume that the call
 * always succeeds, which is on par with the current Linux pthread_yield
 * implementation.
 */
int thread_yield(void) {
  if (!lib.current) return 0;

  log_event("STOPPED", lib.current->thread_id, lib.current->priority);

  lib.current->state = READY;
  append(lib.current);

  // record time here

  swapcontext(&lib.current->context, &lib.scheduler_context);
  return 0;
}

/**
 * suspends execution of the calling thread until the target thread terminates.
 *
 * Upon success, thread_join should return 0 (this includes, of course, the case
 * where the thread is already finished). If given a bad ID or if any other
 * failure ocurres, thread_join should return -1
 */
int thread_join(int tid) {
  if (tid <= 0) return -1;

  thread_t* target = NULL;

  for (thread_t* temp = lib.all_threads; temp != NULL; temp = temp->all_next) {
    if (temp->thread_id == tid) {
      target = temp;
      break;
    }
  }

  if (!target) return -1;

  if (target->state == FINISHED) {
    return 0;
  }

  // block current thread until target finishes
  lib.current->state = BLOCKED;
  lib.current->join_waiting_on = tid;
  log_event("STOPPED", lib.current->thread_id, lib.current->priority);

  swapcontext(&lib.current->context, &lib.scheduler_context);
  return 0;
}
