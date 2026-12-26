// Copyright (C) 2026 Lubos Dolezel
//
// A mach_msg() that sends and then receives must not fail because a signal
// arrives while the kernel maps the received message's out-of-line memory
// into the caller. Once the send is done, an interruption is reported only as
// MACH_RCV_INTERRUPTED, and only to a caller that passed MACH_RCV_INTERRUPT;
// for others mach_msg() makes the receive again, without the send. The
// message is never lost and never sent twice.
//
// One thread keeps signalling the main thread (SIGUSR1, empty handler), which
// 1. calls task_threads(), a MIG routine whose reply has an out-of-line array
//    of ports, and finds its own thread in every result;
// 2. sends itself numbered messages with out-of-line memory and receives them
//    in the same call; every message must arrive once, intact and in order;
// 3. does the same with MACH_RCV_INTERRUPT, making the receive again itself
//    after MACH_RCV_INTERRUPTED;
// 4. sends to one port and waits on another, empty one: with MACH_RCV_INTERRUPT
//    a signal ends the wait with MACH_RCV_INTERRUPTED, without it the wait goes
//    on until a message arrives there; the first message is sent once;
// 5. does 2 while the handler makes such calls of its own, on other ports, and
//    is interrupted in turn; every call gets its own message;
// 6. does 2 on a new port each time while the handler leaves with siglongjmp(),
//    or destroys the port's receive right; the calls after it are unaffected.
// Builds for x86_64 and i386 and runs on macOS.
#include <mach/mach.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CALLS 500
#define ROUNDS 200
#define WAITS 100
#define SIZE 20000
#define DEPTH 3
#define SIGNALS_PER_CALL 8
#define NESTED_CALLS 2000 // then the handler only counts, so that a slow machine gets on

typedef struct {
    mach_msg_header_t header;
    mach_msg_body_t body;
    mach_msg_ool_descriptor_t data;
} ool_message_t;

typedef struct {
    ool_message_t message;
    mach_msg_max_trailer_t trailer;
} receive_buffer_t;

static volatile int done;
static volatile sig_atomic_t signals;
static pthread_t caller;
static unsigned char payload[SIZE + 256];

static enum { COUNT, CALL, JUMP, DESTROY } volatile action;
static volatile int depth, armed;
static volatile int finished; // calls of the main thread, outside the handler
static volatile int nested_calls, nested_failures;
static mach_port_t nested_ports[DEPTH];
static volatile mach_port_t victim;
static sigjmp_buf jump;

static kern_return_t call_self(mach_port_t port, int id, mach_msg_option_t interrupt, receive_buffer_t *b, int *interrupted)
{
    memset(b, 0, sizeof *b);
    ool_message_t *m = &b->message;
    m->header.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS_REMOTE(MACH_MSG_TYPE_MAKE_SEND);
    m->header.msgh_size = sizeof *m;
    m->header.msgh_remote_port = port;
    m->header.msgh_id = id;
    m->body.msgh_descriptor_count = 1;
    m->data.address = payload + id % 251;
    m->data.size = SIZE;
    m->data.copy = MACH_MSG_VIRTUAL_COPY;
    m->data.type = MACH_MSG_OOL_DESCRIPTOR;

    kern_return_t kr = mach_msg(&m->header, MACH_SEND_MSG | MACH_RCV_MSG | interrupt, sizeof *m, sizeof *b, port, 0,
        MACH_PORT_NULL);
    while (interrupt && kr == MACH_RCV_INTERRUPTED) {
        ++*interrupted;
        kr = mach_msg(&m->header, MACH_RCV_MSG | interrupt, 0, sizeof *b, port, 0, MACH_PORT_NULL);
    }
    return kr;
}

// the message with this id arrived; frees its memory
static int check_received(receive_buffer_t *b, int id)
{
    ool_message_t *m = &b->message;
    const int good = m->header.msgh_id == id && m->data.size == SIZE &&
        memcmp(m->data.address, payload + id % 251, SIZE) == 0;
    vm_deallocate(mach_task_self(), (vm_address_t)m->data.address, m->data.size);
    return good;
}

