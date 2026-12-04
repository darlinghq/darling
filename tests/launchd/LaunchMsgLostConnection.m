// launch_msg reports a lost launchd connection as an error instead of killing the caller with
// SIGPIPE, and later requests work again, as they do on macOS. Where launchd cannot be reached again, every
// request fails cleanly; a child process checks that before the parent connects.
#import <Foundation/Foundation.h>
#include <launch.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static unsigned checks;
static void expect(BOOL value, const char *name) {
    if (!value) {
        fprintf(stderr, "FAIL %s\n", name);
        exit(1);
    }
    ++checks;
}

// The errno launchd answers a GETJOB for a label it does not know, or -1 when the request failed.
static int getMissingJob(void) {
    launch_data_t request = launch_data_alloc(LAUNCH_DATA_DICTIONARY);
    launch_data_dict_insert(request, launch_data_new_string("org.darlinghq.tests.no-such-job"), LAUNCH_KEY_GETJOB);
    launch_data_t reply = launch_msg(request);
    launch_data_free(request);
    if (reply == NULL)
        return -1;
    int result = launch_data_get_type(reply) == LAUNCH_DATA_ERRNO ? launch_data_get_errno(reply) : 0;
    launch_data_free(reply);
    return result;
}

// A listener standing in for launchd that goes away after accepting the client's connection.
static void unreachable(void) {
    struct sockaddr_un address = { .sun_family = AF_UNIX };
    snprintf(address.sun_path, sizeof(address.sun_path), "%s/launch-lost.%d",
             [NSHomeDirectory() fileSystemRepresentation], getpid());
    int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    int bound = bind(listener, (struct sockaddr *) &address, sizeof(address));
    if (bound != 0)
        fprintf(stderr, "bind %s: %s\n", address.sun_path, strerror(errno));
    expect(bound == 0 && listen(listener, 1) == 0, "listening");
    setenv("LAUNCHD_SOCKET", address.sun_path, 1);

    int fd = launch_get_fd();
    expect(fd >= 0, "connected to the stand-in");
    close(accept(listener, NULL, NULL));
    close(listener);
    unlink(address.sun_path);

    for (int i = 0; i < 3; i++)
        expect(getMissingJob() == -1, "requests fail cleanly while launchd is unreachable");
}

int main(void) {
    signal(SIGPIPE, SIG_DFL);
    pid_t child = fork();
    if (child == 0) {
        unreachable();
        exit(0);
    }
    int status = 0;
    expect(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0,
          "an unreachable launchd fails requests without killing the caller");

    for (int i = 0; i < 20; i++)
        expect(getMissingJob() == ESRCH, "launchd answers repeated requests");

    int fd = launch_get_fd();
    expect(fd >= 0, "connected to launchd");
    shutdown(fd, SHUT_RDWR);

    getMissingJob();
    expect(YES, "a lost connection does not raise SIGPIPE");
    expect(getMissingJob() == ESRCH, "requests work again after reconnecting");

    printf("PASS LaunchMsgLostConnection (%u checks)\n", checks);
    return 0;
}
