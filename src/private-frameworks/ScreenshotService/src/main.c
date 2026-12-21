#include <xpc/xpc.h>
#include <xpc/connection.h>
#include <dispatch/dispatch.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define SCREENSHOT_SERVICE "com.apple.systemuiserver.screencapture"

// Reply `status` values. Zero is success.
enum {
    STATUS_NO_ACCESS = -1,   // screen capture consent not granted
    STATUS_NO_IMAGE = -2,    // CGDisplayCreateImage returned NULL
    STATUS_ENCODE = -3,      // ImageIO could not produce a PNG
    STATUS_NO_ACCOUNT = -4,  // the service's user has no passwd entry or home directory
    STATUS_WRITE = -5,       // could not create or write the file
};

static unsigned int capture_number;

static CFDataRef copy_png(CGImageRef image)
{
    CFMutableDataRef data = CFDataCreateMutable(kCFAllocatorDefault, 0);
    CGImageDestinationRef destination = data ?
        CGImageDestinationCreateWithData(data, CFSTR("public.png"), 1, NULL) : NULL;
    int ok = 0;
    if (destination) {
        CGImageDestinationAddImage(destination, image, NULL);
        ok = CGImageDestinationFinalize(destination);
        CFRelease(destination);
    }
    if (!ok && data) {
        CFRelease(data);
        data = NULL;
    }
    return data;
}

static int write_all(int fd, const unsigned char *bytes, size_t length)
{
    while (length) {
        ssize_t written = write(fd, bytes, length);
        if (written < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        bytes += written;
        length -= (size_t)written;
    }
    return 0;
}

// Creates Screenshot-<time>-<n>.png in `desktop` without following a symlink and without replacing
// an existing file. Unlinks only the file this call created.
static int save_png(const char *desktop, CFDataRef png)
{
    time_t now = time(NULL);
    struct tm local_time;
    char timestamp[32];
    localtime_r(&now, &local_time);
    strftime(timestamp, sizeof(timestamp), "%Y%m%d-%H%M%S", &local_time);

    for (int attempt = 0; attempt < 1000; attempt++) {
        char path[4096];
        unsigned int number = __atomic_add_fetch(&capture_number, 1, __ATOMIC_RELAXED);
        if (snprintf(path, sizeof(path), "%s/Screenshot-%s-%u.png", desktop, timestamp, number) >= (int)sizeof(path))
            return STATUS_WRITE;
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            return STATUS_WRITE;
        }
        int failed = write_all(fd, CFDataGetBytePtr(png), (size_t)CFDataGetLength(png));
        if (close(fd) != 0)
            failed = -1;
        if (failed) {
            unlink(path);
            return STATUS_WRITE;
        }
        return 0;
    }
    return STATUS_WRITE;
}

// The service is a per-user LaunchAgent, so it already runs as the user whose Desktop it writes.
static int save_to_desktop(CFDataRef png)
{
    struct passwd account, *found = NULL;
    char buffer[4096];
    if (getpwuid_r(geteuid(), &account, buffer, sizeof(buffer), &found) != 0 || !found ||
        !account.pw_dir || account.pw_dir[0] != '/')
        return STATUS_NO_ACCOUNT;
    char desktop[4096];
    if (snprintf(desktop, sizeof(desktop), "%s/Desktop", account.pw_dir) >= (int)sizeof(desktop))
        return STATUS_NO_ACCOUNT;
    if (mkdir(desktop, 0700) != 0 && errno != EEXIST)
        return STATUS_WRITE;
    return save_png(desktop, png);
}

static int capture_display(void)
{
    if (!CGPreflightScreenCaptureAccess() && !CGRequestScreenCaptureAccess())
        return STATUS_NO_ACCESS;

    CGImageRef image = CGDisplayCreateImage(CGMainDisplayID());
    if (!image)
        return STATUS_NO_IMAGE;
    CFDataRef png = copy_png(image);
    CGImageRelease(image);
    if (!png)
        return STATUS_ENCODE;

    int status = save_to_desktop(png);
    CFRelease(png);
    return status;
}

static void handle_request(xpc_connection_t peer, xpc_object_t request)
{
    if (xpc_get_type(request) != XPC_TYPE_DICTIONARY)
        return;

    // Screenshot.app sends { message: 1, nowait: true, args: ["-uUpi"] }. The arguments are ignored:
    // every request saves the main display. Interactive selection is not implemented.
    if (xpc_dictionary_get_uint64(request, "message") != 1)
        return;

    int status = capture_display();

    xpc_object_t reply = xpc_dictionary_create_reply(request);
    if (reply) {
        xpc_dictionary_set_int64(reply, "status", status);
        xpc_connection_send_message(peer, reply);
        xpc_release(reply);
    }
}

int main(void)
{
    xpc_connection_t listener = xpc_connection_create_mach_service(
        SCREENSHOT_SERVICE, NULL, XPC_CONNECTION_MACH_SERVICE_LISTENER);
    if (!listener)
        return 1;

    xpc_connection_set_event_handler(listener, ^(xpc_object_t event) {
        if (xpc_get_type(event) != XPC_TYPE_CONNECTION)
            return;

        xpc_connection_t peer = event;
        xpc_connection_set_event_handler(peer, ^(xpc_object_t request) {
            handle_request(peer, request);
        });
        xpc_connection_resume(peer);
    });
    xpc_connection_resume(listener);
    dispatch_main();
}