static void on_signal(int sig)
{
    (void)sig;
    signals++;
    if (action == CALL && depth < DEPTH && nested_calls < NESTED_CALLS) {
        receive_buffer_t b;
        const int id = 100000 + nested_calls++;
        const mach_port_t port = nested_ports[depth++];
        if (call_self(port, id, 0, &b, NULL) != KERN_SUCCESS || !check_received(&b, id))
            nested_failures++;
        depth--;
    } else if (action == JUMP && armed) {
        armed = 0;
        siglongjmp(jump, 1);
    } else if (action == DESTROY && armed) {
        armed = 0;
        mach_port_mod_refs(mach_task_self(), victim, MACH_PORT_RIGHT_RECEIVE, -1);
    }
}

static void *disturber(void *arg)
{
    (void)arg;
    int seen = -1, sent = 0;
    while (!done) {
        // The signal isn't blocked in its own handler. Without a limit, signals that come faster than the handlers
        // finish would nest until the stack is full.
        if (seen != finished) {
            seen = finished;
            sent = 0;
        }
        if (sent < SIGNALS_PER_CALL) {
            sent++;
            pthread_kill(caller, SIGUSR1);
        }
        usleep(100);
    }
    return NULL;
}

static int check_task_threads(void)
{
    const mach_port_t self = mach_thread_self();
    int failed = 0;
    for (int i = 0; i < CALLS; i++) {
        thread_act_array_t threads = NULL;
        mach_msg_type_number_t count = 0;
        const kern_return_t kr = task_threads(mach_task_self(), &threads, &count);
        finished++;
        if (kr != KERN_SUCCESS) {
            if (failed++ == 0)
                printf("task_threads: call %d returned 0x%x\n", i, kr);
            continue;
        }
        int found = 0;
        for (mach_msg_type_number_t k = 0; k < count; k++) {
            found += threads[k] == self;
            mach_port_deallocate(mach_task_self(), threads[k]);
        }
        vm_deallocate(mach_task_self(), (vm_address_t)threads, count * sizeof *threads);
        if (found != 1) {
            printf("task_threads: call %d found the calling thread %d times\n", i, found);
            failed++;
        }
    }
    printf("task_threads: %d of %d calls failed\n", failed, CALLS);
    mach_port_deallocate(mach_task_self(), self);
    return failed;
}

static int check_messages(mach_port_t port, mach_msg_option_t interrupt)
{
    int interrupted = 0;
    for (int i = 0; i < CALLS; i++) {
        receive_buffer_t b;
        const kern_return_t kr = call_self(port, i, interrupt, &b, &interrupted);
        finished++;
        if (kr != KERN_SUCCESS) {
            printf("messages: call %d returned 0x%x\n", i, kr);
            return 1;
        }
        if (!check_received(&b, i)) {
            printf("messages: call %d got message %d, or wrong contents\n", i, b.message.header.msgh_id);
            return 1;
        }
    }

    // nothing was sent twice
    receive_buffer_t b;
    const kern_return_t kr = mach_msg(&b.message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, port, 0,
        MACH_PORT_NULL);
    if (kr != MACH_RCV_TIMED_OUT) {
        printf("messages: one more receive returned 0x%x\n", kr);
        return 1;
    }
    printf("messages%s: %d received, %d times interrupted\n", interrupt ? " with MACH_RCV_INTERRUPT" : "", CALLS,
        interrupted);
    return 0;
}

