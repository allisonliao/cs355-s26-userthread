#define _XOPEN_SOURCE 700
#include "userthread.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <ucontext.h>
#include <valgrind/valgrind.h>

#include "valgrind.h"

/* -------------------------------- CONSTANTS ------------------------------- */

// aging weight: new = ALPHA * last_time + (1 - ALPHA) * old
#define ALPHA 0.5

// quantum in microseconds
#define QUANTUM 10000

// default initial job length
#define DEFAULT_LENGTH ((double)QUANTUM / 2)

/* ---------------------------------- TYPES --------------------------------- */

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
  double job_length;           // current estimated burst length
  struct timeval burst_start;  // start time of last scheduled

} thread_t;

typedef struct {
  thread_t* r_head;       // head of ready queue
  thread_t* r_tail;       // tail of ready queue
  thread_t* all_threads;  // linked-list all threads
  thread_t* current;      // currently running thread

  int policy;             // fifo, sjf, or priority
  unsigned int next_tid;  // counter for assigning ids

  ucontext_t scheduler_context;
  int scheduler_valgrind_id;

  // for SJF
  double global_avg_len;  // global average job length
  int global_avg_ct;      // number of threads that are counted

  volatile sig_atomic_t preempt;

} thread_lib_t;

static thread_lib_t lib;

/* --------------------------------- LOGGING -------------------------------- */

static FILE* log_fp = NULL;

/**
 * Initializes the log output file.
 */
static void log_init(void) {
  log_fp = fopen("userthread_log.txt", "w");
  if (!log_fp) {
    fprintf(stderr, "Warning: could not open userthread_log.txt for writing\n");
  }
}

/**
 * Prints a log to the output file, including ticks, operation, thread ID, and
 * priority (if applicable).
 * @param op Operation to be logged
 * @param tid ID of thread performing the operation
 * @param priority Priority of thread if applicable
 */
static void log_event(const char* op, int tid, int priority) {
  if (!log_fp) return;
  clock_t ticks = clock();
  fprintf(log_fp, "[%lu]\t%s\t%d\t%d\n", (unsigned long)ticks, op, tid,
          priority);
  fflush(log_fp);
}

/**
 * Closes the log file.
 */
static void log_close(void) {
  if (log_fp) {
    fclose(log_fp);
    log_fp = NULL;
  }
}

/* ----------------------------- SJF SCHEDULING ----------------------------- */

/**
 * For SJF scheduling, starts timer.
 */
static void start_timer(void) {
  if (lib.policy != SJF) return;

  struct itimerval it;
  it.it_value.tv_sec = 0;
  it.it_value.tv_usec = QUANTUM;
  it.it_interval.tv_sec = 0;
  it.it_interval.tv_usec = QUANTUM;

  setitimer(ITIMER_REAL, &it, NULL);
}

/**
 * For SJF scheduling, stops timer.
 */
static void stop_timer(void) {
  struct itimerval it;
  memset(&it, 0, sizeof(it));
  setitimer(ITIMER_REAL, &it, NULL);
}

/* --------------------------- BURST TIME / AGING --------------------------- */

/**
 * Start burst when thread is about to run.
 * @param t Thread that is getting CPU
 */
static void start_burst(thread_t* t) { gettimeofday(&t->burst_start, NULL); }

static void end_burst(thread_t* t) {
  struct timeval now;
  gettimeofday(&now, NULL);

  double elapsed = (now.tv_sec - t->burst_start.tv_sec) * 1e6 +
                   (now.tv_usec - t->burst_start.tv_usec);

  // aging weight: new = ALPHA * last_time + (1 - ALPHA) * old
  t->job_length = ALPHA * elapsed + (1.0 - ALPHA) * t->job_length;

  // update globals
  lib.global_avg_ct++;
  lib.global_avg_len +=
      (t->job_length - lib.global_avg_len) / lib.global_avg_ct;
}

/* ------------------------- READY QUEUE OPERATIONS ------------------------- */

/**
 * Adds thread to end (tail) of ready queue.
 * @param t Thread to append
 */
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

/**
 * Returns last thread from head and removes it from the queue.
 * @return Newly removed thread
 */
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

/**
 * Inserts thread by SJF algorithm. Only called when policy is already
 * guaranteed to be SJF.
 * @param t Thread to be added to ready queue
 */
static void insert_sjf(thread_t* t) {
  t->prev = NULL;
  t->next = NULL;

  if (lib.r_head == NULL) {
    lib.r_head = lib.r_tail = t;
    return;
  }

  // find place to insert
  thread_t* curr = lib.r_head;
  while (curr != NULL && curr->job_length <= t->job_length) {
    curr = curr->next;
  }

  if (curr == NULL) {
    // insert at tail
    t->prev = lib.r_tail;
    lib.r_tail->next = t;
    lib.r_tail = t;
  } else if (curr->prev == NULL) {
    // insert at head
    lib.r_head->prev = t;
    t->next = lib.r_head;
    lib.r_head = t;
  } else {
    // insert before curr
    // curr->prev = t;
    // curr->prev->next = t;
    // t->next = curr;
    // t->prev = curr->prev;
    t->prev = curr->prev;
    t->next = curr->next;
    curr->prev->next = t;
    curr->prev = t;
  }
}

