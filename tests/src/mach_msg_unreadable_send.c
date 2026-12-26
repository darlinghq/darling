// Copyright (C) 2026 Lubos Dolezel
//
// A message that can't be read fails with MACH_SEND_INVALID_DATA (see
// <mach/message.h>); it neither ends the program nor arrives. Tried with a bad
// address, and with messages that begin at the end of a readable page and go
// on in one that isn't: only the header readable, or some of the descriptors.
// Builds for x86_64 and i386 and passes on macOS 10.14.4, whose behaviour it
// pins. On macOS 26.7.3 mach_msg() itself faults on the bad address, and the
// trap gives the error for the first three cases, then the kernel kills the
// program.
#include <mach/mach.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define DESCRIPTORS 4

typedef struct {
    mach_msg_header_t header;
    mach_msg_body_t body;
    mach_msg_ool_descriptor_t data[DESCRIPTORS];
} message_t;

static int check(const char *what, mach_port_t port, void *message, mach_msg_size_t size, kern_return_t expected)
{
    const kern_return_t kr = mach_msg(message, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 0,
        MACH_PORT_NULL);
    struct {
        message_t message;
        mach_msg_max_trailer_t trailer;
    } b;
    const kern_return_t received = mach_msg(&b.message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, port, 0,
        MACH_PORT_NULL);
    printf("%s: send 0x%x, receive 0x%x\n", what, kr, received);
    return kr != expected || received != (expected == KERN_SUCCESS ? KERN_SUCCESS : MACH_RCV_TIMED_OUT);
}

int main(void)
{
    mach_port_t port;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);

    const size_t page = (size_t)getpagesize();
    char *memory = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    char *freed = mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (memory == MAP_FAILED || freed == MAP_FAILED || munmap(memory + page, page) != 0) {
        printf("FAIL: mmap\n");
        return 1;
    }

    message_t m;
    memset(&m, 0, sizeof m);
    m.header.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS_REMOTE(MACH_MSG_TYPE_MAKE_SEND);
    m.header.msgh_size = sizeof m;
    m.header.msgh_remote_port = port;
    m.body.msgh_descriptor_count = DESCRIPTORS;
    for (int i = 0; i < DESCRIPTORS; i++) {
        m.data[i].address = freed;
        m.data[i].size = i == 0 ? (mach_msg_size_t)page : 0;
        m.data[i].deallocate = i == 0;
        m.data[i].copy = MACH_MSG_VIRTUAL_COPY;
        m.data[i].type = MACH_MSG_OOL_DESCRIPTOR;
    }

    int failed = 0;
    failed += check("bad address", port, (void *)16, 32, MACH_SEND_INVALID_DATA);
    failed += check("bad address, long", port, (void *)16, sizeof m, MACH_SEND_INVALID_DATA);
    static const size_t readable[] = { sizeof(mach_msg_header_t), sizeof(mach_msg_header_t) + sizeof(mach_msg_body_t),
        sizeof(mach_msg_header_t) + sizeof(mach_msg_body_t) + 2 * sizeof(mach_msg_ool_descriptor_t) };
    for (size_t i = 0; i < sizeof readable / sizeof *readable; i++) {
        char what[64];
        snprintf(what, sizeof what, "%zu of %zu bytes readable", readable[i], sizeof m);
        void *start = memory + page - readable[i];
        memcpy(start, &m, readable[i]);
        failed += check(what, port, start, sizeof m, MACH_SEND_INVALID_DATA);
    }
    // the memory is still there, and the same message can be sent
    freed[0] = 1;
    failed += check("readable", port, &m, sizeof m, KERN_SUCCESS);

    printf(failed ? "FAIL\n" : "PASS\n");
    return failed != 0;
}