static kern_return_t send_plain(mach_port_t port, int id)
{
    mach_msg_header_t m = { MACH_MSGH_BITS(MACH_MSG_TYPE_MAKE_SEND, 0), sizeof m, port, MACH_PORT_NULL, 0, id };
    return mach_msg(&m, MACH_SEND_MSG, sizeof m, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
}

static volatile int waiting; // until the call has returned

// signals while the call waits; then, if it is given a port, ends the wait with a message
static void *signal_late(void *empty)
{
    for (int i = 0; empty ? i < 5 : waiting; i++) {
        usleep(1000);
        pthread_kill(caller, SIGUSR1);
    }
    if (empty)
        send_plain(*(mach_port_t *)empty, -1);
    return NULL;
}

static int check_waiting(mach_port_t port, mach_msg_option_t interrupt)
{
    mach_port_t empty;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &empty);
    for (int i = 0; i < WAITS; i++) {
        pthread_t helper;
        waiting = 1;
        pthread_create(&helper, NULL, signal_late, interrupt ? NULL : &empty);
        receive_buffer_t b;
        memset(&b, 0, sizeof b);
        mach_msg_header_t *h = &b.message.header;
        h->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MAKE_SEND, 0);
        h->msgh_size = sizeof *h;
        h->msgh_remote_port = port;
        h->msgh_id = i;
        kern_return_t kr = mach_msg(h, MACH_SEND_MSG | MACH_RCV_MSG | interrupt, sizeof *h, sizeof b, empty, 0, MACH_PORT_NULL);
        waiting = 0;
        pthread_join(helper, NULL);
        if (kr != (interrupt ? MACH_RCV_INTERRUPTED : KERN_SUCCESS) || (!interrupt && h->msgh_id != -1)) {
            printf("waiting: call %d returned 0x%x, message %d\n", i, kr, h->msgh_id);
            return 1;
        }
        kr = mach_msg(h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, port, 0, MACH_PORT_NULL);
        if (kr != KERN_SUCCESS || h->msgh_id != i) {
            printf("waiting: the message of call %d wasn't sent (0x%x, message %d)\n", i, kr, h->msgh_id);
            return 1;
        }
        kr = mach_msg(h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, port, 0, MACH_PORT_NULL);
        if (kr != MACH_RCV_TIMED_OUT) {
            printf("waiting: the message of call %d was sent again (0x%x)\n", i, kr);
            return 1;
        }
    }
    mach_port_mod_refs(mach_task_self(), empty, MACH_PORT_RIGHT_RECEIVE, -1);
    printf("waiting%s: %d calls, each sent once\n", interrupt ? " with MACH_RCV_INTERRUPT" : "", WAITS);
    return 0;
}

static int check_nested(mach_port_t port)
{
    for (int i = 0; i < DEPTH; i++)
        mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &nested_ports[i]);
    action = CALL;
    const int failed = check_messages(port, 0);
    action = COUNT;
    printf("nested: %d of %d calls failed\n", nested_failures, nested_calls);
    return failed || nested_failures != 0 || nested_calls == 0;
}

static int check_given_up(int what)
{
    volatile int given_up = 0;
    for (volatile int i = 0; i < ROUNDS; i++) {
        mach_port_t port;
        mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
        victim = port;
        action = what;
        if (sigsetjmp(jump, 1) == 0) {
            receive_buffer_t b;
            armed = 1;
            const kern_return_t kr = call_self(port, i, 0, &b, NULL);
            const int left = armed;
            armed = 0;
            if (kr == KERN_SUCCESS) {
                if (!check_received(&b, i)) {
                    printf("given up: call %d got message %d, or wrong contents\n", i, b.message.header.msgh_id);
                    return 1;
                }
            } else if (what == DESTROY && !left) {
                given_up++;
            } else {
                printf("given up: call %d returned 0x%x\n", i, kr);
                return 1;
            }
        } else {
            given_up++;
        }
        action = COUNT;
        finished++;
        if (what == JUMP)
            mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
    }
    printf("given up with %s: %d of %d calls\n", what == JUMP ? "siglongjmp" : "a destroyed port", given_up, ROUNDS);
    return 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    for (size_t i = 0; i < sizeof payload; i++)
        payload[i] = (unsigned char)(i * 13 + 5);

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sa.sa_flags = SA_NODEFER;
    sigaction(SIGUSR1, &sa, NULL);

    mach_port_t port;
    if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS) {
        printf("FAIL: no port\n");
        return 1;
    }

    caller = pthread_self();
    pthread_t thread;
    pthread_create(&thread, NULL, disturber, NULL);
    int failures = check_task_threads() != 0;
    failures += check_messages(port, 0);
    failures += check_messages(port, MACH_RCV_INTERRUPT);
    failures += check_waiting(port, MACH_RCV_INTERRUPT);
    failures += check_waiting(port, 0);
    failures += check_nested(port);
    failures += check_given_up(JUMP);
    failures += check_given_up(DESTROY);
    failures += check_messages(port, 0);
    done = 1;
    pthread_join(thread, NULL);

    if (signals == 0) {
        printf("no signal arrived\n");
        failures++;
    }
    printf(failures ? "FAIL\n" : "PASS\n");
    return failures != 0;
}