/**
 * Adds thread to queue depending on the policy. Priority scheduling is
 * implemented here.
 * @param t Thread to be added to ready queue
 */
static void add_to_queue(thread_t* t) {
  if (lib.policy == FIFO) {
    append(t);
  } else if (lib.policy == SJF) {
    insert_sjf(t);
  } else if (lib.policy == PRIORITY) {
    // insert sorted by priority descending
    t->next = NULL;
    t->prev = NULL;

    if (lib.r_head == NULL) {
      lib.r_head = lib.r_tail = t;
      return;
    }

    thread_t* curr = lib.r_head;
    while (curr != NULL && curr->priority >= t->priority) curr = curr->next;
    if (curr == NULL) {
      // insert at tail
      t->prev = lib.r_tail;
      lib.r_tail->next = t;
      lib.r_tail = t;
    } else if (curr->prev == NULL) {
      // insert at head
      lib.r_head->prev = t;
      t->next = lib.r_head;
      lib.r_head = t;
    } else {
      // insert before curr
      // curr->prev = t;
      // curr->prev->next = t;
      // t->next = curr;
      // t->prev = curr->prev;
      t->prev = curr->prev;
      t->next = curr->next;
      curr->prev->next = t;
      curr->prev = t;
    }
  }
}

/* ---------------------- SIGNAL HANDLER FOR PREEMPTION --------------------- */

static void sigalrm_handler(int sig) {
  (void)sig;

  // if nothing is happening
  if (!lib.current || lib.r_head == NULL) return;

  // if current thread is still shortest, do nothing
  if (lib.policy == SJF && lib.r_head->job_length >= lib.current->job_length)
    return;

  // pre empt
  lib.preempt = 1;

  end_burst(lib.current);

  // put current back on queue
  lib.current->state = READY;
  add_to_queue(lib.current);

  log_event("READY", lib.current->thread_id, lib.current->priority);

  // swap back to scheduler
  swapcontext(&lib.current->context, &lib.scheduler_context);

  lib.preempt = 0;
}

/* ------------------------------- SCHEDULING ------------------------------- */

/**
 * Checks if all threads are finished.
 * @return 1 if all threads are finished, 0 otherwise
 */
static int all_done(void) {
  for (thread_t* t = lib.all_threads; t; t = t->all_next) {
    if (t->state != FINISHED) return 0;
  }
  return 1;
}

/**
 * Runs the next thread in scheduler_context.
 */
static void scheduler(void) {
  while (1) {
    thread_t* next = pop();
    if (!next) {
      if (all_done()) exit(0);
      continue;
    }

    next->state = RUNNING;
    lib.current = next;

    // for SJF
    start_burst(next);
    start_timer();

    log_event("SCHEDULED", next->thread_id, next->priority);

    swapcontext(&lib.scheduler_context, &next->context);
  }
}

/* -------------------------------- THREADING ------------------------------- */

/**
 * Wrapper that calls the thread's function and provides a place for the thread
 * to return to upon termination.
 */
static void thread_wrapper(void) {
  lib.current->func(lib.current->arg);  // run function

  // for SJF
  stop_timer();
  end_burst(lib.current);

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
 * Initializes the thread library, taking a policy.
 * @param policy FIFO, SJF, or PRIORITY
 * @return 0 on success, -1 failure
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

  // use sigalrm handler
  if (lib.policy == SJF) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));

    sa.sa_handler = sigalrm_handler;
    sigemptyset(&sa.sa_mask);

    // sa restart interrupted calls
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGALRM, &sa, NULL) == -1) return -1;
  }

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
 * Shuts down the thread library and do all necessary clean ups.
 * @return 0
 */
int thread_libterminate(void) {
  stop_timer();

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
 * Creates a new thread, calling the indicated function with the given argument.
 * CPU is not yielded, new thread is put on the ready queue but not immediately
 * executed.
 * @param func Function to be called by new thread
 * @param arg Single argument to be passed in
 * @param priority Priority level, if priority scheduling is in use
 * @return positive integer thread ID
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

  t->job_length = DEFAULT_LENGTH;
  if (lib.global_avg_ct > 0) {
    t->job_length = lib.global_avg_len;
  }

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
  add_to_queue(t);
  return t->thread_id;
}

/**
 * Causes current thread to yield the CPU to the next ready thread. The yielding
 * thread is appended to the ready queue (tail).
 * @return 0 on success
 */
int thread_yield(void) {
  if (!lib.current) return 0;

  // for SJF
  stop_timer();
  end_burst(lib.current);

  log_event("STOPPED", lib.current->thread_id, lib.current->priority);

  lib.current->state = READY;
  append(lib.current);

  // record time here

  swapcontext(&lib.current->context, &lib.scheduler_context);
  return 0;
}

/**
 * Suspends execution of the calling thread until the target thread terminates.
 * @param tid ID of target thread to wait on
 * @return 0 on sucess, -1 on failure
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

  // for SJF
  stop_timer();
  end_burst(lib.current);

  // block current thread until target finishes
  lib.current->state = BLOCKED;
  lib.current->join_waiting_on = tid;
  log_event("STOPPED", lib.current->thread_id, lib.current->priority);

  swapcontext(&lib.current->context, &lib.scheduler_context);
  return 0;
}
