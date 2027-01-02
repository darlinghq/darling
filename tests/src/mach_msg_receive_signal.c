// Copyright (C) 2026 Lubos Dolezel
//
// Signals that arrive while a thread waits in a Mach receive, on a port and on
// a port set:
// 1. the trap returns MACH_RCV_INTERRUPTED, with or without MACH_RCV_INTERRUPT;
// 2. a call that sends and receives sends its message once: mach_msg() repeats
//    only the receive, and with MACH_RCV_INTERRUPT it returns to the caller;
// 3. MACH_RCV_TIMEOUT while signals keep coming, faster than the timeout: each
//    one makes mach_msg() start the receive again with the whole timeout, so
//    the call ends that long after the last signal (macOS 26.7.3 does this);
// 4. signals sent together with messages: every message arrives once, in order.
// Every check has a port of its own: a call that Darling hands to darlingserver
// takes the port's queue there, and later receives wait there too.
// Builds for x86_64 and i386 and runs on macOS.
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// exported by libsystem_kernel, but declared in no public header
extern mach_msg_return_t mach_msg_trap(mach_msg_header_t *msg, mach_msg_option_t option, mach_msg_size_t send_size,
    mach_msg_size_t rcv_size, mach_port_name_t rcv_name, mach_msg_timeout_t timeout, mach_port_name_t notify);

#define CALLS 50
#define MESSAGES 5000
#define TIMEOUT_MS 1000
#define SIGNAL_MS 10
#define SIGNALS 150 // for longer than the timeout

typedef struct {
    mach_msg_header_t header;
    mach_msg_max_trailer_t trailer;
} buffer_t;

static pthread_t caller;
static volatile int waiting, signals;
static mach_port_t message_port; // where the helpers send

static void on_signal(int sig)
{
    (void)sig;
    signals++;
}

static double now_ms(void)
{
    static mach_timebase_info_data_t base;
    if (base.denom == 0)
        mach_timebase_info(&base);
    return (double)mach_absolute_time() * base.numer / base.denom / 1e6;
}

static void fill(mach_msg_header_t *h, mach_port_t port, int id)
{
    memset(h, 0, sizeof *h);
    h->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MAKE_SEND, 0);
    h->msgh_size = sizeof *h;
    h->msgh_remote_port = port;
    h->msgh_id = id;
}

static void send_to(mach_port_t port, int id)
{
    mach_msg_header_t h;
    fill(&h, port, id);
    const kern_return_t kr = mach_msg(&h, MACH_SEND_MSG, sizeof h, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
    if (kr != KERN_SUCCESS)
        printf("send %d: 0x%x\n", id, kr);
}

static void *signal_until_returned(void *arg)
{
    (void)arg;
    while (waiting) {
        usleep(1000);
        pthread_kill(caller, SIGUSR1);
    }
    return NULL;
}

static void *signal_then_send(void *arg)
{
    (void)arg;
    for (int i = 0; i < 5; i++) {
        usleep(1000);
        pthread_kill(caller, SIGUSR1);
    }
    send_to(message_port, -1);
    return NULL;
}

static void *signal_regularly(void *arg)
{
    (void)arg;
    for (int i = 0; i < SIGNALS && waiting; i++) {
        usleep(SIGNAL_MS * 1000);
        pthread_kill(caller, SIGUSR1);
    }
    return NULL;
}

static void *send_with_signals(void *arg)
{
    (void)arg;
    for (int i = 0; i < MESSAGES; i++) {
        // the signal before, after, or on both sides of the message
        if (i % 3 != 1)
            pthread_kill(caller, SIGUSR1);
        send_to(message_port, i);
        if (i % 3 != 0)
            pthread_kill(caller, SIGUSR1);
        if (i % 4 == 0)
            usleep(20);
    }
    return NULL;
}

static int check_trap(const char *what, mach_port_t name, mach_msg_option_t interrupt)
{
    buffer_t b;
    pthread_t helper;
    waiting = 1;
    pthread_create(&helper, NULL, signal_until_returned, NULL);
    const kern_return_t kr = mach_msg_trap(&b.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT | interrupt, 0, sizeof b, name,
        3000, MACH_PORT_NULL);
    waiting = 0;
    pthread_join(helper, NULL);
    printf("%s: trap%s: 0x%x\n", what, interrupt ? " with MACH_RCV_INTERRUPT" : "", kr);
    return kr != MACH_RCV_INTERRUPTED;
}

static int check_send_and_receive(const char *what, mach_port_t name, mach_msg_option_t interrupt)
{
    mach_port_t other;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &other);
    for (int i = 0; i < CALLS; i++) {
        buffer_t b;
        pthread_t helper;
        waiting = 1;
        pthread_create(&helper, NULL, interrupt ? signal_until_returned : signal_then_send, NULL);
        fill(&b.header, other, i);
        kern_return_t kr = mach_msg(&b.header, MACH_SEND_MSG | MACH_RCV_MSG | interrupt, sizeof b.header, sizeof b, name,
            0, MACH_PORT_NULL);
        waiting = 0;
        pthread_join(helper, NULL);
        if (kr != (interrupt ? MACH_RCV_INTERRUPTED : KERN_SUCCESS) || (!interrupt && b.header.msgh_id != -1)) {
            printf("%s: call %d returned 0x%x, message %d\n", what, i, kr, b.header.msgh_id);
            return 1;
        }
        kr = mach_msg(&b.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, other, 0, MACH_PORT_NULL);
        const int id = b.header.msgh_id;
        const kern_return_t again = mach_msg(&b.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, other, 0,
            MACH_PORT_NULL);
        if (kr != KERN_SUCCESS || id != i || again != MACH_RCV_TIMED_OUT) {
            printf("%s: call %d: its message: 0x%x, id %d; once more: 0x%x\n", what, i, kr, id, again);
            return 1;
        }
    }
    mach_port_mod_refs(mach_task_self(), other, MACH_PORT_RIGHT_RECEIVE, -1);
    printf("%s: %d calls%s sent once\n", what, CALLS, interrupt ? " with MACH_RCV_INTERRUPT" : "");
    return 0;
}

