// Copyright (C) 2026 Lubos Dolezel
//
// The descriptors that libdispatch and libkqueue need for themselves are not descriptors a macOS program has, so
// they must not take the low numbers a program counts on: with descriptor 2 closed, the next pipe() hands out 2 even
// after libdispatch ran, and registering the kinds of events that libkqueue backs with extra descriptors takes no
// low descriptor besides the kqueue itself (and neither does statfs()). A kqueue() the program creates is an ordinary lowest-numbered descriptor.
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/event.h>
#include <sys/mount.h>
#include <sys/time.h>
#include <unistd.h>

static int failures;
static void check_that(int condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

static int lowest_free(void)
{
    int fd = dup(0);
    close(fd);
    return fd;
}

int main(void)
{
    // libdispatch first (as a service does), with descriptor 2 closed
    close(2);
    // the mount table that statfs() reads keeps a descriptor of its own open
    struct statfs sf;
    check_that(statfs("/", &sf) == 0, "statfs works");
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    dispatch_source_t timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(0, 0));
    dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, 1000000), 50000000, 0);
    dispatch_source_set_event_handler(timer, ^{ dispatch_semaphore_signal(done); });
    dispatch_resume(timer);
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    check_that(lowest_free() == 2, "descriptor 2 is still the lowest free one after libdispatch ran");
    int fds[2];
    check_that(pipe(fds) == 0 && fds[0] == 2, "the next pipe() gets descriptor 2");
    close(fds[0]);
    close(fds[1]);
    dispatch_source_cancel(timer);

    // a kqueue the program creates is an ordinary one
    int free_before = lowest_free();
    int kq = kqueue();
    check_that(kq == free_before, "kqueue() returns the lowest free descriptor");
    int free_after_kq = lowest_free();

    // the filters libkqueue backs with descriptors of its own take no low descriptor
    struct kevent changes[6];
    int p[2];
    pipe(p);
    int free_after_pipe = lowest_free();
    EV_SET(&changes[0], 1, EVFILT_TIMER, EV_ADD, 0, 1000, 0);
    EV_SET(&changes[1], 2, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, 0);
    EV_SET(&changes[2], SIGUSR2, EVFILT_SIGNAL, EV_ADD, 0, 0, 0);
    EV_SET(&changes[3], p[0], EVFILT_READ, EV_ADD, 0, 0, 0);
    EV_SET(&changes[4], p[1], EVFILT_WRITE, EV_ADD, 0, 0, 0);
    EV_SET(&changes[5], 0, EVFILT_VNODE, EV_ADD, NOTE_WRITE, 0, 0);
    changes[5].ident = (uintptr_t)open("/tmp", O_RDONLY);
    int free_before_register = lowest_free();
    check_that(kevent(kq, changes, 6, NULL, 0, NULL) == 0, "timer, user, signal, read, write and vnode events register");
    // the pipe ends and the vnode descriptor are the program's; the helper descriptors are not
    check_that(lowest_free() == free_before_register, "registering events takes no low descriptor");
    (void)free_after_kq;
    (void)free_after_pipe;
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
