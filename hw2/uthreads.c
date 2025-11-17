#include "uthreads.h"

#define JB_SP 6
#define JB_PC 7
typedef unsigned long address_t;

static thread_t threads[MAX_THREAD_NUM];
static char     stacks[MAX_THREAD_NUM][STACK_SIZE];
static int      total_quantums = 0;
static int      quantum_usecs  = 0;
static int      current_tid    = 0;
static int ready_queue[MAX_THREAD_NUM];
static int ready_front = 0, ready_back = 0;

static address_t translate_address(address_t addr)
{
    address_t ret;
    asm volatile("xor %%fs:0x30, %0\n"
                 "rol $0x11,  %0\n"
                 : "=g"(ret)
                 : "0"(addr));
    return ret;
}

static void enqueue_ready(int tid)
{
    int next = (ready_back + 1) % MAX_THREAD_NUM;
    if (next == ready_front) {
        fprintf(stderr, "thread library error: ready queue overflow\n");
        exit(1);
    }
    ready_queue[ready_back] = tid;
    ready_back              = next;
}

static int dequeue_ready(void)
{
    while (ready_front != ready_back) {
        int tid = ready_queue[ready_front];
        ready_front = (ready_front + 1) % MAX_THREAD_NUM;
        if (threads[tid].state == THREAD_READY)
            return tid;
    }
    return -1;
}

static void setup_timer(void)
{
    struct sigaction sa = {0};
    sa.sa_handler = timer_handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGVTALRM, &sa, NULL) == -1) {
        perror("sigaction"); exit(1);
    }

    struct itimerval tv = {
        .it_value    = { quantum_usecs / 1000000,
                         quantum_usecs % 1000000 },
        .it_interval = { quantum_usecs / 1000000,
                         quantum_usecs % 1000000 }
    };
    if (setitimer(ITIMER_VIRTUAL, &tv, NULL) == -1) {
        perror("setitimer"); exit(1);
    }
}

int uthread_init(int usecs)
{
    if (usecs <= 0) {
        fprintf(stderr, "thread library error: invalid quantum_usecs\n");
        return -1;
    }
    quantum_usecs  = usecs;
    total_quantums = 1;

    for (int i = 0; i < MAX_THREAD_NUM; ++i) {
        threads[i].state = THREAD_UNUSED;
        threads[i].quantums = 0;
    }

    threads[0].tid      = 0;
    threads[0].state    = THREAD_RUNNING;
    threads[0].quantums = 1;

    if (sigsetjmp(threads[0].env, 1) != 0)
        return 0;        

    setup_timer();
    return 0;
}

int uthread_spawn(thread_entry_point entry)
{
    if (!entry) {
        fprintf(stderr, "thread library error: null entry point\n");
        return -1;
    }

    sigset_t blk; sigemptyset(&blk); sigaddset(&blk, SIGVTALRM);
    sigprocmask(SIG_BLOCK, &blk, NULL);

    int tid = -1;
    for (int i = 1; i < MAX_THREAD_NUM; ++i)
        if (threads[i].state == THREAD_UNUSED) { tid = i; break; }

    if (tid == -1) {
        fprintf(stderr, "thread library error: no available TIDs\n");
        sigprocmask(SIG_UNBLOCK, &blk, NULL);
        return -1;
    }

    address_t sp = (address_t)(stacks[tid] + STACK_SIZE - sizeof(address_t));
    address_t pc = (address_t)entry;

    sigsetjmp(threads[tid].env, 1);
    threads[tid].env->__jmpbuf[JB_SP] = translate_address(sp);
    threads[tid].env->__jmpbuf[JB_PC] = translate_address(pc);
    sigemptyset(&threads[tid].env->__saved_mask);

    threads[tid].tid         = tid;
    threads[tid].state       = THREAD_READY;
    threads[tid].quantums    = 0;
    threads[tid].sleep_until = 0;
    threads[tid].entry       = entry;

    enqueue_ready(tid);
    sigprocmask(SIG_UNBLOCK, &blk, NULL);
    return tid;
}

int uthread_terminate(int tid)
{
    if (tid < 0 || tid >= MAX_THREAD_NUM || threads[tid].state == THREAD_UNUSED) {
        fprintf(stderr, "thread library error: invalid terminate tid\n");
        return -1;
    }
    if (tid == 0) { exit(0); } // kills the entire process 

    threads[tid].state = THREAD_UNUSED;
    if (tid == current_tid) schedule_next();
    return 0;
}

int uthread_block(int tid)
{
    if (tid <= 0 || tid >= MAX_THREAD_NUM || threads[tid].state == THREAD_UNUSED) {
        fprintf(stderr, "thread library error: invalid block tid\n");
        return -1;
    }
    if (threads[tid].state == THREAD_BLOCKED) return 0;

    threads[tid].state = THREAD_BLOCKED;
    if (tid == current_tid) schedule_next();
    return 0;
}

int uthread_resume(int tid)
{
    if (tid < 0 || tid >= MAX_THREAD_NUM || threads[tid].state == THREAD_UNUSED) {
        fprintf(stderr, "thread library error: invalid resume tid\n");
        return -1;
    }
    if (threads[tid].state == THREAD_BLOCKED && threads[tid].sleep_until == 0) {
        threads[tid].state = THREAD_READY;
        enqueue_ready(tid);
    }
    return 0;
}

int uthread_sleep(int num_q)
{
    if (current_tid == 0 || num_q <= 0) {
        fprintf(stderr, "thread library error: invalid sleep\n");
        return -1;
    }
    threads[current_tid].state       = THREAD_BLOCKED;
    threads[current_tid].sleep_until = total_quantums + num_q;
    schedule_next();
    return 0;
}

int uthread_get_tid()                { return current_tid;      }
int uthread_get_total_quantums()     { return total_quantums;    }

int uthread_get_quantums(int tid)
{
    if (tid < 0 || tid >= MAX_THREAD_NUM || threads[tid].state == THREAD_UNUSED) {
        fprintf(stderr, "thread library error: invalid get_quantums tid\n");
        return -1;
    }
    return threads[tid].quantums;
}

void schedule_next(void)
{
    sigset_t blk; sigemptyset(&blk); sigaddset(&blk, SIGVTALRM);
    sigprocmask(SIG_BLOCK, &blk, NULL);

    if (sigsetjmp(threads[current_tid].env, 1) != 0) {
        sigprocmask(SIG_UNBLOCK, &blk, NULL);
        return;  // when the thread resumes
    }

    if (threads[current_tid].state == THREAD_RUNNING) {
        threads[current_tid].state = THREAD_READY;
        enqueue_ready(current_tid);
    }

    int next = dequeue_ready();
    if (next == -1) {
        fprintf(stderr, "thread library error: no READY threads\n");
        exit(1);
    }

    current_tid                  = next;
    threads[next].state          = THREAD_RUNNING;
    threads[next].quantums      += 1;

    sigprocmask(SIG_UNBLOCK, &blk, NULL);
    siglongjmp(threads[next].env, 1);
}

void timer_handler(int signum)
{
    ++total_quantums;

    //wake sleeping threads whose timeout expired
    for (int i = 0; i < MAX_THREAD_NUM; ++i)
        if (threads[i].state == THREAD_BLOCKED &&
            threads[i].sleep_until &&
            total_quantums >= threads[i].sleep_until)
        {
            threads[i].sleep_until = 0;
            threads[i].state       = THREAD_READY;
            enqueue_ready(i);
        }

    schedule_next();
}