static int check_timeout(const char *what, mach_port_t name, mach_msg_option_t unused)
{
    (void)unused;
    buffer_t b;
    pthread_t helper;
    waiting = 1;
    const int before = signals;
    pthread_create(&helper, NULL, signal_regularly, NULL);
    const double start = now_ms();
    const kern_return_t kr = mach_msg(&b.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, name, TIMEOUT_MS,
        MACH_PORT_NULL);
    const double took = now_ms() - start;
    waiting = 0;
    pthread_join(helper, NULL);
    printf("%s: timeout of %d ms with a signal every %d ms: 0x%x after %.0f ms, %d signals\n", what, TIMEOUT_MS,
        SIGNAL_MS, kr, took, signals - before);
    return kr != MACH_RCV_TIMED_OUT || took < SIGNALS * SIGNAL_MS + TIMEOUT_MS;
}

static int check_race(const char *what, mach_port_t name, mach_msg_option_t interrupt)
{
    pthread_t helper;
    int interrupted = 0;
    pthread_create(&helper, NULL, send_with_signals, NULL);
    for (int i = 0; i < MESSAGES; i++) {
        buffer_t b;
        kern_return_t kr;
        while ((kr = mach_msg(&b.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT | interrupt, 0, sizeof b, name, 10000,
                    MACH_PORT_NULL)) == MACH_RCV_INTERRUPTED && interrupt)
            interrupted++;
        if (kr != KERN_SUCCESS || b.header.msgh_id != i) {
            printf("%s: receive %d: 0x%x, message %d\n", what, i, kr, b.header.msgh_id);
            return 1;
        }
    }
    pthread_join(helper, NULL);
    buffer_t b;
    const kern_return_t kr = mach_msg(&b.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, name, 0, MACH_PORT_NULL);
    printf("%s: %d messages with signals, %d times interrupted; once more: 0x%x\n", what, MESSAGES, interrupted, kr);
    return kr != MACH_RCV_TIMED_OUT;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGUSR1, &sa, NULL);
    caller = pthread_self();

    static const struct {
        int (*check)(const char *what, mach_port_t name, mach_msg_option_t interrupt);
        mach_msg_option_t interrupt;
    } checks[] = {
        { check_trap, 0 },
        { check_trap, MACH_RCV_INTERRUPT },
        { check_send_and_receive, MACH_RCV_INTERRUPT },
        { check_send_and_receive, 0 },
        { check_timeout, 0 },
        { check_race, MACH_RCV_INTERRUPT },
        { check_race, 0 },
    };
    int failed = 0;
    for (int in_set = 0; in_set < 2; in_set++) {
        for (size_t i = 0; i < sizeof checks / sizeof *checks; i++) {
            mach_port_t name; // the port, or a set with it
            mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &message_port);
            name = message_port;
            if (in_set) {
                mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &name);
                mach_port_insert_member(mach_task_self(), message_port, name);
            }
            failed += checks[i].check(in_set ? "set" : "port", name, checks[i].interrupt);
        }
    }
    printf(failed ? "FAIL\n" : "PASS\n");
    return failed != 0;
}
