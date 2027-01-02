#include <stdlib.h>
#include <stdio.h>  // for fprintf(stderr, "unimplemented")
#include <ctype.h>
#include <string.h>
#include <stdint.h>

#include <pthread.h>
#include <stdatomic.h>
#include <dlfcn.h>
#include <limits.h>
#include <IOKit/IOKitLib.h>

#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLRenderers.h>
#include <OpenGL/glext.h>
#include <OpenGL/CGLInternal.h>
#include <OpenGL/gliDispatch.h>
#include <stddef.h>
// The layout check below compares this file's context struct with the public one.
#define _CGLContextObject _CGLContextObjectPublic
#include <OpenGL/CGLContext.h>
#undef _CGLContextObject
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFRunLoop.h>
#include <CoreFoundation/CFNotificationCenter.h>
#include <sys/time.h>
#include <IOSurface/IOSurface.h>
#include <IOSurface/IOSurfacePriv.h>
#include <dirent.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <elfcalls.h>
#include <pthread.h>

// Try to get the right (generic) type definitions.
// In particular, we really want EGLNativeDisplayType to be void *,
// not int as it is if __APPLE__ is defined.
#undef APPLE
#undef __APPLE__

#define __unix__
#define EGL_NO_X11

#include <EGL/egl.h>
#include <EGL/eglext.h>

#ifndef EGL_PLATFORM_X11_KHR
#define EGL_PLATFORM_X11_KHR 0x31D5
#endif

#include "pixel_transfer.h"
#include "swap_pacing.h"
#include "gl_exports.h"
#include "texture_combine3.h"
#include "vertex_state.h"
#include "block_3dc.h"
#include "drm_formats.h"

#ifndef EGL_PLATFORM_WAYLAND_KHR
#define EGL_PLATFORM_WAYLAND_KHR 0x31D8
#endif

#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif

#ifndef EGL_CONTEXT_MAJOR_VERSION
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#endif

#ifndef EGL_CONTEXT_MINOR_VERSION
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#endif

#ifndef EGL_CONTEXT_OPENGL_PROFILE_MASK
#define EGL_CONTEXT_OPENGL_PROFILE_MASK 0x30FD
#endif

#ifndef EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT
#define EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT 0x00000001
#endif

#define APPLE
#define __APPLE__

// OpenGL.framework on macOS exports no EGL symbols. Linking the native EGL
// into this framework would put every egl* symbol into the global lookup
// scope of each process that uses OpenGL (dlsym(RTLD_DEFAULT), flat-namespace
// binding), where it shadows an EGL implementation that an application ships
// itself. Load the native EGL with RTLD_LOCAL instead and call it through
// this table.
#define CGL_EGL_FUNCTIONS(X) \
    X(eglBindAPI) \
    X(eglChooseConfig) \
    X(eglCreateContext) \
    X(eglCreatePbufferSurface) \
    X(eglCreateWindowSurface) \
    X(eglDestroyContext) \
    X(eglDestroySurface) \
    X(eglGetConfigAttrib) \
    X(eglGetDisplay) \
    X(eglGetPlatformDisplay) \
    X(eglGetProcAddress) \
    X(eglInitialize) \
    X(eglMakeCurrent) \
    X(eglQueryString) \
    X(eglQuerySurface) \
    X(eglSwapBuffers) \
    X(eglSwapInterval)

#define CGL_EGL_DECLARE(name) static __typeof__(name) *p_##name;
CGL_EGL_FUNCTIONS(CGL_EGL_DECLARE)
#undef CGL_EGL_DECLARE

static int native_egl_loaded;

// Host EGL vendor selection.
//
// The host's EGL is libglvnd's libEGL, which loads every vendor driver listed
// in its vendor directories the first time any EGL call needs them, so that it
// can answer client-extension queries and ask each vendor for a display. A
// vendor that will never be used still costs its libraries' memory in every
// process, up to a hundred megabytes or more for a software renderer or a
// proprietary driver. Where the window-system connection already shows that a
// vendor cannot serve it, glvnd is told, through its documented
// __EGL_VENDOR_LIBRARY_FILENAMES variable, to load only the others. NVIDIA's
// vendor is the exception on a host with an NVIDIA device: its Vulkan driver
// (without an X display) initializes through glvnd's EGL and reports no
// devices when its EGL vendor is missing from the list, which glvnd reads only
// once per process. There it stays listed, after the others, so that they are
// asked for a display first. When that cannot be established, or the user set
// glvnd's own variables, nothing is changed and all vendors load as before.
//
// The variable is set in the host C library's environment only (reached the
// way the IOSurface framework reaches host libc), for the duration of glvnd's
// vendor loading. The Darwin environment that child processes inherit is not
// touched.
#define CGL_GLVND_VENDOR_DIRS_COUNT 2
static const char *const glvnd_vendor_dirs[CGL_GLVND_VENDOR_DIRS_COUNT] = {
    "/etc/glvnd/egl_vendor.d",
    "/usr/share/glvnd/egl_vendor.d",
};
// The host file system is visible under this path in the prefix.
#define CGL_HOST_ROOT "/Volumes/SystemRoot"
#define CGL_VENDOR_MAX_FILES 32
#define CGL_VENDOR_NAME_MAX 256

struct vendor_file {
    char host_path[PATH_MAX];
    char name[CGL_VENDOR_NAME_MAX];
    int proprietary_gpu; // the library is NVIDIA's EGL vendor library
};

static int vendor_file_cmp(const void *a, const void *b) {
    return strcmp(((const struct vendor_file *) a)->name, ((const struct vendor_file *) b)->name);
}

// Reads a vendor JSON and tells whether it names NVIDIA's EGL vendor library.
// Only the "library_path" value is looked at.
static int vendor_json_is_nvidia(const char *guest_path) {
    FILE *f = fopen(guest_path, "r");
    if (!f)
        return -1;
    char buf[2048];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    const char *key = strstr(buf, "library_path");
    if (!key)
        return -1;
    const char *colon = strchr(key, ':');
    if (!colon)
        return -1;
    const char *quote = strchr(colon, '"');
    if (!quote)
        return -1;
    const char *end = strchr(quote + 1, '"');
    if (!end)
        return -1;
    size_t len = (size_t) (end - quote - 1);
    return len >= 13 && !strncmp(quote + 1, "libEGL_nvidia", 13);
}

// Lists the vendor files glvnd would read, in its order: sorted by name, a
// file in an earlier directory hiding a later one of the same name.
// Returns the count, or -1 if a file cannot be classified.
static int list_vendor_files(struct vendor_file *files) {
    int count = 0;
    for (int d = 0; d < CGL_GLVND_VENDOR_DIRS_COUNT; d++) {
        char dir[PATH_MAX];
        snprintf(dir, sizeof(dir), CGL_HOST_ROOT "%s", glvnd_vendor_dirs[d]);
        DIR *dp = opendir(dir);
        if (!dp)
            continue;
        struct dirent *ent;
        while ((ent = readdir(dp))) {
            size_t len = strlen(ent->d_name);
            if (len < 6 || strcmp(ent->d_name + len - 5, ".json") || len >= CGL_VENDOR_NAME_MAX)
                continue;
            int dup = 0;
            for (int i = 0; i < count; i++)
                dup |= !strcmp(files[i].name, ent->d_name);
            if (dup)
                continue;
            if (count == CGL_VENDOR_MAX_FILES) {
                closedir(dp);
                return -1;
            }
            struct vendor_file *vf = &files[count];
            char guest_path[PATH_MAX];
            snprintf(guest_path, sizeof(guest_path), "%s/%s", dir, ent->d_name);
            snprintf(vf->host_path, sizeof(vf->host_path), "%s/%s", glvnd_vendor_dirs[d], ent->d_name);
            snprintf(vf->name, sizeof(vf->name), "%s", ent->d_name);
            vf->proprietary_gpu = vendor_json_is_nvidia(guest_path);
            if (vf->proprietary_gpu < 0) {
                closedir(dp);
                return -1;
            }
            count++;
        }
        closedir(dp);
    }
    qsort(files, count, sizeof(files[0]), vendor_file_cmp);
    return count;
}

extern struct elf_calls *_elfcalls;

static int (*host_setenv)(const char *, const char *, int);
static int (*host_unsetenv)(const char *);
static int (*host_access)(const char *, int);

static int resolve_host_libc(void) {
    if (!_elfcalls)
        return 0;
    void *libc = _elfcalls->dlopen("libc.so.6");
    if (!libc)
        return 0;
    host_setenv = _elfcalls->dlsym(libc, "setenv");
    host_unsetenv = _elfcalls->dlsym(libc, "unsetenv");
    host_access = _elfcalls->dlsym(libc, "access");
    return host_setenv && host_unsetenv && host_access;
}

// Whether the NVIDIA proprietary driver has a device on the host (desktop
// driver or the Tegra one), as opposed to its EGL libraries merely being
// installed.
static int host_has_nvidia_device(void) {
    return host_access("/dev/nvidiactl", 0) == 0 || host_access("/dev/nvhost-ctrl", 0) == 0;
}

enum vendor_choice {
    vendors_all,
    vendors_without_nvidia,
    vendors_only_nvidia,
    vendors_nvidia_last,
};

// X11: the NVIDIA EGL platform needs an X server driven by the NVIDIA driver
// (the NV-GLX extension) or one offering DRI3; Mesa's software rasterizer
// works without either. A server with neither can only be served by Mesa,
// and one driven by the NVIDIA driver can only be served by NVIDIA's EGL.
// DRI3 alone does not tell whose device it opens, so it decides nothing.
static enum vendor_choice x11_vendor_choice(void *x11_display) {
    void *xlib = dlopen("/usr/lib/native/libX11.dylib", RTLD_NOW | RTLD_LOCAL);
    if (!xlib)
        return vendors_all;
    int (*query_extension)(void *, const char *, int *, int *, int *) = dlsym(xlib, "XQueryExtension");
    if (!query_extension)
        return vendors_all;
    int major, event, error;
    if (query_extension(x11_display, "NV-GLX", &major, &event, &error))
        return vendors_only_nvidia;
    if (query_extension(x11_display, "DRI3", &major, &event, &error))
        return vendors_all;
    return vendors_without_nvidia;
}

// Wayland: NVIDIA's EGL platform shares buffers with the compositor through
// linux-dmabuf or wl_drm. A compositor offering neither, such as one that
// renders in software, can only be served by shared-memory software
// rendering. The interfaces are looked up on a short connection of their own
// (the wire protocol's registry and sync requests) rather than on the
// backend's, whose event queues are not ours to read. Returns 1 only if the
// whole registry was read and neither interface is among its globals.
// The Wayland wire protocol uses the byte order of the host, which is little endian here, while a PowerPC guest
// works in big endian: every 32-bit word of a message is converted on the way in and out.
static uint32_t wire_word(uint32_t value) {
#ifdef __BIG_ENDIAN__
    return __builtin_bswap32(value);
#else
    return value;
#endif
}

static int wayland_offers_gpu_buffers(void) {
    const char *name = getenv("WAYLAND_DISPLAY");
    if (!name || !*name)
        return 1;
    // The compositor's socket is on the host file system, which the prefix
    // shows under CGL_HOST_ROOT.
    const char *directory = "";
    if (name[0] != '/') {
        directory = getenv("XDG_RUNTIME_DIR");
        if (!directory || !*directory)
            return 1;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (snprintf(addr.sun_path, sizeof(addr.sun_path), CGL_HOST_ROOT "%s%s%s", directory, *directory ? "/" : "", name)
        >= (int) sizeof(addr.sun_path))
        return 1;
    addr.sun_len = sizeof(addr);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return 1;
    struct timeval timeout = { 2, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    int offers = 1;
    // wl_display.get_registry(registry = 2), wl_display.sync(callback = 3)
    uint32_t request[6] = { 1, (12u << 16) | 1, 2, 1, (12u << 16) | 0, 3 };
    for (int i = 0; i < 6; i++)
        request[i] = wire_word(request[i]);
    if (connect(fd, (struct sockaddr *) &addr, sizeof(addr)) != 0
        || write(fd, request, sizeof(request)) != (ssize_t) sizeof(request)) {
        close(fd);
        return 1;
    }
    uint32_t buf[4096];
    size_t have = 0;
    int found = 0;
    for (;;) {
        ssize_t n = read(fd, (char *) buf + have, sizeof(buf) - have);
        if (n <= 0)
            break;
        have += n;
        size_t pos = 0;
        int finished = 0;
        while (have - pos >= 8) {
            uint32_t header = wire_word(buf[pos / 4 + 1]);
            uint32_t object = wire_word(buf[pos / 4]), size = header >> 16, opcode = header & 0xffff;
            if (size < 8 || size > sizeof(buf) || have - pos < size)
                break;
            const uint32_t *args = &buf[pos / 4 + 2];
            if (object == 2 && opcode == 0 && size >= 20) {
                // wl_registry.global: name, interface (length with NUL, padded), version
                uint32_t len = wire_word(args[1]);
                const char *iface = (const char *) &args[2];
                if (len > 0 && len <= size - 20 && iface[len - 1] == 0
                    && (!strcmp(iface, "zwp_linux_dmabuf_v1") || !strcmp(iface, "wl_drm")))
                    found = 1;
            } else if (object == 3 && opcode == 0) {
                offers = found;
                finished = 1;
                break;
            } else if (object == 1 && opcode == 0) {
                finished = 2; // a protocol error: unsure
                break;
            }
            pos += size;
        }
        if (finished)
            break;
        if (pos) {
            memmove(buf, (char *) buf + pos, have - pos);
            have -= pos;
        } else if (have == sizeof(buf)) {
            break;
        }
    }
    close(fd);
    return offers;
}

static enum vendor_choice choose_vendors(void *native_display, EGLenum platform) {
    if (!native_display)
        return vendors_all;
    enum vendor_choice choice = vendors_all;
    if (platform == EGL_PLATFORM_X11_KHR)
        choice = x11_vendor_choice(native_display);
    // Without an NVIDIA device its EGL cannot be used, whatever the server.
    if (platform == EGL_PLATFORM_WAYLAND_KHR && !wayland_offers_gpu_buffers())
        choice = vendors_without_nvidia;
    if (platform == EGL_PLATFORM_X11_KHR || platform == EGL_PLATFORM_WAYLAND_KHR) {
        if (!host_has_nvidia_device())
            choice = vendors_without_nvidia;
        else if (choice == vendors_without_nvidia)
            choice = vendors_nvidia_last; // Vulkan still needs it
    }
    return choice;
}

// Sets the vendor list for glvnd, returning 1 if the variable was set and has
// to be removed again.
static int restrict_host_vendors(void *native_display, EGLenum platform) {
    if (getenv("__EGL_VENDOR_LIBRARY_FILENAMES") || getenv("__EGL_VENDOR_LIBRARY_DIRS"))
        return 0;
    if (!resolve_host_libc())
        return 0;
    enum vendor_choice choice = choose_vendors(native_display, platform);
    if (choice == vendors_all)
        return 0;
    struct vendor_file files[CGL_VENDOR_MAX_FILES];
    int count = list_vendor_files(files);
    if (count <= 0)
        return 0;
    char list[PATH_MAX * 4];
    size_t used = 0;
    int kept = 0, dropped = 0, nvidia = 0;
    // glvnd asks the vendors for a display in the order listed, so a second
    // pass appends NVIDIA's when it is kept only for Vulkan's sake.
    for (int pass = 0; pass < (choice == vendors_nvidia_last ? 2 : 1); pass++) {
        int want_nvidia = choice == vendors_only_nvidia || pass == 1;
        for (int i = 0; i < count; i++) {
            if (files[i].proprietary_gpu != want_nvidia) {
                dropped++;
                continue;
            }
            int n = snprintf(list + used, sizeof(list) - used, "%s%s", kept ? ":" : "", files[i].host_path);
            if (n < 0 || (size_t) n >= sizeof(list) - used)
                return 0;
            used += n;
            kept++;
            nvidia += want_nvidia;
        }
    }
    // Leave glvnd alone when the list would neither drop nor reorder anything.
    if (choice == vendors_nvidia_last ? !nvidia || nvidia == kept : !kept || !dropped)
        return 0;
    return host_setenv("__EGL_VENDOR_LIBRARY_FILENAMES", list, 1) == 0;
}

static void load_native_egl(void *native_display, EGLenum platform) {
    int restricted = restrict_host_vendors(native_display, platform);
    void *handle = dlopen("/usr/lib/native/libEGL.dylib", RTLD_NOW | RTLD_LOCAL);
    if (handle) {
#define CGL_EGL_RESOLVE(name) \
        if (!handle || !(p_##name = (__typeof__(p_##name)) dlsym(handle, #name))) { \
            if (handle) \
                dlclose(handle); \
            handle = NULL; \
        }
        CGL_EGL_FUNCTIONS(CGL_EGL_RESOLVE)
#undef CGL_EGL_RESOLVE
        // Client extensions are answered from the vendor list, so this makes
        // glvnd read the variable now, once, before it is removed again.
        if (handle && restricted)
            p_eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
        native_egl_loaded = handle != NULL;
    }
    if (restricted)
        host_unsetenv("__EGL_VENDOR_LIBRARY_FILENAMES");
}

// The first caller loads the host EGL for good. A registering window-system
// display passes its native display so the vendor can be chosen to match it;
// every other entry point passes none and gets every vendor, as an offscreen
// renderer may want any of them.
static int native_egl_load(void *native_display, EGLenum platform) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static int attempted;
    pthread_mutex_lock(&lock);
    if (!attempted) {
        attempted = 1;
        load_native_egl(native_display, platform);
    }
    int loaded = native_egl_loaded;
    pthread_mutex_unlock(&lock);
    return loaded;
}

// Every entry point that can reach EGL before a context or a window exists
// checks this; contexts and windows only exist once EGL has been loaded.
static int native_egl_available(void) {
    return native_egl_load(NULL, 0);
}

static EGLDisplay display;

static EGLConfig config;
static int num_config;
// kCGLCPSwapInterval is documented to default to 0: CGLFlushDrawable does not
// wait for the vertical refresh unless the application asks for it.
static int default_swap_interval = 0;
// Set while the registered display is Wayland, where the application's swap
// interval is kept in software (swap_pacing.h) and EGL stays at interval 0.
static int default_paced = 0;
// The EGL platform of the registered window-system display. The CoreGraphics
// connection belongs to the same window-system backend, so its native display
// is of this platform too. Until a backend registers, assume X11, the
// platform of the X11 backend's connection.
static EGLenum registered_platform = EGL_PLATFORM_X11_KHR;
static pthread_mutex_t registration_lock = PTHREAD_MUTEX_INITIALIZER;

// Picks a config from those matching attrs. With prefer_unthrottled, one
// whose minimum swap interval is 0 is taken if there is any, so that a swap
// interval of 0 can be honoured; otherwise EGL's first choice is.
static EGLBoolean pick_config(EGLDisplay dpy, const EGLint *attrs, int prefer_unthrottled,
                              EGLConfig *out_config, int *out_count) {
    EGLint count = 0;
    if (!p_eglChooseConfig(dpy, attrs, NULL, 0, &count) || count <= 0)
        return EGL_FALSE;
    EGLConfig *configs = calloc((size_t)count, sizeof(*configs));
    if (!configs)
        return EGL_FALSE;
    EGLBoolean found = EGL_FALSE;
    if (p_eglChooseConfig(dpy, attrs, configs, count, &count) && count > 0) {
        found = EGL_TRUE;
        *out_config = configs[0];
        for (EGLint i = 0; prefer_unthrottled && i < count; i++) {
            EGLint minimum_interval;
            if (p_eglGetConfigAttrib(dpy, configs[i], EGL_MIN_SWAP_INTERVAL, &minimum_interval)
                && minimum_interval == 0) {
                *out_config = configs[i];
                break;
            }
        }
        if (out_count) *out_count = count;
    }
    free(configs);
    return found;
}

#ifndef EGL_OPENGL_ES_API
#define EGL_OPENGL_ES_API 0x30A0
#endif
#ifndef EGL_OPENGL_ES2_BIT
#define EGL_OPENGL_ES2_BIT 0x0004
#endif
#ifndef EGL_OPENGL_ES3_BIT
#define EGL_OPENGL_ES3_BIT 0x0040
#endif
#ifndef EGL_CONTEXT_CLIENT_VERSION
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#endif

static int cgl_gles_mode = 0;

static inline EGLenum cgl_egl_api(void) {
    return cgl_gles_mode ? EGL_OPENGL_ES_API : EGL_OPENGL_API;
}

static inline EGLint cgl_egl_renderable_bit(void) {
    return cgl_gles_mode ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT;
}

// Tries RGBA8 with 24-bit depth and 8-bit stencil, then 16-bit depth, then
// any RGB config with the given surface type.
static EGLBoolean choose_config_for_api(EGLDisplay dpy, EGLint surface_type, EGLint renderable_bit,
                                        int prefer_unthrottled, EGLConfig *out_config, int *out_count) {
    EGLint const attrs_24[] = {
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_SURFACE_TYPE, surface_type,
        EGL_RENDERABLE_TYPE, renderable_bit,
        EGL_NONE
    };
    EGLint const attrs_16[] = {
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 16,
        EGL_SURFACE_TYPE, surface_type,
        EGL_RENDERABLE_TYPE, renderable_bit,
        EGL_NONE
    };
    EGLint const attrs_fallback[] = {
        EGL_RED_SIZE, 1,
        EGL_GREEN_SIZE, 1,
        EGL_BLUE_SIZE, 1,
        EGL_SURFACE_TYPE, surface_type,
        EGL_RENDERABLE_TYPE, renderable_bit,
        EGL_NONE
    };
    const EGLint *tiers[] = { attrs_24, attrs_16, attrs_fallback };
    for (size_t i = 0; i < sizeof(tiers) / sizeof(tiers[0]); i++) {
        if (pick_config(dpy, tiers[i], prefer_unthrottled, out_config, out_count))
            return EGL_TRUE;
    }
    return EGL_FALSE;
}

static EGLBoolean choose_config(EGLDisplay dpy, EGLint surface_type, int prefer_unthrottled,
                                EGLConfig *out_config, int *out_count) {
    return choose_config_for_api(dpy, surface_type, EGL_OPENGL_BIT, prefer_unthrottled, out_config, out_count);
}

// The config of a registered window-system display, the same for every
// platform. Contexts on it may draw into windows and into the pbuffer used
// before a drawable is attached; platforms without pbuffer configs (Wayland
// on some drivers) get a window-only config.
static EGLBoolean choose_registered_config(EGLDisplay dpy, EGLConfig *out_config, int *out_count) {
    return choose_config(dpy, EGL_WINDOW_BIT | EGL_PBUFFER_BIT, 1, out_config, out_count)
        || choose_config(dpy, EGL_WINDOW_BIT, 1, out_config, out_count);
}

// A process that creates a context without registering a window-system
// display, such as an offscreen renderer, gets EGL's default display, whose
// platform EGL picks, or a surfaceless display if that cannot be opened.
// Its contexts render into pbuffers or framebuffer objects.
//
// What the default display is depends on the process' environment: in a
// session with a window system (DISPLAY or WAYLAND_DISPLAY set) EGL's default
// platform is that window system, and on a host whose GPU the window system's
// Mesa cannot drive (an X server or compositor on the NVIDIA driver) the
// default display is Mesa's software rasterizer, although the GPU is there and
// the surfaceless platform reaches it. A hardware display is therefore
// preferred: a display on a software device is only taken when no candidate
// is a hardware one. A context that needs window surfaces (a fullscreen
// pixel format) cannot use a surfaceless display; it keeps the first display
// that opens, the window system's.
static EGLDisplay default_display = EGL_NO_DISPLAY;
static EGLConfig default_config;
static EGLDisplay window_display = EGL_NO_DISPLAY;
static EGLConfig window_config;

static int softwareEGLDevice(EGLDisplay display);

static void open_default_display(void) {
    EGLDisplay candidates[] = {
        p_eglGetDisplay(EGL_DEFAULT_DISPLAY),
        p_eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL),
    };
    EGLDisplay software_display = EGL_NO_DISPLAY;
    EGLConfig software_config = NULL;
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        EGLConfig candidate_config;
        if (candidates[i] == EGL_NO_DISPLAY || !p_eglInitialize(candidates[i], NULL, NULL))
            continue;
        if (!choose_config(candidates[i], EGL_PBUFFER_BIT, 0, &candidate_config, NULL))
            continue;
        if (window_display == EGL_NO_DISPLAY) {
            window_display = candidates[i];
            window_config = candidate_config;
        }
        if (softwareEGLDevice(candidates[i])) {
            if (software_display == EGL_NO_DISPLAY) {
                software_display = candidates[i];
                software_config = candidate_config;
            }
            continue;
        }
        default_display = candidates[i];
        default_config = candidate_config;
        return;
    }
    default_display = software_display;
    default_config = software_config;

    // On hosts without desktop OpenGL (e.g. Android / Darling Pocket), fall back to OpenGL ES via EGL.
    if (default_display == EGL_NO_DISPLAY) {
        EGLDisplay dpy = p_eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (dpy != EGL_NO_DISPLAY && p_eglInitialize(dpy, NULL, NULL)) {
            EGLConfig gles_cfg = NULL;
            if (p_eglBindAPI(EGL_OPENGL_ES_API) &&
                (choose_config_for_api(dpy, EGL_PBUFFER_BIT, EGL_OPENGL_ES3_BIT, 0, &gles_cfg, NULL) ||
                 choose_config_for_api(dpy, EGL_PBUFFER_BIT, EGL_OPENGL_ES2_BIT, 0, &gles_cfg, NULL))) {
                cgl_gles_mode = 1;
                default_display = dpy;
                default_config = gles_cfg;
                if (window_display == EGL_NO_DISPLAY) {
                    window_display = dpy;
                    window_config = gles_cfg;
                }
            }
        }
    }
}

static EGLDisplay get_default_display(EGLConfig *out_config, int needs_windows) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, open_default_display);
    if (needs_windows && window_display != EGL_NO_DISPLAY) {
        *out_config = window_config;
        return window_display;
    }
    *out_config = default_config;
    return default_display;
}

struct _CGLDisplay
{
    EGLDisplay display;
    EGLConfig config;
    int num_config;
};

static CFMutableDictionaryRef g_displays;
static pthread_mutex_t g_displaysMutex = PTHREAD_MUTEX_INITIALIZER;

// Where a context's EGL binding is. EGL binds a context to at most one
// thread at a time and refuses a second thread (EGL_BAD_ACCESS) until the
// first one releases it.
enum cgl_binding {
    CGL_BINDING_FREE,   // bound to no thread
    CGL_BINDING_BOUND,  // bound to binding_thread
    CGL_BINDING_PARKED  // released by binding_thread, which still has it as its current context
};

static pthread_mutex_t g_bindingMutex = PTHREAD_MUTEX_INITIALIZER;
// Signalled (under g_bindingMutex) when a context's binding is released.
static pthread_cond_t g_bindingCond = PTHREAD_COND_INITIALIZER;

struct cgl_profile_strings;

// Pixel store state that hosts do not have (GL_APPLE_row_bytes, GL_APPLE_client_storage)
struct apple_pixel_store {
    GLint rowBytes[2];  // for unpacking and for packing
    GLint clientStorage;
};

#define CGL_CLIENT_ATTRIB_STACK_DEPTH 16  // as on macOS, and the least that OpenGL requires

struct _CGLContextObject {
    // The first four members are the public layout (see CGLContext.h): code
    // built with CGLMacro.h reads rend and calls through disp.
    GLIContext rend;
    GLIFunctionDispatch disp;
    CGLPrivateObj priv;
    void *stak;
    GLuint retain_count;
    // held for the host's eglMakeCurrent that binds or releases this context, see makeCurrent
    pthread_mutex_t make_current_lock;
    pthread_mutex_t lock;
    EGLDisplay egl_display;
    EGLConfig egl_config;
    EGLContext egl_context;
    _Atomic EGLSurface egl_surface;
    EGLSurface fallback_pbuffer;
    // The display-covering window CGLSetFullScreen created and the surface on
    // it (fullscreen_window is 0 when there is none); the context owns both.
    // Guarded by lock.
    CGSConnectionID fullscreen_connection;
    CGSWindowID fullscreen_window;
    EGLSurface fullscreen_surface;
    // The ids CGLSetSurface was given for the drawable, with the EGL surface it
    // made from them. They describe the drawable only while egl_surface is still
    // that surface (any other way of attaching or clearing the drawable changes
    // it). Guarded by lock.
    EGLSurface set_surface;
    CGSConnectionID set_surface_connection;
    CGSWindowID set_surface_window;
    CGSSurfaceID set_surface_id;
    // The pixel buffer or the off-screen buffer the context draws into, if its
    // drawable is one of those (the context's egl_surface is then the buffer's
    // surface). The context holds a reference on the pixel buffer and owns the
    // off-screen buffer's surface. Guarded by lock.
    CGLPBufferObj pbuffer;
    EGLSurface pbuffer_surface;
    GLenum pbuffer_face;
    GLint pbuffer_level;
    GLint pbuffer_screen;
    EGLSurface offscreen_surface;
    GLsizei offscreen_width;
    GLsizei offscreen_height;
    GLint offscreen_rowbytes;
    void *offscreen_base;
    // A copy of the rendering in the layout of the client's memory, made at each readback.
    unsigned char *offscreen_scratch;
    // EGL has no function for getting the current swap interval,
    // so we need to save the last set value. The default is 0.
    // This is the application's value; a paced context never gives it to EGL.
    int swap_interval;
    int surface_opacity;
    // kCGLCPSurfaceBackingSize. Recorded only: a window drawable always has the size of its window.
    GLint backing_size[2];
    // Whether set_surface was made to be shown opaque (see presentsOpaque).
    int set_surface_opaque;
    int paced;
    struct cgl_swap_pacer pacer;
    CGLPixelFormatObj pixel_format;
    // The OpenGL profile requested (kCGLOGLPVersion_*); 0 is a legacy context.
    GLint profile;
    // What glGetString and friends report for the profile (see the profile
    // strings below), made on first use; guarded by profile_lock, not by
    // lock: a thread that waits for the main thread to give the context up
    // holds lock, and the main thread's glGetString must not wait for it.
    pthread_mutex_t profile_lock;
    struct cgl_profile_strings *profile_strings;
    // CGLEnable state, one bit per enable_bit() index. Recorded only: none
    // of the options changes how this implementation renders.
    unsigned enables;
    // Whether the display imports DMA-BUFs (enum dmabuf_import), found out
    // on first use.
    _Atomic int dmabuf_import;
    // How GPU copies between textures are made (enum gpu_copy), found out on
    // first use, and the framebuffers a blit copy uses.
    int gpu_copy;
    // Whether the context renders on the CPU: 0 not known yet, 1 yes, 2 no.
    int software_renderer;
    GLuint copy_framebuffers[2];
    // Contexts that share object state (textures among them) have the same
    // share group number.
    uint64_t share_group;
    struct vertex_group *vertex_group;
    struct vertex_state *vertex_state;
    struct vertex_element default_element;
    int in_begin;
    struct apple_fence *apple_fences;
    GLuint next_fence;
    int fence_backend;
    GLint format_3dc;
    int compressed_pixel_storage;
    int compressed_pixel_buffers;
    int map_buffer_range;
    // What the drawable showed last, once a texture was made of it (see "Surface textures" below).
    struct surface_image *surface_image;
    struct apple_pixel_store apple_pixel_store;
    // What glPopClientAttrib brings back of it. saved tells for each level if it was pushed with pixel store state.
    struct {
        int saved;
        struct apple_pixel_store store;
        int host_vertex;
        struct vertex_snapshot *vertex;
        struct vertex_element element;
    } client_attribs[CGL_CLIENT_ATTRIB_STACK_DEPTH];
    int client_attrib_depth;
    // GL_MAX_COLOR_ATTACHMENTS, found out on first use (0 until then).
    GLint max_color_attachments;
    // The draw and read buffers of the default framebuffer (see
    // initDefaultBuffers): 0 the context was never current, 1 it was first
    // made current without a drawable, 2 settled.
    int default_buffers;
    // What the host chose as the draw and read buffers of the private pbuffer
    // that stands in while there is no drawable.
    GLint viewless_draw, viewless_read;
    struct _CGLContextObject *prev_active;
    struct _CGLContextObject *next_active;
    // Which thread the EGL context is bound to (see the thread hand-off
    // notes above setCurrentContext). Guarded by g_bindingMutex.
    enum cgl_binding binding;
    pthread_t binding_thread;
    int binding_thread_is_main;
    // Set once another thread has been refused the context because it was
    // bound elsewhere.
    int multi_thread;
    // A request to release the binding is queued on the main thread.
    int release_pending;
    // The pixel format asked for no back buffer (see "Single-buffered
    // contexts" below): something was drawn since the drawable was last
    // presented; the drawable is hidden; and what keeps the buffers' contents
    // over a swap.
    int single_buffered;
    int front_dirty;
    // The back buffer was swapped out and nothing was drawn since, so it holds no frame.
    int back_undefined;
    // Something was drawn into the drawable since its frame was last taken for the textures of it.
    int surface_stale;
    // How the frames are taken (enum surface_copy), found out on first use.
    int surface_copy;
    // the program's draw framebuffer: drawing into a framebuffer object leaves the drawable as it was
    GLuint draw_framebuffer;
    int drawable_hidden;
    // the hidden drawable was resized while no thread held the context: see followHiddenDrawable
    int hidden_size_pending;
    struct {
        GLuint framebuffer, renderbuffers[2];
        EGLint width, height;
        // the objects were made with the calls of EXT_framebuffer_object
        int extension;
    } kept;
    // The texture environment modes that the host lacks, if it does (texture_combine3.c). Guarded by profile_lock
    // until it is known.
    struct combine3_state *combine3;
    int combine3_known;
    // The main thread waits for a thread other than the main thread to
    // release the binding (where that thread is between uses of the context,
    // see releaseWantedBinding). handoff_timed_out: it did not come to such a
    // place in time, and is not waited for again until it does.
    int release_wanted;
    int handoff_timed_out;
    // Counts the successful binds: a thread that gave the binding up to the
    // main thread waits for the main thread's.
    unsigned bind_count;
    // A glViewport of a thread that did not get the binding, made later.
    int viewport_deferred;
    GLint deferred_viewport[4];
    // Counts how often the binding was given up (parked or freed), so that a
    // thread that waited for one can tell it happened even if the binding was
    // taken again before the thread woke up. Guarded by g_bindingMutex.
    unsigned release_count;
    // Nesting depth of CGLLockContext and the thread holding it; only that
    // thread writes them, under the context's lock.
    unsigned lock_depth;
    pthread_t lock_owner;
};

// eglMakeCurrent on behalf of owner, the context it binds or releases (NULL: none of ours). A release and a bind of
// the same context exclude each other: EGL calls a context free for another thread before the releasing thread's
// driver is done with it, and a bind that overlaps the release can be left without window-system buffers (Mesa then
// crashes at the next glBindFramebuffer of 0). Nothing else is locked while this lock is held. A bind does not release
// the thread's previous context on the way (see releaseBeforeBind), so one call never concerns two contexts.
static EGLBoolean makeCurrent(CGLContextObj owner, EGLDisplay display, EGLSurface draw, EGLSurface read,
    EGLContext context) {
    if (owner != NULL)
        pthread_mutex_lock(&owner->make_current_lock);
    EGLBoolean done = p_eglMakeCurrent(display, draw, read, context);
    if (owner != NULL)
        pthread_mutex_unlock(&owner->make_current_lock);
    return done;
}

_Static_assert(offsetof(struct _CGLContextObject, rend) == offsetof(struct _CGLContextObjectPublic, rend) &&
               offsetof(struct _CGLContextObject, disp) == offsetof(struct _CGLContextObjectPublic, disp) &&
               offsetof(struct _CGLContextObject, priv) == offsetof(struct _CGLContextObjectPublic, priv) &&
               offsetof(struct _CGLContextObject, stak) == offsetof(struct _CGLContextObjectPublic, stak),
               "the context starts with the public layout");

static struct _CGLContextObject *g_activeContexts = NULL;
// GL_NOTE_ bits: until one is set a draw call has nothing to do besides drawing (see gl_exports.h)
atomic_int gl_note_draws;
static pthread_mutex_t g_activeContextsMutex = PTHREAD_MUTEX_INITIALIZER;

struct _CGLPixelFormatObj {
    GLuint retain_count;
    CGLPixelFormatAttribute *attributes;
    EGLDisplay egl_display;
    EGLConfig egl_config;
    int swap_interval;
    int paced;
};

static inline int attribute_has_argument(CGLPixelFormatAttribute attr) {
    switch (attr) {
    case kCGLPFAAuxBuffers:
    case kCGLPFAColorSize:
    case kCGLPFAAlphaSize:
    case kCGLPFADepthSize:
    case kCGLPFAStencilSize:
    case kCGLPFAAccumSize:
    case kCGLPFARendererID:
    case kCGLPFADisplayMask:
    case kCGLPFAOpenGLProfile:
    case kCGLPFASampleBuffers:
    case kCGLPFASamples:
        return 1;
    default:
        return 0;
   }
}

static void writeBackSurface(IOSurfaceRef ioSurface);
static void finishSurface(IOSurfaceRef ioSurface);

__attribute__((constructor))
static void _CGLInitialize(void)
{
    g_displays = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);

    // A binding retains its surface, so a surface is never freed while
    // this framework has state for it and no forget callback is needed.
    // Rendering into textures is reported to IOSurface as it is noted (see
    // "Writing GL rendering back into surfaces").
#ifndef __ppc__ // no IOSurface on ppc
    static const _IOSurfaceGPUCallbacks callbacks = {
        .version = _IOSURFACE_GPU_CALLBACKS_VERSION_REPORTS_WRITES,
        .writeback = writeBackSurface,
        .forget = NULL,
        .finish = finishSurface,
    };
    _IOSurfaceSetGPUCallbacks(&callbacks);
#endif
}

static int attributes_count(const CGLPixelFormatAttribute *attrs) {
    int result;
    for (result = 0; attrs[result] != 0; result++) {
        if (attribute_has_argument(attrs[result])) {
            result++;
        }
    }
    return result;
}

// Opens and checks the native display on the given platform, then makes it
// the registered display. A display that fails any step is not published,
// so a rejected registration leaves a working one in place. Such a display
// is not terminated either: EGL may have returned a handle that a live
// context still uses.
static CGLError register_native_display(void *native_display, EGLenum platform) {
    if (!native_display || !native_egl_load(native_display, platform))
        return kCGLBadConnection;
    EGLDisplay candidate = p_eglGetPlatformDisplay(platform, native_display, NULL);
    if (candidate == EGL_NO_DISPLAY || !p_eglInitialize(candidate, NULL, NULL))
        return kCGLBadConnection;
    EGLConfig candidate_config;
    int count = 0;
    if (!choose_registered_config(candidate, &candidate_config, &count))
        return kCGLBadPixelFormat;
    if (!p_eglBindAPI(EGL_OPENGL_API))
        return kCGLBadState;

    pthread_mutex_lock(&registration_lock);
    display = candidate;
    config = candidate_config;
    num_config = count;
    registered_platform = platform;
    default_swap_interval = 0;
    // On Wayland the swap interval is kept in software: layer animations may
    // keep drawing while their parent is hidden, and waiting for a frame
    // callback on an unmapped surface can block forever.
    default_paced = platform == EGL_PLATFORM_WAYLAND_KHR;
    pthread_mutex_unlock(&registration_lock);
    return kCGLNoError;
}

// A fullscreen context draws into a window of the process's own window-system
// connection, so its EGL display has to be that connection's: the platform
// EGL picks by itself (X11 whenever DISPLAY is set) is not necessarily the
// one the connection is to. AppKit, AGL and Carbon register the connection
// when they are loaded; a program that uses CGL alone has nobody else to do
// it, so the connection is registered when a pixel format asks for fullscreen
// and no display was registered. Does nothing without a window system.
// CGSNativeConnectionKind of CoreGraphics, whose header is Objective-C.
enum { kConnectionKindX11 = 1, kConnectionKindWayland = 2 };
extern int _CGSNativeConnectionKind(void);

static void register_connection_display(void) {
    pthread_mutex_lock(&registration_lock);
    int registered = display != EGL_NO_DISPLAY;
    pthread_mutex_unlock(&registration_lock);
    if (registered)
        return;
    CGSConnectionID cid = CGSMainConnectionID();
    void *native_display = cid ? _CGSNativeDisplay(cid) : NULL;
    if (!native_display)
        return;
    switch (_CGSNativeConnectionKind()) {
    case kConnectionKindX11:
        register_native_display(native_display, EGL_PLATFORM_X11_KHR);
        break;
    case kConnectionKindWayland:
        register_native_display(native_display, EGL_PLATFORM_WAYLAND_KHR);
        break;
    default:
        break;
    }
}

CGLError CGLRegisterNativeDisplay(void *native_display) {
    return register_native_display(native_display, EGL_PLATFORM_X11_KHR);
}

// For backends whose native display is not an X11 Display, such as Wayland.
CGLError CGLRegisterNativeDisplayForPlatform(void *native_display, unsigned int platform) {
    return register_native_display(native_display, (EGLenum) platform);
}

static struct _CGLDisplay* getCGLDisplay(CGSConnectionID cid)
{
    struct _CGLDisplay* rv;

    if (!native_egl_available())
        return NULL;

    pthread_mutex_lock(&g_displaysMutex);
    rv = (struct _CGLDisplay*) CFDictionaryGetValue(g_displays, (const void*)(unsigned long) cid);
    pthread_mutex_unlock(&g_displaysMutex);

    if (!rv)
    {
        void *native_display = _CGSNativeDisplay(cid);
        if (!native_display)
            return NULL;

        pthread_mutex_lock(&registration_lock);
        EGLenum platform = registered_platform;
        pthread_mutex_unlock(&registration_lock);

        EGLDisplay disp = p_eglGetPlatformDisplay(platform, native_display, NULL);
        if (disp == EGL_NO_DISPLAY)
            return NULL;

        struct _CGLDisplay* new_disp = (struct _CGLDisplay*) malloc(sizeof(*new_disp));
        if (!new_disp)
            return NULL;

        new_disp->display = disp;
        if (!p_eglInitialize(new_disp->display, NULL, NULL))
        {
            free(new_disp);
            return NULL;
        }
        if (!choose_registered_config(new_disp->display, &new_disp->config, &new_disp->num_config))
        {
            // Not terminated: EGL returns the same handle for the same native
            // display, so it may be the registered display that live contexts use.
            free(new_disp);
            return NULL;
        }

        pthread_mutex_lock(&g_displaysMutex);
        rv = (struct _CGLDisplay*) CFDictionaryGetValue(g_displays, (const void*)(unsigned long) cid);
        if (rv)
        {
            pthread_mutex_unlock(&g_displaysMutex);
            free(new_disp);
            return rv;
        }
        CFDictionaryAddValue(g_displays, (const void*)(unsigned long) cid, new_disp);
        pthread_mutex_unlock(&g_displaysMutex);
        rv = new_disp;
    }

    return rv;
}

// The pixel buffer, the off-screen buffer and the window surface of a context (see "Pixel buffers and off-screen
// buffers" below) are taken out of the context, with its lock held, when another drawable replaces them, and released
// once the context no longer draws to them.
struct alternate_drawables {
    CGLPBufferObj pbuffer;
    EGLSurface offscreen_surface;
    unsigned char *scratch;
    // The surface made for the window of CGLSetSurface (the context owns it: it is destroyed with the drawable).
    EGLSurface window_surface;
};
static void takeAlternateDrawables(CGLContextObj ctx, struct alternate_drawables *taken);
static void releaseAlternateDrawables(CGLContextObj ctx, struct alternate_drawables *taken);
static void destroyFullScreen(CGLContextObj ctx, CGSConnectionID connection, CGSWindowID window, EGLSurface surface);
static CGLError setCurrentContext(CGLContextObj context);

// The fullscreen window of a context, which a window surface given to the context replaces.
struct fullscreen_drawable {
    CGSConnectionID connection;
    CGSWindowID window;
    EGLSurface surface;
};
static void takeFullScreen(CGLContextObj ctx, struct fullscreen_drawable *taken) {
    taken->connection = ctx->fullscreen_connection;
    taken->window = ctx->fullscreen_window;
    taken->surface = ctx->fullscreen_surface;
    ctx->fullscreen_connection = 0;
    ctx->fullscreen_window = 0;
    ctx->fullscreen_surface = EGL_NO_SURFACE;
}

#ifndef EGL_NO_CONFIG_KHR
#define EGL_NO_CONFIG_KHR ((EGLConfig) 0)
#endif

#ifndef EGL_PRESENT_OPAQUE_EXT
#define EGL_PRESENT_OPAQUE_EXT 0x31DF
#endif

// Whether a list of extension names (separated by spaces) has the name.
static int extensionListHas(const char *list, const char *name) {
    size_t length = strlen(name);
    for (const char *at = list; at != NULL && (at = strstr(at, name)) != NULL; at += length) {
        if ((at == list || at[-1] == ' ') && (at[length] == ' ' || at[length] == '\0'))
            return 1;
    }
    return 0;
}

// Whether a window surface of the config is made to be shown opaque: a context's surface is opaque unless its
// kCGLCPSurfaceOpacity is 0, and the window system then ignores the alpha channel of what it draws, as it does on
// macOS. A config without alpha is opaque anyway; one with alpha needs EGL_EXT_present_opaque, without which the
// window system blends the pixels with what is below them.
static int presentsOpaque(EGLDisplay display, EGLConfig config, int opacity) {
    EGLint alpha = 0;
    return opacity && p_eglGetConfigAttrib(display, config, EGL_ALPHA_SIZE, &alpha) && alpha > 0 &&
        extensionListHas(p_eglQueryString(display, EGL_EXTENSIONS), "EGL_EXT_present_opaque");
}

// The configs of a display that can draw into windows and have the depth and stencil buffers of like (any, if like is
// NULL). The caller frees the array.
static EGLConfig *copyWindowConfigs(EGLDisplay display, EGLConfig like, EGLint *count) {
    EGLint depth = 0, stencil = 0;
    if (like != NULL) {
        p_eglGetConfigAttrib(display, like, EGL_DEPTH_SIZE, &depth);
        p_eglGetConfigAttrib(display, like, EGL_STENCIL_SIZE, &stencil);
    }
    EGLint const attributes[] = {
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, depth,
        EGL_STENCIL_SIZE, stencil,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_NONE
    };
    *count = 0;
    if (!p_eglChooseConfig(display, attributes, NULL, 0, count) || *count <= 0)
        return NULL;
    EGLConfig *configs = calloc((size_t) *count, sizeof(*configs));
    if (configs != NULL && !p_eglChooseConfig(display, attributes, configs, *count, count)) {
        free(configs);
        configs = NULL;
    }
    return configs;
}

// Whether contexts on the display are made without a config (EGL_KHR_no_config_context), so that they can draw into
// surfaces of any config. EGL makes a surface for an X11 window only with a config of the window's visual. Mesa gives
// its configs with an alpha channel the visual of ordinary windows too. NVIDIA's driver gives them only the visual with
// alpha, so the config of our contexts, which has alpha, can't be the config of an ordinary window's surface.
// A Wayland window has no visual, so our contexts keep their config there. Mesa (seen with 26.3) also crashes when a
// context without a config flushes drawing done in a pbuffer on Wayland, as before a drawable is attached.
// The test is for Wayland and not for anything but X11: a program that registered no window system keeps its context
// on EGL's default display when it attaches an X11 window to it later, and that window can need another config.
static int contextsNeedNoConfig(EGLDisplay display) {
    if (registered_platform == EGL_PLATFORM_WAYLAND_KHR)
        return 0;
    if (!extensionListHas(p_eglQueryString(display, EGL_EXTENSIONS), "EGL_KHR_no_config_context"))
        return 0;
    EGLint count = 0;
    EGLConfig *configs = copyWindowConfigs(display, NULL, &count);
    int with_alpha = 0, without_alpha = 0, shared = 0;
    for (EGLint i = 0; configs != NULL && i < count && !shared; i++) {
        EGLint alpha = 0, visual = 0;
        p_eglGetConfigAttrib(display, configs[i], EGL_ALPHA_SIZE, &alpha);
        p_eglGetConfigAttrib(display, configs[i], EGL_NATIVE_VISUAL_ID, &visual);
        if (alpha == 0) {
            without_alpha = 1;
            continue;
        }
        with_alpha = 1;
        for (EGLint j = 0; j < count && !shared; j++) {
            EGLint other_alpha = 0, other_visual = 0;
            p_eglGetConfigAttrib(display, configs[j], EGL_ALPHA_SIZE, &other_alpha);
            p_eglGetConfigAttrib(display, configs[j], EGL_NATIVE_VISUAL_ID, &other_visual);
            shared = other_alpha == 0 && other_visual == visual;
        }
    }
    free(configs);
    return with_alpha && without_alpha && !shared;
}

static EGLSurface createWindowSurface(EGLDisplay display, EGLConfig config, EGLNativeWindowType native, int opaque) {
    static const EGLint opaque_attributes[] = { EGL_PRESENT_OPAQUE_EXT, EGL_TRUE, EGL_NONE };
    EGLSurface surface = p_eglCreateWindowSurface(display, config, native, opaque ? opaque_attributes : NULL);
    if (surface != EGL_NO_SURFACE || !contextsNeedNoConfig(display))
        return surface;
    // The window has another visual than the config: only a config of the same visual is accepted.
    EGLint count = 0, tried = 0;
    EGLConfig *configs = copyWindowConfigs(display, config, &count);
    p_eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &tried);
    for (EGLint i = 0; configs != NULL && i < count && surface == EGL_NO_SURFACE; i++) {
        EGLint visual = 0;
        p_eglGetConfigAttrib(display, configs[i], EGL_NATIVE_VISUAL_ID, &visual);
        if (visual == tried)
            continue;
        tried = visual;
        surface = p_eglCreateWindowSurface(display, configs[i], native,
                                           presentsOpaque(display, configs[i], opaque) ? opaque_attributes : NULL);
    }
    free(configs);
    return surface;
}

CGLError CGLSetSurface(CGLContextObj gl, CGSConnectionID cid, CGSWindowID wid, CGSSurfaceID sid)
{
    if (!gl)
        return kCGLBadContext;
    struct _CGLDisplay* disp = getCGLDisplay(cid);
    if (!disp)
        return kCGLBadConnection;

    EGLNativeWindowType window;
    if (sid)
        window = (EGLNativeWindowType) _CGSNativeWindowForSurfaceID(cid, wid, sid);
    else
        window = (EGLNativeWindowType) _CGSNativeWindowForID(cid, wid);

    if (!window)
        return kCGLBadWindow;

    int opaque = presentsOpaque(gl->egl_display, gl->egl_config, gl->surface_opacity);
    EGLSurface surf = createWindowSurface(gl->egl_display, gl->egl_config, window, opaque);
    struct alternate_drawables replaced;
    struct fullscreen_drawable fullscreen;
    pthread_mutex_lock(&gl->lock);
    takeAlternateDrawables(gl, &replaced);
    takeFullScreen(gl, &fullscreen);
    atomic_store_explicit(&gl->egl_surface, surf, memory_order_release);
    gl->set_surface = surf;
    gl->set_surface_opaque = opaque;
    gl->set_surface_connection = cid;
    gl->set_surface_window = wid;
    gl->set_surface_id = sid;
    pthread_mutex_unlock(&gl->lock);
    // A context that is current draws into the new drawable from now on, not only after it is made current again
    if (surf != EGL_NO_SURFACE && CGLGetCurrentContext() == gl)
        setCurrentContext(gl);
    releaseAlternateDrawables(gl, &replaced);
    destroyFullScreen(gl, fullscreen.connection, fullscreen.window, fullscreen.surface);
    if (surf == EGL_NO_SURFACE)
        return kCGLBadState;
    return kCGLNoError;
}

// CGLWindowRef is opaque: retain the display that owns its EGL surface.
struct _CGLWindow {
    EGLDisplay display;
    EGLConfig config;
    EGLSurface surface;
    // The window-system handle the surface was made for, and the list of live
    // windows (guarded by g_windowsMutex) that a swap uses to find it.
    void *native_window;
    // Made for a context (CGLGetWindowForContext): the surface follows the context's opacity, and whether it is
    // shown opaque (see presentsOpaque).
    int for_context;
    int opaque;
    // whether the surface has been swapped (guarded by g_windowsMutex)
    int swapped;
    // Whether a swap of the surface is under way, and how many callers of _CGLBeginWindowSurfaceChange() wait for its end
    // or are changing the surface (guarded by g_windowsMutex; g_windowsChanged tells when they get less).
    int swapping, surface_changes;
    // The size of the buffer that the last swap attached, on Wayland; 0 before one (guarded by g_windowsMutex).
    EGLint swapped_width, swapped_height;
    // The thread of the last swap and when it was made (guarded by g_windowsMutex; 0 before one).
    pthread_t swapper;
    uint64_t swapped_at;
    // A size that _CGLResizeWindowSurface() left for the swapper to give to the window; NULL resize: none.
    void (*resize)(void *native_window, int width, int height, int dx, int dy);
    int resize_width, resize_height;
    struct _CGLWindow *next;
};

static pthread_mutex_t g_windowsMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_windowsChanged = PTHREAD_COND_INITIALIZER;
static struct _CGLWindow *g_windows;

// With g_windowsMutex held. The surface or the native window is NULL when it is not what is looked for.
static struct _CGLWindow *findWindow(EGLSurface surface, void *native_window) {
    for (struct _CGLWindow *window = g_windows; window != NULL; window = window->next)
        if (surface != EGL_NO_SURFACE ? window->surface == surface : window->native_window == native_window)
            return window;
    return NULL;
}

// EGL_KHR_swap_buffers_with_damage or its EXT twin: the swap shows a frame that differs from the last one only in the
// rectangles, x, y (from the bottom), width and height each. NULL when the display has neither.
static PFNEGLSWAPBUFFERSWITHDAMAGEKHRPROC swapWithDamageFunction(EGLDisplay display) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static EGLDisplay asked = EGL_NO_DISPLAY;
    static PFNEGLSWAPBUFFERSWITHDAMAGEKHRPROC function;
    pthread_mutex_lock(&lock);
    if (asked != display) {
        const char *extensions = p_eglQueryString(display, EGL_EXTENSIONS);
        function = NULL;
        if (extensionListHas(extensions, "EGL_KHR_swap_buffers_with_damage"))
            function = (PFNEGLSWAPBUFFERSWITHDAMAGEKHRPROC) p_eglGetProcAddress("eglSwapBuffersWithDamageKHR");
        else if (extensionListHas(extensions, "EGL_EXT_swap_buffers_with_damage"))
            function = (PFNEGLSWAPBUFFERSWITHDAMAGEKHRPROC) p_eglGetProcAddress("eglSwapBuffersWithDamageEXT");
        asked = display;
    }
    PFNEGLSWAPBUFFERSWITHDAMAGEKHRPROC result = function;
    pthread_mutex_unlock(&lock);
    return result;
}

static EGLBoolean swapSurface(EGLDisplay display, EGLSurface surface, const GLint *damage) {
    PFNEGLSWAPBUFFERSWITHDAMAGEKHRPROC swapWithDamage = damage != NULL ? swapWithDamageFunction(display) : NULL;
    if (swapWithDamage == NULL)
        return p_eglSwapBuffers(display, surface);
    EGLint rect[4];
    memcpy(rect, damage, sizeof(rect));
    return swapWithDamage(display, surface, rect, 1);
}

// Swaps the surface, not while the backend changes it (see _CGLBeginWindowSurfaceChange). The window is looked for again
// after each wait and after the swap, as it may be destroyed meanwhile. damage is what changed in the frame, or NULL.
static EGLBoolean swapWindowSurface(EGLDisplay owner, EGLSurface surface, const GLint *damage) {
    struct _CGLWindow *window;
    pthread_mutex_lock(&g_windowsMutex);
    while ((window = findWindow(surface, NULL)) != NULL && window->surface_changes > 0)
        pthread_cond_wait(&g_windowsChanged, &g_windowsMutex);
    if (window != NULL)
        window->swapping = 1;
    pthread_mutex_unlock(&g_windowsMutex);

    // Asked before the swap: after a resize the frame under way keeps the size it was begun with.
    EGLint width = 0, height = 0;
    if (window != NULL && registered_platform == EGL_PLATFORM_WAYLAND_KHR) {
        p_eglQuerySurface(owner, surface, EGL_WIDTH, &width);
        p_eglQuerySurface(owner, surface, EGL_HEIGHT, &height);
    }
    EGLBoolean ok = swapSurface(owner, surface, damage);

    pthread_mutex_lock(&g_windowsMutex);
    window = findWindow(surface, NULL);
    if (window != NULL) {
        window->swapping = 0;
        if (ok && width > 0 && height > 0) {
            window->swapped_width = width;
            window->swapped_height = height;
        }
        window->swapper = pthread_self();
        window->swapped_at = cgl_monotonic_ns();
        // Between two frames of this thread, so nothing of it is drawing into a buffer of the old size.
        if (window->resize != NULL) {
            window->resize(window->native_window, window->resize_width, window->resize_height, 0, 0);
            window->resize = NULL;
        }
        if (window->surface_changes > 0)
            pthread_cond_broadcast(&g_windowsChanged);
    }
    pthread_mutex_unlock(&g_windowsMutex);
    return ok;
}

CGL_EXPORT int _CGLBeginWindowSurfaceChange(void *native_window, unsigned milliseconds) {
    pthread_mutex_lock(&g_windowsMutex);
    struct _CGLWindow *window = findWindow(EGL_NO_SURFACE, native_window);
    if (window != NULL) {
        // Counted from here on, so that a thread that swaps again and again lets this one in.
        window->surface_changes++;
        const uint64_t end = cgl_monotonic_ns() + milliseconds * 1000000ull;
        while ((window = findWindow(EGL_NO_SURFACE, native_window)) != NULL && window->swapping) {
            const uint64_t now = cgl_monotonic_ns();
            if (now >= end) {
                window->surface_changes--;
                pthread_cond_broadcast(&g_windowsChanged);
                pthread_mutex_unlock(&g_windowsMutex);
                return 0;
            }
            const struct timespec left = {(time_t) ((end - now) / 1000000000ull), (long) ((end - now) % 1000000000ull)};
            pthread_cond_timedwait_relative_np(&g_windowsChanged, &g_windowsMutex, &left);
        }
    }
    pthread_mutex_unlock(&g_windowsMutex);
    return 1;
}

CGL_EXPORT void _CGLEndWindowSurfaceChange(void *native_window) {
    pthread_mutex_lock(&g_windowsMutex);
    struct _CGLWindow *window = findWindow(EGL_NO_SURFACE, native_window);
    if (window != NULL && window->surface_changes > 0 && --window->surface_changes == 0)
        pthread_cond_broadcast(&g_windowsChanged);
    pthread_mutex_unlock(&g_windowsMutex);
}

// The EGL platform library is not safe against a new size of the window while another thread draws a frame for it: it can
// attach a buffer of the old size and report the new one. So while another thread is drawing, the size is left for it to
// apply after its swap. A thread that has not swapped for a while is taken to be between frames.
CGL_EXPORT void _CGLResizeWindowSurface(void *native_window, int width, int height,
    void (*resize)(void *native_window, int width, int height, int dx, int dy)) {
    pthread_mutex_lock(&g_windowsMutex);
    struct _CGLWindow *window = findWindow(EGL_NO_SURFACE, native_window);
    if (window != NULL && window->swapped_at != 0 && !pthread_equal(window->swapper, pthread_self())
        && cgl_monotonic_ns() - window->swapped_at < 250000000ull) {
        window->resize = resize;
        window->resize_width = width;
        window->resize_height = height;
    } else {
        if (window != NULL)
            window->resize = NULL;
        resize(native_window, width, height, 0, 0);
    }
    pthread_mutex_unlock(&g_windowsMutex);
}

CGL_EXPORT int _CGLGetWindowBufferSize(void *native_window, int *width, int *height) {
    pthread_mutex_lock(&g_windowsMutex);
    struct _CGLWindow *window = findWindow(EGL_NO_SURFACE, native_window);
    const int known = window != NULL && window->swapped_width > 0;
    if (known) {
        *width = window->swapped_width;
        *height = window->swapped_height;
    }
    pthread_mutex_unlock(&g_windowsMutex);
    return known;
}

// After a swap on a window surface, tells whoever presents that native
// window (its window-system backend, which lives above this framework) that a
// new frame is ready. The notification is posted on the swapping thread to the
// local notification center, with the native window handle as its object.
static void postWindowDidSwap(EGLSurface surface) {
    void *native = NULL;
    pthread_mutex_lock(&g_windowsMutex);
    for (struct _CGLWindow *window = g_windows; window != NULL; window = window->next) {
        if (window->surface == surface) {
            native = window->native_window;
            break;
        }
    }
    pthread_mutex_unlock(&g_windowsMutex);
    if (native != NULL)
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            kCGLWindowDidSwapNotification, native, NULL, true);
}

// Before the first swap of a window surface, tells whoever presents the native window that it is about to get its
// first frame, so that a surface which was never presented can be kept out of sight. Posted like the one above.
static void postWindowWillFirstSwap(EGLSurface surface) {
    void *native = NULL;
    pthread_mutex_lock(&g_windowsMutex);
    for (struct _CGLWindow *window = g_windows; window != NULL; window = window->next) {
        if (window->surface == surface && !window->swapped) {
            window->swapped = 1;
            native = window->native_window;
            break;
        }
    }
    pthread_mutex_unlock(&g_windowsMutex);
    if (native != NULL)
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            kCGLWindowWillFirstSwapNotification, native, NULL, true);
}

static void announceFrontBufferDrawing(void);
static void followHiddenDrawable(CGLContextObj context);

static CGLWindowRef createWindow(EGLDisplay owner, EGLConfig owner_config, void *native_window, int for_context,
                                 int opaque) {
    if (!native_window || owner == EGL_NO_DISPLAY)
        return NULL;
    struct _CGLWindow *window = calloc(1, sizeof(*window));
    if (!window)
        return NULL;
    window->display = owner;
    window->config = owner_config;
    window->for_context = for_context;
    window->opaque = opaque;
    window->swapped = 0;
    window->swapping = window->surface_changes = 0;
    window->surface = createWindowSurface(owner, owner_config, (EGLNativeWindowType) native_window, opaque);
    if (window->surface == EGL_NO_SURFACE) {
        free(window);
        return NULL;
    }
    window->native_window = native_window;
    pthread_mutex_lock(&g_windowsMutex);
    window->next = g_windows;
    g_windows = window;
    pthread_mutex_unlock(&g_windowsMutex);
    return window;
}

CGLWindowRef CGLGetWindow(void *native_window) {
    pthread_mutex_lock(&registration_lock);
    EGLDisplay owner = display;
    EGLConfig owner_config = config;
    pthread_mutex_unlock(&registration_lock);
    return createWindow(owner, owner_config, native_window, 0, 0);
}

CGLWindowRef CGLGetWindowForContext(CGLContextObj context, void *native_window) {
    if (!context)
        return NULL;
    return createWindow(context->egl_display, context->egl_config, native_window, 1,
                        presentsOpaque(context->egl_display, context->egl_config, context->surface_opacity));
}

CGLWindowRef CGLGetWindowWithAlpha(void *native_window, unsigned long visual_id) {
    static EGLint const alpha_attributes[] = {
        EGL_RED_SIZE, 1,
        EGL_GREEN_SIZE, 1,
        EGL_BLUE_SIZE, 1,
        EGL_ALPHA_SIZE, 1,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_NONE
    };

    pthread_mutex_lock(&registration_lock);
    EGLDisplay owner = display;
    pthread_mutex_unlock(&registration_lock);

    EGLint count = 0;
    if (!native_window || owner == EGL_NO_DISPLAY ||
        !p_eglChooseConfig(owner, alpha_attributes, NULL, 0, &count) || count <= 0)
        return NULL;
    EGLConfig *configs = calloc((size_t)count, sizeof(*configs));
    if (!configs)
        return NULL;

    CGLWindowRef window = NULL;
    if (p_eglChooseConfig(owner, alpha_attributes, configs, count, &count)) {
        for (EGLint i = 0; i < count && !window; i++) {
            EGLint visual = 0;
            if (visual_id != 0 &&
                (!p_eglGetConfigAttrib(owner, configs[i], EGL_NATIVE_VISUAL_ID, &visual) ||
                 (unsigned long) visual != visual_id))
                continue;
            window = createWindow(owner, configs[i], native_window, 0, 0);
        }
    }
    free(configs);
    return window;
}

static int threadHoldsBinding(CGLContextObj context);

CGL_EXPORT void CGLDestroyWindow(CGLWindowRef ref) {
    struct _CGLWindow *window = ref;
    if (!window)
        return;

    CGLContextObj current = CGLGetCurrentContext();
    int current_cleared = 0;

    if (window->surface != EGL_NO_SURFACE) {
        pthread_mutex_lock(&g_activeContextsMutex);
        for (struct _CGLContextObject *ctx = g_activeContexts; ctx != NULL; ctx = ctx->next_active) {
            EGLSurface target = window->surface;
            if (atomic_compare_exchange_strong_explicit(&ctx->egl_surface, &target, (EGLSurface)EGL_NO_SURFACE,
                                                        memory_order_acq_rel, memory_order_acquire)) {
                if (ctx == current) {
                    current_cleared = 1;
                }
            }
        }
        pthread_mutex_unlock(&g_activeContextsMutex);
    }

    // Disassociate the destroyed window surface from the current EGL thread,
    // if this thread holds the context (a context that is current here but not
    // held is bound without the surface the next time, and binding it here
    // would bypass the record of which thread holds it).
    if (current_cleared && current && current->egl_display != EGL_NO_DISPLAY) {
        pthread_mutex_lock(&g_bindingMutex);
        int held = threadHoldsBinding(current);
        pthread_mutex_unlock(&g_bindingMutex);
        if (held)
            makeCurrent(current, current->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, current->egl_context);
    }

    pthread_mutex_lock(&g_windowsMutex);
    for (struct _CGLWindow **link = &g_windows; *link != NULL; link = &(*link)->next) {
        if (*link == window) {
            *link = window->next;
            break;
        }
    }
    pthread_cond_broadcast(&g_windowsChanged);
    pthread_mutex_unlock(&g_windowsMutex);
    p_eglDestroySurface(window->display, window->surface);
    free(window);
}

// The native window handle that the context's current EGL surface was made
// for, when that surface belongs to a CGLWindowRef; NULL otherwise.
static void *nativeWindowOfSurface(EGLSurface surface) {
    void *native = NULL;
    pthread_mutex_lock(&g_windowsMutex);
    for (struct _CGLWindow *window = g_windows; window != NULL; window = window->next) {
        if (window->surface == surface) {
            native = window->native_window;
            break;
        }
    }
    pthread_mutex_unlock(&g_windowsMutex);
    return native;
}

// The window server ids of the context's drawable: those it was given with
// CGLSetSurface, or those of the AppKit view's window surface for a context
// attached to one through its CGLWindowRef (CoreGraphics keeps that
// registry). A context with no drawable of either kind reports zeros and no
// error.
//
// QUIRK: the ids of a context without a drawable are 0, 0, 0 and the call
// succeeds. Not documented. Evidence: black-box observation on macOS 26.7.3
// (tier 2). A NULL context gives kCGLBadContext and leaves the outputs
// untouched. Test: cgl_get_surface (cgl_get_surface_no_drawable and
// cgl_get_surface_null_context checks).
CGLError CGLGetSurface(CGLContextObj gl, CGSConnectionID *cid, CGSWindowID *wid, CGSSurfaceID *sid)
{
    if (!gl)
        return kCGLBadContext;

    CGSConnectionID connection = 0;
    CGSWindowID window = 0;
    CGSSurfaceID surface = 0;

    EGLSurface current = atomic_load_explicit(&gl->egl_surface, memory_order_acquire);
    if (current != EGL_NO_SURFACE) {
        pthread_mutex_lock(&gl->lock);
        int set_here = gl->set_surface == current;
        if (set_here) {
            connection = gl->set_surface_connection;
            window = gl->set_surface_window;
            surface = gl->set_surface_id;
        }
        pthread_mutex_unlock(&gl->lock);
        if (!set_here) {
            void *native = nativeWindowOfSurface(current);
            if (native != NULL)
                _CGSWindowSurfaceForNativeWindow(native, &connection, &window, &surface);
        }
    }

    if (cid)
        *cid = connection;
    if (wid)
        *wid = window;
    if (sid)
        *sid = surface;
    return kCGLNoError;
}

static void lockContextState(CGLContextObj context);

CGL_EXPORT CGLError CGLContextMakeCurrentAndAttachToWindow(CGLContextObj context, CGLWindowRef window) {
    if (!context)
        return kCGLBadContext;
    if (!window)
        return kCGLBadDrawable;
    struct _CGLWindow *drawable = window;
    if (drawable->display != context->egl_display)
        return kCGLBadMatch;
    EGLSurface previous_surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    EGLSurface old_fallback = context->fallback_pbuffer;
    atomic_store_explicit(&context->egl_surface, drawable->surface, memory_order_release);
    CGLError error = CGLSetCurrentContext(context);
    if (error != kCGLNoError) {
        atomic_store_explicit(&context->egl_surface, previous_surface, memory_order_release);
        return error;
    }
    struct alternate_drawables replaced;
    struct fullscreen_drawable fullscreen;
    lockContextState(context);
    takeAlternateDrawables(context, &replaced);
    takeFullScreen(context, &fullscreen);
    pthread_mutex_unlock(&context->lock);
    releaseAlternateDrawables(context, &replaced);
    destroyFullScreen(context, fullscreen.connection, fullscreen.window, fullscreen.surface);
    if (old_fallback != EGL_NO_SURFACE) {
        p_eglDestroySurface(context->egl_display, old_fallback);
        context->fallback_pbuffer = EGL_NO_SURFACE;
    }
    return kCGLNoError;
}

static pthread_key_t current_context_key;

static void make_key() {
    pthread_key_create(&current_context_key, NULL);
}

// What EGL gets: a paced context must never wait for a frame callback.
static int egl_swap_interval(CGLContextObj context) {
    return context->paced ? 0 : context->swap_interval;
}

static pthread_key_t get_current_context_key() {
    static pthread_once_t key_once = PTHREAD_ONCE_INIT;
    pthread_once(&key_once, make_key);
    return current_context_key;
}

CGLContextObj CGLGetCurrentContext(void) {
    pthread_key_t key = get_current_context_key();
    return pthread_getspecific(key);
}

static void initDefaultBuffers(CGLContextObj context, EGLSurface surface);

// The EGL part of making context current on this thread.
static CGLError bindCurrentContext(CGLContextObj context) {
    // A context exists only if EGL was loaded, and without EGL nothing can be current.
    if (!native_egl_available())
        return context ? kCGLBadContext : kCGLNoError;
    if (!p_eglBindAPI(cgl_egl_api()))
        return kCGLBadState;
    if (context != NULL) {
        EGLSurface surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
        if (surface == EGL_NO_SURFACE) {
            // A drawable-less CGL context still has a complete default framebuffer.
            // EGL surfaceless contexts do not: framebuffer commands fail with
            // GL_INVALID_FRAMEBUFFER_OPERATION. Give every such context the same
            // private backing surface that is used when EGL lacks surfaceless contexts.
            const EGLint pbufferAttribs[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
            EGLSurface pbuf = p_eglCreatePbufferSurface(context->egl_display, context->egl_config, pbufferAttribs);
            if (pbuf != EGL_NO_SURFACE && makeCurrent(context, context->egl_display, pbuf, pbuf, context->egl_context)) {
                context->fallback_pbuffer = pbuf;
                atomic_store_explicit(&context->egl_surface, pbuf, memory_order_release);
                surface = pbuf;
            } else {
                if (pbuf != EGL_NO_SURFACE)
                    p_eglDestroySurface(context->egl_display, pbuf);
                EGLint pbufConfAttrs[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RED_SIZE, 1, EGL_NONE };
                EGLConfig pbufConfig = NULL;
                EGLint numPbuf = 0;
                if (p_eglChooseConfig(context->egl_display, pbufConfAttrs, &pbufConfig, 1, &numPbuf) && numPbuf > 0) {
                    pbuf = p_eglCreatePbufferSurface(context->egl_display, pbufConfig, pbufferAttribs);
                    if (pbuf != EGL_NO_SURFACE && makeCurrent(context, context->egl_display, pbuf, pbuf, context->egl_context)) {
                        context->fallback_pbuffer = pbuf;
                        atomic_store_explicit(&context->egl_surface, pbuf, memory_order_release);
                        surface = pbuf;
                    } else {
                        if (pbuf != EGL_NO_SURFACE)
                            p_eglDestroySurface(context->egl_display, pbuf);
                        return kCGLBadContext;
                    }
                } else {
                    return kCGLBadContext;
                }
            }
        } else {
            if (!makeCurrent(context, context->egl_display, surface, surface, context->egl_context)) {
                return kCGLBadContext;
            }
        }
        pthread_setspecific(get_current_context_key(), context);
        if (surface != EGL_NO_SURFACE) {
            p_eglSwapInterval(context->egl_display, egl_swap_interval(context));
        }
        initDefaultBuffers(context, surface);
    } else {
        CGLContextObj current = CGLGetCurrentContext();
        if (!current)
            return kCGLNoError;
        if (!makeCurrent(current, current->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT))
            return kCGLBadContext;
        pthread_setspecific(get_current_context_key(), NULL);
    }
    return kCGLNoError;
}

// Thread hand-off. On macOS an application may make one context current on
// several threads: typically the main thread makes it current at set-up and
// a render thread (a display link callback, an NSThread) later makes it
// current there and draws, serialised with CGLLockContext, while the main
// thread goes back to its run loop and never touches GL again. EGL cannot
// move a bound context to another thread, so this framework moves it.
//
// When a thread is refused a context that the main thread has bound, the
// context is marked shared and the main thread is asked, through its run
// loop (CoreFoundation, which the macOS OpenGL framework links as well), to
// release the EGL binding when it next runs. The main thread keeps the
// context as its current context ("parked"): a later CGLSetCurrentContext,
// or CGLLockContext of the current context, binds it again if no other
// thread holds it. The refused thread waits a bounded time for the
// release, once per request, so that it cannot deadlock against a main
// thread that is itself waiting for it; if the main thread does not respond
// it is refused as before. A thread other than the main thread that binds a
// context is not asked: its run loop, if it has one, is not known.
// A context that no other thread asked for is never released this way.
//
// Waiting for the request has a hole: a render thread that holds an
// application lock while it asks for the context deadlocks with a main thread
// that blocks on that lock instead of returning to its run loop (the render
// thread then gives up after the wait below). On macOS the second thread's
// CGLSetCurrentContext succeeds at once whatever the main thread is doing,
// because the context stays current on the main thread as well (observed on
// macOS 26.7.3 with a two-thread probe). To come as close as EGL allows, once
// a context is known to be used by more than one thread the main thread
// releases its binding every time it returns to its run loop (before it
// waits, and when a nested run loop exits), so that the other thread finds
// the context free. The request above remains as the fallback for a main
// thread that has not been back in its run loop yet. The main thread still
// has the context as its current context and binds it again at its next
// CGLSetCurrentContext or CGLLockContext of it. Limitation: raw GL calls on
// the main thread after it was parked, with neither of those calls in
// between, find no EGL context (macOS allows them); EGL gives no cheaper way
// to have the binding follow the thread.
//
// The other direction: the render thread then keeps the binding between
// frames, so the main thread's next CGLSetCurrentContext (or the rebind in
// CGLLockContext) is refused. The main thread then asks the holding thread
// (only a thread other than the main thread can be asked this way) to give
// the binding up where it next enters or leaves CGLLockContext, which is
// between its uses of the context, and waits for that, while still answering
// requests of its own by the same rule. A bind that loses against another
// thread's bind of a shared context is repeated a few times. Raw GL calls
// of the thread that gave the binding up, before its next lock or
// CGLSetCurrentContext, find no EGL context.

// How long a refused thread waits for the main thread to answer. The main
// thread may be in the middle of a long run of GL calls (set-up that compiles
// shaders can take seconds on a software driver) before it is back in its run
// loop; a refused thread draws with no context, which crashes the host GL
// driver, so it is better to wait. Only the first refusal of a request waits.
#define HANDOFF_WAIT_SECONDS 10
// How long the main thread waits for another thread: that one hands the context
// over at the end of a frame at the latest, and the main thread's user interface
// stands still while it waits.
#define HANDOFF_FRAME_WAIT_SECONDS 1

static int threadHoldsBinding(CGLContextObj context);
static void (*host_viewport)(GLint, GLint, GLsizei, GLsizei);
static void *gl_native_symbol(const char *name);

// Called with g_bindingMutex held, on the thread that holds the binding.
static void applyDeferredViewport(CGLContextObj context) {
    if (!context->viewport_deferred)
        return;
    if (!host_viewport)
        host_viewport = (__typeof__(host_viewport)) gl_native_symbol("glViewport");
    host_viewport(context->deferred_viewport[0], context->deferred_viewport[1], context->deferred_viewport[2],
                  context->deferred_viewport[3]);
    context->viewport_deferred = 0;
}

// A glViewport that found the context held by another thread, which did not
// hand it over in time, is not lost: it is made by the next thread to bind the
// context or by the holder where it would hand it over. This is what a
// -reshape on the main thread amounts to for a view that a thread of its own
// draws into.
void gl_defer_viewport(int x, int y, int width, int height) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context == NULL)
        return;
    pthread_mutex_lock(&g_bindingMutex);
    context->deferred_viewport[0] = x;
    context->deferred_viewport[1] = y;
    context->deferred_viewport[2] = width;
    context->deferred_viewport[3] = height;
    context->viewport_deferred = 1;
    pthread_mutex_unlock(&g_bindingMutex);
}

static int threadHoldsBinding(CGLContextObj context) {
    return context->binding == CGL_BINDING_BOUND && pthread_equal(context->binding_thread, pthread_self());
}

// Gives the EGL binding up on the calling (main) thread if another thread
// asked for the context. The context stays this thread's current context
// ("parked").
static void releaseRequestedBinding(CGLContextObj context) {
    pthread_mutex_lock(&g_bindingMutex);
    // Not while this thread is inside CGLLockContext (a nested lock, or a
    // nested run loop): it is drawing with the context. The request stays
    // pending, and the thread that made it keeps waiting, until
    // CGLUnlockContext of the outermost lock answers it.
    int in_lock = context->lock_depth > 0 && pthread_equal(context->lock_owner, pthread_self());
    if (in_lock && threadHoldsBinding(context)) {
        pthread_mutex_unlock(&g_bindingMutex);
        return;
    }
    context->release_pending = 0;
    if (threadHoldsBinding(context) &&
        makeCurrent(context, context->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
        context->binding = CGL_BINDING_PARKED;
        context->release_count++;
        if (gl_tls_bound == context)
            gl_tls_bound = NULL;
    }
    pthread_cond_broadcast(&g_bindingCond);
    pthread_mutex_unlock(&g_bindingMutex);
}

// Parks the calling (main) thread's binding if other threads use the context
// or asked for it.
static void parkMultiThreadBinding(CGLContextObj context) {
    pthread_mutex_lock(&g_bindingMutex);
    int park = (context->multi_thread || context->release_pending) && threadHoldsBinding(context);
    pthread_mutex_unlock(&g_bindingMutex);
    if (park)
        releaseRequestedBinding(context);
}

// Run loop observer (on the main run loop): parks the main thread's binding
// of every context that other threads use. Runs on the main thread only.
static void parkMultiThreadBindings(void) {
    pthread_mutex_lock(&g_activeContextsMutex);
    for (struct _CGLContextObject *ctx = g_activeContexts; ctx != NULL; ctx = ctx->next_active) {
        pthread_mutex_lock(&g_bindingMutex);
        int park = ctx->multi_thread && threadHoldsBinding(ctx);
        pthread_mutex_unlock(&g_bindingMutex);
        if (park)
            releaseRequestedBinding(ctx);
    }
    pthread_mutex_unlock(&g_activeContextsMutex);
}

// Makes sure the main run loop gives up the main thread's bindings of contexts
// that other threads use whenever it goes idle: the main thread then holds such
// a context's binding only while it uses it, and its next GL call takes the
// binding again. A context that no other thread has used or asked for keeps
// its binding across idle: unbinding and rebinding every single-thread
// context at every pass of the run loop is not what its application expects.
static void parkOnIdle(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *info) {
    (void) observer;
    (void) activity;
    (void) info;
    parkMultiThreadBindings();
}

static void ensureIdleObserver(void) {
    static int observer_added;
    pthread_mutex_lock(&g_bindingMutex);
    int add = !observer_added;
    observer_added = 1;
    pthread_mutex_unlock(&g_bindingMutex);
    if (!add)
        return;
    CFRunLoopObserverRef observer = CFRunLoopObserverCreate(
        NULL, kCFRunLoopBeforeWaiting | kCFRunLoopExit, true, LONG_MAX, parkOnIdle, NULL);
    if (observer) {
        CFRunLoopAddObserver(CFRunLoopGetMain(), observer, kCFRunLoopCommonModes);
        CFRelease(observer);
    }
}

// Marks context as used by more than one thread.
static void noteMultiThread(CGLContextObj context) {
    pthread_mutex_lock(&g_bindingMutex);
    context->multi_thread = 1;
    pthread_mutex_unlock(&g_bindingMutex);
    ensureIdleObserver();
}

// Runs on the main thread's run loop. The context was retained for it.
static void releaseBindingOnThisThread(CGLContextObj context) {
    releaseRequestedBinding(context);
    CGLReleaseContext(context);
}

#ifndef __BLOCKS__
// Without Blocks (the ppc slice: Mac OS X 10.4 and 10.5 had none), a run loop
// source that removes itself after it ran stands in for CFRunLoopPerformBlock.
struct main_run_loop_call {
    CGLContextObj context;
    CFRunLoopSourceRef source;
};

static void mainRunLoopCallPerform(void *info) {
    struct main_run_loop_call *call = info;
    CFRunLoopSourceRef source = call->source;
    releaseBindingOnThisThread(call->context);
    CFRunLoopSourceInvalidate(source);
    CFRelease(source);
}

static void mainRunLoopCallRelease(const void *info) {
    free((void *) info);
}
#endif

// Has the main run loop give up the context's binding on the main thread, in
// its common modes, at its next pass.
static void performOnMainRunLoop(CFRunLoopRef main_loop, CGLContextObj context) {
#ifdef __BLOCKS__
    CFRunLoopPerformBlock(main_loop, kCFRunLoopCommonModes, ^{ releaseBindingOnThisThread(context); });
#else
    struct main_run_loop_call *call = malloc(sizeof(*call));
    if (call == NULL)
        return;
    call->context = context;
    CFRunLoopSourceContext source_context = { 0 };
    source_context.info = call;
    source_context.release = mainRunLoopCallRelease;
    source_context.perform = mainRunLoopCallPerform;
    call->source = CFRunLoopSourceCreate(NULL, 0, &source_context);
    if (call->source == NULL) {
        free(call);
        return;
    }
    CFRunLoopAddSource(main_loop, call->source, kCFRunLoopCommonModes);
    CFRunLoopSourceSignal(call->source);
#endif
}

// The main thread is about to wait for the context's lock, which the thread
// that asked for the binding may hold while it waits for the main thread:
// answer the request first instead of leaving both waiting.
static void answerPendingRelease(CGLContextObj context) {
    if (!pthread_main_np())
        return;
    pthread_mutex_lock(&g_bindingMutex);
    int pending = context->release_pending && threadHoldsBinding(context);
    pthread_mutex_unlock(&g_bindingMutex);
    if (pending)
        releaseRequestedBinding(context);
}

// Takes the context's lock, which CGLLockContext and the framework's own
// changes of the context's drawables share. On the main thread it keeps
// answering a request to release the binding while it waits: the thread that
// holds the lock may be waiting for the main thread's binding (its first GL
// call after CGLLockContext), and would otherwise wait for the main thread
// while the main thread waits for it.
static void lockContextState(CGLContextObj context) {
    if (!pthread_main_np()) {
        pthread_mutex_lock(&context->lock);
        return;
    }
    while (pthread_mutex_trylock(&context->lock) != 0) {
        answerPendingRelease(context);
        usleep(1000);
    }
}

static CGLError bindCurrentContext(CGLContextObj context);

// The release of the context that this thread has bound, ahead of binding another one. Returns whether it released:
// if the other one then cannot be bound, the caller has to see to the previous one (see restoreBinding).
static int releaseBeforeBind(CGLContextObj next) {
    CGLContextObj previous = CGLGetCurrentContext();
    if (previous == NULL || next == NULL || previous == next)
        return 0;
    int released = 0;
    pthread_mutex_lock(&g_bindingMutex);
    if (threadHoldsBinding(previous) &&
        makeCurrent(previous, previous->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
        previous->binding = CGL_BINDING_FREE;
        previous->release_count++;
        gl_tls_bound = NULL;
        pthread_cond_broadcast(&g_bindingCond);
        released = 1;
    }
    pthread_mutex_unlock(&g_bindingMutex);
    return released;
}

// A context that could not be made current leaves the current one as it was: binds that one again. One that other
// threads use stays without the binding, as it does between calls, and so does one that a thread took meanwhile: its
// next GL call gets it.
static void restoreBinding(CGLContextObj context) {
    pthread_mutex_lock(&g_bindingMutex);
    int bind = !context->multi_thread && context->binding != CGL_BINDING_BOUND;
    pthread_mutex_unlock(&g_bindingMutex);
    int bound = bind && bindCurrentContext(context) == kCGLNoError;
    pthread_mutex_lock(&g_bindingMutex);
    if (bound) {
        context->binding = CGL_BINDING_BOUND;
        context->binding_thread = pthread_self();
        context->binding_thread_is_main = pthread_main_np();
        context->bind_count++;
        gl_tls_bound = context;
    } else if (context->binding == CGL_BINDING_FREE) {
        context->binding = CGL_BINDING_PARKED;
    }
    pthread_mutex_unlock(&g_bindingMutex);
}

static struct timespec handoffDeadline(void) {
    struct timeval now;
    gettimeofday(&now, NULL);
    struct timespec deadline = { now.tv_sec + HANDOFF_WAIT_SECONDS, (long) now.tv_usec * 1000 };
    if (deadline.tv_nsec >= 1000 * 1000 * 1000) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000 * 1000 * 1000;
    }
    return deadline;
}

// How long the thread that gave the binding up for the main thread waits for
// the main thread to have taken it, so that it does not take it back first.
#define HANDOFF_TAKE_MILLISECONDS 100

// Gives the binding up on the calling thread, which is not the main thread,
// if the main thread is waiting for it. Called where this thread is between
// uses of the context: where it enters or leaves the context's lock, and, for
// a thread that does not lock, where it flushes (a frame is done) or makes
// the context current again. In the ordinary case this is a test of two flags.
static void releaseWantedBinding(CGLContextObj context) {
    if (!__atomic_load_n(&context->release_wanted, __ATOMIC_RELAXED) &&
        !__atomic_load_n(&context->handoff_timed_out, __ATOMIC_RELAXED))
        return;
    if (pthread_main_np())
        return;
    pthread_mutex_lock(&g_bindingMutex);
    if (threadHoldsBinding(context)) {
        context->handoff_timed_out = 0;
        applyDeferredViewport(context);
        if (context->release_wanted &&
            makeCurrent(context, context->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
            unsigned binds = context->bind_count;
            context->binding = CGL_BINDING_PARKED;
            context->release_count++;
            if (gl_tls_bound == context)
                gl_tls_bound = NULL;
            context->release_wanted = 0;
            pthread_cond_broadcast(&g_bindingCond);
            struct timeval now;
            gettimeofday(&now, NULL);
            long nanoseconds = (now.tv_usec + HANDOFF_TAKE_MILLISECONDS * 1000L) * 1000;
            struct timespec deadline = { now.tv_sec + nanoseconds / 1000000000, nanoseconds % 1000000000 };
            while (context->bind_count == binds) {
                if (pthread_cond_timedwait(&g_bindingCond, &g_bindingMutex, &deadline) != 0)
                    break;
            }
        }
    }
    pthread_mutex_unlock(&g_bindingMutex);
}

// The same where a thread may be inside the context's lock, which keeps the
// binding until the lock is left.
static void releaseWantedBindingUnlocked(CGLContextObj context) {
    if (!__atomic_load_n(&context->release_wanted, __ATOMIC_RELAXED) &&
        !__atomic_load_n(&context->handoff_timed_out, __ATOMIC_RELAXED))
        return;
    pthread_mutex_lock(&g_bindingMutex);
    int in_lock = context->lock_depth > 0 && pthread_equal(context->lock_owner, pthread_self());
    pthread_mutex_unlock(&g_bindingMutex);
    if (!in_lock)
        releaseWantedBinding(context);
}

// Called when binding was refused because another thread holds the context.
// Returns whether a release was requested and awaited (the caller retries).
static int requestRelease(CGLContextObj context) {
    noteMultiThread(context);
    pthread_mutex_lock(&g_bindingMutex);
    // The holder gave the binding up between the refused bind and here: bind
    // again.
    if (context->binding != CGL_BINDING_BOUND) {
        pthread_mutex_unlock(&g_bindingMutex);
        return 1;
    }
    struct timespec deadline = handoffDeadline();
    unsigned start = context->release_count;
    int released;
    if (!context->binding_thread_is_main) {
        // Another thread than the main thread holds the context and the main
        // thread, for which a context is current whatever other threads do,
        // wants it back: that thread gives it up where it next locks or
        // unlocks the context.
        if (!pthread_main_np()) {
            pthread_mutex_unlock(&g_bindingMutex);
            return 0;
        }
        // A thread that did not come to hand the context over is not waited
        // for again until it does.
        if (context->handoff_timed_out) {
            pthread_mutex_unlock(&g_bindingMutex);
            return 0;
        }
        context->release_wanted = 1;
        struct timeval now;
        gettimeofday(&now, NULL);
        struct timespec short_deadline = { now.tv_sec + HANDOFF_FRAME_WAIT_SECONDS, (long) now.tv_usec * 1000 };
        while (context->release_count == start && context->release_wanted) {
            if (pthread_cond_timedwait(&g_bindingCond, &g_bindingMutex, &short_deadline) != 0)
                break;
        }
        context->release_wanted = 0;
        released = context->release_count != start;
        context->handoff_timed_out = !released;
        pthread_mutex_unlock(&g_bindingMutex);
        return released;
    }
    if (pthread_main_np()) {
        pthread_mutex_unlock(&g_bindingMutex);
        return 0;
    }
    if (!context->release_pending) {
        context->release_pending = 1;
        CGLRetainContext(context);
        CFRunLoopRef main_loop = CFRunLoopGetMain();
        performOnMainRunLoop(main_loop, context);
        CFRunLoopWakeUp(main_loop);
    }
    // (A request that another thread made is waited for in the same way.)
    while (context->release_count == start && context->release_pending) {
        if (pthread_cond_timedwait(&g_bindingCond, &g_bindingMutex, &deadline) != 0)
            break;
    }
    released = context->release_count != start;
    // No answer in time: do not leave the request pending, or no later
    // refusal could ask again.
    if (!released)
        context->release_pending = 0;
    pthread_mutex_unlock(&g_bindingMutex);
    return released;
}

// Makes context current without bringing IOSurface contents into its
// rectangle textures; used inside this framework.
static CGLError setCurrentContextEx(CGLContextObj context, int may_wait) {
    CGLContextObj previous = CGLGetCurrentContext();
    int released = releaseBeforeBind(context);
    CGLError error = bindCurrentContext(context);
    // A bind that fails because another thread holds the context asks that
    // thread to release it; the thread that got released may bind it again
    // before this one does (or be in the middle of binding it), so try again
    // a few times.
    for (int attempt = 0; may_wait && error != kCGLNoError && context != NULL && attempt < 20; attempt++) {
        pthread_mutex_lock(&g_bindingMutex);
        int held_elsewhere = context->binding == CGL_BINDING_BOUND &&
                             !pthread_equal(context->binding_thread, pthread_self());
        int multi_thread = context->multi_thread;
        pthread_mutex_unlock(&g_bindingMutex);
        if (held_elsewhere) {
            if (!requestRelease(context))
                break;
        } else if (multi_thread || attempt < 5) {
            // Another thread may be in the middle of binding the context (its
            // binding is recorded only after EGL accepted it): try again.
            usleep(1000);
        } else {
            break;
        }
        error = bindCurrentContext(context);
    }
    pthread_mutex_lock(&g_bindingMutex);
    if (error == kCGLNoError) {
        // Binding another context (or none) releases the previous one.
        if (previous != NULL && previous != context && threadHoldsBinding(previous)) {
            previous->binding = CGL_BINDING_FREE;
            previous->release_count++;
            gl_tls_bound = NULL;
            // A thread that was refused the context may be waiting for this.
            pthread_cond_broadcast(&g_bindingCond);
        }
        if (context != NULL) {
            context->binding = CGL_BINDING_BOUND;
            context->binding_thread = pthread_self();
            context->binding_thread_is_main = pthread_main_np();
            context->bind_count++;
            if (context->multi_thread) {
                applyDeferredViewport(context);
                pthread_cond_broadcast(&g_bindingCond);
            }
        }
        gl_tls_bound = context;
    } else if (context != NULL && pthread_main_np() && context->handoff_timed_out) {
        // Another thread did not hand the context over in time. As on macOS
        // it is the main thread current context nevertheless, without the
        // binding (parked): its next GL call that can get the binding does.
        if (previous != NULL && previous != context && threadHoldsBinding(previous) &&
            makeCurrent(previous, previous->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
            previous->binding = CGL_BINDING_FREE;
            previous->release_count++;
            pthread_cond_broadcast(&g_bindingCond);
        }
        pthread_setspecific(get_current_context_key(), context);
        gl_tls_bound = NULL;
        error = kCGLNoError;
        released = 0;
    }
    pthread_mutex_unlock(&g_bindingMutex);
    if (error != kCGLNoError && released)
        restoreBinding(previous);
    return error;
}

static CGLError setCurrentContext(CGLContextObj context) {
    // making the context current again is a place to hand it over
    if (context != NULL && context == CGLGetCurrentContext())
        releaseWantedBindingUnlocked(context);
    return setCurrentContextEx(context, 1);
}

static void refreshRectangleTextures(CGLContextObj context);
static void captureSurfaceImage(CGLContextObj context);
static void updateCurrentSurfaceTextures(CGLContextObj context);
static void forgetContextSurfaceTextures(CGLContextObj context);

// For a context that more than one thread uses, making it current only
// records it as this thread's current context: the host binding is taken by the
// first GL call (see gl_acquire_binding) and given up again at the outermost
// CGLUnlockContext, so that no thread keeps the binding while it does
// something else. Without this a thread that makes the context current and
// then waits (for an application lock, say) keeps the others from it.
static int setCurrentContextLazily(CGLContextObj context) {
    pthread_mutex_lock(&g_bindingMutex);
    int lazy = context->multi_thread && !threadHoldsBinding(context);
    pthread_mutex_unlock(&g_bindingMutex);
    if (!lazy || !native_egl_available())
        return 0;
    CGLContextObj previous = CGLGetCurrentContext();
    if (previous != NULL && previous != context) {
        pthread_mutex_lock(&g_bindingMutex);
        if (threadHoldsBinding(previous) &&
            makeCurrent(previous, previous->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
            previous->binding = CGL_BINDING_FREE;
            previous->release_count++;
            if (gl_tls_bound == previous)
                gl_tls_bound = NULL;
            pthread_cond_broadcast(&g_bindingCond);
        }
        pthread_mutex_unlock(&g_bindingMutex);
    }
    pthread_setspecific(get_current_context_key(), context);
    return 1;
}

CGLError CGLSetCurrentContext(CGLContextObj context) {
    // What a context that textures are made of has drawn is taken when it is left.
    CGLContextObj previous = CGLGetCurrentContext();
    if (previous != context && previous != NULL && previous->surface_image != NULL && GL_BOUND_HERE())
        captureSurfaceImage(previous);
    CGLError error = (context != NULL && !context->hidden_size_pending && setCurrentContextLazily(context)) ? kCGLNoError : setCurrentContext(context);
    // A context that becomes current is about to be used, so rectangle
    // textures specified from surfaces the CPU has written since get the
    // new contents.
    if (error == kCGLNoError && context != NULL && GL_BOUND_HERE()) {
        if (context->hidden_size_pending)
            followHiddenDrawable(context);
        refreshRectangleTextures(context);
        updateCurrentSurfaceTextures(context);
    }
    return error;
}

// The dispatch table of a context (CGL_MACRO). Each entry makes the context
// current on the calling thread when it is not, and calls the host function.
static int gli_enter(GLIContext rend) {
    CGLContextObj context = (CGLContextObj) rend;
    if (CGLGetCurrentContext() != context)
        CGLSetCurrentContext(context);
    if (GL_BOUND_HERE())
        return 1;
    return gl_acquire_binding();
}

__thread void *gl_tls_bound;

static void gli_missing(void) {}

// The host's OpenGL library (the wrapper this framework re-exports): where the
// real functions live, as the framework's own gl* exports have the same names.
// It is not the public libGL.dylib, which re-exports this framework.
static void *gl_native_handle(void) {
    static void *handle;
    if (handle == NULL)
        handle = dlopen(GL_HOST_LIBRARY, RTLD_LAZY);
    return handle;
}

static void *gles_raw_symbol(const char *name) {
    static void *gles3_handle;
    static void *gles2_handle;
    static int loaded;
    if (!loaded) {
        loaded = 1;
        if (_elfcalls != NULL) {
            gles3_handle = _elfcalls->dlopen("libGLESv3.so");
            gles2_handle = _elfcalls->dlopen("libGLESv2.so");
            if (!gles2_handle)
                gles2_handle = _elfcalls->dlopen("libGLESv2.so.2");
        }
    }
    void *sym = NULL;
    if (gles3_handle && _elfcalls)
        sym = _elfcalls->dlsym(gles3_handle, name);
    if (!sym && gles2_handle && _elfcalls)
        sym = _elfcalls->dlsym(gles2_handle, name);
    if (!sym && p_eglGetProcAddress)
        sym = (void *) p_eglGetProcAddress(name);
    return sym;
}

// Desktop GL 2.1 -> OpenGL ES 3.x compatibility shims (only used when cgl_gles_mode == 1).
static const GLubyte *gles_compat_glGetString(GLenum name) {
    static const GLubyte *(*real_glGetString)(GLenum);
    if (!real_glGetString)
        real_glGetString = gles_raw_symbol("glGetString");
    if (name == GL_VERSION)
        return (const GLubyte *) "2.1 Darling-GLES";
    if (name == GL_SHADING_LANGUAGE_VERSION)
        return (const GLubyte *) "1.20 Darling-GLES";
    if (name == GL_EXTENSIONS) {
        static char *ext_cache;
        if (!ext_cache) {
            const char *base = real_glGetString ? (const char *) real_glGetString(GL_EXTENSIONS) : "";
            if (!base) base = "";
            const char *extra = " GL_ARB_texture_non_power_of_two GL_ARB_pixel_buffer_object "
                                "GL_EXT_unpack_subimage GL_ARB_texture_rg GL_EXT_bgra";
            size_t len = strlen(base) + strlen(extra) + 1;
            ext_cache = malloc(len);
            if (ext_cache) {
                memcpy(ext_cache, base, strlen(base));
                strcpy(ext_cache + strlen(base), extra);
            }
        }
        return (const GLubyte *) (ext_cache ? ext_cache : "");
    }
    return real_glGetString ? real_glGetString(name) : NULL;
}

// Where a precision statement may go in the rest of a shader: before its first line that is neither blank, a comment
// nor a directive, as #extension has to precede every other statement; before the conditional block that line is in.
static size_t gles_precision_offset(const char *source) {
    size_t i = 0, block = 0;
    int depth = 0;
    while (source[i]) {
        if (isspace((unsigned char) source[i])) {
            i++;
            continue;
        }
        if (source[i] == '/' && source[i + 1] == '*') {
            const char *end = strstr(source + i + 2, "*/");
            if (!end)
                break;
            i = (size_t) (end + 2 - source);
            continue;
        }
        if (source[i] == '#') {
            const char *word = source + i + 1;
            while (*word == ' ' || *word == '\t')
                word++;
            if (!strncmp(word, "if", 2)) {
                if (depth++ == 0)
                    block = i;
            } else if (!strncmp(word, "endif", 5) && depth > 0) {
                depth--;
            }
        } else if (!(source[i] == '/' && source[i + 1] == '/')) {
            break;
        }
        i += strcspn(source + i, "\n");
    }
    return depth ? block : i;
}

static void gles_compat_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length) {
    static void (*real_glShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *);
    if (!real_glShaderSource)
        real_glShaderSource = gles_raw_symbol("glShaderSource");
    if (!real_glShaderSource || count <= 0 || !string)
        return;

    const GLchar **patched = calloc((size_t) count, sizeof(GLchar *));
    GLint *patched_len = calloc((size_t) count, sizeof(GLint));
    char **owned = calloc((size_t) count, sizeof(char *));
    if (!patched || !patched_len || !owned) {
        free(patched); free(patched_len); free(owned);
        real_glShaderSource(shader, count, string, length);
        return;
    }

    for (GLsizei i = 0; i < count; i++) {
        const char *src = string[i] ? string[i] : "";
        size_t slen = (length && length[i] >= 0) ? (size_t) length[i] : strlen(src);
        // a source given by its length need not end in a NUL
        char *text = strndup(src, slen);
        char *ver = text ? strstr(text, "#version ") : NULL;
        if (ver) {
            size_t ver_len = strcspn(ver, "\n");
            int vnum = atoi(ver + 9);
            const char *es = strstr(ver, " es");
            const char *replacement = NULL;
            if (es == NULL || (size_t) (es - ver) >= ver_len) {
                if (vnum > 0 && vnum <= 120)
                    replacement = "#version 100\n";
                else if (vnum >= 130 && vnum <= 460)
                    replacement = "#version 300 es\n";
            }
            if (replacement) {
                const char *precision = "\nprecision highp float;\n";
                const char *rest = ver + ver_len + (ver[ver_len] == '\n');
                size_t at = gles_precision_offset(rest);
                size_t size = strlen(text) + strlen(replacement) + strlen(precision) + 1;
                char *buf = malloc(size);
                if (buf) {
                    patched_len[i] = (GLint) snprintf(buf, size, "%.*s%s%.*s%s%s", (int) (ver - text), text,
                                                      replacement, (int) at, rest, precision, rest + at);
                    owned[i] = buf;
                    patched[i] = buf;
                    free(text);
                    continue;
                }
            }
        }
        free(text);
        patched[i] = src;
        patched_len[i] = (GLint) slen;
    }

    real_glShaderSource(shader, count, patched, patched_len);
    for (GLsizei i = 0; i < count; i++)
        free(owned[i]);
    free(owned);
    free(patched);
    free(patched_len);
}

static void gles_compat_glTexImage2D(GLenum target, GLint level, GLint internalFormat,
                                     GLsizei width, GLsizei height, GLint border,
                                     GLenum format, GLenum type, const GLvoid *pixels) {
    static void (*real_glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *);
    if (!real_glTexImage2D)
        real_glTexImage2D = gles_raw_symbol("glTexImage2D");
    if (!real_glTexImage2D)
        return;
    if (type == 0x8367 /* GL_UNSIGNED_INT_8_8_8_8_REV */)
        type = GL_UNSIGNED_BYTE;
    if (format == 0x80E1 /* GL_BGRA */) {
        if (pixels == NULL) {
            internalFormat = 0x8058; /* GL_RGBA8 */
            format = GL_RGBA;
        } else {
            internalFormat = 0x80E1; /* GL_BGRA_EXT */
        }
    } else if (internalFormat == 0x1903 /* GL_RED */ && format == 0x1903 && type == GL_UNSIGNED_BYTE) {
        internalFormat = 0x8229; /* GL_R8 */
    } else if (internalFormat == 0x8227 /* GL_RG */ && format == 0x8227 && type == GL_UNSIGNED_BYTE) {
        internalFormat = 0x822B; /* GL_RG8 */
    } else if (internalFormat == 4) {
        internalFormat = GL_RGBA;
    } else if (internalFormat == 3) {
        internalFormat = GL_RGB;
    }
    real_glTexImage2D(target, level, internalFormat, width, height, 0, format, type, pixels);
}

static void gles_compat_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,
                                        GLsizei width, GLsizei height, GLenum format, GLenum type,
                                        const GLvoid *pixels) {
    static void (*real_glTexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *);
    if (!real_glTexSubImage2D)
        real_glTexSubImage2D = gles_raw_symbol("glTexSubImage2D");
    if (!real_glTexSubImage2D)
        return;
    if (type == 0x8367 /* GL_UNSIGNED_INT_8_8_8_8_REV */)
        type = GL_UNSIGNED_BYTE;
    real_glTexSubImage2D(target, level, xoffset, yoffset, width, height, format, type, pixels);
}

static void gles_compat_glTexParameterf(GLenum target, GLenum pname, GLfloat param) {
    static void (*real_glTexParameterf)(GLenum, GLenum, GLfloat);
    if (pname == 0x8066 /* GL_TEXTURE_PRIORITY */)
        return;
    if (!real_glTexParameterf)
        real_glTexParameterf = gles_raw_symbol("glTexParameterf");
    if (real_glTexParameterf)
        real_glTexParameterf(target, pname, param);
}

static void gles_compat_glTexParameteri(GLenum target, GLenum pname, GLint param) {
    static void (*real_glTexParameteri)(GLenum, GLenum, GLint);
    if (pname == 0x8066 /* GL_TEXTURE_PRIORITY */)
        return;
    if (!real_glTexParameteri)
        real_glTexParameteri = gles_raw_symbol("glTexParameteri");
    if (real_glTexParameteri)
        real_glTexParameteri(target, pname, param);
}

static void gles_compat_glTexEnvf(GLenum target, GLenum pname, GLfloat param) {
    (void)target; (void)pname; (void)param;
}

static void gles_compat_glTexEnvi(GLenum target, GLenum pname, GLint param) {
    (void)target; (void)pname; (void)param;
}

static void gles_compat_glGetFramebufferAttachmentParameteriv(GLenum target, GLenum attachment, GLenum pname, GLint *params) {
    static void (*real_fn)(GLenum, GLenum, GLenum, GLint *);
    if (attachment == 0x0402 /* GL_BACK_LEFT */ || attachment == 0x0403 /* GL_BACK_RIGHT */) {
        if (params) *params = 8;
        return;
    }
    if (!real_fn)
        real_fn = gles_raw_symbol("glGetFramebufferAttachmentParameteriv");
    if (real_fn)
        real_fn(target, attachment, pname, params);
}

static void gles_compat_glClearDepth(GLdouble d) {
    static void (*real_fn)(GLfloat);
    if (!real_fn)
        real_fn = gles_raw_symbol("glClearDepthf");
    if (real_fn)
        real_fn((GLfloat) d);
}

static void gles_compat_glDepthRange(GLdouble n, GLdouble f) {
    static void (*real_fn)(GLfloat, GLfloat);
    if (!real_fn)
        real_fn = gles_raw_symbol("glDepthRangef");
    if (real_fn)
        real_fn((GLfloat) n, (GLfloat) f);
}

static void gles_compat_glDrawBuffer(GLenum mode) {
    (void)mode;
}

static void gles_compat_glReadBuffer(GLenum mode) {
    static void (*real_fn)(GLenum);
    if (mode == 0x0402 /* GL_BACK_LEFT */)
        mode = GL_BACK;
    if (!real_fn)
        real_fn = gles_raw_symbol("glReadBuffer");
    if (real_fn)
        real_fn(mode);
}

static void *gles_compat_symbol(const char *name) {
    if (!strcmp(name, "glGetString")) return (void *) gles_compat_glGetString;
    if (!strcmp(name, "glShaderSource")) return (void *) gles_compat_glShaderSource;
    if (!strcmp(name, "glTexImage2D")) return (void *) gles_compat_glTexImage2D;
    if (!strcmp(name, "glTexSubImage2D")) return (void *) gles_compat_glTexSubImage2D;
    if (!strcmp(name, "glTexParameterf")) return (void *) gles_compat_glTexParameterf;
    if (!strcmp(name, "glTexParameteri")) return (void *) gles_compat_glTexParameteri;
    if (!strcmp(name, "glTexEnvf")) return (void *) gles_compat_glTexEnvf;
    if (!strcmp(name, "glTexEnvi")) return (void *) gles_compat_glTexEnvi;
    if (!strcmp(name, "glGetFramebufferAttachmentParameteriv")) return (void *) gles_compat_glGetFramebufferAttachmentParameteriv;
    if (!strcmp(name, "glClearDepth")) return (void *) gles_compat_glClearDepth;
    if (!strcmp(name, "glDepthRange")) return (void *) gles_compat_glDepthRange;
    if (!strcmp(name, "glDrawBuffer")) return (void *) gles_compat_glDrawBuffer;
    if (!strcmp(name, "glReadBuffer")) return (void *) gles_compat_glReadBuffer;
    return NULL;
}

static void *gl_native_symbol(const char *name) {
    if (cgl_gles_mode) {
        void *compat = gles_compat_symbol(name);
        if (compat)
            return compat;
        return gles_raw_symbol(name);
    }
    void *handle = gl_native_handle();
    return handle != NULL ? dlsym(handle, name) : NULL;
}

// may_wait: a thread refused the context waits for the thread that holds it to
// give it up (see requestRelease); without it the refusal is final.
static int acquireBinding(int may_wait) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context == NULL)
        return 0;
    if (setCurrentContextEx(context, may_wait) != kCGLNoError)
        return 0;
    if (gl_tls_bound == NULL)
        return 0;
    // Outside CGLLockContext, on a context that other threads use, the binding
    // is only for this call.
    pthread_mutex_lock(&g_bindingMutex);
    int in_lock = context->lock_depth > 0 && pthread_equal(context->lock_owner, pthread_self());
    int transient = context->multi_thread && !in_lock;
    pthread_mutex_unlock(&g_bindingMutex);
    return transient ? 2 : 1;
}

int gl_acquire_binding(void) {
    return acquireBinding(1);
}

void gl_release_transient(void) {
    CGLContextObj context = gl_tls_bound;
    if (context == NULL)
        return;
    pthread_mutex_lock(&g_bindingMutex);
    if (threadHoldsBinding(context) &&
        makeCurrent(context, context->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
        context->binding = CGL_BINDING_PARKED;
        context->release_count++;
        gl_tls_bound = NULL;
        pthread_cond_broadcast(&g_bindingCond);
    }
    pthread_mutex_unlock(&g_bindingMutex);
}

extern const char *const gl_export_names[];

// Called by the generated trampolines (gl_trampolines.c) of the host names no
// signature is known for, with the argument registers saved. The binding is
// kept: nothing is left to run after the host function.
void *gl_trampoline_target(unsigned index) {
    if (!GL_BOUND_HERE())
        gl_acquire_binding();
    void *function = gl_trampoline_functions[index];
    if (function == NULL) {
        function = gl_native_symbol(gl_trampoline_names[index]);
        if (function == NULL)
            function = (void *) gli_missing;
        gl_trampoline_functions[index] = function;
    }
    return function;
}

void *gl_resolve_real(unsigned index) {
    void *function = gl_native_symbol(gl_export_names[index]);
    if (function == NULL)
        function = (void *) gli_missing;
    gl_real_functions[index] = function;
    return function;
}

static void *gli_host(unsigned slot);

#include "gli_thunks.inc"

_Static_assert(sizeof(GLIFunctionDispatch) == GLI_SLOT_COUNT * sizeof(void *), "one pointer per dispatch slot");

static void *gli_host_functions[975];

static void *gli_host(unsigned slot) {
    void *function = gli_host_functions[slot];
    if (function == NULL) {
        for (const char *const *name = gli_host_names[slot]; *name != NULL && function == NULL; name++)
            function = gl_native_symbol(*name);
        if (function == NULL)
            function = (void *) gli_missing;
        gli_host_functions[slot] = function;
    }
    return function;
}

static int enable_bit(CGLContextEnable pname) {
    switch (pname) {
    case kCGLCESwapRectangle: return 0;
    case kCGLCESwapLimit: return 1;
    case kCGLCERasterization: return 2;
    case kCGLCEStateValidation: return 3;
    case kCGLCESurfaceBackingSize: return 4;
    case kCGLCEDisplayListOptimization: return 5;
    case kCGLCEMPEngine: return 6;
    default: return -1;
    }
}

static CGLError set_enabled(CGLContextObj ctx, CGLContextEnable pname, int on) {
    if (ctx == NULL)
        return kCGLBadContext;
    int bit = enable_bit(pname);
    if (bit < 0)
        return kCGLBadEnumeration;
    lockContextState(ctx);
    if (on)
        ctx->enables |= 1u << bit;
    else
        ctx->enables &= ~(1u << bit);
    pthread_mutex_unlock(&ctx->lock);
    return kCGLNoError;
}

CGLError CGLEnable(CGLContextObj ctx, CGLContextEnable pname) {
    return set_enabled(ctx, pname, 1);
}

CGLError CGLDisable(CGLContextObj ctx, CGLContextEnable pname) {
    return set_enabled(ctx, pname, 0);
}

CGLError CGLIsEnabled(CGLContextObj ctx, CGLContextEnable pname, GLint *enable) {
    if (enable == NULL)
        return kCGLBadAddress;
    *enable = 0;
    if (ctx == NULL)
        return kCGLBadContext;
    int bit = enable_bit(pname);
    if (bit < 0)
        return kCGLBadEnumeration;
    lockContextState(ctx);
    *enable = (ctx->enables >> bit) & 1;
    pthread_mutex_unlock(&ctx->lock);
    return kCGLNoError;
}

const char *CGLErrorString(CGLError error) {
    switch (error) {
    case kCGLNoError: return "no error";
    case kCGLBadAttribute: return "invalid pixel format attribute";
    case kCGLBadProperty: return "invalid renderer property";
    case kCGLBadPixelFormat: return "invalid pixel format";
    case kCGLBadRendererInfo: return "invalid renderer info";
    case kCGLBadContext: return "invalid context";
    case kCGLBadDrawable: return "invalid drawable";
    case kCGLBadDisplay: return "invalid display";
    case kCGLBadState: return "invalid context state";
    case kCGLBadValue: return "invalid numerical value";
    case kCGLBadMatch: return "invalid share context";
    case kCGLBadEnumeration: return "invalid enumerant";
    case kCGLBadOffScreen: return "invalid offscreen drawable";
    case kCGLBadFullScreen: return "invalid fullscreen drawable";
    case kCGLBadWindow: return "invalid window";
    case kCGLBadAddress: return "invalid pointer";
    case kCGLBadCodeModule: return "invalid code module";
    case kCGLBadAlloc: return "memory allocation failure";
    case kCGLBadConnection: return "invalid CoreGraphics connection";
    default: return "No such error code.";
    }
}

// A context always uses virtual screen 0, the only one there is.
CGLError CGLGetVirtualScreen(CGLContextObj context, GLint *screen) {
    if (!screen)
        return kCGLBadAddress;
    // the screen is -1 when the function fails
    *screen = -1;
    if (!context)
        return kCGLBadContext;
    *screen = 0;
    return kCGLNoError;
}

CGLError CGLSetVirtualScreen(CGLContextObj context, GLint screen) {
    if (!context)
        return kCGLBadContext;
    return screen == 0 ? kCGLNoError : kCGLBadValue;
}

// Releases the surface and window of a fullscreen drawable that was taken out
// of a context (see CGLClearDrawable and CGLSetFullScreenOnDisplay).
static void destroyFullScreen(CGLContextObj ctx, CGSConnectionID connection, CGSWindowID window,
                              EGLSurface surface) {
    if (surface != EGL_NO_SURFACE)
        p_eglDestroySurface(ctx->egl_display, surface);
    if (window != 0)
        CGSReleaseWindow(connection, window);
}

// The display a fullscreen context covers: the one named by the display mask,
// or the main display when the pixel format has no mask.
static CGDirectDisplayID fullScreenDisplay(CGLContextObj ctx, int use_format_mask, GLuint mask) {
    if (use_format_mask) {
        GLint format_mask = 0;
        if (CGLDescribePixelFormat(ctx->pixel_format, 0, kCGLPFADisplayMask, &format_mask) != kCGLNoError)
            return CGMainDisplayID();
        mask = (GLuint) format_mask;
        // A pixel format without a display mask attribute describes none.
        if (mask == 0)
            return CGMainDisplayID();
    }
    return CGOpenGLDisplayMaskToDisplayID(mask);
}

static CGLError setFullScreen(CGLContextObj ctx, int use_format_mask, GLuint mask) {
    if (!ctx)
        return kCGLBadContext;

    // Only a context whose pixel format asked for kCGLPFAFullScreen can be
    // given a fullscreen drawable.
    GLint wanted = 0;
    if (!ctx->pixel_format ||
        CGLDescribePixelFormat(ctx->pixel_format, 0, kCGLPFAFullScreen, &wanted) != kCGLNoError ||
        !wanted)
        return kCGLBadFullScreen;

    if (!use_format_mask && mask == 0)
        return kCGLBadDisplay;
    CGDirectDisplayID display = fullScreenDisplay(ctx, use_format_mask, mask);
    if (display == kCGNullDirectDisplay)
        return kCGLBadDisplay;

    CGSConnectionID cid = CGSMainConnectionID();
    if (!getCGLDisplay(cid))
        return kCGLBadConnection;

    // A window of the display's size above everything else, which leaves the
    // application's own windows to receive the input; the context draws into it.
    CGSWindowID window = 0;
    void *drawable = NULL;
    if (_CGSCreateDisplayOverlayWindow(cid, CGDisplayBounds(display), &window, &drawable) != kCGErrorSuccess)
        return kCGLBadWindow;
    EGLSurface surface = createWindowSurface(ctx->egl_display, ctx->egl_config, (EGLNativeWindowType) drawable,
                                             presentsOpaque(ctx->egl_display, ctx->egl_config, ctx->surface_opacity));
    if (surface == EGL_NO_SURFACE) {
        CGSReleaseWindow(cid, window);
        return kCGLBadState;
    }

    lockContextState(ctx);
    CGSConnectionID old_connection = ctx->fullscreen_connection;
    CGSWindowID old_window = ctx->fullscreen_window;
    EGLSurface old_surface = ctx->fullscreen_surface;
    EGLSurface old_fallback = ctx->fallback_pbuffer;
    struct alternate_drawables replaced;
    takeAlternateDrawables(ctx, &replaced);
    ctx->fullscreen_connection = cid;
    ctx->fullscreen_window = window;
    ctx->fullscreen_surface = surface;
    ctx->fallback_pbuffer = EGL_NO_SURFACE;
    atomic_store_explicit(&ctx->egl_surface, surface, memory_order_release);
    int is_current = (CGLGetCurrentContext() == ctx);
    pthread_mutex_unlock(&ctx->lock);

    // A context that is current draws into the new surface from now on.
    if (is_current)
        setCurrentContext(ctx);
    if (old_fallback != EGL_NO_SURFACE)
        p_eglDestroySurface(ctx->egl_display, old_fallback);
    destroyFullScreen(ctx, old_connection, old_window, old_surface);
    releaseAlternateDrawables(ctx, &replaced);
    return kCGLNoError;
}

CGLError _CGLSetFullScreenOnDisplay(CGLContextObj ctx, GLuint display_mask) {
    return setFullScreen(ctx, 0, display_mask);
}

#ifndef __ppc__ // not API of Mac OS X 10.4 and 10.5, which the ppc slice has
CGLError CGLSetFullScreenOnDisplay(CGLContextObj ctx, GLuint display_mask) {
    return _CGLSetFullScreenOnDisplay(ctx, display_mask);
}
#endif

CGLError CGLSetFullScreen(CGLContextObj ctx) {
    return setFullScreen(ctx, 1, 0);
}

// An off-screen drawable holds 32 bit pixels (see readBackOffScreen): the reference lets a pixel format for one
// consider only renderers whose buffer depth is exactly the depth asked for, and there is no renderer here with
// another. A color size of 32, or of 24, which is the 8 bit channels of the 32 bit pixels (kCGLRGB888Bit), and none
// at all, which means the depth of the screen, are therefore met; any other size has no pixel format, instead of
// a pixel format whose pixels are of another size than the client sized the buffer for.
static int attributes_have(const CGLPixelFormatAttribute *attrs, CGLPixelFormatAttribute wanted, GLint *value) {
    for (int i = 0; attrs[i] != 0; i++) {
        int has_argument = attribute_has_argument(attrs[i]);
        if (attrs[i] == wanted) {
            if (value)
                *value = has_argument ? (GLint) attrs[i + 1] : 1;
            return 1;
        }
        if (has_argument)
            i++;
    }
    return 0;
}

static int offscreen_depth_available(const CGLPixelFormatAttribute *attrs) {
    GLint size = 0;
    if (!attributes_have(attrs, kCGLPFAOffScreen, NULL) || !attributes_have(attrs, kCGLPFAColorSize, &size))
        return 1;
    return size == 0 || size == 24 || size == 32;
}

CGLError CGLChoosePixelFormat(
    const CGLPixelFormatAttribute *attrs,
    CGLPixelFormatObj *result,
    GLint *number_of_screens
) {
    if (!attrs) {
        return kCGLBadAttribute;
    }
    if (!result) {
        return kCGLBadAddress;
    }
    // no pixel format satisfies the attributes: none is made, and no virtual screen is counted
    if (!offscreen_depth_available(attrs)) {
        *result = NULL;
        if (number_of_screens) {
            *number_of_screens = 0;
        }
        return kCGLNoError;
    }

    // A fullscreen pixel format needs the display of the window-system connection.
    for (int i = 0; attrs[i] != 0; i++) {
        if (attrs[i] == kCGLPFAFullScreen) {
            register_connection_display();
            break;
        }
        if (attribute_has_argument(attrs[i]))
            i++;
    }

    CGLPixelFormatObj format = malloc(sizeof(struct _CGLPixelFormatObj));
    if (!format) {
        return kCGLBadAlloc;
    }

    int count = attributes_count(attrs);

    pthread_mutex_lock(&registration_lock);
    format->egl_display = display;
    format->egl_config = config;
    format->swap_interval = default_swap_interval;
    format->paced = default_paced;
    pthread_mutex_unlock(&registration_lock);
    format->retain_count = 1;
    format->attributes = malloc(sizeof(CGLPixelFormatAttribute) * (count + 1));
    if (!format->attributes) {
        free(format);
        return kCGLBadAlloc;
    }
    for (int i = 0; i <= count; i++) {
        format->attributes[i] = attrs[i];
    }

    *result = format;
    if (number_of_screens) {
        *number_of_screens = 1;
    }

    return kCGLNoError;
}

CGLError CGLClearDrawable(CGLContextObj ctx)
{
    if (!ctx)
        return kCGLBadContext;

    lockContextState(ctx);
    EGLSurface old_fallback = ctx->fallback_pbuffer;
    ctx->fallback_pbuffer = EGL_NO_SURFACE;
    struct alternate_drawables replaced;
    takeAlternateDrawables(ctx, &replaced);
    int had_alternate = replaced.pbuffer != NULL || replaced.offscreen_surface != EGL_NO_SURFACE;
    CGSConnectionID fullscreen_connection = ctx->fullscreen_connection;
    CGSWindowID fullscreen_window = ctx->fullscreen_window;
    EGLSurface fullscreen_surface = ctx->fullscreen_surface;
    ctx->fullscreen_connection = 0;
    ctx->fullscreen_window = 0;
    ctx->fullscreen_surface = EGL_NO_SURFACE;
    atomic_store_explicit(&ctx->egl_surface, (EGLSurface)EGL_NO_SURFACE, memory_order_release);
    int is_current = (CGLGetCurrentContext() == ctx);
    pthread_mutex_unlock(&ctx->lock);
    // Whether this thread holds the context: only then is the surface detached
    // from the EGL binding here. A context that is current but not held is
    // bound without it the next time (see bindCurrentContext).
    pthread_mutex_lock(&g_bindingMutex);
    int held = is_current && threadHoldsBinding(ctx);
    pthread_mutex_unlock(&g_bindingMutex);

    /* egl_display and egl_context are immutable after CGLCreateContext */
    if (ctx->egl_display != EGL_NO_DISPLAY) {
        if (old_fallback != EGL_NO_SURFACE) {
            p_eglDestroySurface(ctx->egl_display, old_fallback);
        }
        if (held) {
            // Disassociate any surface from the current thread's EGL context
            makeCurrent(ctx, ctx->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx->egl_context);
        }
        // Leaving fullscreen: the surface is unbound now, so it can go together with its window.
        destroyFullScreen(ctx, fullscreen_connection, fullscreen_window, fullscreen_surface);
        releaseAlternateDrawables(ctx, &replaced);
        // A current context that was drawing fullscreen, or into a pixel buffer or an off-screen buffer, stays
        // usable: it gets the small pbuffer a context without a drawable draws into, so that its drawing calls do
        // not fail with an incomplete framebuffer.
        if (is_current && (fullscreen_surface != EGL_NO_SURFACE || had_alternate)) {
            const EGLint pbufferAttribs[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
            EGLSurface pbuf = p_eglCreatePbufferSurface(ctx->egl_display, ctx->egl_config, pbufferAttribs);
            if (pbuf != EGL_NO_SURFACE
                && (!held || makeCurrent(ctx, ctx->egl_display, pbuf, pbuf, ctx->egl_context))) {
                lockContextState(ctx);
                ctx->fallback_pbuffer = pbuf;
                atomic_store_explicit(&ctx->egl_surface, pbuf, memory_order_release);
                pthread_mutex_unlock(&ctx->lock);
            } else if (pbuf != EGL_NO_SURFACE) {
                p_eglDestroySurface(ctx->egl_display, pbuf);
            }
        }
    }

    return kCGLNoError;
}

CGLError CGLUpdateContext(CGLContextObj ctx)
{
    if (ctx != NULL)
        followHiddenDrawable(ctx);
    return kCGLNoError;
}

CGLError CGLDescribePixelFormat(
    CGLPixelFormatObj format,
    GLint sreen_num,
    CGLPixelFormatAttribute attr,
    GLint *value
) {
    if (!format || !format->attributes) {
        return kCGLBadPixelFormat;
    }
    if (!value) {
        return kCGLBadAddress;
    }
    // Every pixel format has a single virtual screen, number 0.
    if (sreen_num != 0) {
        return kCGLBadValue;
    }
    if (attr == kCGLPFAVirtualScreenCount) {
        *value = 1;
        return kCGLNoError;
    }
    // QUIRK: the color and alpha sizes of a pixel format are those of the 32 bit pixels every drawable here has, 8 bits
    // in each of the four channels, however they were asked for: an empty attribute list, a color size of 16, 24 or 32 and
    // an alpha size of 0 or 8 all report a color size of 32 and an alpha size of 8, and a context made from the format has
    // a destination alpha. Not documented.
    // Evidence: black-box observation on macOS 10.14.4 and 26.7.3 (tier 2): window, off-screen and pixel buffer formats
    // made from those lists, described through CGL and NSOpenGLPixelFormat, with GL_ALPHA_BITS of 8 in the context.
    // The sizes of a floating point color format are not covered and are left as they were requested.
    // Test: tests/appkit-opengl-default-pixel-format.m and tests/cgl-window-pixel-format-values.c (darling-cocotron)
    if ((attr == kCGLPFAColorSize || attr == kCGLPFAAlphaSize)
        && !attributes_have(format->attributes, kCGLPFAColorFloat, NULL)) {
        *value = attr == kCGLPFAColorSize ? 32 : 8;
        return kCGLNoError;
    }

    for (int i = 0; format->attributes[i] != 0; i++) {
        int has_arg = attribute_has_argument(format->attributes[i]);

        if (format->attributes[i] == attr) {
            if (has_arg) {
                *value = format->attributes[i + 1];
            } else {
                *value = 1;
            }
            return kCGLNoError;
        }

        if (has_arg) {
            i++;
        }
    }

    *value = 0;
    return kCGLNoError;
}

CGLPixelFormatObj CGLRetainPixelFormat(CGLPixelFormatObj format) {
    if (format == NULL) {
        return NULL;
    }

    __sync_fetch_and_add(&format->retain_count, 1);
    return format;
}

void CGLReleasePixelFormat(CGLPixelFormatObj format) {
    if (format == NULL) {
        return;
    }

    if (__sync_sub_and_fetch(&format->retain_count, 1) == 0) {
        free(format->attributes);
        free(format);
    }
}

CGLError CGLDestroyPixelFormat(CGLPixelFormatObj pixelFormat) {
    CGLReleasePixelFormat(pixelFormat);
    return kCGLNoError;
}

GLuint CGLGetPixelFormatRetainCount(CGLPixelFormatObj pixelFormat) {
    return pixelFormat->retain_count;
}

static void ensure_host_gl(void);

static CGLError createContext(CGLPixelFormatObj pixelFormat, CGLContextObj share,
                              const struct _CGLWindow *window, CGLContextObj *resultp) {

    if (resultp == NULL)
        return kCGLBadAddress;
    *resultp = NULL;
    if (!native_egl_available())
        return kCGLBadConnection;

    pthread_mutex_lock(&registration_lock);
    EGLDisplay owner = share ? share->egl_display : (pixelFormat ? pixelFormat->egl_display : display);
    EGLConfig owner_config = share ? share->egl_config : (pixelFormat ? pixelFormat->egl_config : config);
    int interval = share ? share->swap_interval : (pixelFormat ? pixelFormat->swap_interval : default_swap_interval);
    int paced = share ? share->paced : (pixelFormat ? pixelFormat->paced : default_paced);
    pthread_mutex_unlock(&registration_lock);
    if (window) {
        owner = window->display;
        owner_config = window->config;
    }
    if (owner == EGL_NO_DISPLAY) {
        GLint fullscreen = 0;
        int needs_windows = pixelFormat
            && CGLDescribePixelFormat(pixelFormat, 0, kCGLPFAFullScreen, &fullscreen) == kCGLNoError && fullscreen;
        owner = get_default_display(&owner_config, needs_windows);
        if (owner == EGL_NO_DISPLAY)
            return kCGLBadConnection;
    }
    if (!p_eglBindAPI(cgl_egl_api()))
        return kCGLBadState;
    // A NULL share context means no sharing of object state.
    EGLContext egl_share = share ? share->egl_context : EGL_NO_CONTEXT;
    EGLint context_attribs[16] = { EGL_NONE };
    int attr_idx = 0;
    GLint profile = 0;
    if (cgl_gles_mode) {
        context_attribs[attr_idx++] = EGL_CONTEXT_CLIENT_VERSION;
        context_attribs[attr_idx++] = 3;
    } else if (pixelFormat && CGLDescribePixelFormat(pixelFormat, 0, kCGLPFAOpenGLProfile, &profile) == kCGLNoError) {
        if (profile == kCGLOGLPVersion_3_2_Core || profile == kCGLOGLPVersion_GL4_Core) {
            // A 3.2 core request gets a 4.1 context too, as it does on macOS (see makeProfileStrings()); not every
            // driver gives a later version than the one asked for.
            context_attribs[attr_idx++] = EGL_CONTEXT_MAJOR_VERSION;
            context_attribs[attr_idx++] = 4;
            context_attribs[attr_idx++] = EGL_CONTEXT_MINOR_VERSION;
            context_attribs[attr_idx++] = 1;
            context_attribs[attr_idx++] = EGL_CONTEXT_OPENGL_PROFILE_MASK;
            context_attribs[attr_idx++] = EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT;
        } else if (profile != 0 && profile != kCGLOGLPVersion_Legacy) {
            return kCGLBadValue;
        }
        /* Note: kCGLOGLPVersion_Legacy (0x1000) passes NULL attributes to request a compatibility context */
    }
    context_attribs[attr_idx] = EGL_NONE;
    // A core profile request is not downgraded to a compatibility context,
    // and a share context the new one cannot share with is an error.
    EGLContext egl_context = p_eglCreateContext(owner, contextsNeedNoConfig(owner) ? EGL_NO_CONFIG_KHR : owner_config,
                                                egl_share, attr_idx > 0 ? context_attribs : NULL);
    // a host without OpenGL 4.1 still serves a 3.2 core request
    if (egl_context == EGL_NO_CONTEXT && profile == kCGLOGLPVersion_3_2_Core) {
        context_attribs[1] = 3;
        context_attribs[3] = 2;
        egl_context = p_eglCreateContext(owner, contextsNeedNoConfig(owner) ? EGL_NO_CONFIG_KHR : owner_config,
                                         egl_share, context_attribs);
    }
    if (egl_context == EGL_NO_CONTEXT && cgl_gles_mode) {
        EGLint es2_attribs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
        egl_context = p_eglCreateContext(owner, owner_config, egl_share, es2_attribs);
    }
    if (egl_context == EGL_NO_CONTEXT) {
        return egl_share != EGL_NO_CONTEXT ? kCGLBadMatch : kCGLBadContext;
    }

    CGLContextObj context = malloc(sizeof(struct _CGLContextObject));

    if (context == NULL) {
        p_eglDestroyContext(owner, egl_context);
        return kCGLBadAlloc;
    }

    context->vertex_group = vertex_group_retain(share ? share->vertex_group : NULL);
    if (!context->vertex_group) {
        free(context);
        p_eglDestroyContext(owner, egl_context);
        return kCGLBadAlloc;
    }
    context->vertex_state = NULL;
    context->default_element = (struct vertex_element) { NULL, GL_UNSIGNED_INT, GL_FALSE };
    context->in_begin = 0;
    context->apple_fences = NULL;
    context->next_fence = 1;
    context->fence_backend = 0;
    context->format_3dc = -1;
    context->compressed_pixel_storage = 0;
    context->compressed_pixel_buffers = 0;
    context->map_buffer_range = 0;
    ensure_host_gl();
    context->rend = (GLIContext) context;
    memcpy(&context->disp, gli_template, sizeof(context->disp));
    context->priv = NULL;
    context->stak = NULL;
    context->retain_count = 1;
    pthread_mutexattr_t lock_attr;
    pthread_mutexattr_init(&lock_attr);
    pthread_mutexattr_settype(&lock_attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&(context->lock), &lock_attr);
    pthread_mutexattr_destroy(&lock_attr);
    context->egl_display = owner;
    context->egl_config = owner_config;
    context->egl_context = egl_context;
    atomic_init(&context->egl_surface, (EGLSurface)EGL_NO_SURFACE);
    context->fallback_pbuffer = EGL_NO_SURFACE;
    context->fullscreen_connection = 0;
    context->fullscreen_window = 0;
    context->fullscreen_surface = EGL_NO_SURFACE;
    context->set_surface = EGL_NO_SURFACE;
    context->pbuffer = NULL;
    context->pbuffer_surface = EGL_NO_SURFACE;
    context->pbuffer_face = 0;
    context->pbuffer_level = 0;
    context->pbuffer_screen = 0;
    context->offscreen_surface = EGL_NO_SURFACE;
    context->offscreen_width = context->offscreen_height = 0;
    context->offscreen_rowbytes = 0;
    context->offscreen_base = NULL;
    context->offscreen_scratch = NULL;
    context->swap_interval = interval;
    context->surface_opacity = 1;
    context->backing_size[0] = context->backing_size[1] = 0;
    context->paced = paced;
    context->pacer.period_ns = cgl_period_ns_from_millihertz(0);
    context->pacer.last_ns = 0;
    context->pixel_format = pixelFormat ? CGLRetainPixelFormat(pixelFormat) : NULL;
    context->single_buffered = !cgl_gles_mode && pixelFormat &&
        !attributes_have(pixelFormat->attributes, kCGLPFADoubleBuffer, NULL);
    context->front_dirty = 0;
    context->back_undefined = 0;
    context->draw_framebuffer = 0;
    context->drawable_hidden = 0;
    context->hidden_size_pending = 0;
    memset(&context->kept, 0, sizeof(context->kept));
    context->combine3 = NULL;
    context->combine3_known = 0;
    if (context->single_buffered)
        atomic_fetch_or_explicit(&gl_note_draws, GL_NOTE_WINDOWS, memory_order_relaxed);
    context->profile = profile == kCGLOGLPVersion_Legacy ? 0 : profile;
    pthread_mutex_init(&context->profile_lock, NULL);
    pthread_mutex_init(&context->make_current_lock, NULL);
    context->profile_strings = NULL;
    context->enables = 0;
    context->binding = CGL_BINDING_FREE;
    context->multi_thread = 0;
    context->release_pending = 0;
    context->release_wanted = 0;
    context->handoff_timed_out = 0;
    context->bind_count = 0;
    context->viewport_deferred = 0;
    context->binding_thread_is_main = 0;
    context->lock_depth = 0;
    atomic_init(&context->dmabuf_import, 0);
    context->gpu_copy = 0;
    context->software_renderer = 0;
    context->copy_framebuffers[0] = context->copy_framebuffers[1] = 0;
    static _Atomic uint64_t lastShareGroup;
    context->share_group = share ? share->share_group : atomic_fetch_add(&lastShareGroup, 1) + 1;
    context->max_color_attachments = 0;
    context->surface_image = NULL;
    context->apple_pixel_store = (struct apple_pixel_store) { { 0, 0 }, 0 };
    context->client_attrib_depth = 0;
    context->surface_stale = 1;
    context->surface_copy = 0;  // not known yet

    pthread_mutex_lock(&g_activeContextsMutex);
    context->prev_active = NULL;
    context->next_active = g_activeContexts;
    if (g_activeContexts != NULL) {
        g_activeContexts->prev_active = context;
    }
    g_activeContexts = context;
    pthread_mutex_unlock(&g_activeContextsMutex);

    *resultp = context;

    return kCGLNoError;
}

CGLError CGLCreateContext(CGLPixelFormatObj pixelFormat, CGLContextObj share, CGLContextObj *resultp) {
    return createContext(pixelFormat, share, NULL, resultp);
}

CGLError CGLCreateContextForWindow(CGLWindowRef window, CGLContextObj *resultp) {
    if (resultp)
        *resultp = NULL;
    if (!window)
        return kCGLBadDrawable;
    return createContext(NULL, NULL, window, resultp);
}

CGLContextObj CGLRetainContext(CGLContextObj context) {
    if (context == NULL) {
        return NULL;
    }

    __sync_fetch_and_add(&context->retain_count, 1);
    return context;
}

static void forgetSurfaceBindings(CGLContextObj context);
static void finishUnflushedBindings(CGLContextObj context, GLuint texture);
static void freeProfileStrings(struct cgl_profile_strings *strings);
static void deleteKept(CGLContextObj context);
static void deleteAppleFences(CGLContextObj context);
static void forgetAppleBufferParameters(uint64_t group, GLsizei n, const GLuint *names);

enum { VERTEX_STATE_USED = 1, BUFFER_PARAMETERS_USED = 2 };
static _Atomic unsigned g_bufferStateUsed;

static CGLError release_context(CGLContextObj context) {
    if (context == NULL) {
        return kCGLBadContext;
    }

    if (__atomic_load_n(&context->retain_count, __ATOMIC_ACQUIRE) == 1) {
        deleteAppleFences(context);
        deleteKept(context);
    }

    // Do not free a context while EGL/TLS still identify it as current.
    // A failed unbind leaves ownership with the caller for a later retry.
    if (__atomic_load_n(&context->retain_count, __ATOMIC_ACQUIRE) == 1 && CGLGetCurrentContext() == context) {
        // Needs a current context, which forgetSurfaceBindings no longer has after the unbind.
        finishUnflushedBindings(context, 0);
        if (context->combine3 != NULL)
            combine3_delete_programs(context->combine3);
        CGLError error = CGLSetCurrentContext(NULL);
        if (error != kCGLNoError) {
            return error;
        }
    }

    if (__sync_sub_and_fetch(&context->retain_count, 1) != 0) {
        return kCGLNoError;
    }

    forgetSurfaceBindings(context);

    pthread_mutex_lock(&g_activeContextsMutex);
    if (context->prev_active != NULL) {
        context->prev_active->next_active = context->next_active;
    } else if (g_activeContexts == context) {
        g_activeContexts = context->next_active;
    }
    if (context->next_active != NULL) {
        context->next_active->prev_active = context->prev_active;
    }
    context->prev_active = NULL;
    context->next_active = NULL;
    if (atomic_load_explicit(&g_bufferStateUsed, memory_order_relaxed) & BUFFER_PARAMETERS_USED) {
        CGLContextObj shared = g_activeContexts;
        while (shared && shared->share_group != context->share_group)
            shared = shared->next_active;
        if (!shared)
            forgetAppleBufferParameters(context->share_group, 0, NULL);
    }
    pthread_mutex_unlock(&g_activeContextsMutex);
    forgetContextSurfaceTextures(context);

    if (CGLGetCurrentContext() == context) {
        CGLSetCurrentContext(NULL);
    }

    if (context->fallback_pbuffer != EGL_NO_SURFACE) {
        p_eglDestroySurface(context->egl_display, context->fallback_pbuffer);
        context->fallback_pbuffer = EGL_NO_SURFACE;
    }
    destroyFullScreen(context, context->fullscreen_connection, context->fullscreen_window,
                      context->fullscreen_surface);
    struct alternate_drawables alternates;
    takeAlternateDrawables(context, &alternates);
    releaseAlternateDrawables(context, &alternates);

    pthread_mutex_destroy(&(context->lock));

    if (context->pixel_format != NULL)
        CGLReleasePixelFormat(context->pixel_format);
    vertex_state_destroy(context->vertex_state);
    vertex_group_release(context->vertex_group);
    free(context->combine3);
    freeProfileStrings(context->profile_strings);
    pthread_mutex_destroy(&context->profile_lock);
    pthread_mutex_destroy(&context->make_current_lock);

    p_eglDestroyContext(context->egl_display, context->egl_context);

    free(context);
    return kCGLNoError;
}

void CGLReleaseContext(CGLContextObj context) {
    (void)release_context(context);
}

CGL_EXPORT CGLPixelFormatObj CGLGetPixelFormat(CGLContextObj context) {
    if (context == NULL)
        return NULL;
    return context->pixel_format;
}

GLuint CGLGetContextRetainCount(CGLContextObj context) {
    if (context == NULL) {
        return 0;
    }

    return context->retain_count;
}

CGLError CGLDestroyContext(CGLContextObj context) {
    return release_context(context);
}

CGLError CGLLockContext(CGLContextObj context) {
    if (context == NULL) {
        return kCGLBadContext;
    }
    answerPendingRelease(context);
    if (!pthread_main_np()) {
        pthread_mutex_lock(&g_bindingMutex);
        int nested = context->lock_depth > 0 && pthread_equal(context->lock_owner, pthread_self());
        pthread_mutex_unlock(&g_bindingMutex);
        if (!nested)
            releaseWantedBinding(context);
        // A second thread uses a context the main thread has bound.
        pthread_mutex_lock(&g_bindingMutex);
        int main_bound = context->binding_thread_is_main && context->binding != CGL_BINDING_FREE;
        pthread_mutex_unlock(&g_bindingMutex);
        if (main_bound)
            noteMultiThread(context);
    }
    lockContextState(context);
    if (context->lock_depth++ == 0) {
        pthread_mutex_lock(&g_bindingMutex);
        context->lock_owner = pthread_self();
        pthread_mutex_unlock(&g_bindingMutex);
    }
    // The binding that was handed to another thread or parked is not taken
    // back here: the first GL call of this thread on the context does that (see
    // gl_acquire_binding), so a thread that only locks the context never waits
    // for the thread that holds the binding.
    // Locking the current context precedes drawing with it, so rectangle
    // textures specified from surfaces the CPU has written since get the
    // new contents.
    if (CGLGetCurrentContext() == context)
        refreshRectangleTextures(context);
    return kCGLNoError;
}

CGLError CGLUnlockContext(CGLContextObj context) {
    if (context == NULL) {
        return kCGLBadContext;
    }
    if (context->lock_depth > 0 && --context->lock_depth == 0) {
        pthread_mutex_lock(&g_bindingMutex);
        context->lock_owner = (pthread_t) 0;
        pthread_mutex_unlock(&g_bindingMutex);
        releaseWantedBinding(context);
        // A thread's use of a context other threads use ends with the outermost
        // unlock: park the binding now (it also answers a request
        // that arrived while the lock was held, see releaseRequestedBinding).
        // macOS leaves a context that several threads use unsafe to touch
        // without the lock, and a thread that wants the context while the
        // main thread is blocked outside this framework (on an application
        // lock, say) would otherwise wait for a binding nobody gives up.
        parkMultiThreadBinding(context);
    }
    pthread_mutex_unlock(&(context->lock));
    return kCGLNoError;
}

static int isBufferSurface(CGLContextObj context, EGLSurface surface);
static int windowedDrawableSize(CGLContextObj context, EGLint *width, EGLint *height);
static void presentSingleBuffered(CGLContextObj context);
static void readBackOffScreen(CGLContextObj context);
static void readBackCurrentOffScreen(void);

static void flushCurrent(void);
static void finishCurrent(void);
static void releaseWantedBindingUnlocked(CGLContextObj context);

// A program that draws from a timer and again from an update notification of AppKit's flushes twice a frame, and
// pacing every flush to the refresh rate would halve the rate of its timer. AppKit marks the thread while it updates the
// windows, which it does at most once a frame: a flush made then neither waits nor takes the refresh period from the
// other flushes. All others are paced, so timers faster than the display and plain flush loops stay at the refresh
// rate. This is our own design for the software swap interval, not macOS behaviour: black-box, macOS 26.7.3 never
// blocks in CGLFlushDrawable at interval 1, and 10.14.4 blocks from the fifth back to back flush on.
static __thread int t_unpacedFlushes;

void _CGLBeginUnpacedFlushes(void) {
    t_unpacedFlushes++;
}

void _CGLEndUnpacedFlushes(void) {
    t_unpacedFlushes--;
}

GLint _CGLGetBackBufferAge(CGLContextObj context, GLint *width, GLint *height) {
    *width = *height = 0;
    if (context == NULL || context->single_buffered)
        return 0;
    pthread_mutex_lock(&g_bindingMutex);
    int bound_here = threadHoldsBinding(context);
    pthread_mutex_unlock(&g_bindingMutex);
    EGLint age = 0;
    // The age comes first: asking for it is what takes the buffer that the next frame is drawn in.
    if (bound_here && extensionListHas(p_eglQueryString(context->egl_display, EGL_EXTENSIONS), "EGL_EXT_buffer_age")) {
        EGLSurface surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
        if (surface == EGL_NO_SURFACE || !p_eglQuerySurface(context->egl_display, surface, EGL_BUFFER_AGE_EXT, &age))
            age = 0;
    }
    return windowedDrawableSize(context, width, height) && age > 0 ? age : 0;
}

static CGLError flushDrawable(CGLContextObj context, const GLint *damage) {
    EGLSurface surf = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    if (surf == EGL_NO_SURFACE) {
        flushCurrent();
        return kCGLNoError;
    }
    // Swapping needs the context bound on this thread; a thread without it
    // (for instance one that was refused the context, see the thread
    // hand-off notes at setCurrentContext) must not reach the driver.
    pthread_mutex_lock(&g_bindingMutex);
    int bound_here = threadHoldsBinding(context);
    pthread_mutex_unlock(&g_bindingMutex);
    if (!bound_here)
        return kCGLBadContext;
    finishCurrent();
    // Re-check after glFinish() in case CGLDestroyWindow cleared the surface concurrently
    EGLSurface surf_after = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    if (surf_after == EGL_NO_SURFACE || surf_after != surf) {
        return kCGLNoError;
    }
    // A pixel buffer or an off-screen buffer is not shown anywhere: flushing it only finishes the rendering (which
    // also copies the off-screen buffer's contents to the client's memory, see override_glFinish).
    if (isBufferSurface(context, surf))
        return kCGLNoError;
    // flushing a single-buffered context is glFlush()
    if (context->single_buffered) {
        presentSingleBuffered(context);
        return kCGLNoError;
    }
    if (context->paced && t_unpacedFlushes == 0)
        cgl_swap_pace(&context->pacer, context->swap_interval);
    postWindowWillFirstSwap(surf);
    // Where EGL paces the swaps itself, a flush that is not to be paced has to turn that off for its own swap.
    int unpaced = !context->paced && context->swap_interval > 0 && t_unpacedFlushes != 0;
    if (unpaced)
        p_eglSwapInterval(context->egl_display, 0);
    EGLBoolean ok = swapWindowSurface(context->egl_display, surf, damage);
    if (unpaced)
        p_eglSwapInterval(context->egl_display, context->swap_interval);
    if (ok) {
        context->back_undefined = 1;
        postWindowDidSwap(surf);
    }
    return ok ? kCGLNoError : kCGLBadDrawable;
}

CGLError CGLFlushDrawable(CGLContextObj context) {
    return _CGLFlushDrawableWithDamage(context, NULL);
}

CGLError _CGLFlushDrawableWithDamage(CGLContextObj context, const GLint *damage) {
    if (context == NULL) {
        return kCGLBadContext;
    }
    // Another thread may hold the host binding of the context that is current
    // here, or the thread's own was parked or given up: get it (see
    // gl_acquire_binding), and give a binding taken for this call up again.
    int acquired = 1;
    if (!GL_BOUND_HERE() && CGLGetCurrentContext() == context)
        acquired = gl_acquire_binding();
    CGLError error = flushDrawable(context, damage);
    if (CGLGetCurrentContext() == context)
        releaseWantedBindingUnlocked(context);
    if (acquired == 2)
        gl_release_transient();
    return error;
}

// GL_APPLE_flush_render: swaps the drawable of the current context, like
// CGLFlushDrawable on it. The function has no result, and with no current
// context there is nothing to swap.
void glSwapAPPLE(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context != NULL)
        CGLFlushDrawable(context);
}

// GL_APPLE_flush_render: glFlush and glFinish without the copy to the screen
// that they make when single buffered. Window surfaces here are double
// buffered, so there is no such copy to leave out.
void glFlushRenderAPPLE(void) {
    glFlush();
}

void glFinishRenderAPPLE(void) {
    glFinish();
}

// GL functions this framework exports in place of the host's, so that
// rendering into IOSurface-backed textures reaches the surfaces (see
// "Writing GL rendering back into surfaces" below). The framework's own
// calls go straight to the host's through these.
#define CGL_HOST_GL_FUNCTIONS(X) \
    X(glFlush) \
    X(glFinish) \
    X(glHint) \
    X(glFenceSync) \
    X(glDeleteSync) \
    X(glClientWaitSync) \
    X(glGenFencesNV) \
    X(glDeleteFencesNV) \
    X(glSetFenceNV) \
    X(glFinishFenceNV) \
    X(glTestFenceNV) \
    X(glIsTexture) \
    X(glIsVertexArray) \
    X(glIsBuffer) \
    X(glIsRenderbuffer) \
    X(glStencilFuncSeparate) \
    X(glStencilOpSeparate) \
    X(glVertexPointer) \
    X(glNormalPointer) \
    X(glColorPointer) \
    X(glIndexPointer) \
    X(glTexCoordPointer) \
    X(glEdgeFlagPointer) \
    X(glSecondaryColorPointer) \
    X(glFogCoordPointer) \
    X(glEnableClientState) \
    X(glDisableClientState) \
    X(glEnableVertexAttribArray) \
    X(glDisableVertexAttribArray) \
    X(glVertexAttribPointer) \
    X(glVertexAttribIPointer) \
    X(glClientActiveTexture) \
    X(glInterleavedArrays) \
    X(glBindBuffer) \
    X(glDeleteBuffers) \
    X(glBegin) \
    X(glDrawElements) \
    X(glDrawRangeElements) \
    X(glGetPointerv) \
    X(glIsEnabled) \
    X(glEnd) \
    X(glEndList) \
    X(glDeleteTextures) \
    X(glBindTexture) \
    X(glTexImage2D) \
    X(glTexImage1D) \
    X(glTexImage3D) \
    X(glTexSubImage1D) \
    X(glTexSubImage2D) \
    X(glTexSubImage3D) \
    X(glDrawPixels) \
    X(glReadPixels) \
    X(glGetTexImage) \
    X(glGetError) \
    X(glCopyTexImage2D) \
    X(glColorTable) \
    X(glColorSubTable) \
    X(glGetColorTable) \
    X(glConvolutionFilter1D) \
    X(glConvolutionFilter2D) \
    X(glSeparableFilter2D) \
    X(glGetConvolutionFilter) \
    X(glGetSeparableFilter) \
    X(glGetHistogram) \
    X(glGetMinmax) \
    X(glPixelStorei) \
    X(glPixelStoref) \
    X(glCompressedTexImage2D) \
    X(glCompressedTexSubImage2D) \
    X(glGetCompressedTexImage) \
    X(glGetTexLevelParameteriv) \
    X(glGetTexLevelParameterfv) \
    X(glGetBufferParameteriv) \
    X(glMapBuffer) \
    X(glMapBufferRange) \
    X(glGetBufferParameteri64v) \
    X(glGetBufferSubData) \
    X(glBufferSubData) \
    X(glTexParameteri) \
    X(glBindFramebuffer) \
    X(glBindFramebufferEXT) \
    X(glDrawBuffer) \
    X(glReadBuffer) \
    X(glGetBooleanv) \
    X(glGetFloatv) \
    X(glGetDoublev) \
    X(glGetInteger64v) \
    X(glPushClientAttrib) \
    X(glPopClientAttrib) \
    X(glTexParameterf) \
    X(glTexParameteriv) \
    X(glTexParameterfv) \
    X(glGetTexParameteriv) \
    X(glGetTexParameterfv) \
    X(glDeleteFramebuffers) \
    X(glDeleteFramebuffersEXT) \
    X(glGetFramebufferAttachmentParameteriv)

#define CGL_HOST_GL_DECLARE(name) static __typeof__(name) *p_host_##name;
CGL_HOST_GL_FUNCTIONS(CGL_HOST_GL_DECLARE)
#undef CGL_HOST_GL_DECLARE

// The library this framework re-exports the host's GL functions from.
#define CGL_HOST_GL_LIBRARY GL_HOST_LIBRARY

static void load_host_gl(void) {
    if (cgl_gles_mode) {
#define CGL_HOST_GL_LOAD(name) p_host_##name = (__typeof__(p_host_##name)) gl_native_symbol(#name);
        CGL_HOST_GL_FUNCTIONS(CGL_HOST_GL_LOAD)
#undef CGL_HOST_GL_LOAD
        return;
    }
    void *library = dlopen(CGL_HOST_GL_LIBRARY, RTLD_LAZY | RTLD_LOCAL);
    if (!library)
        return;
#define CGL_HOST_GL_LOAD(name) p_host_##name = (__typeof__(p_host_##name)) dlsym(library, #name);
    CGL_HOST_GL_FUNCTIONS(CGL_HOST_GL_LOAD)
#undef CGL_HOST_GL_LOAD
}

static void ensure_host_gl(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_host_gl);
}

// host_glFlush() and so on: the host's function, or nothing without one.
#define CGL_HOST_GL_CALL(result, name, params, args) \
    static result host_##name params { \
        ensure_host_gl(); \
        if (p_host_##name) \
            return p_host_##name args; \
        return (result) 0; \
    }
#define CGL_HOST_GL_CALL_VOID(name, params, args) \
    static void host_##name params { \
        ensure_host_gl(); \
        if (p_host_##name) \
            p_host_##name args; \
    }
// These entry points always hold a context, which loads the host table at creation.
#define CGL_BOUND_GL_CALL(result, name, params, args) \
    static result host_##name params { \
        return p_host_##name ? p_host_##name args : (result) 0; \
    }
#define CGL_BOUND_GL_CALL_VOID(name, params, args) \
    static void host_##name params { \
        if (p_host_##name) \
            p_host_##name args; \
    }
CGL_HOST_GL_CALL_VOID(glFlush, (void), ())
CGL_HOST_GL_CALL_VOID(glFinish, (void), ())
CGL_HOST_GL_CALL_VOID(glHint, (GLenum target, GLenum mode), (target, mode))
CGL_BOUND_GL_CALL_VOID(glVertexPointer, (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer), (size, type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glNormalPointer, (GLenum type, GLsizei stride, const GLvoid *pointer), (type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glColorPointer, (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer), (size, type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glIndexPointer, (GLenum type, GLsizei stride, const GLvoid *pointer), (type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glTexCoordPointer, (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer), (size, type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glEdgeFlagPointer, (GLsizei stride, const GLvoid *pointer), (stride, pointer))
CGL_BOUND_GL_CALL_VOID(glSecondaryColorPointer, (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer), (size, type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glFogCoordPointer, (GLenum type, GLsizei stride, const GLvoid *pointer), (type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glEnableClientState, (GLenum array), (array))
CGL_BOUND_GL_CALL_VOID(glDisableClientState, (GLenum array), (array))
CGL_BOUND_GL_CALL_VOID(glEnableVertexAttribArray, (GLuint index), (index))
CGL_BOUND_GL_CALL_VOID(glDisableVertexAttribArray, (GLuint index), (index))
CGL_BOUND_GL_CALL_VOID(glVertexAttribPointer, (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pointer), (index, size, type, normalized, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glVertexAttribIPointer, (GLuint index, GLint size, GLenum type, GLsizei stride, const GLvoid *pointer), (index, size, type, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glClientActiveTexture, (GLenum texture), (texture))
CGL_BOUND_GL_CALL_VOID(glInterleavedArrays, (GLenum format, GLsizei stride, const GLvoid *pointer), (format, stride, pointer))
CGL_BOUND_GL_CALL_VOID(glBindBuffer, (GLenum target, GLuint buffer), (target, buffer))
CGL_BOUND_GL_CALL_VOID(glDeleteBuffers, (GLsizei n, const GLuint *buffers), (n, buffers))
CGL_BOUND_GL_CALL_VOID(glBegin, (GLenum mode), (mode))
CGL_HOST_GL_CALL_VOID(glDrawElements, (GLenum mode, GLsizei count, GLenum type, const GLvoid *indices),
                     (mode, count, type, indices))
CGL_HOST_GL_CALL_VOID(glDrawRangeElements, (GLenum mode, GLuint start, GLuint end, GLsizei count,
                                           GLenum type, const GLvoid *indices),
                     (mode, start, end, count, type, indices))
CGL_BOUND_GL_CALL_VOID(glGetPointerv, (GLenum name, GLvoid **value), (name, value))
CGL_BOUND_GL_CALL(GLboolean, glIsEnabled, (GLenum name), (name))
CGL_BOUND_GL_CALL_VOID(glEnd, (void), ())
CGL_BOUND_GL_CALL_VOID(glEndList, (void), ())
CGL_HOST_GL_CALL_VOID(glGetCompressedTexImage, (GLenum target, GLint level, GLvoid *data), (target, level, data))
CGL_BOUND_GL_CALL_VOID(glGetTexLevelParameteriv, (GLenum target, GLint level, GLenum name, GLint *value), (target, level, name, value))
CGL_BOUND_GL_CALL_VOID(glGetTexLevelParameterfv, (GLenum target, GLint level, GLenum name, GLfloat *value), (target, level, name, value))
CGL_BOUND_GL_CALL(GLvoid *, glMapBuffer, (GLenum target, GLenum access), (target, access))
CGL_HOST_GL_CALL(GLvoid *, glMapBufferRange, (GLenum target, GLintptr offset, GLsizeiptr size, GLbitfield access),
                 (target, offset, size, access))
CGL_BOUND_GL_CALL_VOID(glGetBufferParameteriv, (GLenum target, GLenum name, GLint *value), (target, name, value))
CGL_HOST_GL_CALL_VOID(glGetBufferParameteri64v, (GLenum target, GLenum name, GLint64 *value), (target, name, value))
CGL_HOST_GL_CALL_VOID(glGetBufferSubData, (GLenum target, GLintptr offset, GLsizeiptr length, GLvoid *data), (target, offset, length, data))
CGL_HOST_GL_CALL_VOID(glBufferSubData, (GLenum target, GLintptr offset, GLsizeiptr length, const GLvoid *data), (target, offset, length, data))
// The final pointer already occupies an 8-byte stack slot on arm64.
CGL_HOST_GL_CALL_VOID(glCompressedTexSubImage2D, (GLenum target, GLint level, GLint x, GLint y,
                                                GLsizei width, GLsizei height, GLenum format,
                                                GLsizei imageSize, const GLvoid *data),
                     (target, level, x, y, width, height, format, imageSize, data))
CGL_HOST_GL_CALL_VOID(glStencilOpSeparate, (GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass),
                     (face, sfail, dpfail, dppass))
CGL_HOST_GL_CALL_VOID(glStencilFuncSeparate, (GLenum face, GLenum func, GLint ref, GLuint mask),
                     (face, func, ref, mask))
CGL_HOST_GL_CALL_VOID(glDeleteSync, (GLsync sync), (sync))
CGL_HOST_GL_CALL(GLenum, glClientWaitSync, (GLsync sync, GLbitfield flags, GLuint64 timeout), (sync, flags, timeout))
CGL_HOST_GL_CALL_VOID(glGenFencesNV, (GLsizei n, GLuint *names), (n, names))
CGL_HOST_GL_CALL_VOID(glDeleteFencesNV, (GLsizei n, const GLuint *names), (n, names))
CGL_HOST_GL_CALL_VOID(glSetFenceNV, (GLuint name, GLenum condition), (name, condition))
CGL_HOST_GL_CALL_VOID(glFinishFenceNV, (GLuint name), (name))
CGL_HOST_GL_CALL(GLboolean, glTestFenceNV, (GLuint name), (name))
CGL_HOST_GL_CALL(GLboolean, glIsTexture, (GLuint name), (name))
CGL_HOST_GL_CALL(GLboolean, glIsVertexArray, (GLuint name), (name))
CGL_HOST_GL_CALL(GLboolean, glIsBuffer, (GLuint name), (name))
CGL_HOST_GL_CALL(GLboolean, glIsRenderbuffer, (GLuint name), (name))
CGL_HOST_GL_CALL(GLsync, glFenceSync, (GLenum condition, GLbitfield flags), (condition, flags))
CGL_HOST_GL_CALL_VOID(glDeleteTextures, (GLsizei n, const GLuint *textures), (n, textures))
CGL_HOST_GL_CALL_VOID(glBindTexture, (GLenum target, GLuint texture), (target, texture))
CGL_HOST_GL_CALL(GLenum, glGetError, (void), ())
CGL_HOST_GL_CALL_VOID(glCopyTexImage2D, (GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y,
                                         GLsizei width, GLsizei height, GLint border),
                      (target, level, internalFormat, x, y, width, height, border))
CGL_HOST_GL_CALL_VOID(glTexImage1D, (GLenum target, GLint level, GLint internalFormat, GLsizei width, GLint border,
                                     GLenum format, GLenum type, const GLvoid *pixels),
                      (target, level, internalFormat, width, border, format, type, pixels))
// type is the ninth integer argument (see GL_HOST_CALL)
static void host_glTexImage3D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height,
                              GLsizei depth, GLint border, GLenum format, GLenum type, const GLvoid *pixels) {
    ensure_host_gl();
    if (p_host_glTexImage3D)
        GL_HOST_CALL(((void (*)(GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, unsigned long,
                                const GLvoid *)) p_host_glTexImage3D)(target, level, internalFormat, width, height,
                                                                     depth, border, format, type, pixels),
                     p_host_glTexImage3D(target, level, internalFormat, width, height, depth, border, format, type,
                                         pixels));
}
CGL_HOST_GL_CALL_VOID(glTexSubImage1D, (GLenum target, GLint level, GLint x, GLsizei width, GLenum format,
                                        GLenum type, const GLvoid *pixels),
                      (target, level, x, width, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glTexSubImage3D, (GLenum target, GLint level, GLint x, GLint y, GLint z, GLsizei width,
                                        GLsizei height, GLsizei depth, GLenum format, GLenum type,
                                        const GLvoid *pixels),
                      (target, level, x, y, z, width, height, depth, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glDrawPixels, (GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels),
                      (width, height, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glReadPixels, (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
                                     GLvoid *pixels),
                      (x, y, width, height, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glGetTexImage, (GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pixels),
                      (target, level, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glColorTable, (GLenum target, GLenum internalFormat, GLsizei width, GLenum format, GLenum type,
                                     const GLvoid *pixels),
                      (target, internalFormat, width, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glColorSubTable, (GLenum target, GLsizei start, GLsizei width, GLenum format, GLenum type,
                                        const GLvoid *pixels),
                      (target, start, width, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glGetColorTable, (GLenum target, GLenum format, GLenum type, GLvoid *pixels),
                      (target, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glConvolutionFilter1D, (GLenum target, GLenum internalFormat, GLsizei width, GLenum format,
                                              GLenum type, const GLvoid *pixels),
                      (target, internalFormat, width, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glConvolutionFilter2D, (GLenum target, GLenum internalFormat, GLsizei width, GLsizei height,
                                              GLenum format, GLenum type, const GLvoid *pixels),
                      (target, internalFormat, width, height, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glSeparableFilter2D, (GLenum target, GLenum internalFormat, GLsizei width, GLsizei height,
                                            GLenum format, GLenum type, const GLvoid *row, const GLvoid *column),
                      (target, internalFormat, width, height, format, type, row, column))
CGL_HOST_GL_CALL_VOID(glGetConvolutionFilter, (GLenum target, GLenum format, GLenum type, GLvoid *pixels),
                      (target, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glGetSeparableFilter, (GLenum target, GLenum format, GLenum type, GLvoid *row, GLvoid *column,
                                             GLvoid *span),
                      (target, format, type, row, column, span))
CGL_HOST_GL_CALL_VOID(glGetHistogram, (GLenum target, GLboolean reset, GLenum format, GLenum type, GLvoid *pixels),
                      (target, reset, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glGetMinmax, (GLenum target, GLboolean reset, GLenum format, GLenum type, GLvoid *pixels),
                      (target, reset, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glTexImage2D, (GLenum target, GLint level, GLint internalFormat, GLsizei width,
                                     GLsizei height, GLint border, GLenum format, GLenum type,
                                     const GLvoid *pixels),
                      (target, level, internalFormat, width, height, border, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glTexSubImage2D, (GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height,
                                        GLenum format, GLenum type, const GLvoid *pixels),
                      (target, level, x, y, width, height, format, type, pixels))
CGL_HOST_GL_CALL_VOID(glPixelStorei, (GLenum name, GLint value), (name, value))
CGL_HOST_GL_CALL_VOID(glPixelStoref, (GLenum name, GLfloat value), (name, value))
CGL_HOST_GL_CALL_VOID(glCompressedTexImage2D, (GLenum target, GLint level, GLenum internalFormat, GLsizei width,
                                               GLsizei height, GLint border, GLsizei imageSize, const GLvoid *data),
                      (target, level, internalFormat, width, height, border, imageSize, data))
CGL_HOST_GL_CALL_VOID(glTexParameteri, (GLenum target, GLenum pname, GLint param), (target, pname, param))
CGL_HOST_GL_CALL_VOID(glBindFramebuffer, (GLenum target, GLuint framebuffer), (target, framebuffer))
CGL_HOST_GL_CALL_VOID(glBindFramebufferEXT, (GLenum target, GLuint framebuffer), (target, framebuffer))
CGL_HOST_GL_CALL_VOID(glDeleteFramebuffers, (GLsizei n, const GLuint *framebuffers), (n, framebuffers))
CGL_HOST_GL_CALL_VOID(glDeleteFramebuffersEXT, (GLsizei n, const GLuint *framebuffers), (n, framebuffers))
CGL_HOST_GL_CALL_VOID(glGetFramebufferAttachmentParameteriv,
                      (GLenum target, GLenum attachment, GLenum pname, GLint *params),
                      (target, attachment, pname, params))
CGL_HOST_GL_CALL_VOID(glDrawBuffer, (GLenum mode), (mode))
CGL_HOST_GL_CALL_VOID(glReadBuffer, (GLenum mode), (mode))
CGL_HOST_GL_CALL_VOID(glGetBooleanv, (GLenum pname, GLboolean *params), (pname, params))
CGL_HOST_GL_CALL_VOID(glGetFloatv, (GLenum pname, GLfloat *params), (pname, params))
CGL_HOST_GL_CALL_VOID(glGetDoublev, (GLenum pname, GLdouble *params), (pname, params))
CGL_HOST_GL_CALL_VOID(glGetInteger64v, (GLenum pname, GLint64 *params), (pname, params))
CGL_HOST_GL_CALL_VOID(glPushClientAttrib, (GLbitfield mask), (mask))
CGL_HOST_GL_CALL_VOID(glPopClientAttrib, (void), ())
CGL_HOST_GL_CALL_VOID(glTexParameterf, (GLenum target, GLenum pname, GLfloat value), (target, pname, value))
CGL_HOST_GL_CALL_VOID(glTexParameteriv, (GLenum target, GLenum pname, const GLint *params), (target, pname, params))
CGL_HOST_GL_CALL_VOID(glTexParameterfv, (GLenum target, GLenum pname, const GLfloat *params), (target, pname, params))
CGL_HOST_GL_CALL_VOID(glGetTexParameteriv, (GLenum target, GLenum pname, GLint *params), (target, pname, params))
CGL_HOST_GL_CALL_VOID(glGetTexParameterfv, (GLenum target, GLenum pname, GLfloat *params), (target, pname, params))
#undef CGL_HOST_GL_CALL
#undef CGL_HOST_GL_CALL_VOID
#undef CGL_BOUND_GL_CALL
#undef CGL_BOUND_GL_CALL_VOID

// IOSurface-backed textures.
//
// On macOS the IOSurface is the storage of a texture that
// CGLTexImageIOSurface2D binds to it. Here that holds when IOSurface can
// export the surface's memory as a DMA-BUF and the host driver imports it
// (EGL_EXT_image_dma_buf_import) into a GL_TEXTURE_2D texture: the texture
// then uses the plane's memory itself, CPU writes reach it and GL rendering
// reaches the surface without a copy. Before a lock of the surface, or the
// creation of a Mach port for it, this framework waits for the context's
// GL work to finish, so that the CPU and other processes see it.
//
// Otherwise, for other targets and formats or without driver support, the
// plane's pixels are copied into the texture by the call, and
// CGLReadbackIOSurface copies the texture back into the surface. CPU writes
// to the surface after the call, in this or another process, reach the
// texture when it is bound next (see refreshBoundTexture). GL rendering into the texture reaches the surface when the context
// flushes it, before the texture is deleted or given other contents (see
// "Writing GL rendering back into surfaces"), and through
// CGLReadbackIOSurface, which IOSurface also calls before a lock of the
// surface or the creation of a Mach port for it (see writeBackSurface).
//
// Each texture remembers the surface it was last specified from. The binding
// retains the surface, as the texture would on macOS, and is dropped when
// the same texture is specified from another surface, when the texture is
// deleted, or when the context is destroyed.

struct surface_binding {
    CGLContextObj context;
    GLuint texture;
    GLenum target;
    GLenum format;
    GLenum type;
    GLuint plane;
    IOSurfaceRef surface;
    // The surface's seed when the texture and the surface last held the
    // same contents.
    uint32_t seed;
    // The version of the surface's memory (_IOSurfaceGetMemoryVersion) that
    // the texture holds a copy of, read before the copy was made.
    uint64_t memoryVersion;
    // The texture uses the surface's memory (imported as a DMA-BUF) with
    // this internal format and size, instead of holding a copy.
    int imported;
    GLenum internalFormat;
    GLsizei width, height;
    // For a rectangle texture, which cannot use the surface's memory: a 2D
    // texture of the same context that does (the shadow), with the DRM
    // format it was imported as. The rectangle texture holds a copy that
    // GPU copies keep in step with the shadow. Bindings of one context to
    // the same plane in the same format and size share a shadow.
    GLuint shadow;
    uint32_t shadowFormat;
    // The texture may have been rendered into since it was last written
    // back (one that holds a copy) or since the binding was made (one that
    // uses the surface's memory), and when that was last noted (a value of
    // g_renderSerial; 0 if never).
    int dirty;
    uint64_t rendered;
    // A texture that uses the surface's memory has been rendered into since
    // a context that shares it last flushed.
    int unflushed;
    // The texture (imported) or its shadow uses the surface's GPU buffer
    // instead of its memory (see "GPU buffers"), or giving the surface one
    // failed and is not tried again for this binding.
    int gpuBuffer;
    int noGPUBuffer;
};

static struct surface_binding *g_surfaceBindings;
static size_t g_surfaceBindingCount, g_surfaceBindingCapacity;
static pthread_mutex_t g_surfaceBindingsMutex = PTHREAD_MUTEX_INITIALIZER;
// The number of bindings, read without the lock so that GL calls skip the
// writeback work when there are none.
static _Atomic size_t g_bindingCount;
// Orders the notes of rendering. Guarded by g_surfaceBindingsMutex.
static uint64_t g_renderSerial;

// The share group number is the identity of the group (a number is never
// reused, so it stays distinct from the groups of later contexts); the
// group object an application sees is that number.
#ifndef __ppc__ // Mac OS X 10.6 API
CGLShareGroupObj CGLGetShareGroup(CGLContextObj ctx) {
    return ctx ? (CGLShareGroupObj)(uintptr_t) ctx->share_group : NULL;
}
#endif

// Whether the two contexts share textures.
static int sharesTextures(CGLContextObj a, CGLContextObj b) {
    return a == b || a->share_group == b->share_group;
}

// QUIRK: whether two contexts share objects: 1 for contexts of one share group (in either order, also when they share
// through a third context, and for a context with itself) and 0 for others. A NULL context is no error: it shares with
// no context. Not documented. Evidence: black-box observation on macOS 15.8.4, arm64 and x86_64 (tier 2); two NULL
// contexts were not observed and give 0 here.
// Test: tests/src/cgl_are_contexts_shared.c
int CGLAreContextsShared(CGLContextObj a, CGLContextObj b) {
    return a != NULL && b != NULL && sharesTextures(a, b);
}

static int contextIsSoftware(CGLContextObj context);

// Whether rendering into the surface's DMA-BUF memory has to be finished before
// it is reported, so that whoever reads the memory next sees it. A GPU buffer
// is copied into the memory by IOSurface, and another process cannot wait for
// this context's work. On a software renderer nothing orders a reader (another
// context's import of the same DMA-BUF, a Metal texture, a later lookup of the
// surface) behind the work, which runs on the renderer's own threads. A
// hardware GL driver orders its own contexts through the kernel's fences on
// the buffer (Asahi: no stale read of a flushed rendering in 40 of 40 trials);
// a reader that is not such a context (a Vulkan importer, a CPU read) is not
// ordered by them. The kind of renderer is the producer's: a software consumer
// context of a hardware producer is ordered by nothing either, and is covered
// only where it fills a texture by the CPU (CGLTexImageIOSurface2D waits).
// software comes from contextIsSoftware, asked outside the bindings' lock.
//
// The ppc slice has no IOSurface (Mac OS X 10.6; ppc Macs ran 10.4 and 10.5):
// CGLTexImageIOSurface2D and CGLReadbackIOSurface are not part of it, so no
// texture is ever specified from a surface there and no binding exists. Each
// function of this framework that calls IOSurface has an empty ppc version,
// which the paths that every slice shares can call as they do with no binding.
#ifdef __ppc__
static int mustFinishBeforeReport(const struct surface_binding *binding, int software) {
    return 0;
}
#else
static int mustFinishBeforeReport(const struct surface_binding *binding, int software) {
    return binding->gpuBuffer || software || _IOSurfaceIsShared(binding->surface);
}
#endif

// A binding with rendering that no flush has reported yet is about to be
// dropped (the texture is respecified or deleted, or its context destroyed):
// if the rendering has to be finished before it is reported, finish it now,
// before the caller locks the bindings. Only bindings of context (and of
// texture, unless it is 0) count; it can only be waited for where a context
// that shares the texture is current.
static void finishUnflushedBindings(CGLContextObj context, GLuint texture) {
    CGLContextObj current = CGLGetCurrentContext();
    if (current == NULL || atomic_load_explicit(&g_bindingCount, memory_order_relaxed) == 0)
        return;
    int software = contextIsSoftware(current);
    int finish = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount && !finish; i++) {
        const struct surface_binding *binding = &g_surfaceBindings[i];
        finish = binding->unflushed && binding->context == context && (texture == 0 || binding->texture == texture)
            && sharesTextures(current, binding->context) && mustFinishBeforeReport(binding, software);
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    if (finish)
        host_glFinish();
}

// Rendering into the surface's memory or GPU buffer that no flush has
// reported yet changed the contents all the same. Called with the bindings
// locked, after finishUnflushedBindings.
#ifdef __ppc__
static void reportUnflushedBinding(const struct surface_binding *binding) {
}
#else
static void reportUnflushedBinding(const struct surface_binding *binding) {
    if (!binding->unflushed)
        return;
    if (binding->gpuBuffer)
        _IOSurfaceGPUDidWriteBuffer(binding->surface);
    else
        _IOSurfaceGPUDidWriteMemory(binding->surface);
}
#endif

// Fences of the work a flush submitted into a surface's memory.
//
// A consumer that is not the producer (a texture another context fills by the
// CPU, a Metal texture, a lock) cannot finish the work of a context that
// another thread has bound: making that context current waits for the thread,
// possibly for seconds, and a render thread that keeps its context never gives
// it up. So the flush leaves a fence behind, which any thread can wait for
// without owning a context (EGL_KHR_fence_sync). The producer's own flush
// already finished the work on a software renderer, and the fence is not made
// there. Work that has not been flushed has no fence: that is the
// application's to flush, as on macOS.
static PFNEGLCREATESYNCKHRPROC p_eglCreateSyncKHR;
static PFNEGLDESTROYSYNCKHRPROC p_eglDestroySyncKHR;
static PFNEGLCLIENTWAITSYNCKHRPROC p_eglClientWaitSyncKHR;

struct flush_fence {
    EGLDisplay display;
    EGLSyncKHR sync;
    unsigned refs;
};

#define MAX_FLUSH_FENCES 64
static struct {
    void *surface;
    IOSurfaceID id;
    struct flush_fence *fence;
    uint64_t used;
} g_flushFences[MAX_FLUSH_FENCES];
static uint64_t g_flushFenceClock;
static pthread_mutex_t g_flushFencesMutex = PTHREAD_MUTEX_INITIALIZER;

// Called with the fences locked.
static void releaseFlushFence(struct flush_fence *fence) {
    if (--fence->refs == 0) {
        p_eglDestroySyncKHR(fence->display, fence->sync);
        free(fence);
    }
}

// Leaves a fence for the work submitted so far into the surface. context is
// current. The commands are flushed so that the fence can signal without the
// application's own flush.
#ifdef __ppc__
static void recordFlushFence(CGLContextObj context, IOSurfaceRef surface) {
}
#else
static void recordFlushFence(CGLContextObj context, IOSurfaceRef surface) {
    if (!p_eglCreateSyncKHR || !p_eglDestroySyncKHR || !p_eglClientWaitSyncKHR)
        return;
    EGLSyncKHR sync = p_eglCreateSyncKHR(context->egl_display, EGL_SYNC_FENCE_KHR, NULL);
    if (sync == EGL_NO_SYNC_KHR)
        return;
    host_glFlush();
    struct flush_fence *fence = malloc(sizeof(*fence));
    if (!fence) {
        p_eglDestroySyncKHR(context->egl_display, sync);
        return;
    }
    *fence = (struct flush_fence) { .display = context->egl_display, .sync = sync, .refs = 1 };
    IOSurfaceID id = IOSurfaceGetID(surface);
    pthread_mutex_lock(&g_flushFencesMutex);
    size_t slot = 0;
    int found = 0;
    for (size_t i = 0; i < MAX_FLUSH_FENCES; i++) {
        if (g_flushFences[i].surface == surface && g_flushFences[i].id == id) {
            slot = i;
            found = 1;
            break;
        }
        // The least recently used slot, an empty one first.
        if (g_flushFences[i].fence == NULL || g_flushFences[i].used < g_flushFences[slot].used)
            slot = i;
    }
    if (!found && g_flushFences[slot].fence != NULL)
        releaseFlushFence(g_flushFences[slot].fence);
    else if (found)
        releaseFlushFence(g_flushFences[slot].fence);
    g_flushFences[slot].surface = surface;
    g_flushFences[slot].id = id;
    g_flushFences[slot].fence = fence;
    g_flushFences[slot].used = ++g_flushFenceClock;
    pthread_mutex_unlock(&g_flushFencesMutex);
}
#endif

// Waits, on any thread, for the work that the last flush of any context
// submitted into the surface.
#ifdef __ppc__
static void waitForFlushedWork(IOSurfaceRef surface) {
}
#else
static void waitForFlushedWork(IOSurfaceRef surface) {
    if (!p_eglClientWaitSyncKHR)
        return;
    struct flush_fence *fence = NULL;
    IOSurfaceID id = IOSurfaceGetID(surface);
    pthread_mutex_lock(&g_flushFencesMutex);
    for (size_t i = 0; i < MAX_FLUSH_FENCES && fence == NULL; i++) {
        if (g_flushFences[i].surface == surface && g_flushFences[i].id == id && g_flushFences[i].fence) {
            fence = g_flushFences[i].fence;
            fence->refs++;
        }
    }
    pthread_mutex_unlock(&g_flushFencesMutex);
    if (fence == NULL)
        return;
    // Five seconds is far above any frame; a fence that never signals (a
    // driver that lost the context) must not hang the caller.
    p_eglClientWaitSyncKHR(fence->display, fence->sync, 0, 5000000000LL);
    pthread_mutex_lock(&g_flushFencesMutex);
    releaseFlushFence(fence);
    pthread_mutex_unlock(&g_flushFencesMutex);
}
#endif

// Removes the binding at index i. Called with the bindings locked.
static void removeSurfaceBinding(size_t i) {
    atomic_fetch_sub(&g_bindingCount, 1);
    reportUnflushedBinding(&g_surfaceBindings[i]);
    CFRelease(g_surfaceBindings[i].surface);
    g_surfaceBindings[i] = g_surfaceBindings[--g_surfaceBindingCount];
}

static void forgetSurfaceBindings(CGLContextObj context) {
    finishUnflushedBindings(context, 0);
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; ) {
        if (g_surfaceBindings[i].context == context) {
            removeSurfaceBinding(i);
        } else {
            i++;
        }
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
}

// Looks up the binding of a texture. Returns 0 if it has none.
static int findSurfaceBinding(CGLContextObj context, GLuint texture, struct surface_binding *binding) {
    int found = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        if (g_surfaceBindings[i].context == context && g_surfaceBindings[i].texture == texture) {
            *binding = g_surfaceBindings[i];
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    return found;
}

// Whether a binding of context other than the one at index skip uses shadow.
// Called with the bindings locked.
static int shadowInUse(CGLContextObj context, GLuint shadow, size_t skip) {
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        if (i != skip && g_surfaceBindings[i].context == context && g_surfaceBindings[i].shadow == shadow)
            return 1;
    }
    return 0;
}

static int shadowInUseByAny(CGLContextObj context, GLuint shadow) {
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    int used = shadowInUse(context, shadow, SIZE_MAX);
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    return used;
}

// Records binding, replacing the texture's previous one. Called with the
// binding's context current, so that a shadow no binding uses any more is
// deleted.
static int rememberSurfaceBinding(const struct surface_binding *binding) {
    int ok = 1;
    GLuint unusedShadow = 0;
    finishUnflushedBindings(binding->context, binding->texture);
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    size_t i;
    for (i = 0; i < g_surfaceBindingCount; i++) {
        if (g_surfaceBindings[i].context == binding->context && g_surfaceBindings[i].texture == binding->texture)
            break;
    }
    if (i == g_surfaceBindingCount && g_surfaceBindingCount == g_surfaceBindingCapacity) {
        size_t capacity = g_surfaceBindingCapacity ? g_surfaceBindingCapacity * 2 : 16;
        struct surface_binding *larger = realloc(g_surfaceBindings, capacity * sizeof(*larger));
        if (larger) {
            g_surfaceBindings = larger;
            g_surfaceBindingCapacity = capacity;
        } else {
            ok = 0;
        }
    }
    if (ok) {
        CFRetain(binding->surface);
        if (i < g_surfaceBindingCount) {
            GLuint shadow = g_surfaceBindings[i].shadow;
            if (shadow != 0 && shadow != binding->shadow && !shadowInUse(binding->context, shadow, i))
                unusedShadow = shadow;
            reportUnflushedBinding(&g_surfaceBindings[i]);
            CFRelease(g_surfaceBindings[i].surface);
        } else {
            g_surfaceBindingCount++;
            atomic_fetch_add(&g_bindingCount, 1);
        }
        g_surfaceBindings[i] = *binding;
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    if (unusedShadow != 0)
        host_glDeleteTextures(1, &unusedShadow);
    return ok;
}

static GLenum textureBindingQuery(GLenum target) {
    switch (target) {
    case GL_TEXTURE_2D: return GL_TEXTURE_BINDING_2D;
    case GL_TEXTURE_RECTANGLE: return GL_TEXTURE_BINDING_RECTANGLE;
    default: return 0;
    }
}

// The size of one element of client memory of type, or 0 if there is no such type
static size_t pixelDatumSize(GLenum type) {
    switch (type) {
    case GL_BYTE: case GL_UNSIGNED_BYTE: case GL_UNSIGNED_BYTE_3_3_2: case GL_UNSIGNED_BYTE_2_3_3_REV: case GL_BITMAP:
        return 1;
    case GL_SHORT: case GL_UNSIGNED_SHORT: case GL_HALF_FLOAT:
    case GL_UNSIGNED_SHORT_5_6_5: case GL_UNSIGNED_SHORT_5_6_5_REV:
    case GL_UNSIGNED_SHORT_4_4_4_4: case GL_UNSIGNED_SHORT_4_4_4_4_REV:
    case GL_UNSIGNED_SHORT_5_5_5_1: case GL_UNSIGNED_SHORT_1_5_5_5_REV:
    case GL_UNSIGNED_SHORT_8_8_APPLE: case GL_UNSIGNED_SHORT_8_8_REV_APPLE:
        return 2;
    case GL_FLOAT: case GL_INT: case GL_UNSIGNED_INT:
    case GL_UNSIGNED_INT_8_8_8_8: case GL_UNSIGNED_INT_8_8_8_8_REV:
    case GL_UNSIGNED_INT_10_10_10_2: case GL_UNSIGNED_INT_2_10_10_10_REV:
    case GL_UNSIGNED_INT_24_8: case GL_UNSIGNED_INT_10F_11F_11F_REV: case GL_UNSIGNED_INT_5_9_9_9_REV:
        return 4;
    case GL_FLOAT_32_UNSIGNED_INT_24_8_REV:
        return 8;
    default:
        return 0;
    }
}

// The size of one pixel of client memory in format and type, or 0 if the
// combination is not one this implementation knows.
static size_t pixelSize(GLenum format, GLenum type) {
    size_t datum = pixelDatumSize(type);
    switch (type) {
    case GL_UNSIGNED_BYTE: case GL_BYTE: case GL_UNSIGNED_SHORT: case GL_SHORT: case GL_HALF_FLOAT:
    case GL_UNSIGNED_INT: case GL_INT: case GL_FLOAT:
        break;
    case GL_BITMAP:
        return 0;
    default:
        return datum;  // a packed type: one datum has all components
    }

    switch (format) {
    case GL_RED: case GL_GREEN: case GL_BLUE: case GL_ALPHA: case GL_LUMINANCE: case GL_RED_INTEGER:
    case GL_GREEN_INTEGER: case GL_BLUE_INTEGER: case GL_COLOR_INDEX: case GL_STENCIL_INDEX: case GL_DEPTH_COMPONENT:
        return datum;
    case GL_RG: case GL_RG_INTEGER: case GL_LUMINANCE_ALPHA:
        return 2 * datum;
    case GL_RGB: case GL_BGR: case GL_RGB_INTEGER: case GL_BGR_INTEGER:
        return 3 * datum;
    case GL_RGBA: case GL_BGRA: case GL_RGBA_INTEGER: case GL_BGRA_INTEGER: case GL_ABGR_EXT:
        return 4 * datum;
    default:
        return 0;
    }
}

static int packed422Type(GLenum type) {
    return type == GL_UNSIGNED_SHORT_8_8_APPLE || type == GL_UNSIGNED_SHORT_8_8_REV_APPLE;
}

// Whether the host may not know what to do with a transfer. Everything else costs a program only this check.
static int needsPixelStage(GLenum format, GLenum type) {
    return __builtin_expect(format == GL_YCBCR_422_APPLE || format == GL_RGB_422_APPLE || packed422Type(type), 0);
}

// Pixel store state that a transfer between a surface plane and a texture
// sets for itself, restored afterwards so the application's state is kept.
struct pixel_store {
    GLint buffer, rowLength, skipRows, skipPixels, alignment;
    GLint rowBytes;  // GL_APPLE_row_bytes
};

// Set once a program uses GL_APPLE_row_bytes; until then transfers need not look at the context.
static _Atomic int g_rowBytesUsed;

static GLint *rowBytesOfContext(int pack) {
    if (!atomic_load_explicit(&g_rowBytesUsed, memory_order_relaxed))
        return NULL;
    CGLContextObj context = CGLGetCurrentContext();
    return context != NULL ? &context->apple_pixel_store.rowBytes[pack] : NULL;
}

static void savePixelStore(int pack, struct pixel_store *saved) {
    glGetIntegerv(pack ? GL_PIXEL_PACK_BUFFER_BINDING : GL_PIXEL_UNPACK_BUFFER_BINDING, &saved->buffer);
    glGetIntegerv(pack ? GL_PACK_ROW_LENGTH : GL_UNPACK_ROW_LENGTH, &saved->rowLength);
    glGetIntegerv(pack ? GL_PACK_SKIP_ROWS : GL_UNPACK_SKIP_ROWS, &saved->skipRows);
    glGetIntegerv(pack ? GL_PACK_SKIP_PIXELS : GL_UNPACK_SKIP_PIXELS, &saved->skipPixels);
    glGetIntegerv(pack ? GL_PACK_ALIGNMENT : GL_UNPACK_ALIGNMENT, &saved->alignment);
    const GLint *rowBytes = rowBytesOfContext(pack);
    saved->rowBytes = rowBytes != NULL ? *rowBytes : 0;
}

static void setPixelStore(int pack, const struct pixel_store *store) {
    glBindBuffer(pack ? GL_PIXEL_PACK_BUFFER : GL_PIXEL_UNPACK_BUFFER, (GLuint) store->buffer);
    glPixelStorei(pack ? GL_PACK_ROW_LENGTH : GL_UNPACK_ROW_LENGTH, store->rowLength);
    glPixelStorei(pack ? GL_PACK_SKIP_ROWS : GL_UNPACK_SKIP_ROWS, store->skipRows);
    glPixelStorei(pack ? GL_PACK_SKIP_PIXELS : GL_UNPACK_SKIP_PIXELS, store->skipPixels);
    glPixelStorei(pack ? GL_PACK_ALIGNMENT : GL_UNPACK_ALIGNMENT, store->alignment);
    GLint *rowBytes = rowBytesOfContext(pack);
    if (rowBytes != NULL)
        *rowBytes = store->rowBytes;
}

// Checks that width x height pixels of format and type fit in the plane, and
// returns the plane's address, its row stride in pixels, and the stride and
// pixel size in bytes. The row stride in pixels is 0 when the row stride in
// bytes is not a multiple of the pixel size (24-bit pixels in rows aligned to a
// power of two): GL's row length cannot express that, so such planes are
// transferred one row at a time.
#ifdef __ppc__
static CGLError planeForTransfer(IOSurfaceRef surface, GLuint plane, GLsizei width, GLsizei height,
                                 GLenum format, GLenum type, void **pixels, GLint *rowLength,
                                 size_t *rowBytes, size_t *pixelBytes) {
    return kCGLBadAddress;
}
#else
static CGLError planeForTransfer(IOSurfaceRef surface, GLuint plane, GLsizei width, GLsizei height,
                                 GLenum format, GLenum type, void **pixels, GLint *rowLength,
                                 size_t *rowBytes, size_t *pixelBytes) {
    size_t bytesPerRow = IOSurfaceGetBytesPerRowOfPlane(surface, plane);
    size_t planeHeight = IOSurfaceGetHeightOfPlane(surface, plane);
    size_t size = pixelSize(format, type);
    if (size == 0)
        size = IOSurfaceGetBytesPerElementOfPlane(surface, plane);
    *pixels = IOSurfaceGetBaseAddressOfPlane(surface, plane);
    if (!*pixels || bytesPerRow == 0 || size == 0)
        return kCGLBadValue;
    if (width <= 0 || height <= 0 || (size_t) width > bytesPerRow / size || (size_t) height > planeHeight)
        return kCGLBadValue;
    if (bytesPerRow / size > INT32_MAX)
        return kCGLBadValue;
    *rowLength = bytesPerRow % size == 0 ? (GLint) (bytesPerRow / size) : 0;
    *rowBytes = bytesPerRow;
    *pixelBytes = size;
    return kCGLNoError;
}
#endif

// Importing surface planes as DMA-BUFs.

enum dmabuf_import {
    DMABUF_IMPORT_UNKNOWN = 0,
    DMABUF_IMPORT_UNSUPPORTED,
    DMABUF_IMPORT_SUPPORTED,
    // Also takes an explicit layout modifier
    // (EGL_EXT_image_dma_buf_import_modifiers).
    DMABUF_IMPORT_WITH_MODIFIERS,
};

static PFNEGLCREATEIMAGEKHRPROC p_eglCreateImageKHR;
static PFNEGLDESTROYIMAGEKHRPROC p_eglDestroyImageKHR;
// glEGLImageTargetTexture2DOES (OES_EGL_image), which Apple's GL headers
// do not declare.
typedef void (*cgl_image_target_texture_proc)(GLenum target, void *image);
static cgl_image_target_texture_proc p_glEGLImageTargetTexture2DOES;
// eglWaitSyncKHR (EGL_KHR_wait_sync): makes the GPU, not the caller, wait for a fence of another context.
static PFNEGLWAITSYNCKHRPROC p_eglWaitSyncKHR;
// eglQueryDmaBufModifiersEXT (EGL_EXT_image_dma_buf_import_modifiers).
typedef EGLBoolean (*cgl_query_modifiers_proc)(EGLDisplay display, EGLint format, EGLint maxModifiers,
                                               uint64_t *modifiers, EGLBoolean *externalOnly,
                                               EGLint *modifierCount);
static cgl_query_modifiers_proc p_eglQueryDmaBufModifiersEXT;

// GPU copies between textures. Looked up rather than linked, as the host GL
// library need not export them. The _direct types are for an arm64 host
// (GL_HOST_CALL in gl_exports.h).
typedef void (*cgl_copy_image_proc)(GLuint srcName, GLenum srcTarget, GLint srcLevel, GLint srcX,
                                    GLint srcY, GLint srcZ, GLuint dstName, GLenum dstTarget,
                                    GLint dstLevel, GLint dstX, GLint dstY, GLint dstZ, GLsizei width,
                                    GLsizei height, GLsizei depth);
typedef void (*cgl_blit_framebuffer_proc)(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0,
                                          GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask,
                                          GLenum filter);
typedef void (*cgl_copy_image_direct_proc)(GLuint srcName, GLenum srcTarget, GLint srcLevel, GLint srcX,
                                           GLint srcY, GLint srcZ, GLuint dstName, GLenum dstTarget,
                                           long dstLevel, long dstX, long dstY, long dstZ, long width,
                                           long height, long depth);
typedef void (*cgl_blit_framebuffer_direct_proc)(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1,
                                                 GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1,
                                                 unsigned long mask, unsigned long filter);
typedef const GLubyte *(*cgl_get_stringi_proc)(GLenum name, GLuint index);
static cgl_copy_image_proc p_glCopyImageSubData;
static cgl_blit_framebuffer_proc p_glBlitFramebuffer;
static cgl_get_stringi_proc p_glGetStringi;
static pthread_once_t image_functions_once = PTHREAD_ONCE_INIT;

static void load_image_functions(void) {
    p_glCopyImageSubData = (cgl_copy_image_proc) p_eglGetProcAddress("glCopyImageSubData");
    p_glBlitFramebuffer = (cgl_blit_framebuffer_proc) p_eglGetProcAddress("glBlitFramebuffer");
    p_glGetStringi = (cgl_get_stringi_proc) p_eglGetProcAddress("glGetStringi");
    p_eglCreateImageKHR = (PFNEGLCREATEIMAGEKHRPROC) p_eglGetProcAddress("eglCreateImageKHR");
    p_eglDestroyImageKHR = (PFNEGLDESTROYIMAGEKHRPROC) p_eglGetProcAddress("eglDestroyImageKHR");
    p_eglCreateSyncKHR = (PFNEGLCREATESYNCKHRPROC) p_eglGetProcAddress("eglCreateSyncKHR");
    p_eglDestroySyncKHR = (PFNEGLDESTROYSYNCKHRPROC) p_eglGetProcAddress("eglDestroySyncKHR");
    p_eglClientWaitSyncKHR = (PFNEGLCLIENTWAITSYNCKHRPROC) p_eglGetProcAddress("eglClientWaitSyncKHR");
    p_eglWaitSyncKHR = (PFNEGLWAITSYNCKHRPROC) p_eglGetProcAddress("eglWaitSyncKHR");
    p_glEGLImageTargetTexture2DOES =
        (cgl_image_target_texture_proc) p_eglGetProcAddress("glEGLImageTargetTexture2DOES");
    p_eglQueryDmaBufModifiersEXT =
        (cgl_query_modifiers_proc) p_eglGetProcAddress("eglQueryDmaBufModifiersEXT");
}

static int has_extension(const char *extensions, const char *name) {
    size_t length = strlen(name);
    for (const char *found = extensions; (found = strstr(found, name)) != NULL; found += length) {
        if ((found == extensions || found[-1] == ' ') && (found[length] == ' ' || found[length] == '\0'))
            return 1;
    }
    return 0;
}


// OpenGL profiles: what a context reports about itself.
//
// A context asks for a profile through kCGLPFAOpenGLProfile. The host's
// context can offer more than that profile (a compatibility context is
// usually the host's newest version, and a core one the newest core
// version), so glGetString, glGetStringi and glGetIntegerv answer for the
// profile instead, with the version, shading language version and
// extensions a Mac reports for it:
//  - a legacy context (the default) is OpenGL 2.1, GLSL 1.20, and lists the
//    extensions of a 2.1 context through glGetString(GL_EXTENSIONS);
//  - a core context (3.2 or 4.1) reports at most 4.1, GLSL 4.10, and lists
//    its extensions through glGetStringi and GL_NUM_EXTENSIONS.
// Only what the host context supports is listed, and nothing is added to
// what the host version has: a host below the cap reports its own version.
// Functions stay resolvable whatever the profile says; only the reports
// change. GL_VENDOR and GL_RENDERER are the host's.
//
// The framework's own questions to the host driver (which copy method it
// has, which renderer it is) use the host_* functions, not these answers.

#ifndef GL_MAJOR_VERSION
#define GL_MAJOR_VERSION 0x821B
#endif
#ifndef GL_MINOR_VERSION
#define GL_MINOR_VERSION 0x821C
#endif
#ifndef GL_NUM_EXTENSIONS
#define GL_NUM_EXTENSIONS 0x821D
#endif

typedef const GLubyte *(*cgl_host_get_string_proc)(GLenum name);
typedef const GLubyte *(*cgl_host_get_stringi_proc)(GLenum name, GLuint index);
typedef void (*cgl_host_get_integerv_proc)(GLenum pname, GLint *params);
static cgl_host_get_string_proc p_hostGetString;
static cgl_host_get_stringi_proc p_hostGetStringi;
static cgl_host_get_integerv_proc p_hostGetIntegerv;

static void load_host_queries(void) {
    p_hostGetString = (cgl_host_get_string_proc) p_eglGetProcAddress("glGetString");
    p_hostGetStringi = (cgl_host_get_stringi_proc) p_eglGetProcAddress("glGetStringi");
    p_hostGetIntegerv = (cgl_host_get_integerv_proc) p_eglGetProcAddress("glGetIntegerv");
}

static void ensure_host_queries(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    if (native_egl_available())
        pthread_once(&once, load_host_queries);
}

static const GLubyte *host_glGetString(GLenum name) {
    ensure_host_queries();
    return p_hostGetString ? p_hostGetString(name) : NULL;
}

static const GLubyte *host_glGetStringi(GLenum name, GLuint index) {
    ensure_host_queries();
    return p_hostGetStringi ? p_hostGetStringi(name, index) : NULL;
}

static void host_glGetIntegerv(GLenum pname, GLint *params) {
    ensure_host_queries();
    if (p_hostGetIntegerv)
        p_hostGetIntegerv(pname, params);
}

void override_glHint(GLenum target, GLenum mode) {
    if (target == GL_TRANSFORM_HINT_APPLE &&
        (mode == GL_FASTEST || mode == GL_NICEST || mode == GL_DONT_CARE)) {
        // GL_APPLE_transform_hint is an implementation-selection hint. The
        // host has no corresponding transform paths, so either choice is the
        // same and the documented valid hint is accepted without changing
        // rendering state.
        return;
    }
    host_glHint(target, mode);
}

static const char *const legacy_extensions[] = {
    "GL_ARB_color_buffer_float", "GL_ARB_depth_buffer_float", "GL_ARB_depth_clamp", "GL_ARB_depth_texture",
    "GL_ARB_draw_buffers", "GL_ARB_draw_elements_base_vertex", "GL_ARB_draw_instanced",
    "GL_ARB_fragment_program", "GL_ARB_fragment_program_shadow", "GL_ARB_fragment_shader",
    "GL_ARB_framebuffer_object", "GL_ARB_framebuffer_sRGB", "GL_ARB_half_float_pixel",
    "GL_ARB_half_float_vertex", "GL_ARB_imaging", "GL_ARB_instanced_arrays", "GL_ARB_multisample",
    "GL_ARB_multitexture", "GL_ARB_occlusion_query", "GL_ARB_pixel_buffer_object", "GL_ARB_point_parameters",
    "GL_ARB_point_sprite", "GL_ARB_provoking_vertex", "GL_ARB_seamless_cube_map", "GL_ARB_shader_objects",
    "GL_ARB_shader_texture_lod", "GL_ARB_shading_language_100", "GL_ARB_shadow", "GL_ARB_shadow_ambient",
    "GL_ARB_sync", "GL_ARB_texture_border_clamp", "GL_ARB_texture_compression",
    "GL_ARB_texture_compression_rgtc", "GL_ARB_texture_cube_map", "GL_ARB_texture_env_add",
    "GL_ARB_texture_env_combine", "GL_ARB_texture_env_crossbar", "GL_ARB_texture_env_dot3",
    "GL_ARB_texture_float", "GL_ARB_texture_mirrored_repeat", "GL_ARB_texture_non_power_of_two",
    "GL_ARB_texture_rectangle", "GL_ARB_texture_rg", "GL_ARB_transpose_matrix", "GL_ARB_vertex_array_bgra",
    "GL_ARB_vertex_blend", "GL_ARB_vertex_buffer_object", "GL_ARB_vertex_program", "GL_ARB_vertex_shader",
    "GL_ARB_window_pos", "GL_EXT_abgr", "GL_EXT_bgra", "GL_EXT_bindable_uniform", "GL_EXT_blend_color",
    "GL_EXT_blend_equation_separate", "GL_EXT_blend_func_separate", "GL_EXT_blend_minmax",
    "GL_EXT_blend_subtract", "GL_EXT_clip_volume_hint", "GL_EXT_debug_label", "GL_EXT_debug_marker",
    "GL_EXT_depth_bounds_test", "GL_EXT_draw_buffers2", "GL_EXT_draw_range_elements", "GL_EXT_fog_coord",
    "GL_EXT_framebuffer_blit", "GL_EXT_framebuffer_multisample", "GL_EXT_framebuffer_multisample_blit_scaled",
    "GL_EXT_framebuffer_object", "GL_EXT_framebuffer_sRGB", "GL_EXT_geometry_shader4",
    "GL_EXT_gpu_program_parameters", "GL_EXT_gpu_shader4", "GL_EXT_multi_draw_arrays",
    "GL_EXT_packed_depth_stencil", "GL_EXT_packed_float", "GL_EXT_provoking_vertex", "GL_EXT_rescale_normal",
    "GL_EXT_secondary_color", "GL_EXT_separate_specular_color", "GL_EXT_shadow_funcs",
    "GL_EXT_stencil_two_side", "GL_EXT_stencil_wrap", "GL_EXT_texture_array",
    "GL_EXT_texture_compression_dxt1", "GL_EXT_texture_compression_s3tc", "GL_EXT_texture_env_add",
    "GL_EXT_texture_filter_anisotropic", "GL_EXT_texture_integer", "GL_EXT_texture_lod_bias",
    "GL_EXT_texture_mirror_clamp", "GL_EXT_texture_rectangle", "GL_EXT_texture_shared_exponent",
    "GL_EXT_texture_sRGB", "GL_EXT_texture_sRGB_decode", "GL_EXT_timer_query", "GL_EXT_transform_feedback",
    "GL_EXT_vertex_array_bgra", "GL_APPLE_aux_depth_stencil", "GL_APPLE_client_storage",
    "GL_APPLE_element_array", "GL_APPLE_fence", "GL_APPLE_float_pixels", "GL_APPLE_flush_buffer_range",
    "GL_APPLE_flush_render", "GL_APPLE_packed_pixels", "GL_APPLE_pixel_buffer", "GL_APPLE_rgb_422",
    "GL_APPLE_row_bytes", "GL_APPLE_specular_vector", "GL_APPLE_texture_range", "GL_APPLE_transform_hint",
    "GL_APPLE_vertex_array_object", "GL_APPLE_vertex_array_range", "GL_APPLE_vertex_point_size",
    "GL_APPLE_vertex_program_evaluators", "GL_APPLE_ycbcr_422", "GL_ATI_separate_stencil",
    "GL_ATI_texture_compression_3dc", "GL_ATI_texture_env_combine3", "GL_ATI_texture_float",
    "GL_ATI_texture_mirror_once", "GL_IBM_rasterpos_clip", "GL_NV_blend_square", "GL_NV_conditional_render",
    "GL_NV_depth_clamp", "GL_NV_fog_distance", "GL_NV_light_max_exponent", "GL_NV_texgen_reflection",
    "GL_NV_texture_barrier", "GL_SGIS_generate_mipmap", "GL_SGIS_texture_edge_clamp", "GL_SGIS_texture_lod",
};

static const char *const core_extensions[] = {
    "GL_ARB_blend_func_extended", "GL_ARB_draw_buffers_blend", "GL_ARB_draw_indirect",
    "GL_ARB_ES2_compatibility", "GL_ARB_explicit_attrib_location", "GL_ARB_gpu_shader_fp64",
    "GL_ARB_gpu_shader5", "GL_ARB_instanced_arrays", "GL_ARB_internalformat_query", "GL_ARB_occlusion_query2",
    "GL_ARB_sample_shading", "GL_ARB_sampler_objects", "GL_ARB_separate_shader_objects",
    "GL_ARB_shader_bit_encoding", "GL_ARB_shader_subroutine", "GL_ARB_shading_language_include",
    "GL_ARB_tessellation_shader", "GL_ARB_texture_buffer_object_rgb32", "GL_ARB_texture_cube_map_array",
    "GL_ARB_texture_gather", "GL_ARB_texture_query_lod", "GL_ARB_texture_rgb10_a2ui",
    "GL_ARB_texture_storage", "GL_ARB_texture_swizzle", "GL_ARB_timer_query", "GL_ARB_transform_feedback2",
    "GL_ARB_transform_feedback3", "GL_ARB_vertex_attrib_64bit", "GL_ARB_vertex_type_2_10_10_10_rev",
    "GL_ARB_viewport_array", "GL_EXT_debug_label", "GL_EXT_debug_marker", "GL_EXT_depth_bounds_test",
    "GL_EXT_framebuffer_multisample_blit_scaled", "GL_EXT_texture_compression_s3tc",
    "GL_EXT_texture_filter_anisotropic", "GL_EXT_texture_mirror_clamp", "GL_EXT_texture_sRGB_decode",
    "GL_APPLE_client_storage", "GL_APPLE_container_object_shareable", "GL_APPLE_flush_render",
    "GL_APPLE_rgb_422", "GL_APPLE_row_bytes", "GL_APPLE_texture_range", "GL_ATI_texture_mirror_once",
    "GL_NV_texture_barrier",
};

struct cgl_profile_strings {
    int core;
    int major, minor;
    char version[160];
    char shading_language[16];
    // legacy: the extension list as one string
    char *legacy_list;
    // core: the extensions, pointing into core_extensions
    const char **core_list;
    GLint core_count;
};

static void freeProfileStrings(struct cgl_profile_strings *strings) {
    if (!strings)
        return;
    free(strings->legacy_list);
    free(strings->core_list);
    free(strings);
}

// The part of a host version string after the number: what follows
// "major.minor[.release] ", without a "(Core Profile)" kind of note.
static const char *version_vendor_text(const char *version) {
    const char *p = version;
    while ((*p >= '0' && *p <= '9') || *p == '.')
        p++;
    while (*p == ' ')
        p++;
    if (*p == '(') {
        const char *close = strchr(p, ')');
        p = close ? close + 1 : p + strlen(p);
        while (*p == ' ')
            p++;
    }
    return p;
}

// The extensions of the list that this framework provides itself, whatever the host has.
static int providedHere(const char *name) {
    return !strcmp(name, "GL_APPLE_client_storage") || !strcmp(name, "GL_APPLE_ycbcr_422")
        // OpenGL ES hosts lack some of the functions that take these
        || (!cgl_gles_mode && (!strcmp(name, "GL_APPLE_rgb_422") || !strcmp(name, "GL_APPLE_row_bytes")
                               || !strcmp(name, "GL_APPLE_texture_range")
                               || !strcmp(name, "GL_APPLE_vertex_array_object")
                               || !strcmp(name, "GL_APPLE_element_array") || !strcmp(name, "GL_APPLE_fence")
                               || !strcmp(name, "GL_APPLE_flush_buffer_range")));
}

static int host_list_has(const char *list, const char *name) {
    return list && has_extension(list, name);
}

// The texture environment modes of GL_ATI_texture_env_combine3 where the host lacks them, or NULL. Called with
// profile_lock held and the context current.
static struct combine3_state *combine3Of(CGLContextObj context) {
    if (!context->combine3_known) {
        const char *list = cgl_gles_mode || context->profile != 0 ? NULL : (const char *) host_glGetString(GL_EXTENSIONS);
        if (list != NULL && !has_extension(list, "GL_ATI_texture_env_combine3") && combine3_possible(list))
            context->combine3 = combine3_create();
        __atomic_store_n(&context->combine3_known, 1, __ATOMIC_RELEASE);
    }
    return context->combine3;
}

struct combine3_state *_CGLCurrentCombine3(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context == NULL)
        return NULL;
    if (__atomic_load_n(&context->combine3_known, __ATOMIC_ACQUIRE))
        return context->combine3;
    pthread_mutex_lock(&context->profile_lock);
    struct combine3_state *state = combine3Of(context);
    pthread_mutex_unlock(&context->profile_lock);
    return state;
}

void *_CGLHostFunction(const char *name) {
    return gl_native_symbol(name);
}

// Names of extensions for something that the host has under another name, with the same tokens.
static int listedAs(const char *list, const char *name) {
    if (!strcmp(name, "GL_ATI_texture_compression_3dc"))
        return !cgl_gles_mode && host_list_has(list, "GL_EXT_texture_compression_latc");
    if (!strcmp(name, "GL_EXT_texture_rectangle"))
        return host_list_has(list, "GL_ARB_texture_rectangle") || host_list_has(list, "GL_NV_texture_rectangle");
    if (!strcmp(name, "GL_SGIS_texture_edge_clamp"))
        return host_list_has(list, "GL_EXT_texture_edge_clamp");
    return 0;
}

// Works out what a context reports. Called with the context current (its
// host context answers the questions), from the thread that has it.
static struct cgl_profile_strings *makeProfileStrings(CGLContextObj context) {
    const char *hostVersion = (const char *) host_glGetString(GL_VERSION);
    int major = 0, minor = 0;
    if (!hostVersion || sscanf(hostVersion, "%d.%d", &major, &minor) != 2)
        return NULL;

    struct cgl_profile_strings *strings = calloc(1, sizeof(*strings));
    if (!strings)
        return NULL;
    strings->core = context->profile != 0;

    // QUIRK: a 3.2 core request reports the same version as a 4.1 core
    // request (the newest core version, capped at 4.1), not 3.2. Not
    // documented. Evidence: black-box observation on macOS 10.14.4 and
    // 26.7.3 (tier 2), probes in the PR's Provenance. Test:
    // cgl_profile_strings ("QUIRK test": 3.2 and 4.1 describe alike).
    int capMajor = strings->core ? 4 : 2, capMinor = 1;
    if (major > capMajor || (major == capMajor && minor > capMinor)) {
        major = capMajor;
        minor = capMinor;
    }
    strings->major = major;
    strings->minor = minor;
    const char *text = version_vendor_text(hostVersion);
    snprintf(strings->version, sizeof(strings->version), "%d.%d%s%s", major, minor, *text ? " " : "", text);

    // GLSL: 1.20 for legacy, 4.10 for core, or the host's number when it is lower.
    int glsl = strings->core ? 410 : 120;
    const char *hostGlsl = (const char *) host_glGetString(GL_SHADING_LANGUAGE_VERSION);
    int glslMajor = 0, glslMinor = 0;
    if (hostGlsl && sscanf(hostGlsl, "%d.%d", &glslMajor, &glslMinor) == 2 && glslMajor * 100 + glslMinor < glsl)
        glsl = glslMajor * 100 + glslMinor;
    snprintf(strings->shading_language, sizeof(strings->shading_language), "%d.%02d", glsl / 100, glsl % 100);

    if (!strings->core) {
        const char *hostList = (const char *) host_glGetString(GL_EXTENSIONS);
        size_t size = 1;
        for (size_t i = 0; i < sizeof(legacy_extensions) / sizeof(legacy_extensions[0]); i++)
            size += strlen(legacy_extensions[i]) + 1;
        strings->legacy_list = malloc(size);
        if (!strings->legacy_list) {
            freeProfileStrings(strings);
            return NULL;
        }
        char *out = strings->legacy_list;
        *out = '\0';
        for (size_t i = 0; i < sizeof(legacy_extensions) / sizeof(legacy_extensions[0]); i++) {
            const char *name = legacy_extensions[i];
            if (!providedHere(name) && !host_list_has(hostList, name) && !listedAs(hostList, name) &&
                !(!cgl_gles_mode && major >= 2 && !strcmp(name, "GL_ATI_separate_stencil")) &&
                !(combine3Of(context) != NULL && !strcmp(name, "GL_ATI_texture_env_combine3")))
                continue;
            size_t length = strlen(legacy_extensions[i]);
            if (out != strings->legacy_list)
                *out++ = ' ';
            memcpy(out, legacy_extensions[i], length + 1);
            out += length;
        }
    } else {
        const size_t count = sizeof(core_extensions) / sizeof(core_extensions[0]);
        strings->core_list = calloc(count, sizeof(char *));
        if (!strings->core_list) {
            freeProfileStrings(strings);
            return NULL;
        }
        GLint hostCount = 0;
        host_glGetIntegerv(GL_NUM_EXTENSIONS, &hostCount);
        for (size_t i = 0; i < count; i++) {
            if (providedHere(core_extensions[i])) {
                strings->core_list[strings->core_count++] = core_extensions[i];
                continue;
            }
            for (GLint j = 0; j < hostCount; j++) {
                const char *name = (const char *) host_glGetStringi(GL_EXTENSIONS, (GLuint) j);
                if (name && strcmp(name, core_extensions[i]) == 0) {
                    strings->core_list[strings->core_count++] = core_extensions[i];
                    break;
                }
            }
        }
    }
    return strings;
}

// The strings of the current context of this thread, or NULL when there is
// none (the host answers then, with an error or its own values).
static struct cgl_profile_strings *currentProfileStrings(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (!context)
        return NULL;
    pthread_mutex_lock(&context->profile_lock);
    if (!context->profile_strings)
        context->profile_strings = makeProfileStrings(context);
    struct cgl_profile_strings *strings = context->profile_strings;
    pthread_mutex_unlock(&context->profile_lock);
    return strings;
}

const GLubyte *override_glGetString(GLenum name) {
    if (cgl_gles_mode)
        return gles_compat_glGetString(name);
    if (name == GL_VERSION || name == GL_SHADING_LANGUAGE_VERSION || name == GL_EXTENSIONS) {
        struct cgl_profile_strings *strings = currentProfileStrings();
        if (strings) {
            if (name == GL_VERSION)
                return (const GLubyte *) strings->version;
            if (name == GL_SHADING_LANGUAGE_VERSION)
                return (const GLubyte *) strings->shading_language;
            // a core context has no extension string; the host raises GL_INVALID_ENUM
            if (!strings->core)
                return (const GLubyte *) strings->legacy_list;
        }
    }
    return host_glGetString(name);
}

const GLubyte *override_glGetStringi(GLenum name, GLuint index) {
    if (name == GL_EXTENSIONS) {
        struct cgl_profile_strings *strings = currentProfileStrings();
        if (strings && strings->core)
            return index < (GLuint) strings->core_count ? (const GLubyte *) strings->core_list[index] : host_glGetStringi(name, UINT_MAX);
        // OpenGL 2.1 has no indexed strings: nothing to return, and the host
        // is asked for an index no list has so that it raises an error.
        if (strings)
            return host_glGetStringi(name, UINT_MAX);
    }
    return host_glGetStringi(name, index);
}

static CGLContextObj singleBufferedWindow(void);
static void singleBufferedState(GLenum pname, GLint *params);
static int doubleBufferedWindow(void);

static int raiseGLError(GLenum error);

static struct vertex_element currentElement(CGLContextObj context) {
    return context->vertex_state ? vertex_get_element(context->vertex_state) : context->default_element;
}

static int appleVertexArrayValue(GLenum pname, GLuint *value) {
    if ((pname != GL_VERTEX_ARRAY_BINDING_APPLE && pname != GL_ELEMENT_ARRAY_TYPE_APPLE) || cgl_gles_mode)
        return 0;
    CGLContextObj context = gl_tls_bound;
    if (!context || context->profile != 0)
        return 0;
    if (context->in_begin) {
        raiseGLError(GL_INVALID_OPERATION);
        return -1;
    }
    *value = pname == GL_VERTEX_ARRAY_BINDING_APPLE ? vertex_binding(context->vertex_state) : currentElement(context).type;
    return 1;
}

static const GLint *applePixelStoreValue(GLenum pname) {
    if (pname != GL_UNPACK_ROW_BYTES_APPLE && pname != GL_PACK_ROW_BYTES_APPLE && pname != GL_UNPACK_CLIENT_STORAGE_APPLE)
        return NULL;
    CGLContextObj context = CGLGetCurrentContext();
    return context == NULL ? NULL : pname == GL_UNPACK_CLIENT_STORAGE_APPLE ? &context->apple_pixel_store.clientStorage
        : &context->apple_pixel_store.rowBytes[pname == GL_PACK_ROW_BYTES_APPLE];
}

void override_glGetFloatv(GLenum pname, GLfloat *params) {
    GLuint apple;
    int handled = appleVertexArrayValue(pname, &apple);
    if (handled) {
        if (handled > 0)
            *params = (GLfloat) apple;
        return;
    }
    const GLint *value = applePixelStoreValue(pname);
    if (value != NULL)
        *params = (GLfloat) *value;
    else
        host_glGetFloatv(pname, params);
}

void override_glGetDoublev(GLenum pname, GLdouble *params) {
    GLuint apple;
    int handled = appleVertexArrayValue(pname, &apple);
    if (handled) {
        if (handled > 0)
            *params = (GLdouble) apple;
        return;
    }
    const GLint *value = applePixelStoreValue(pname);
    if (value != NULL)
        *params = *value;
    else
        host_glGetDoublev(pname, params);
}

void override_glGetInteger64v(GLenum pname, GLint64 *params) {
    const GLint *value = applePixelStoreValue(pname);
    if (value != NULL)
        *params = *value;
    else
        host_glGetInteger64v(pname, params);
}

void override_glGetIntegerv(GLenum pname, GLint *params) {
    GLuint apple;
    int handled = appleVertexArrayValue(pname, &apple);
    if (handled) {
        if (handled > 0)
            *params = (GLint) apple;
        return;
    }
    const GLint *value = applePixelStoreValue(pname);
    if (value != NULL) {
        *params = *value;
        return;
    }
    if (pname == GL_MAJOR_VERSION || pname == GL_MINOR_VERSION || pname == GL_NUM_EXTENSIONS) {
        struct cgl_profile_strings *strings = currentProfileStrings();
        if (strings && strings->core) {
            *params = pname == GL_MAJOR_VERSION ? strings->major
                : pname == GL_MINOR_VERSION ? strings->minor : strings->core_count;
            return;
        }
        // These queries start with OpenGL 3.0; a 2.1 context raises
        // GL_INVALID_ENUM. The host would answer, so it is given a pname
        // that no version knows, which raises it.
        if (strings) {
            host_glGetIntegerv(0, params);
            return;
        }
    }
    host_glGetIntegerv(pname, params);
    if ((pname == GL_DOUBLEBUFFER || pname == GL_DRAW_BUFFER || pname == GL_READ_BUFFER) && singleBufferedWindow())
        singleBufferedState(pname, params);
    else if (pname == GL_DOUBLEBUFFER && doubleBufferedWindow())
        *params = GL_TRUE;
}

static enum dmabuf_import dmabuf_import(CGLContextObj context) {
    int support = atomic_load(&context->dmabuf_import);
    if (support != DMABUF_IMPORT_UNKNOWN)
        return (enum dmabuf_import) support;

    pthread_once(&image_functions_once, load_image_functions);

    support = DMABUF_IMPORT_UNSUPPORTED;
    const char *extensions = p_eglQueryString(context->egl_display, EGL_EXTENSIONS);
    if (extensions && has_extension(extensions, "EGL_EXT_image_dma_buf_import")
        && p_eglCreateImageKHR && p_eglDestroyImageKHR && p_glEGLImageTargetTexture2DOES) {
        support = has_extension(extensions, "EGL_EXT_image_dma_buf_import_modifiers")
            ? DMABUF_IMPORT_WITH_MODIFIERS : DMABUF_IMPORT_SUPPORTED;
    }
    atomic_store(&context->dmabuf_import, support);
    return (enum dmabuf_import) support;
}

// The DRM format of a plane whose pixels are in format and type, as a
// texture of internal_format, or 0 if a texture of that format cannot be
// made from the plane's memory as it is. Only formats whose GL meaning does
// not depend on how the texture is stored are taken: luminance, alpha and
// sRGB textures, for instance, are copied.
static uint32_t drmFormat(GLenum internal_format, GLenum format, GLenum type) {
    int alpha;
    switch (internal_format) {
    case GL_RGBA: case GL_RGBA8: case GL_RGBA16F:
        alpha = 1;
        break;
    case GL_RGB: case GL_RGB8: case GL_RGB16F:
        alpha = 0;
        break;
    case GL_RED: case GL_R8:
        return format == GL_RED && type == GL_UNSIGNED_BYTE ? CGL_DRM_FORMAT_R8 : 0;
    case GL_RG: case GL_RG8:
        return format == GL_RG && type == GL_UNSIGNED_BYTE ? CGL_DRM_FORMAT_GR88 : 0;
    default:
        return 0;
    }

    int halfFloat = internal_format == GL_RGBA16F || internal_format == GL_RGB16F;
    if (halfFloat != (type == GL_HALF_FLOAT))
        return 0;

    switch (format) {
    case GL_BGRA:
        switch (type) {
        case GL_UNSIGNED_BYTE:
        case GL_UNSIGNED_INT_8_8_8_8_REV:
            return alpha ? CGL_DRM_FORMAT_ARGB8888 : CGL_DRM_FORMAT_XRGB8888;
        case GL_UNSIGNED_INT_8_8_8_8:
            return alpha ? CGL_DRM_FORMAT_BGRA8888 : CGL_DRM_FORMAT_BGRX8888;
        }
        return 0;
    case GL_RGBA:
        switch (type) {
        case GL_UNSIGNED_BYTE:
        case GL_UNSIGNED_INT_8_8_8_8_REV:
            return alpha ? CGL_DRM_FORMAT_ABGR8888 : CGL_DRM_FORMAT_XBGR8888;
        case GL_UNSIGNED_INT_8_8_8_8:
            return alpha ? CGL_DRM_FORMAT_RGBA8888 : CGL_DRM_FORMAT_RGBX8888;
        case GL_HALF_FLOAT:
            return alpha ? CGL_DRM_FORMAT_ABGR16161616F : CGL_DRM_FORMAT_XBGR16161616F;
        }
        return 0;
    default:
        return 0;
    }
}

// Whether the display can use an image of the plane memory's linear layout
// (a pitch-linear dma-buf, which is what IOSurface exports) as a 2D texture
// of DRM format fourcc that GL can sample, copy from and render into. Some
// drivers import such images but accept them only as external-only
// textures: binding one to GL_TEXTURE_2D fails, and importing one with a
// plane offset or through another route can crash the driver. The
// modifiers the display lists for the format say which case it is, so
// nothing needs to be tried. Answers are kept per display and format. With
// no modifier listing to ask, the import is left to be tried.
struct linear_import_answer {
    EGLDisplay display;
    uint32_t fourcc;
    int usable;
};
#define LINEAR_IMPORT_ANSWERS 32
static struct linear_import_answer g_linearImportAnswers[LINEAR_IMPORT_ANSWERS];
static size_t g_linearImportAnswerCount;
static pthread_mutex_t g_linearImportMutex = PTHREAD_MUTEX_INITIALIZER;

static int queryLinearImportUsable(EGLDisplay display, uint32_t fourcc) {
    if (!p_eglQueryDmaBufModifiersEXT)
        return 1;
    EGLint count = 0;
    if (!p_eglQueryDmaBufModifiersEXT(display, (EGLint) fourcc, 0, NULL, NULL, &count))
        return 1;
    if (count <= 0)
        return 1;
    uint64_t *modifiers = malloc((size_t) count * sizeof(*modifiers));
    EGLBoolean *externalOnly = malloc((size_t) count * sizeof(*externalOnly));
    int usable = 1;
    if (modifiers && externalOnly) {
        EGLint returned = 0;
        if (p_eglQueryDmaBufModifiersEXT(display, (EGLint) fourcc, count, modifiers, externalOnly, &returned)) {
            usable = 0;
            for (EGLint i = 0; i < returned; i++) {
                if (modifiers[i] == CGL_DRM_FORMAT_MOD_LINEAR && !externalOnly[i])
                    usable = 1;
            }
        }
    }
    free(modifiers);
    free(externalOnly);
    return usable;
}

static int linearImportUsable(CGLContextObj context, uint32_t fourcc) {
    EGLDisplay display = context->egl_display;
    pthread_mutex_lock(&g_linearImportMutex);
    for (size_t i = 0; i < g_linearImportAnswerCount; i++) {
        if (g_linearImportAnswers[i].display == display && g_linearImportAnswers[i].fourcc == fourcc) {
            int usable = g_linearImportAnswers[i].usable;
            pthread_mutex_unlock(&g_linearImportMutex);
            return usable;
        }
    }
    pthread_mutex_unlock(&g_linearImportMutex);

    int usable = queryLinearImportUsable(display, fourcc);
    pthread_mutex_lock(&g_linearImportMutex);
    if (g_linearImportAnswerCount < LINEAR_IMPORT_ANSWERS)
        g_linearImportAnswers[g_linearImportAnswerCount++] =
            (struct linear_import_answer) { display, fourcc, usable };
    pthread_mutex_unlock(&g_linearImportMutex);
    return usable;
}

// GL errors that were pending when an import attempt began. The attempt
// may fail in the driver and raise errors of its own, which belong to no
// application call; they are cleared afterwards and the earlier ones are
// raised again, so that glGetError shows the application exactly its own.
// Only the error codes that a harmless call can raise again are kept
// (the others are rare enough that dropping them is the lesser harm).
struct gl_errors {
    unsigned enumError : 1, valueError : 1, operationError : 1;
};

static void saveGLErrors(struct gl_errors *saved) {
    memset(saved, 0, sizeof(*saved));
    // Each code has its own flag, so one call returns at most one per code.
    for (int i = 0; i < 16; i++) {
        GLenum error = glGetError();
        if (error == GL_NO_ERROR)
            break;
        if (error == GL_INVALID_ENUM)
            saved->enumError = 1;
        else if (error == GL_INVALID_VALUE)
            saved->valueError = 1;
        else if (error == GL_INVALID_OPERATION)
            saved->operationError = 1;
    }
}

static void restoreGLErrors(const struct gl_errors *saved) {
    for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; i++)
        ;
    // None of these calls changes state when it fails. An invalid uniform
    // location other than -1 is an error with or without a current program.
    if (saved->enumError)
        glDisable(0xffff);
    if (saved->valueError)
        glGenTextures(-1, NULL);
    if (saved->operationError)
        glUniform1i(-2, 0);
}

// The context has just been made current on this thread, with surface as its
// drawable (EGL_NO_SURFACE: none). Without a drawable the draw and read
// buffers are GL_NONE, as the GL specification has them for a context
// without a default framebuffer and as macOS reports them. Once the context
// has a drawable they are the drawable's buffer on macOS (GL_BACK for a
// double-buffered pixel format), also when the context was made current
// before it had one; a host EGL may instead keep them at GL_NONE then, so
// that nothing drawn reaches the drawable (Mesa on Wayland does). They are
// set when such a context first gets a drawable, unless they are no longer
// GL_NONE. The private pbuffer of a drawable-less context (see
// bindCurrentContext) is no drawable either: a host EGL may draw to it in
// GL_FRONT (Mesa on Wayland does), which shows nothing in a window, so that
// choice is replaced the same way.
static void initDefaultBuffers(CGLContextObj context, EGLSurface surface) {
    if (cgl_gles_mode || context->default_buffers == 2)
        return;
    if (surface == EGL_NO_SURFACE || surface == context->fallback_pbuffer) {
        int first = context->default_buffers == 0;
        // Set first: the queries below may bind the context again.
        context->default_buffers = 1;
        if (surface != EGL_NO_SURFACE && first) {
            host_glGetIntegerv(GL_DRAW_BUFFER, &context->viewless_draw);
            host_glGetIntegerv(GL_READ_BUFFER, &context->viewless_read);
        }
        return;
    }
    int first_without_drawable = context->default_buffers == 1;
    context->default_buffers = 2;
    if (!first_without_drawable)
        return;

    // The viewport and the scissor box of a context are those of the window it is first attached to (OpenGL
    // specification, "Controlling the viewport"). Without a drawable they were those of the private pbuffer.
    GLint viewport[4] = { 0 };
    EGLint width = 0, height = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 1 && viewport[3] <= 1
        && p_eglQuerySurface(context->egl_display, surface, EGL_WIDTH, &width)
        && p_eglQuerySurface(context->egl_display, surface, EGL_HEIGHT, &height)) {
        glViewport(0, 0, width, height);
        glScissor(0, 0, width, height);
    }

    EGLint render_buffer = EGL_BACK_BUFFER;
    p_eglQuerySurface(context->egl_display, surface, EGL_RENDER_BUFFER, &render_buffer);
    GLenum buffer = render_buffer == EGL_SINGLE_BUFFER ? GL_FRONT : GL_BACK;
    struct gl_errors saved;
    saveGLErrors(&saved);
    // The buffers belong to the default framebuffer: it is bound while they are set.
    GLint framebuffers[2] = { 0, 0 };
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffers[0]);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &framebuffers[1]);
    if (framebuffers[0] != 0)
        host_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    if (framebuffers[1] != 0)
        host_glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    GLint draw = GL_NONE, read = GL_NONE;
    host_glGetIntegerv(GL_DRAW_BUFFER, &draw);
    host_glGetIntegerv(GL_READ_BUFFER, &read);
    if (draw == GL_NONE || draw == context->viewless_draw)
        host_glDrawBuffer(buffer);
    if (read == GL_NONE || read == context->viewless_read)
        host_glReadBuffer(buffer);
    if (framebuffers[0] != 0)
        host_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint) framebuffers[0]);
    if (framebuffers[1] != 0)
        host_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) framebuffers[1]);
    restoreGLErrors(&saved);
}

#ifndef __ppc__
// An EGL image of a pitch-linear DMA-BUF of one plane at offset 0 or later.
static EGLImageKHR importLinear(EGLDisplay display, enum dmabuf_import support, uint32_t fourcc,
                                GLsizei width, GLsizei height, const _IOSurfaceDMABuf *buffer) {
    EGLint attributes[] = {
        EGL_WIDTH, width,
        EGL_HEIGHT, height,
        EGL_LINUX_DRM_FOURCC_EXT, (EGLint) fourcc,
        EGL_DMA_BUF_PLANE0_FD_EXT, buffer->fd,
        EGL_DMA_BUF_PLANE0_OFFSET_EXT, (EGLint) buffer->offset,
        EGL_DMA_BUF_PLANE0_PITCH_EXT, (EGLint) buffer->bytesPerRow,
        // Without the modifier extension, the driver assumes a linear
        // layout for memory that has no layout of its own.
        EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, (EGLint) (CGL_DRM_FORMAT_MOD_LINEAR & 0xffffffff),
        EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, (EGLint) (CGL_DRM_FORMAT_MOD_LINEAR >> 32),
        EGL_NONE,
    };
    if (support != DMABUF_IMPORT_WITH_MODIFIERS)
        attributes[12] = EGL_NONE;

    return p_eglCreateImageKHR(display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, attributes);
}

// Some drivers import a linear image whose rows are not aligned as their
// render targets have to be, and then drop everything drawn into it, with no
// GL error (seen with Mesa's nouveau on a Maxwell GPU: rows of 832 or 1216
// bytes, not of 768, 896 or 1280). No query tells the alignment, so it is
// tried once per display: a small surface whose row length has the same
// alignment is cleared through an import, and its memory is read. That is done
// in a context of its own, so none of the application's GL state is touched.
// Rows aligned to CGL_PITCH_ALWAYS_USABLE bytes satisfy every driver.
#define CGL_PITCH_ALWAYS_USABLE 256
#define CGL_PITCH_PROBE_HEIGHT 4

static IOSurfaceRef createProbeSurface(int bytesPerRow) {
    int values[] = { bytesPerRow / 4, CGL_PITCH_PROBE_HEIGHT, 4, bytesPerRow, 'BGRA' };
    const void *keys[] = { kIOSurfaceWidth, kIOSurfaceHeight, kIOSurfaceBytesPerElement,
        kIOSurfaceBytesPerRow, kIOSurfacePixelFormat };
    const void *numbers[5];
    for (int i = 0; i < 5; i++)
        numbers[i] = CFNumberCreate(NULL, kCFNumberIntType, &values[i]);
    CFDictionaryRef properties = CFDictionaryCreate(NULL, keys, numbers, 5,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOSurfaceRef surface = IOSurfaceCreate(properties);
    CFRelease(properties);
    for (int i = 0; i < 5; i++)
        CFRelease(numbers[i]);
    return surface;
}

// Returns 0 only if drawing through the import was seen to be lost.
static int probeRenderPitch(CGLContextObj context, enum dmabuf_import support, int alignment) {
    EGLDisplay display = context->egl_display;
    EGLContext (*currentContext)(void) = (void *) p_eglGetProcAddress("eglGetCurrentContext");
    EGLSurface (*currentSurface)(EGLint) = (void *) p_eglGetProcAddress("eglGetCurrentSurface");
    void (*genTextures)(GLsizei, GLuint *) = (void *) p_eglGetProcAddress("glGenTextures");
    void (*bindTexture)(GLenum, GLuint) = (void *) p_eglGetProcAddress("glBindTexture");
    void (*genFramebuffers)(GLsizei, GLuint *) = (void *) p_eglGetProcAddress("glGenFramebuffers");
    void (*bindFramebuffer)(GLenum, GLuint) = (void *) p_eglGetProcAddress("glBindFramebuffer");
    void (*framebufferTexture)(GLenum, GLenum, GLenum, GLuint, GLint) =
        (void *) p_eglGetProcAddress("glFramebufferTexture2D");
    void (*clearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = (void *) p_eglGetProcAddress("glClearColor");
    void (*clear)(GLbitfield) = (void *) p_eglGetProcAddress("glClear");
    void (*finish)(void) = (void *) p_eglGetProcAddress("glFinish");
    EGLDisplay (*currentDisplay)(void) = (void *) p_eglGetProcAddress("eglGetCurrentDisplay");
    if (!currentContext || !currentSurface || !currentDisplay || !genTextures || !bindTexture || !genFramebuffers
        || !bindFramebuffer || !framebufferTexture || !clearColor || !clear || !finish)
        return 1;

    int usable = 1, cleared = 0;
    // A row length whose lowest set bit is the alignment in question.
    IOSurfaceRef surface = createProbeSurface(2 * CGL_PITCH_ALWAYS_USABLE + alignment);
    if (surface == NULL)
        return 1;
    _IOSurfaceDMABuf buffer = { .version = _IOSURFACE_DMABUF_VERSION };
    p_eglBindAPI(EGL_OPENGL_API);
    EGLContext previous = currentContext();
    EGLDisplay previousDisplay = previous != EGL_NO_CONTEXT ? currentDisplay() : display;
    EGLSurface draw = currentSurface(EGL_DRAW), read = currentSurface(EGL_READ);
    EGLContext probe = p_eglCreateContext(display,
        contextsNeedNoConfig(display) ? EGL_NO_CONFIG_KHR : context->egl_config, EGL_NO_CONTEXT, NULL);
    if (probe != EGL_NO_CONTEXT && _IOSurfaceGetDMABuf(surface, 0, &buffer)
        && makeCurrent(CGLGetCurrentContext(), display, EGL_NO_SURFACE, EGL_NO_SURFACE, probe)) {
        EGLImageKHR image = importLinear(display, support, CGL_DRM_FORMAT_ARGB8888,
            (GLsizei) (buffer.bytesPerRow / 4), CGL_PITCH_PROBE_HEIGHT, &buffer);
        if (image != EGL_NO_IMAGE_KHR) {
            GLuint texture = 0, framebuffer = 0;
            genTextures(1, &texture);
            bindTexture(GL_TEXTURE_2D, texture);
            p_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, image);
            genFramebuffers(1, &framebuffer);
            bindFramebuffer(GL_FRAMEBUFFER, framebuffer);
            framebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
            clearColor(1, 1, 1, 1);
            clear(GL_COLOR_BUFFER_BIT);
            finish();
            cleared = 1;
            p_eglDestroyImageKHR(display, image);
        }
        makeCurrent(CGLGetCurrentContext(), previousDisplay, draw, read, previous);
    }
    // The memory is read with the caller's context current again: a lock runs
    // the framework's write-back, which looks at the current context.
    if (cleared && IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess) {
        usable = *(const uint32_t *) IOSurfaceGetBaseAddress(surface) == 0xffffffff;
        IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
    }
    // The texture and the framebuffer go with the context.
    if (probe != EGL_NO_CONTEXT)
        p_eglDestroyContext(display, probe);
    CFRelease(surface);
    return usable;
}

struct render_pitch_answer {
    EGLDisplay display;
    int alignment;
    int usable;
};
#define RENDER_PITCH_ANSWERS 32
static struct render_pitch_answer g_renderPitchAnswers[RENDER_PITCH_ANSWERS];
static size_t g_renderPitchAnswerCount;
static pthread_mutex_t g_renderPitchMutex = PTHREAD_MUTEX_INITIALIZER;

// Whether the driver draws into a linear image with rows of bytesPerRow bytes.
static int renderPitchUsable(CGLContextObj context, enum dmabuf_import support, size_t bytesPerRow) {
    int alignment = (int) (bytesPerRow & -bytesPerRow);
    if (alignment >= CGL_PITCH_ALWAYS_USABLE || alignment < 4)
        return 1;

    EGLDisplay display = context->egl_display;
    pthread_mutex_lock(&g_renderPitchMutex);
    for (size_t i = 0; i < g_renderPitchAnswerCount; i++) {
        if (g_renderPitchAnswers[i].display == display && g_renderPitchAnswers[i].alignment == alignment) {
            int usable = g_renderPitchAnswers[i].usable;
            pthread_mutex_unlock(&g_renderPitchMutex);
            return usable;
        }
    }
    int usable = probeRenderPitch(context, support, alignment);
    if (g_renderPitchAnswerCount < RENDER_PITCH_ANSWERS)
        g_renderPitchAnswers[g_renderPitchAnswerCount++] =
            (struct render_pitch_answer) { display, alignment, usable };
    pthread_mutex_unlock(&g_renderPitchMutex);
    return usable;
}
#endif

// Makes an EGL image of width x height pixels of the plane's memory in DRM
// format fourcc, or returns EGL_NO_IMAGE_KHR.
#ifdef __ppc__
static EGLImageKHR createPlaneImage(CGLContextObj context, uint32_t fourcc, GLsizei width, GLsizei height,
                                   IOSurfaceRef surface, GLuint plane) {
    return EGL_NO_IMAGE_KHR;
}
#else
static EGLImageKHR createPlaneImage(CGLContextObj context, uint32_t fourcc, GLsizei width, GLsizei height,
                                   IOSurfaceRef surface, GLuint plane) {
    enum dmabuf_import support = dmabuf_import(context);
    if (support == DMABUF_IMPORT_UNSUPPORTED)
        return EGL_NO_IMAGE_KHR;
    if (!linearImportUsable(context, fourcc))
        return EGL_NO_IMAGE_KHR;

    _IOSurfaceDMABuf buffer = { .version = _IOSURFACE_DMABUF_VERSION };
    if (!_IOSurfaceGetDMABuf(surface, plane, &buffer))
        return EGL_NO_IMAGE_KHR;
    if (buffer.offset > INT32_MAX || buffer.bytesPerRow > INT32_MAX)
        return EGL_NO_IMAGE_KHR;
    // Some GL drivers (Asahi's) ignore EGL_DMA_BUF_PLANE0_OFFSET_EXT and read the
    // buffer from its first byte, with no error: another plane's contents. A plane
    // that has a buffer of its own is at offset 0; one that is only a range of the
    // whole surface's buffer (an explicit layout that is not page aligned, a host
    // that does not export per plane) is left to the CPU copy.
    if (buffer.offset != 0)
        return EGL_NO_IMAGE_KHR;
    // The surface is then copied, as where nothing can be imported.
    if (!renderPitchUsable(context, support, buffer.bytesPerRow))
        return EGL_NO_IMAGE_KHR;

    return importLinear(context->egl_display, support, fourcc, width, height, &buffer);
}
#endif

#define CGL_MAX_NOTED_ATTACHMENTS 16

// Attaches the texture again where the current context's draw or read
// framebuffer has it as a color attachment, after its storage has been
// replaced with an EGLImage or taken away from one. The framebuffer refers
// to the texture object, so rendering should reach the new storage anyway,
// but a host driver was seen to keep rendering into the old one until the
// texture was attached again.
static void reattachTexture(CGLContextObj context, GLenum target, GLuint texture) {
    static const GLenum framebufferTargets[2] = { GL_DRAW_FRAMEBUFFER, GL_READ_FRAMEBUFFER };
    static const GLenum bindings[2] = { GL_DRAW_FRAMEBUFFER_BINDING, GL_READ_FRAMEBUFFER_BINDING };
    GLint framebuffers[2] = { 0, 0 };
    glGetIntegerv(bindings[0], &framebuffers[0]);
    glGetIntegerv(bindings[1], &framebuffers[1]);
    if (context->max_color_attachments == 0) {
        GLint max = 0;
        glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &max);
        context->max_color_attachments = max < 1 ? 1 : max > CGL_MAX_NOTED_ATTACHMENTS ? CGL_MAX_NOTED_ATTACHMENTS : max;
    }
    for (int f = 0; f < 2; f++) {
        if (framebuffers[f] == 0 || (f == 1 && framebuffers[1] == framebuffers[0]))
            continue;
        for (GLint i = 0; i < context->max_color_attachments; i++) {
            GLint type = GL_NONE, name = 0, level = 0;
            host_glGetFramebufferAttachmentParameteriv(framebufferTargets[f], GL_COLOR_ATTACHMENT0 + i,
                                                       GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
            if (type != GL_TEXTURE)
                continue;
            host_glGetFramebufferAttachmentParameteriv(framebufferTargets[f], GL_COLOR_ATTACHMENT0 + i,
                                                       GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
            if ((GLuint) name != texture)
                continue;
            host_glGetFramebufferAttachmentParameteriv(framebufferTargets[f], GL_COLOR_ATTACHMENT0 + i,
                                                       GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL, &level);
            glFramebufferTexture2D(framebufferTargets[f], GL_COLOR_ATTACHMENT0 + i, target, texture, level);
        }
    }
}

// Makes the 2D texture bound in the current context use image, which it
// destroys. Returns whether the driver took it; if not, the texture may
// have been emptied.
static int importImage(CGLContextObj context, GLenum target, GLenum internal_format,
                       GLsizei width, GLsizei height, GLenum format, GLenum type, EGLImageKHR image) {
    // The texture has the image's size afterwards only if the driver took
    // the image; it is emptied first so that its old size does not count.
    // Errors of the attempt are not the application's.
    struct gl_errors saved;
    saveGLErrors(&saved);
    host_glTexImage2D(target, 0, (GLint) internal_format, 0, 0, 0, format, type, NULL);
    p_glEGLImageTargetTexture2DOES(target, image);
    // The texture keeps the memory after the image is gone.
    p_eglDestroyImageKHR(context->egl_display, image);

    GLint importedWidth = 0, importedHeight = 0;
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_WIDTH, &importedWidth);
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_HEIGHT, &importedHeight);
    restoreGLErrors(&saved);
    return importedWidth == width && importedHeight == height;
}

// Makes the texture bound to target in the current context use the plane's
// memory. Returns 0, leaving the texture as it was, if the context, the
// surface, the target or the format do not allow that.
static int importSurfacePlane(CGLContextObj context, GLenum target, GLenum internal_format,
                              GLsizei width, GLsizei height, GLenum format, GLenum type,
                              IOSurfaceRef surface, GLuint plane) {
    // OES_EGL_image defines the import for 2D textures only.
    if (target != GL_TEXTURE_2D)
        return 0;
    uint32_t fourcc = drmFormat(internal_format, format, type);
    if (fourcc == 0)
        return 0;
    EGLImageKHR image = createPlaneImage(context, fourcc, width, height, surface, plane);
    if (image == EGL_NO_IMAGE_KHR)
        return 0;
    return importImage(context, target, internal_format, width, height, format, type, image);
}

// Makes context current on this thread for the duration of a call, with the
// thread holding its host binding: the framework's own calls into the host
// driver (the ones that do not go through the gl* exports) need it, and a
// context that is current here may have been parked, or given up after the
// last call (see gl_acquire_binding).
struct context_scope {
    CGLContextObj previous;
    // The binding was taken for this scope only (see gl_acquire_binding).
    int transient;
};

//
// A thread that has no current context or another one is given the context by
// making it current (waiting for its holder, see setCurrentContext). A thread
// whose current context it is only gets the binding back; may_wait is 0 where
// that is not the thread's own request (the callbacks of IOSurface, which run
// on whatever thread locks a surface, and the refresh when a context is made
// current or locked): it must not wait for another thread's binding, and the
// work is left undone when it cannot have it.
static CGLError enterContext(CGLContextObj context, struct context_scope *scope, int may_wait) {
    scope->previous = CGLGetCurrentContext();
    scope->transient = 0;
    if (scope->previous != context)
        return setCurrentContextEx(context, may_wait);
    if (GL_BOUND_HERE())
        return kCGLNoError;
    int acquired = acquireBinding(may_wait);
    if (acquired == 0)
        return kCGLBadContext;
    scope->transient = acquired == 2;
    return kCGLNoError;
}

static void leaveContext(CGLContextObj context, const struct context_scope *scope) {
    if (scope->previous != context) {
        // The thread's own context stays lazily current if it was.
        if (scope->previous == NULL || !setCurrentContextLazily(scope->previous))
            setCurrentContext(scope->previous);
    } else if (scope->transient) {
        gl_release_transient();
    }
}

// Rectangle textures kept in step with a surface through a shadow.

enum gpu_copy {
    GPU_COPY_UNKNOWN = 0,
    GPU_COPY_NONE,
    // glCopyImageSubData (OpenGL 4.3, ARB_copy_image).
    GPU_COPY_IMAGE,
    // glBlitFramebuffer (OpenGL 3.0, EXT_framebuffer_blit).
    GPU_COPY_BLIT,
};

// Whether the current context has an extension, asked in the way its
// version allows, so that no GL error is raised.
static int has_gl_extension(int major, const char *name) {
    if (major >= 3) {
        if (!p_glGetStringi)
            return 0;
        GLint count = 0;
        host_glGetIntegerv(GL_NUM_EXTENSIONS, &count);
        for (GLint i = 0; i < count; i++) {
            const GLubyte *extension = p_glGetStringi(GL_EXTENSIONS, (GLuint) i);
            if (extension && strcmp((const char *) extension, name) == 0)
                return 1;
        }
        return 0;
    }
    const GLubyte *extensions = host_glGetString(GL_EXTENSIONS);
    return extensions && has_extension((const char *) extensions, name);
}

// What the host's OpenGL under the current context has: 1 or 0, and -1 when no
// context is current. Private, for the frameworks that share objects with the
// host's OpenGL (QuartzCore imports the memory of Metal textures): the extensions
// a context reports are those of its profile, as on macOS.
CGL_EXPORT int _CGLHostHasExtension(const char *name) {
    if (!CGLGetCurrentContext())
        return -1;
    const char *version = (const char *) host_glGetString(GL_VERSION);
    int major = 0;
    if (!version || sscanf(version, "%d", &major) != 1)
        return -1;
    pthread_once(&image_functions_once, load_image_functions);
    return has_gl_extension(major, name);
}

// Whether the EGL device behind the display is a software renderer
// (EGL_EXT_device_query, EGL_MESA_device_software).
static int softwareEGLDevice(EGLDisplay display) {
    const char *client = p_eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    if (!client || !has_extension(client, "EGL_EXT_device_query"))
        return 0;
    typedef EGLBoolean (*query_display_attrib_proc)(EGLDisplay display, EGLint attribute, EGLAttrib *value);
    typedef const char *(*query_device_string_proc)(void *device, EGLint name);
    query_display_attrib_proc queryDisplayAttrib =
        (query_display_attrib_proc) p_eglGetProcAddress("eglQueryDisplayAttribEXT");
    query_device_string_proc queryDeviceString =
        (query_device_string_proc) p_eglGetProcAddress("eglQueryDeviceStringEXT");
    EGLAttrib device = 0;
    // EGL_DEVICE_EXT
    if (!queryDisplayAttrib || !queryDeviceString || !queryDisplayAttrib(display, 0x322C, &device) || !device)
        return 0;
    const char *extensions = queryDeviceString((void *) device, EGL_EXTENSIONS);
    return extensions && has_extension(extensions, "EGL_MESA_device_software");
}

// Whether the current context renders on the CPU. There a "GPU" copy is a
// CPU copy through the imported memory, which costs more than the plain
// CPU copy (measured on llvmpipe), so rectangle textures keep the latter.
static int softwareRenderer(CGLContextObj context) {
    const GLubyte *renderer = host_glGetString(GL_RENDERER);
    static const char *const names[] = { "llvmpipe", "lavapipe", "softpipe", "swrast", "Software Rasterizer" };
    for (size_t i = 0; renderer && i < sizeof(names) / sizeof(names[0]); i++) {
        if (strstr((const char *) renderer, names[i]))
            return 1;
    }
    return softwareEGLDevice(context->egl_display);
}

// softwareRenderer, once per context. context is current.
// Not known (the host GL has no renderer string yet, as for a context that is
// only lazily current): reported as software without remembering it, since
// finishing is the safe answer and the device query alone would take hardware
// for the answer.
static int contextIsSoftware(CGLContextObj context) {
    if (context->software_renderer == 0) {
        if (host_glGetString(GL_RENDERER) == NULL)
            return 1;
        context->software_renderer = softwareRenderer(context) ? 1 : 2;
    }
    return context->software_renderer == 1;
}

// How the current context copies between textures for rectangle textures
// kept in step with a surface; GPU_COPY_NONE on software renderers. Found
// out once per context.
static enum gpu_copy gpu_copy(CGLContextObj context) {
    if (context->gpu_copy != GPU_COPY_UNKNOWN)
        return (enum gpu_copy) context->gpu_copy;
    if (softwareRenderer(context)) {
        context->gpu_copy = GPU_COPY_NONE;
        return GPU_COPY_NONE;
    }

    int major = 0, minor = 0;
    const GLubyte *version = host_glGetString(GL_VERSION);
    if (version)
        sscanf((const char *) version, "%d.%d", &major, &minor);

    enum gpu_copy method = GPU_COPY_NONE;
    if (p_glCopyImageSubData && (major > 4 || (major == 4 && minor >= 3) || has_gl_extension(major, "GL_ARB_copy_image")))
        method = GPU_COPY_IMAGE;
    else if (p_glBlitFramebuffer && (major >= 3 || has_gl_extension(major, "GL_EXT_framebuffer_blit")))
        method = GPU_COPY_BLIT;
    context->gpu_copy = method;
    return method;
}

// Copies width x height texels of level 0 from one texture to another in
// the current context, on the GPU. The textures have formats of the same
// size. With convert, the copy goes by colour components rather than by
// bits (a blit), for textures whose formats order the components
// differently, as a GPU buffer may to the driver. Returns 0 if the context
// has no way to do it.
static int gpuCopy(CGLContextObj context, GLuint source, GLenum sourceTarget, GLuint destination,
                             GLenum destinationTarget, GLsizei width, GLsizei height, int convert) {
    enum gpu_copy method = gpu_copy(context);
    if (convert && method != GPU_COPY_NONE)
        method = p_glBlitFramebuffer ? GPU_COPY_BLIT : GPU_COPY_NONE;
    switch (method) {
    case GPU_COPY_IMAGE:
        GL_HOST_CALL(((cgl_copy_image_direct_proc) p_glCopyImageSubData)(source, sourceTarget, 0, 0, 0, 0, destination,
                                                                         destinationTarget, 0, 0, 0, 0, width, height, 1),
                     p_glCopyImageSubData(source, sourceTarget, 0, 0, 0, 0, destination, destinationTarget, 0, 0, 0, 0,
                                          width, height, 1));
        return 1;
    case GPU_COPY_BLIT:
        break;
    default:
        return 0;
    }

    // A blit goes through framebuffers and is subject to the scissor test
    // and sRGB conversion, so the application's state is put aside.
    if (context->copy_framebuffers[0] == 0)
        glGenFramebuffers(2, context->copy_framebuffers);
    GLint readFramebuffer = 0, drawFramebuffer = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
    GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    GLboolean srgb = glIsEnabled(GL_FRAMEBUFFER_SRGB);

    glDisable(GL_SCISSOR_TEST);
    if (srgb)
        glDisable(GL_FRAMEBUFFER_SRGB);
    host_glBindFramebuffer(GL_READ_FRAMEBUFFER, context->copy_framebuffers[0]);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, sourceTarget, source, 0);
    host_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, context->copy_framebuffers[1]);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, destinationTarget, destination, 0);
    GL_HOST_CALL(((cgl_blit_framebuffer_direct_proc) p_glBlitFramebuffer)(0, 0, width, height, 0, 0, width, height,
                                                                          GL_COLOR_BUFFER_BIT, GL_NEAREST),
                 p_glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST));
    // Detached again, so that the framebuffers keep no texture alive.
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, sourceTarget, 0, 0);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, destinationTarget, 0, 0);

    host_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) readFramebuffer);
    host_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint) drawFramebuffer);
    if (scissor)
        glEnable(GL_SCISSOR_TEST);
    if (srgb)
        glEnable(GL_FRAMEBUFFER_SRGB);
    return 1;
}

// GPU buffers.
//
// Some drivers can sample a DMA-BUF in the linear layout of a surface's
// memory but not render into it (it is external only to them; see
// linearImportUsable). Where such a driver renders into a surface, the
// surface gets a GPU buffer in a layout the driver renders into, from
// IOSurface (_IOSurfaceGetGPUBuffer in IOSurfacePriv.h), which keeps it in
// step with the memory. That happens the first time rendering into a
// texture specified from the surface is written back (copyBindingToSurface):
// the texture's rendering is copied into the new buffer on the GPU, and the
// texture itself is made to use the buffer, a 2D texture by import and a
// rectangle texture through a shadow imported from it. Later textures
// specified from the surface in this process use the buffer the same way.
// Completed rendering into the buffer is reported at the same points as
// rendering into imported memory, after the context has finished it, and
// IOSurface then copies it into the memory. Drivers that render into the
// linear layout never get here: their textures use the memory itself.
//
// DMA-BUFs (the surface's memory or its GPU buffer) are only ever given to
// the driver through EGL_EXT_image_dma_buf_import, always at offset 0 for
// GPU buffers, and never through glImportMemoryFdEXT: some drivers take
// only their own memory objects there and crash on a DMA-BUF.

// EGL_EXT_device_query and EGL_EXT_device_drm_render_node.
#define CGL_EGL_DEVICE_EXT 0x322C
#define CGL_EGL_DRM_RENDER_NODE_FILE_EXT 0x3377
#define CGL_MAX_MODIFIERS 64

struct render_node_answer {
    EGLDisplay display;
    char path[64];
};
#define RENDER_NODE_ANSWERS 8
static struct render_node_answer g_renderNodeAnswers[RENDER_NODE_ANSWERS];
static size_t g_renderNodeAnswerCount;
static pthread_mutex_t g_renderNodeMutex = PTHREAD_MUTEX_INITIALIZER;

static void queryRenderNode(EGLDisplay display, char *path, size_t size) {
    path[0] = '\0';
    const char *client = p_eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    if (!client || !has_extension(client, "EGL_EXT_device_query"))
        return;
    typedef EGLBoolean (*query_display_attrib_proc)(EGLDisplay display, EGLint attribute, EGLAttrib *value);
    typedef const char *(*query_device_string_proc)(void *device, EGLint name);
    query_display_attrib_proc queryDisplayAttrib =
        (query_display_attrib_proc) p_eglGetProcAddress("eglQueryDisplayAttribEXT");
    query_device_string_proc queryDeviceString =
        (query_device_string_proc) p_eglGetProcAddress("eglQueryDeviceStringEXT");
    EGLAttrib device = 0;
    if (!queryDisplayAttrib || !queryDeviceString || !queryDisplayAttrib(display, CGL_EGL_DEVICE_EXT, &device)
        || !device)
        return;
    const char *extensions = queryDeviceString((void *) device, EGL_EXTENSIONS);
    if (!extensions || !has_extension(extensions, "EGL_EXT_device_drm_render_node"))
        return;
    const char *node = queryDeviceString((void *) device, CGL_EGL_DRM_RENDER_NODE_FILE_EXT);
    if (node && strlen(node) < size)
        strcpy(path, node);
}

// The host path of the DRM render node of the context's display, or NULL.
// Answers are kept per display.
static const char *renderNode(CGLContextObj context) {
    EGLDisplay display = context->egl_display;
    const char *path = NULL;
    pthread_mutex_lock(&g_renderNodeMutex);
    for (size_t i = 0; i < g_renderNodeAnswerCount && path == NULL; i++) {
        if (g_renderNodeAnswers[i].display == display)
            path = g_renderNodeAnswers[i].path;
    }
    if (path == NULL && g_renderNodeAnswerCount < RENDER_NODE_ANSWERS) {
        struct render_node_answer *answer = &g_renderNodeAnswers[g_renderNodeAnswerCount++];
        answer->display = display;
        queryRenderNode(display, answer->path, sizeof(answer->path));
        path = answer->path;
    }
    pthread_mutex_unlock(&g_renderNodeMutex);
    return path && path[0] ? path : NULL;
}

// The layout modifiers that the display lists for fourcc as usable for
// rendering, the linear layout left out. Returns how many there are.
static size_t renderModifiers(EGLDisplay display, uint32_t fourcc, uint64_t *modifiers, size_t max) {
    if (!p_eglQueryDmaBufModifiersEXT)
        return 0;
    uint64_t listed[CGL_MAX_MODIFIERS];
    EGLBoolean externalOnly[CGL_MAX_MODIFIERS];
    EGLint count = 0;
    if (!p_eglQueryDmaBufModifiersEXT(display, (EGLint) fourcc, CGL_MAX_MODIFIERS, listed, externalOnly, &count))
        return 0;
    size_t usable = 0;
    for (EGLint i = 0; i < count && i < CGL_MAX_MODIFIERS && usable < max; i++) {
        if (!externalOnly[i] && listed[i] != CGL_DRM_FORMAT_MOD_LINEAR)
            modifiers[usable++] = listed[i];
    }
    return usable;
}

// Whether the current context renders into surfaces of DRM format fourcc
// through GPU buffers: its driver cannot render into the linear layout, can
// import other layouts, and can copy between textures on the GPU.
static int gpuBufferUsable(CGLContextObj context, uint32_t fourcc) {
    if (fourcc != CGL_DRM_FORMAT_ARGB8888 && fourcc != CGL_DRM_FORMAT_ABGR8888)
        return 0;
    if (dmabuf_import(context) != DMABUF_IMPORT_WITH_MODIFIERS || linearImportUsable(context, fourcc))
        return 0;
    // Copies to and from the buffer are blits (gpuCopy with convert).
    return gpu_copy(context) != GPU_COPY_NONE && p_glBlitFramebuffer != NULL;
}

// Fills in *buffer with the GPU buffer of the plane, made if create is set
// and the surface has none. Returns 0 if the context does not use GPU
// buffers for the format, or the surface has or can get no buffer of the
// given size that the context can render into.
#ifdef __ppc__
static int getGPUBuffer(CGLContextObj context, IOSurfaceRef surface, GLuint plane, uint32_t fourcc,
                        GLsizei width, GLsizei height, int create, _IOSurfaceGPUBuffer *buffer) {
    return 0;
}
#else
static int getGPUBuffer(CGLContextObj context, IOSurfaceRef surface, GLuint plane, uint32_t fourcc,
                        GLsizei width, GLsizei height, int create, _IOSurfaceGPUBuffer *buffer) {
    if (!gpuBufferUsable(context, fourcc))
        return 0;
    const char *node = renderNode(context);
    if (node == NULL)
        return 0;
    uint64_t modifiers[CGL_MAX_MODIFIERS];
    size_t count = renderModifiers(context->egl_display, fourcc, modifiers, CGL_MAX_MODIFIERS);
    if (count == 0)
        return 0;
    *buffer = (_IOSurfaceGPUBuffer) { .version = _IOSURFACE_GPU_BUFFER_VERSION };
    if (!_IOSurfaceGetGPUBuffer(surface, plane, node, fourcc, modifiers, count,
                                create ? _IOSURFACE_GPU_BUFFER_CREATE : 0, buffer))
        return 0;
    if (buffer->width != (uint32_t) width || buffer->height != (uint32_t) height || buffer->offset != 0
        || buffer->stride > INT32_MAX)
        return 0;
    for (size_t i = 0; i < count; i++) {
        if (modifiers[i] == buffer->modifier)
            return 1;
    }
    return 0;
}
#endif

static EGLImageKHR createGPUBufferImage(CGLContextObj context, const _IOSurfaceGPUBuffer *buffer) {
    EGLint attributes[] = {
        EGL_WIDTH, (EGLint) buffer->width,
        EGL_HEIGHT, (EGLint) buffer->height,
        EGL_LINUX_DRM_FOURCC_EXT, (EGLint) buffer->fourcc,
        EGL_DMA_BUF_PLANE0_FD_EXT, buffer->fd,
        EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
        EGL_DMA_BUF_PLANE0_PITCH_EXT, (EGLint) buffer->stride,
        EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, (EGLint) (buffer->modifier & 0xffffffff),
        EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, (EGLint) (buffer->modifier >> 32),
        EGL_NONE,
    };
    return p_eglCreateImageKHR(context->egl_display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, attributes);
}

// Makes the 2D texture bound in the current context use the GPU buffer.
static int importGPUBuffer(CGLContextObj context, GLenum internal_format, GLsizei width, GLsizei height,
                           GLenum format, GLenum type, const _IOSurfaceGPUBuffer *buffer) {
    EGLImageKHR image = createGPUBufferImage(context, buffer);
    if (image == EGL_NO_IMAGE_KHR)
        return 0;
    return importImage(context, GL_TEXTURE_2D, internal_format, width, height, format, type, image);
}

// The shadow for a rectangle texture of the plane: a binding's shadow of
// the same plane, format and size in the context, or a new 2D texture
// imported from the plane's memory, or from its GPU buffer if buffer is not
// NULL. Returns 0 if there is none.
static GLuint shadowTexture(CGLContextObj context, IOSurfaceRef surface, GLuint plane, uint32_t fourcc,
                            GLsizei width, GLsizei height, const _IOSurfaceGPUBuffer *buffer) {
    GLuint shadow = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount && shadow == 0; i++) {
        const struct surface_binding *binding = &g_surfaceBindings[i];
        if (binding->context == context && binding->shadow != 0 && binding->surface == surface
            && binding->plane == plane && binding->shadowFormat == fourcc
            && binding->width == width && binding->height == height
            && binding->gpuBuffer == (buffer != NULL))
            shadow = binding->shadow;
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    if (shadow != 0)
        return shadow;

    EGLImageKHR image = buffer ? createGPUBufferImage(context, buffer)
                               : createPlaneImage(context, fourcc, width, height, surface, plane);
    if (image == EGL_NO_IMAGE_KHR)
        return 0;
    struct gl_errors saved;
    saveGLErrors(&saved);
    GLint previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    glGenTextures(1, &shadow);
    host_glBindTexture(GL_TEXTURE_2D, shadow);
    p_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, image);
    p_eglDestroyImageKHR(context->egl_display, image);
    // Complete with one level, as copies need.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    GLint importedWidth = 0, importedHeight = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &importedWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &importedHeight);
    host_glBindTexture(GL_TEXTURE_2D, (GLuint) previous);
    if (importedWidth != width || importedHeight != height) {
        host_glDeleteTextures(1, &shadow);
        shadow = 0;
    }
    restoreGLErrors(&saved);
    return shadow;
}

// Whether a binding of the context keeps a rectangle texture in step through a shadow.
static int contextHasShadow(CGLContextObj context) {
    int found = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount && !found; i++)
        found = g_surfaceBindings[i].shadow != 0 && sharesTextures(g_surfaceBindings[i].context, context);
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    return found;
}

// Gives the rectangle texture bound to target the plane's contents through
// a shadow. Returns the shadow, or 0, leaving the texture to the CPU copy,
// if the format, the driver or the context do not allow it.
static GLuint copySurfacePlaneToRectangle(CGLContextObj context, GLenum target, GLint texture,
                                          GLenum internal_format, GLsizei width, GLsizei height,
                                          GLenum format, GLenum type, IOSurfaceRef surface,
                                          GLuint plane, const _IOSurfaceGPUBuffer *buffer,
                                          uint32_t *shadowFormat) {
    if (target != GL_TEXTURE_RECTANGLE || texture == 0)
        return 0;
    // Formats without alpha are left out: the copy would carry the
    // padding byte of the memory into the texture's alpha.
    uint32_t fourcc = drmFormat(internal_format, format, type);
    if (fourcc == 0 || fourcc == CGL_DRM_FORMAT_XRGB8888 || fourcc == CGL_DRM_FORMAT_XBGR8888
        || fourcc == CGL_DRM_FORMAT_BGRX8888 || fourcc == CGL_DRM_FORMAT_RGBX8888
        || fourcc == CGL_DRM_FORMAT_XBGR16161616F)
        return 0;
    if (dmabuf_import(context) == DMABUF_IMPORT_UNSUPPORTED || gpu_copy(context) == GPU_COPY_NONE)
        return 0;
    GLuint shadow = shadowTexture(context, surface, plane, fourcc, width, height, buffer);
    if (shadow == 0)
        return 0;

    GLint allocatedWidth = 0, allocatedHeight = 0, allocatedFormat = 0;
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_WIDTH, &allocatedWidth);
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_HEIGHT, &allocatedHeight);
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_INTERNAL_FORMAT, &allocatedFormat);
    if (allocatedWidth != width || allocatedHeight != height || allocatedFormat != (GLint) internal_format) {
        struct pixel_store saved, none = { 0, 0, 0, 0, 4 };
        savePixelStore(0, &saved);
        setPixelStore(0, &none);
        host_glTexImage2D(target, 0, (GLint) internal_format, width, height, 0, format, type, NULL);
        setPixelStore(0, &saved);
    }
    // The driver may refuse the copy, which leaves the texture without the
    // plane's contents: Asahi's GL raises an error for the copy between a
    // texture imported from a DMA-BUF and a rectangle texture, either way
    // gpuCopy makes it. The texture then keeps the CPU copy. The context stops
    // trying GPU copies only if none of its bindings has a shadow that works:
    // one that has must keep its copies in step.
    struct gl_errors saved;
    saveGLErrors(&saved);
    int copied = gpuCopy(context, shadow, GL_TEXTURE_2D, (GLuint) texture, target, width, height, buffer != NULL);
    int refused = !copied || glGetError() != GL_NO_ERROR;
    restoreGLErrors(&saved);
    if (refused) {
        if (!shadowInUseByAny(context, shadow))
            host_glDeleteTextures(1, &shadow);
        if (!contextHasShadow(context))
            context->gpu_copy = GPU_COPY_NONE;
        return 0;
    }
    *shadowFormat = fourcc;
    return shadow;
}

// Whether the rectangle texture of binding still has the size and format
// it was specified with, so that a copy from or to its shadow fits. The
// application may have respecified it since.
static int rectangleMatchesShadow(const struct surface_binding *binding) {
    GLint previous = 0, width = 0, height = 0, internalFormat = 0;
    glGetIntegerv(textureBindingQuery(binding->target), &previous);
    host_glBindTexture(binding->target, binding->texture);
    glGetTexLevelParameteriv(binding->target, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(binding->target, 0, GL_TEXTURE_HEIGHT, &height);
    glGetTexLevelParameteriv(binding->target, 0, GL_TEXTURE_INTERNAL_FORMAT, &internalFormat);
    host_glBindTexture(binding->target, (GLuint) previous);
    return width == binding->width && height == binding->height
        && internalFormat == (GLint) binding->internalFormat;
}

#ifdef __ppc__
static void refreshRectangleTextures(CGLContextObj context) {
}
#else
static void refreshRectangleTextures(CGLContextObj context) {
    for (;;) {
        // One binding at a time, as the copy runs without the lock.
        struct surface_binding binding = { 0 };
        uint32_t seed = 0;
        pthread_mutex_lock(&g_surfaceBindingsMutex);
        for (size_t i = 0; i < g_surfaceBindingCount; i++) {
            struct surface_binding *candidate = &g_surfaceBindings[i];
            if (candidate->context != context || (candidate->shadow == 0 && !candidate->gpuBuffer))
                continue;
            seed = IOSurfaceGetSeed(candidate->surface);
            uint64_t memoryVersion = _IOSurfaceGetMemoryVersion(candidate->surface);
            // The memory's version also tells of a CPU write that was still
            // going on when the seed was last read.
            if (seed != candidate->seed || (memoryVersion != candidate->memoryVersion && !candidate->dirty)) {
                candidate->seed = seed;
                candidate->memoryVersion = memoryVersion;
                binding = *candidate;
                break;
            }
        }
        pthread_mutex_unlock(&g_surfaceBindingsMutex);
        if (binding.context == NULL)
            return;
        // A GPU buffer gets what the CPU wrote in another process first.
        if (binding.gpuBuffer)
            _IOSurfaceGPUWillUse(binding.surface);
        // The copy goes to the host driver directly, so the thread must hold
        // the context's binding while it runs (a thread that only made the
        // context current, or locked it, may not yet).
        struct context_scope scope;
        if (binding.shadow != 0 && enterContext(context, &scope, 0) == kCGLNoError) {
            if (glIsTexture(binding.texture) && rectangleMatchesShadow(&binding))
                gpuCopy(context, binding.shadow, GL_TEXTURE_2D, binding.texture, binding.target,
                    binding.width, binding.height, binding.gpuBuffer);
            leaveContext(context, &scope);
        }
    }
}
#endif

static void writeBackTexture(CGLContextObj context, GLuint texture);
static int finishImportedSurface(IOSurfaceRef ioSurface, int reportBuffers);

// Set while a call of this framework that specifies a texture from a surface runs.
static __thread int t_inIOSurfaceCall;

// Copies a plane's pixels, laid out as planeForTransfer says, into the
// texture bound to target, whose storage is made first unless it is
// allocated with this size and format already.
static __thread int t_readingBack;

// Uploads a plane of the surface's memory to the texture. The memory is read under a lock: rendering that went into the
// surface's GPU buffer (a context of a GPU that has one) reaches the memory only then, and the context that is filled
// here may be one of another device, which has no other way to it.
static void uploadSurfacePlane(IOSurfaceRef surface, GLenum target, GLenum internal_format, GLsizei width,
                               GLsizei height, GLenum format, GLenum type, const void *pixels, GLint rowLength,
                               size_t rowBytes, int allocated);

static void uploadPlane(GLenum target, GLenum internal_format, GLsizei width, GLsizei height, GLenum format,
                        GLenum type, const void *pixels, GLint rowLength, size_t rowBytes, int allocated) {
    struct pixel_store saved, transfer = { 0, rowLength, 0, 0, 1 };
    savePixelStore(0, &saved);
    setPixelStore(0, &transfer);

    // A format that the host may not know is converted by the glTexSubImage2D here.
    if (!allocated && needsPixelStage(format, type)) {
        host_glTexImage2D(target, 0, (GLint) internal_format, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, NULL);
        allocated = 1;
    }
    if (rowLength == 0) {
        // Rows that are not a whole number of pixels apart go up one by one.
        if (!allocated)
            host_glTexImage2D(target, 0, (GLint) internal_format, width, height, 0, format, type, NULL);
        for (GLsizei row = 0; row < height; row++)
            glTexSubImage2D(target, 0, 0, row, width, 1, format, type, (const char *) pixels + row * rowBytes);
    } else if (allocated)
        glTexSubImage2D(target, 0, 0, 0, width, height, format, type, pixels);
    else
        host_glTexImage2D(target, 0, (GLint) internal_format, width, height, 0, format, type, pixels);

    setPixelStore(0, &saved);
}

#ifdef __ppc__
static void uploadSurfacePlane(IOSurfaceRef surface, GLenum target, GLenum internal_format, GLsizei width,
                               GLsizei height, GLenum format, GLenum type, const void *pixels, GLint rowLength,
                               size_t rowBytes, int allocated) {
}
#else
static void uploadSurfacePlane(IOSurfaceRef surface, GLenum target, GLenum internal_format, GLsizei width,
                               GLsizei height, GLenum format, GLenum type, const void *pixels, GLint rowLength,
                               size_t rowBytes, int allocated) {
    // no writeback from inside: the copy goes from the memory to the texture
    t_readingBack = 1;
    int locked = IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess;
    uploadPlane(target, internal_format, width, height, format, type, pixels, rowLength, rowBytes, allocated);
    if (locked)
        IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
    t_readingBack = 0;
}
#endif

#ifndef __ppc__ // CGLTexImageIOSurface2D is Mac OS X 10.6 API
static CGLError texImageIOSurface2D(CGLContextObj ctx, GLenum target, GLenum internal_format,
                                GLsizei width, GLsizei height, GLenum format, GLenum type,
                                IOSurfaceRef ioSurface, GLuint plane) {
    if (!ctx)
        return kCGLBadContext;
    if (!ioSurface)
        return kCGLBadAddress;
    GLenum bindingQuery = textureBindingQuery(target);
    if (!bindingQuery)
        return kCGLBadEnumeration;
    // The packed 4:2:2 formats go into RGB textures only (the combinations that CGLIOSurface.h lists); macOS 10.14.4 and
    // 26.7.3 return this error for others, and for GL_YCBCR_422_APPLE in a core context, which does not have it.
    if (needsPixelStage(format, type)
        && ((format == GL_YCBCR_422_APPLE ? ctx->profile != 0 : format != GL_RGB_422_APPLE || width % 2 != 0)
            || !packed422Type(type) || (internal_format != GL_RGB && internal_format != GL_RGB8)))
        return kCGLBadValue;

    void *pixels;
    GLint rowLength;
    size_t rowBytes, pixelBytes;
    CGLError error = planeForTransfer(ioSurface, plane, width, height, format, type, &pixels, &rowLength,
                                      &rowBytes, &pixelBytes);
    if (error != kCGLNoError)
        return error;

    // Before the contents are read: a write that ends during the copy then
    // counts as newer than the copy. The write-back of the texture's
    // rendering below is into the surface it was specified from before.
    uint64_t memoryVersion = _IOSurfaceGetMemoryVersion(ioSurface);

    struct context_scope scope;
    error = enterContext(ctx, &scope, 1);
    if (error != kCGLNoError)
        return error;

    // GL errors from the upload are left for the application to query, as
    // are errors that were pending before this call.
    GLint texture = 0;
    glGetIntegerv(bindingQuery, &texture);

    // Rendering into the texture since its last copy belongs to the surface
    // it was specified from before.
    if (texture != 0)
        writeBackTexture(ctx, (GLuint) texture);
    // A texture that used another surface's memory must have finished
    // rendering into it before it uses this one's: nothing else waits for
    // that rendering once the binding is gone.
    struct surface_binding previousBinding;
    if (texture != 0 && findSurfaceBinding(ctx, (GLuint) texture, &previousBinding) && previousBinding.imported
        && previousBinding.dirty && (previousBinding.surface != ioSurface || previousBinding.plane != plane))
        host_glFinish();

    // A texture that already uses this plane's memory in the same way is
    // left alone; it has the surface's current contents.
    GLint allocatedWidth = 0, allocatedHeight = 0, allocatedFormat = 0;
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_WIDTH, &allocatedWidth);
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_HEIGHT, &allocatedHeight);
    glGetTexLevelParameteriv(target, 0, GL_TEXTURE_INTERNAL_FORMAT, &allocatedFormat);
    int hadBinding = texture != 0 && findSurfaceBinding(ctx, (GLuint) texture, &previousBinding);
    int imported = hadBinding
        && previousBinding.imported && previousBinding.surface == ioSurface && previousBinding.plane == plane
        && previousBinding.target == target && previousBinding.internalFormat == internal_format
        && previousBinding.format == format && previousBinding.type == type
        && previousBinding.width == width && previousBinding.height == height
        && allocatedWidth == width && allocatedHeight == height;
    int gpuBuffer = imported && previousBinding.gpuBuffer;
    // The GPU buffer gets writes the CPU made in other processes.
    if (gpuBuffer)
        _IOSurfaceGPUWillUse(ioSurface);

    if (!imported && texture != 0)
        imported = importSurfacePlane(ctx, target, internal_format, width, height, format, type, ioSurface, plane);

    uint32_t shadowFormat = 0;
    GLuint shadow = 0;
    if (!imported)
        shadow = copySurfacePlaneToRectangle(ctx, target, texture, internal_format, width, height, format, type,
                                             ioSurface, plane, NULL, &shadowFormat);

    // A surface that has a GPU buffer is used through it where its memory
    // cannot be.
    _IOSurfaceGPUBuffer buffer;
    if (!imported && shadow == 0 && texture != 0
        && getGPUBuffer(ctx, ioSurface, plane, drmFormat(internal_format, format, type), width, height, 0, &buffer)) {
        _IOSurfaceGPUWillUse(ioSurface);
        if (target == GL_TEXTURE_2D)
            imported = gpuBuffer = importGPUBuffer(ctx, internal_format, width, height, format, type, &buffer);
        else
            shadow = copySurfacePlaneToRectangle(ctx, target, texture, internal_format, width, height, format,
                                                 type, ioSurface, plane, &buffer, &shadowFormat);
        gpuBuffer = imported || shadow != 0;
    }

    if (!imported && shadow == 0) {
        // The texture is filled from the surface's memory by the CPU, and no
        // lock waits for the GL work that other contexts have submitted into
        // that memory: a driver that orders its own contexts on the buffer
        // does not order this read, so do what a lock does.
        waitForFlushedWork(ioSurface);
        // A failed import may have emptied the texture. A texture that used
        // other memory gets storage of its own, so that the upload does not
        // write into that memory.
        glGetTexLevelParameteriv(target, 0, GL_TEXTURE_WIDTH, &allocatedWidth);
        glGetTexLevelParameteriv(target, 0, GL_TEXTURE_HEIGHT, &allocatedHeight);
        glGetTexLevelParameteriv(target, 0, GL_TEXTURE_INTERNAL_FORMAT, &allocatedFormat);
        if (hadBinding && previousBinding.imported)
            allocatedWidth = allocatedHeight = 0;

        int allocated = allocatedWidth == width && allocatedHeight == height
            && allocatedFormat == (GLint) internal_format;
        uploadSurfacePlane(ioSurface, target, internal_format, width, height, format, type, pixels, rowLength, rowBytes, allocated);
    }

    // The texture's storage moved to or away from a GPU buffer.
    if (texture != 0 && target == GL_TEXTURE_2D && (gpuBuffer || (hadBinding && previousBinding.gpuBuffer)))
        reattachTexture(ctx, target, (GLuint) texture);

    if (texture != 0) {
        struct surface_binding binding = {
            .context = ctx, .texture = (GLuint) texture, .target = target,
            .format = format, .type = type, .plane = plane, .surface = ioSurface,
            .seed = IOSurfaceGetSeed(ioSurface),
            .memoryVersion = memoryVersion,
            .imported = imported, .internalFormat = internal_format,
            .width = width, .height = height,
            .shadow = shadow, .shadowFormat = shadowFormat,
            .gpuBuffer = gpuBuffer,
        };
        if (!rememberSurfaceBinding(&binding)) {
            if (shadow != 0 && !shadowInUseByAny(ctx, shadow))
                host_glDeleteTextures(1, &shadow);
            error = kCGLBadAlloc;
        }
    }

    leaveContext(ctx, &scope);
    return error;
}

CGLError CGLTexImageIOSurface2D(CGLContextObj ctx, GLenum target, GLenum internal_format,
                                GLsizei width, GLsizei height, GLenum format, GLenum type,
                                IOSurfaceRef ioSurface, GLuint plane) {
    t_inIOSurfaceCall++;
    CGLError error = texImageIOSurface2D(ctx, target, internal_format, width, height, format, type, ioSurface, plane);
    t_inIOSurfaceCall--;
    return error;
}
#endif

// Set while this thread copies a texture into a surface.

// Records that the texture of binding matches its surface at seed, so it
// has nothing left to write back.
static void setBindingSeed(const struct surface_binding *binding, uint32_t seed) {
#ifdef __ppc__
    uint64_t memoryVersion = 0;
#else
    // Another write since seed was read counts as newer than the texture.
    uint64_t memoryVersion = _IOSurfaceGetMemoryVersion(binding->surface);
    if (IOSurfaceGetSeed(binding->surface) != seed)
        memoryVersion = 0;
#endif
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        if (g_surfaceBindings[i].context == binding->context
            && g_surfaceBindings[i].texture == binding->texture
            && g_surfaceBindings[i].surface == binding->surface) {
            g_surfaceBindings[i].seed = seed;
            g_surfaceBindings[i].memoryVersion = memoryVersion;
            g_surfaceBindings[i].dirty = 0;
        }
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
}

// Records how the texture of binding now uses its surface (the fields
// that moveToGPUBuffer changes).
static void updateBinding(const struct surface_binding *binding) {
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        struct surface_binding *recorded = &g_surfaceBindings[i];
        if (recorded->context == binding->context && recorded->texture == binding->texture
            && recorded->surface == binding->surface) {
            recorded->imported = binding->imported;
            recorded->gpuBuffer = binding->gpuBuffer;
            recorded->noGPUBuffer = binding->noGPUBuffer;
            recorded->shadow = binding->shadow;
            recorded->shadowFormat = binding->shadowFormat;
            recorded->seed = binding->seed;
            recorded->dirty = binding->dirty;
            break;
        }
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
}

// Gives the surface of binding, whose texture holds a copy that has been
// rendered into, a GPU buffer (see "GPU buffers"): the texture's contents
// are copied into the buffer, and the texture uses the buffer from then on,
// directly (a 2D texture) or through a shadow. The rendering is then
// reported to IOSurface. In context, which is current and shares the
// texture. Returns 0, changing nothing, if the context does not use GPU
// buffers or the surface cannot have one.
#ifdef __ppc__
static int moveToGPUBuffer(CGLContextObj context, const struct surface_binding *binding) {
    return 0;
}
#else
static int moveToGPUBuffer(CGLContextObj context, const struct surface_binding *binding) {
    if (binding->imported || binding->shadow != 0 || binding->rendered == 0 || binding->noGPUBuffer)
        return 0;
    uint32_t fourcc = drmFormat(binding->internalFormat, binding->format, binding->type);
    if (!gpuBufferUsable(context, fourcc))
        return 0;
    if (!glIsTexture(binding->texture) || !rectangleMatchesShadow(binding))
        return 0;

    struct surface_binding updated = *binding;
    _IOSurfaceGPUBuffer buffer;
    GLuint shadow = 0;
    if (getGPUBuffer(context, binding->surface, binding->plane, fourcc, binding->width, binding->height, 1,
                     &buffer))
        shadow = shadowTexture(context, binding->surface, binding->plane, fourcc, binding->width,
                               binding->height, &buffer);
    if (shadow == 0) {
        updated.noGPUBuffer = 1;
        updateBinding(&updated);
        return 0;
    }
    gpuCopy(context, binding->texture, binding->target, shadow, GL_TEXTURE_2D, binding->width,
                      binding->height, 1);

    updated.gpuBuffer = 1;
    updated.dirty = 0;
    updated.shadow = shadow;
    updated.shadowFormat = fourcc;
    if (binding->target == GL_TEXTURE_2D) {
        // The texture becomes the buffer, as a texture specified from a
        // surface that has one would; the temporary shadow goes.
        GLint previous = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        host_glBindTexture(GL_TEXTURE_2D, binding->texture);
        if (importGPUBuffer(context, binding->internalFormat, binding->width, binding->height, binding->format,
                            binding->type, &buffer)) {
            updated.imported = 1;
            updated.shadow = 0;
            updated.shadowFormat = 0;
        } else {
            // The texture may have been emptied; it keeps a copy of the
            // buffer through the shadow instead.
            struct pixel_store saved, none = { 0, 0, 0, 0, 4 };
            savePixelStore(0, &saved);
            setPixelStore(0, &none);
            host_glTexImage2D(GL_TEXTURE_2D, 0, (GLint) binding->internalFormat, binding->width, binding->height, 0,
                              binding->format, binding->type, NULL);
            setPixelStore(0, &saved);
            gpuCopy(context, shadow, GL_TEXTURE_2D, binding->texture, GL_TEXTURE_2D, binding->width,
                              binding->height, 1);
        }
        host_glBindTexture(GL_TEXTURE_2D, (GLuint) previous);
        reattachTexture(context, GL_TEXTURE_2D, binding->texture);
        if (updated.imported && !shadowInUseByAny(context, shadow))
            host_glDeleteTextures(1, &shadow);
    }

    // The rendering is in the buffer once the GPU is done; IOSurface then
    // copies it into the memory and changes the seed.
    host_glFinish();
    _IOSurfaceGPUDidWriteBuffer(binding->surface);
    updated.seed = IOSurfaceGetSeed(binding->surface);
    updateBinding(&updated);
    return 1;
}
#endif

// The most contexts whose work finishImportedSurface waits for at once.
#define MAX_FINISHED_CONTEXTS 16

// Rendering into the surface's GPU buffer through textures that context
// shares, which the context has finished, is reported to IOSurface, which
// copies it into the memory.
#ifdef __ppc__
static void reportFinishedBufferWrites(CGLContextObj context, IOSurfaceRef ioSurface) {
}
#else
static void reportFinishedBufferWrites(CGLContextObj context, IOSurfaceRef ioSurface) {
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    int report = 0;
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        struct surface_binding *binding = &g_surfaceBindings[i];
        if (binding->surface == ioSurface && binding->gpuBuffer && binding->unflushed
            && sharesTextures(binding->context, context)) {
            binding->unflushed = 0;
            report = 1;
        }
    }
    if (report)
        _IOSurfaceGPUDidWriteBuffer(ioSurface);
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
}
#endif

// Waits for the GL work of the contexts that have textures using the
// surface's memory or GPU buffer, so that it holds their rendering, and with
// reportBuffers, has the rendering in the GPU buffer copied into the memory.
// A context current on another thread cannot be made current here and is
// skipped; its application flushes it before handing the surface on, as on
// macOS. Returns whether the surface has any such texture.
static int finishImportedSurface(IOSurfaceRef ioSurface, int reportBuffers) {
    CGLContextObj contexts[MAX_FINISHED_CONTEXTS];
    size_t count = 0;
    int found = 0;

    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        if (g_surfaceBindings[i].surface != ioSurface || !g_surfaceBindings[i].imported)
            continue;
        found = 1;
        size_t j;
        for (j = 0; j < count && contexts[j] != g_surfaceBindings[i].context; j++)
            ;
        if (j == count && count < MAX_FINISHED_CONTEXTS)
            contexts[count++] = CGLRetainContext(g_surfaceBindings[i].context);
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);

    for (size_t i = 0; i < count; i++) {
        struct context_scope scope;
        if (enterContext(contexts[i], &scope, 0) == kCGLNoError) {
            host_glFinish();
            leaveContext(contexts[i], &scope);
            if (reportBuffers)
                reportFinishedBufferWrites(contexts[i], ioSurface);
        }
        CGLReleaseContext(contexts[i]);
    }
    return found;
}

// Copies the texture of binding, which holds a copy of its surface, into
// the surface, in context, which is current and shares the texture. On the
// GPU through the shadow if there is one, else through the CPU.
#ifdef __ppc__
static CGLError copyBindingToSurface(CGLContextObj context, const struct surface_binding *binding) {
    return kCGLBadAddress;
}
#else
static CGLError copyBindingToSurface(CGLContextObj context, const struct surface_binding *binding) {
    IOSurfaceRef ioSurface = binding->surface;
    if (moveToGPUBuffer(context, binding))
        return kCGLNoError;
    if (binding->shadow != 0) {
        // The shadow is the surface's memory: the copy lands there once the
        // GPU is done, and a lock marks the surface modified, as the CPU
        // copy does. A texture respecified since is left alone.
        if (!glIsTexture(binding->texture) || !rectangleMatchesShadow(binding))
            return kCGLBadValue;
        gpuCopy(context, binding->texture, binding->target, binding->shadow, GL_TEXTURE_2D,
                          binding->width, binding->height, binding->gpuBuffer);
        host_glFinish();
        if (binding->gpuBuffer) {
            // The shadow is the GPU buffer, which IOSurface copies into the
            // memory.
            _IOSurfaceGPUDidWriteBuffer(ioSurface);
            setBindingSeed(binding, IOSurfaceGetSeed(ioSurface));
            return kCGLNoError;
        }
        uint32_t seed = 0;
        t_readingBack = 1;
        IOSurfaceLock(ioSurface, 0, NULL);
        IOSurfaceUnlock(ioSurface, 0, &seed);
        t_readingBack = 0;
        setBindingSeed(binding, seed);
        return kCGLNoError;
    }

    if (!glIsTexture(binding->texture))
        return kCGLBadValue;
    GLenum bindingQuery = textureBindingQuery(binding->target);
    GLint oldTexture = 0, width = 0, height = 0;
    glGetIntegerv(bindingQuery, &oldTexture);
    host_glBindTexture(binding->target, binding->texture);
    glGetTexLevelParameteriv(binding->target, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(binding->target, 0, GL_TEXTURE_HEIGHT, &height);

    // The texture may have been respecified since; it must still fit.
    void *pixels;
    GLint rowLength;
    size_t rowBytes, pixelBytes;
    CGLError error = planeForTransfer(ioSurface, binding->plane, width, height, binding->format, binding->type,
                                      &pixels, &rowLength, &rowBytes, &pixelBytes);
    if (error == kCGLNoError) {
        struct pixel_store saved, transfer = { 0, rowLength, 0, 0, 1 };
        savePixelStore(1, &saved);
        setPixelStore(1, &transfer);
        uint32_t seed = 0;
        t_readingBack = 1;
        IOSurfaceLock(ioSurface, 0, NULL);
        if (rowLength == 0) {
            // Rows that are not a whole number of pixels apart: read the
            // texture packed and copy the rows to where they belong.
            size_t packedRow = (size_t) width * pixelBytes;
            uint8_t *packed = malloc(packedRow * (size_t) height);
            if (packed != NULL) {
                glGetTexImage(binding->target, 0, binding->format, binding->type, packed);
                for (GLint row = 0; row < height; row++)
                    memcpy((uint8_t *) pixels + row * rowBytes, packed + row * packedRow, packedRow);
                free(packed);
            }
        } else {
            glGetTexImage(binding->target, 0, binding->format, binding->type, pixels);
        }
        IOSurfaceUnlock(ioSurface, 0, &seed);
        t_readingBack = 0;
        setPixelStore(1, &saved);
        setBindingSeed(binding, seed);
    }

    host_glBindTexture(binding->target, (GLuint) oldTexture);
    return error;
}
#endif

// Brings GL rendering on ioSurface into the surface's memory. Textures that
// use the memory itself only need their contexts' work to finish. A texture
// that holds a copy is copied into the surface: the one last rendered into
// (see "Writing GL rendering back into surfaces"), or, if none has been and
// no texture uses the memory, the one last specified from the surface.
// With onlyIfUnmodified, not if
// the CPU has written the surface since the texture last matched it, as
// its contents are newer then.
#ifdef __ppc__
static CGLError readBackSurface(IOSurfaceRef ioSurface, int onlyIfUnmodified) {
    return kCGLBadAddress;
}
#else
static CGLError readBackSurface(IOSurfaceRef ioSurface, int onlyIfUnmodified) {
    waitForFlushedWork(ioSurface);
    int imported = finishImportedSurface(ioSurface, 1);

    struct surface_binding binding = { 0 };
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    size_t chosen = SIZE_MAX;
    for (size_t i = g_surfaceBindingCount; i-- > 0; ) {
        if (g_surfaceBindings[i].surface != ioSurface || g_surfaceBindings[i].imported)
            continue;
        if (chosen == SIZE_MAX || g_surfaceBindings[i].rendered > g_surfaceBindings[chosen].rendered)
            chosen = i;
    }
    if (chosen != SIZE_MAX)
        binding = g_surfaceBindings[chosen];
    if (binding.context && onlyIfUnmodified && IOSurfaceGetSeed(ioSurface) != binding.seed)
        binding.context = NULL;
    // Where textures use the surface's memory, the memory has their
    // rendering, and a copy not rendered into since it was last copied
    // holds nothing newer.
    if (binding.context && imported && !binding.dirty)
        binding.context = NULL;
    // A texture whose rendering has been noted and written back since holds
    // nothing newer either. Other textures are copied, so that changes made
    // in other ways (glTexSubImage2D, glCopyTexSubImage2D) reach the surface.
    if (binding.context && onlyIfUnmodified && binding.rendered != 0 && !binding.dirty)
        binding.context = NULL;
    // A texture GL never rendered into holds nothing newer than rendering
    // another API has made into a copy of its own and not yet written back
    // (Metal without a DMA-BUF): copying the texture would overwrite it.
    if (binding.context && onlyIfUnmodified && binding.rendered == 0 && _IOSurfaceHasPendingGPUWrite(ioSurface))
        binding.context = NULL;
    if (binding.context)
        CGLRetainContext(binding.context);
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    if (!binding.context) {
        if (!imported)
            return kCGLBadValue;
        // An explicit readback marks the surface modified, as a copy does.
        if (!onlyIfUnmodified) {
            t_readingBack = 1;
            IOSurfaceLock(ioSurface, 0, NULL);
            IOSurfaceUnlock(ioSurface, 0, NULL);
            t_readingBack = 0;
        }
        return kCGLNoError;
    }

    // A context current here that shares the texture copies it without a
    // switch; otherwise the binding's own context is made current.
    CGLContextObj current = CGLGetCurrentContext();
    CGLContextObj copier = current && sharesTextures(current, binding.context) ? current : binding.context;
    struct context_scope scope;
    CGLError error = enterContext(copier, &scope, 0);
    if (error == kCGLNoError) {
        error = copyBindingToSurface(copier, &binding);
        leaveContext(copier, &scope);
    }
    CGLReleaseContext(binding.context);
    return error;
}
#endif

#ifndef __ppc__ // no IOSurface on ppc
CGLError CGLReadbackIOSurface(IOSurfaceRef ioSurface) {
    if (!ioSurface)
        return kCGLBadAddress;
    return readBackSurface(ioSurface, 0);
}
#endif

// IOSurface's writeback callback. Rendering into textures that use the
// surface's memory is waited for. A texture that holds a copy has the GPU's
// rendering, so it is copied into the surface unless the CPU has written
// the surface since. A surface with no texture, or one this thread is
// already copying into, is left alone.
static void noteDrawFramebuffer(CGLContextObj context);

static void writeBackSurface(IOSurfaceRef ioSurface) {
    if (t_readingBack)
        return;
    // Rendering of this thread's context is noted first, so that the
    // texture last rendered into is the one copied.
    // (The query goes to the host driver directly: the thread must hold the
    // binding of its current context, which a lock of the surface may find
    // given up.)
    CGLContextObj current = CGLGetCurrentContext();
    struct context_scope scope;
    if (current != NULL && enterContext(current, &scope, 0) == kCGLNoError) {
        noteDrawFramebuffer(current);
        leaveContext(current, &scope);
    }
    readBackSurface(ioSurface, 1);
}

// IOSurface's finish callback, before a lock with kIOSurfaceLockAvoidSync:
// rendering into textures that use the surface's memory is waited for, and
// nothing is copied.
static void finishSurface(IOSurfaceRef ioSurface) {
    if (t_readingBack)
        return;
    waitForFlushedWork(ioSurface);
    // Inside one of this framework's own calls the thread's context binding is
    // in use, and making another context current there would leave it unbound
    // afterwards; the fence has done what can be done.
    if (!t_inIOSurfaceCall)
        finishImportedSurface(ioSurface, 0);
}

// Writing GL rendering back into surfaces.
//
// On macOS the surface is the storage of a texture specified from it, so
// rendering into the texture is in the surface for the CPU and for other
// contexts and processes once the producer has flushed it, whatever happens
// to the texture afterwards. A texture that holds a copy of its surface has
// the rendering only in the texture, so this framework copies it into the
// surface:
//  - when a context that shares the texture calls glFlush, glFinish,
//    glFenceSync or CGLFlushDrawable;
//  - before the texture is deleted (glDeleteTextures), or its level 0 is
//    given other contents (glTexImage2D, which the host carries out, while
//    on macOS the texture keeps the surface) or specified from another
//    surface (CGLTexImageIOSurface2D).
// Only textures that may have been rendered into since their last copy are
// copied, once each. Rendering is noted, without following individual
// draws, when the texture is a color attachment of the context's draw
// framebuffer at one of these calls, when another draw framebuffer is
// bound, when the framebuffer is deleted, and before a lock of the
// surface. The copy keeps to the rule of the copy before a lock: a CPU write
// made since the texture last matched the surface is newer and is kept.
//
// The copy is made in the calling context, which shares the texture, so
// that no other context has to be made current.
//
// IOSurface is told about the rendering as it is noted. Rendering into a
// copy is reported with _IOSurfaceGPUDidWrite, so that a lock with
// kIOSurfaceLockAvoidSync fails until the copy has been written back.
// Rendering into a surface's memory is reported with
// _IOSurfaceGPUDidWriteMemory at the next of these calls, so that the seed
// changes, as it does on macOS when a flush makes rendering into a surface
// visible. A lock with kIOSurfaceLockAvoidSync waits for that rendering
// (the finish callback) but copies nothing.

// The most color attachments of one framebuffer that are looked at.

// Whether a context that shares textures with context has a texture
// specified from a surface.
static int sharesBinding(CGLContextObj context) {
    int found = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount && !found; i++)
        found = sharesTextures(g_surfaceBindings[i].context, context);
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    return found;
}

// The current context, if there may be anything for it to write back.
#define CGL_MAX_BUFFER_SIZE 16384

// Surface textures (aglSurfaceTexture). The reference has the call act "like" glTexImage2D, with "the surface
// contents as the source data for the texture". The texture stays tied to the surface: Apple's sample for the call
// (AGLSurfaceTexture) makes it once, then draws into the source again and again and only binds the texture to show
// the new frames, and programs rely on that.
//
// What a source context has drawn is taken when it flushes, finishes, swaps or is left for another context, and a
// texture of it gets that at the next glBindTexture, or when a context of its share group is made current, so it does
// not matter whether the program binds it again.
// QUIRK: the reference says nothing about later frames. Evidence: Apple's AGLSurfaceTexture sample (tier 1), which
// binds the texture before every use; that a binding made before the source drew shows the new frame too is an
// inference. Test: tests/src/agl_surface_texture.c (followsSource).
struct surface_image {
    pthread_mutex_t lock;
    atomic_int references;
    unsigned char *pixels;
    GLsizei width, height;
    // Changes with each frame taken.
    uint64_t generation;
    // The drawable that the frame was taken from.
    EGLSurface surface;
    // A context of another EGL display reads the frames, which an EGL image of this one cannot give it.
    int cpu_only;
    // Where the driver allows it, the frame stays on the GPU instead of in pixels: an EGL image, which every
    // context of the display can read whether or not it shares objects with the source, and the fence of the copy
    // into it. The image is kept from frame to frame and remade when the size changes.
    int on_gpu;
    EGLDisplay display;
    EGLImageKHR gpu_image;
    EGLSyncKHR gpu_fence;
    GLsizei gpu_width, gpu_height;
};

struct surface_texture {
    uint64_t share_group;
    GLuint texture;
    // The target of glTexImage2D: a face of a cube map, not the cube map.
    GLenum target;
    GLint internal_format;
    struct surface_image *image;
    // The frame and size the texture has.
    uint64_t generation;
    GLsizei width, height;
};

static struct surface_texture *g_surfaceTextures;
static atomic_size_t g_surfaceTextureCount;
static size_t g_surfaceTextureCapacity;
static pthread_mutex_t g_surfaceTexturesMutex = PTHREAD_MUTEX_INITIALIZER;

static void releaseSurfaceImage(struct surface_image *image) {
    if (image == NULL || atomic_fetch_sub(&image->references, 1) != 1)
        return;
    pthread_mutex_destroy(&image->lock);
#ifndef __ppc__
    if (image->gpu_fence != EGL_NO_SYNC_KHR)
        p_eglDestroySyncKHR(image->display, image->gpu_fence);
    if (image->gpu_image != EGL_NO_IMAGE_KHR)
        p_eglDestroyImageKHR(image->display, image->gpu_image);
#endif
    free(image->pixels);
    free(image);
}

static int isCubeFace(GLenum target) {
    return target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z;
}

static GLenum bindingTarget(GLenum target) {
    return isCubeFace(target) ? GL_TEXTURE_CUBE_MAP : target;
}

// Called with g_surfaceTexturesMutex held.
static void removeSurfaceTexture(size_t index) {
    releaseSurfaceImage(g_surfaceTextures[index].image);
    size_t count = atomic_load(&g_surfaceTextureCount) - 1;
    g_surfaceTextures[index] = g_surfaceTextures[count];
    atomic_store(&g_surfaceTextureCount, count);
}

// Unties the texture (one face of it, or all with target 0) from its surface.
static void forgetSurfaceTexture(uint64_t share_group, GLuint texture, GLenum target) {
    if (atomic_load_explicit(&g_surfaceTextureCount, memory_order_relaxed) == 0)
        return;
    pthread_mutex_lock(&g_surfaceTexturesMutex);
    for (size_t i = atomic_load(&g_surfaceTextureCount); i-- > 0;) {
        struct surface_texture *tied = &g_surfaceTextures[i];
        if (tied->share_group == share_group && tied->texture == texture && (target == 0 || tied->target == target))
            removeSurfaceTexture(i);
    }
    pthread_mutex_unlock(&g_surfaceTexturesMutex);
}

static void forgetRespecifiedSurfaceTexture(GLenum target, GLint level) {
    if (level != 0 || atomic_load_explicit(&g_surfaceTextureCount, memory_order_relaxed) == 0)
        return;
    CGLContextObj context = CGLGetCurrentContext();
    GLenum binding = bindingTarget(target);
    GLenum query = binding == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_BINDING_CUBE_MAP : textureBindingQuery(binding);
    GLint texture = 0;
    if (context == NULL || query == 0)
        return;
    glGetIntegerv(query, &texture);
    if (texture != 0)
        forgetSurfaceTexture(context->share_group, (GLuint) texture, target);
}

static void forgetTextureRanges(CGLContextObj context, GLuint texture, int last);

// A released context gives no more frames, and the textures of its share group go with the last context of it.
static void forgetContextSurfaceTextures(CGLContextObj context) {
    int shared = 0;
    pthread_mutex_lock(&g_activeContextsMutex);
    for (CGLContextObj other = g_activeContexts; other != NULL; other = other->next_active) {
        if (other != context && other->share_group == context->share_group)
            shared = 1;
    }
    pthread_mutex_unlock(&g_activeContextsMutex);
    forgetTextureRanges(context, 0, !shared);
    pthread_mutex_lock(&g_surfaceTexturesMutex);
    for (size_t i = atomic_load(&g_surfaceTextureCount); i-- > 0;) {
        if ((context->surface_image != NULL && g_surfaceTextures[i].image == context->surface_image)
            || (!shared && g_surfaceTextures[i].share_group == context->share_group))
            removeSurfaceTexture(i);
    }
    pthread_mutex_unlock(&g_surfaceTexturesMutex);
    releaseSurfaceImage(context->surface_image);
    context->surface_image = NULL;
}

// QUIRK: a surface texture has the top row of the window at t = 0, not the bottom row as glTexImage2D of a
// glReadPixels would. Not documented (the AGL reference and Apple's samples do not say). Evidence: inference only, not
// observed on macOS: programs that use the call draw into the source window with a projection flipped vertically,
// and their picture comes out upright only that way. Approved by the maintainer on 2026-12-26; a run on a Mac with a
// 32-bit window drawable would settle it. Test: tests/src/agl_surface_texture.c (takeAndCheck).
static void topRowFirst(unsigned char *pixels, size_t width, size_t height) {
    size_t row = width * 4;
    for (size_t top = 0, bottom = height - 1; top < bottom; top++, bottom--) {
        unsigned char *a = pixels + top * row, *b = pixels + bottom * row;
        for (size_t i = 0; i < row; i++) {
            unsigned char kept = a[i];
            a[i] = b[i];
            b[i] = kept;
        }
    }
}

// Reads the back buffer of the current context's drawable as RGBA, in the row order of a surface texture.
static void readDrawablePixels(GLsizei width, GLsizei height, unsigned char *pixels) {
    struct pixel_store saved, plain = { 0, 0, 0, 0, 1 };
    GLint read_framebuffer = 0, read_buffer = GL_BACK;
    savePixelStore(1, &saved);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_framebuffer);
    if (read_framebuffer != 0)
        host_glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    host_glGetIntegerv(GL_READ_BUFFER, &read_buffer);
    host_glReadBuffer(GL_BACK);
    setPixelStore(1, &plain);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    setPixelStore(1, &saved);
    host_glReadBuffer((GLenum) read_buffer);
    if (read_framebuffer != 0)
        host_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) read_framebuffer);
    topRowFirst(pixels, (size_t) width, (size_t) height);
}

// The size of the context's window or view, if it has one: a pixel buffer, an off-screen buffer and a full-screen
// window are drawables, but not windowed ones, and a context that was never given a drawable draws to a placeholder.
static int windowedDrawableSize(CGLContextObj context, EGLint *width, EGLint *height) {
    pthread_mutex_lock(&context->lock);
    EGLSurface surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    int windowed = surface != EGL_NO_SURFACE && surface != context->fallback_pbuffer
        && surface != context->pbuffer_surface && surface != context->offscreen_surface
        && surface != context->fullscreen_surface;
    pthread_mutex_unlock(&context->lock);
    return windowed && p_eglQuerySurface(context->egl_display, surface, EGL_WIDTH, width)
        && p_eglQuerySurface(context->egl_display, surface, EGL_HEIGHT, height) && *width > 0 && *height > 0
        && *width <= CGL_MAX_BUFFER_SIZE && *height <= CGL_MAX_BUFFER_SIZE;
}

// The frames of a surface stay on the GPU where a copy there is possible and cheaper than reading the pixels back,
// which waits for the drawing to finish and moves them twice. The PowerPC slice reads them back.
enum surface_copy {
    SURFACE_COPY_UNKNOWN = 0,
    SURFACE_COPY_CPU,
    SURFACE_COPY_GPU,
};

#ifndef __ppc__
static enum surface_copy surfaceCopyOf(CGLContextObj context) {
    if (context->surface_copy != SURFACE_COPY_UNKNOWN)
        return (enum surface_copy) context->surface_copy;
    pthread_once(&image_functions_once, load_image_functions);
    context->surface_copy = SURFACE_COPY_CPU;
    const char *egl = p_eglQueryString(context->egl_display, EGL_EXTENSIONS);
    const char *version = (const char *) host_glGetString(GL_VERSION);
    int major = 0;
    // A multisampled drawable cannot be copied upside down, which the row order of a surface texture needs. On a
    // software renderer the copy through the image costs more than reading the pixels.
    GLint samples = 0;
    host_glGetIntegerv(GL_SAMPLE_BUFFERS, &samples);
    if (!cgl_gles_mode && samples == 0 && version && sscanf(version, "%d", &major) == 1 && egl
        && has_extension(egl, "EGL_KHR_gl_texture_2D_image") && has_extension(egl, "EGL_KHR_fence_sync")
        && p_eglCreateImageKHR && p_eglDestroyImageKHR && p_eglCreateSyncKHR && p_eglDestroySyncKHR
        && p_eglClientWaitSyncKHR && p_glBlitFramebuffer && p_glEGLImageTargetTexture2DOES
        && (major >= 3 || has_gl_extension(major, "GL_EXT_framebuffer_blit"))
        && has_gl_extension(major, "GL_OES_EGL_image") && !softwareRenderer(context))
        context->surface_copy = SURFACE_COPY_GPU;
    return (enum surface_copy) context->surface_copy;
}

// A texture of the current context with the storage of the image, for the time of one copy (deleting it leaves the
// image as it is). Its framebuffer attachment is the read framebuffer on return; endImageTexture() undoes both.
struct image_texture {
    GLuint texture;
    GLint read_framebuffer, draw_framebuffer;
};

static void beginImageTexture(CGLContextObj context, EGLImageKHR image, GLenum framebuffer,
                              struct image_texture *use) {
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGenTextures(1, &use->texture);
    host_glBindTexture(GL_TEXTURE_2D, use->texture);
    p_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, image);
    host_glBindTexture(GL_TEXTURE_2D, (GLuint) bound);
    if (context->copy_framebuffers[0] == 0)
        glGenFramebuffers(2, context->copy_framebuffers);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &use->read_framebuffer);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &use->draw_framebuffer);
    host_glBindFramebuffer(framebuffer,
                           context->copy_framebuffers[framebuffer == GL_READ_FRAMEBUFFER ? 0 : 1]);
    glFramebufferTexture2D(framebuffer, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, use->texture, 0);
}

static void endImageTexture(GLenum framebuffer, const struct image_texture *use) {
    // detached, so that the framebuffer keeps no texture alive
    glFramebufferTexture2D(framebuffer, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    host_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) use->read_framebuffer);
    host_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint) use->draw_framebuffer);
    host_glDeleteTextures(1, &use->texture);
}

// Makes the image of a frame of this size, with the context current.
static int makeSurfaceGPUImage(CGLContextObj context, struct surface_image *image, GLsizei width, GLsizei height) {
    if (image->gpu_image != EGL_NO_IMAGE_KHR && image->display == context->egl_display
        && image->gpu_width == width && image->gpu_height == height)
        return 1;
    if (image->gpu_image != EGL_NO_IMAGE_KHR) {
        p_eglDestroyImageKHR(image->display, image->gpu_image);
        image->gpu_image = EGL_NO_IMAGE_KHR;
    }
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    host_glBindTexture(GL_TEXTURE_2D, texture);
    struct pixel_store saved, plain = { 0, 0, 0, 0, 1 };
    savePixelStore(0, &saved);
    setPixelStore(0, &plain);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    host_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    setPixelStore(0, &saved);
    const EGLint attributes[] = { EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE };
    image->display = context->egl_display;
    image->gpu_image = p_eglCreateImageKHR(context->egl_display, context->egl_context, EGL_GL_TEXTURE_2D_KHR,
                                           (EGLClientBuffer) (uintptr_t) texture, attributes);
    image->gpu_width = width;
    image->gpu_height = height;
    host_glBindTexture(GL_TEXTURE_2D, (GLuint) bound);
    host_glDeleteTextures(1, &texture);
    return image->gpu_image != EGL_NO_IMAGE_KHR;
}

// Copies the back buffer of the current context's drawable into the image, upside down: the row order of a surface
// texture. Called with image->lock held.
static int captureSurfaceOnGPU(CGLContextObj context, struct surface_image *image, GLsizei width, GLsizei height) {
    struct gl_errors errors;
    saveGLErrors(&errors);
    int made = makeSurfaceGPUImage(context, image, width, height);
    if (made) {
        struct image_texture use;
        beginImageTexture(context, image->gpu_image, GL_DRAW_FRAMEBUFFER, &use);
        GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST), srgb = glIsEnabled(GL_FRAMEBUFFER_SRGB);
        glDisable(GL_SCISSOR_TEST);
        if (srgb)
            glDisable(GL_FRAMEBUFFER_SRGB);
        GLint read_buffer = GL_BACK;
        host_glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        host_glGetIntegerv(GL_READ_BUFFER, &read_buffer);
        host_glReadBuffer(GL_BACK);
        GL_HOST_CALL(((cgl_blit_framebuffer_direct_proc) p_glBlitFramebuffer)(0, 0, width, height, 0, height, width, 0,
                                                                              GL_COLOR_BUFFER_BIT, GL_NEAREST),
                     p_glBlitFramebuffer(0, 0, width, height, 0, height, width, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST));
        host_glReadBuffer((GLenum) read_buffer);
        endImageTexture(GL_DRAW_FRAMEBUFFER, &use);
        if (scissor)
            glEnable(GL_SCISSOR_TEST);
        if (srgb)
            glEnable(GL_FRAMEBUFFER_SRGB);
        if (image->gpu_fence != EGL_NO_SYNC_KHR)
            p_eglDestroySyncKHR(image->display, image->gpu_fence);
        image->gpu_fence = p_eglCreateSyncKHR(image->display, EGL_SYNC_FENCE_KHR, NULL);
        // another context can wait for the fence once it is submitted
        host_glFlush();
        if (image->gpu_fence == EGL_NO_SYNC_KHR)
            host_glFinish();
    }
    restoreGLErrors(&errors);
    return made;
}

// Gives level 0 of the texture bound to target in the current context the frame of the image. Called with
// image->lock held.
static void copySurfaceImageOnGPU(CGLContextObj context, struct surface_image *image, GLenum target,
                                  GLint internal_format, int respecify) {
    pthread_once(&image_functions_once, load_image_functions);
    struct gl_errors errors;
    saveGLErrors(&errors);
    if (image->gpu_fence != EGL_NO_SYNC_KHR
        && !(p_eglWaitSyncKHR && p_eglWaitSyncKHR(image->display, image->gpu_fence, 0) == EGL_TRUE))
        p_eglClientWaitSyncKHR(image->display, image->gpu_fence, 0, EGL_FOREVER_KHR);
    struct image_texture use;
    beginImageTexture(context, image->gpu_image, GL_READ_FRAMEBUFFER, &use);
    if (respecify) {
        struct pixel_store saved, plain = { 0, 0, 0, 0, 1 };
        savePixelStore(0, &saved);
        setPixelStore(0, &plain);
        host_glTexImage2D(target, 0, internal_format, image->width, image->height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                          NULL);
        setPixelStore(0, &saved);
    }
    glCopyTexSubImage2D(target, 0, 0, 0, 0, 0, image->width, image->height);
    endImageTexture(GL_READ_FRAMEBUFFER, &use);
    restoreGLErrors(&errors);
}
#endif

// Takes what the current context has drawn, if a texture is tied to it and something was drawn since the last time.
static void captureSurfaceImage(CGLContextObj context) {
    struct surface_image *image = context->surface_image;
    EGLint width = 0, height = 0;
    // after a swap the back buffer is undefined: the frame taken before the swap stays
    if (image == NULL || context->back_undefined || atomic_load(&image->references) < 2
        || !windowedDrawableSize(context, &width, &height))
        return;
    EGLSurface surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    pthread_mutex_lock(&image->lock);
    // a flush and leaving the context take the same frame, which is not to be copied twice
    if (!context->surface_stale && surface == image->surface && width == image->width && height == image->height) {
        pthread_mutex_unlock(&image->lock);
        return;
    }
    context->surface_stale = 0;
    image->surface = surface;
#ifndef __ppc__
    if (!image->cpu_only && surfaceCopyOf(context) == SURFACE_COPY_GPU && captureSurfaceOnGPU(context, image, width, height)) {
        image->on_gpu = 1;
        image->width = width;
        image->height = height;
        free(image->pixels);
        image->pixels = NULL;
        image->generation++;
        pthread_mutex_unlock(&image->lock);
        return;
    }
#endif
    if (image->on_gpu || image->pixels == NULL || width != image->width || height != image->height) {
        image->on_gpu = 0;
        unsigned char *pixels = realloc(image->pixels, (size_t) width * (size_t) height * 4);
        if (pixels == NULL) {
            pthread_mutex_unlock(&image->lock);
            return;
        }
        image->pixels = pixels;
        image->width = width;
        image->height = height;
    }
    readDrawablePixels(width, height, image->pixels);
    image->generation++;
    pthread_mutex_unlock(&image->lock);
}

static void captureCurrentSurfaceImage(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context != NULL && context->surface_image != NULL && GL_BOUND_HERE())
        captureSurfaceImage(context);
}

// Gives the texture, which is bound in the current context, the surface's frame if it has another one. Called with
// g_surfaceTexturesMutex held.
static void updateSurfaceTexture(struct surface_texture *tied) {
    struct surface_image *image = tied->image;
    pthread_mutex_lock(&image->lock);
    int power_of_two = (image->width & (image->width - 1)) == 0 && (image->height & (image->height - 1)) == 0;
    int takes = image->generation != tied->generation && (tied->target != GL_TEXTURE_2D || power_of_two)
        && (!isCubeFace(tied->target) || image->width == image->height);
#ifndef __ppc__
    CGLContextObj context = CGLGetCurrentContext();
    if (takes && image->on_gpu && context->egl_display == image->display) {
        copySurfaceImageOnGPU(context, image, tied->target, tied->internal_format,
                              image->width != tied->width || image->height != tied->height);
        tied->width = image->width;
        tied->height = image->height;
        tied->generation = image->generation;
    }
#endif
    if (takes && !image->on_gpu) {
        struct pixel_store saved, plain = { 0, 0, 0, 0, 1 };
        savePixelStore(0, &saved);
        setPixelStore(0, &plain);
        if (image->width == tied->width && image->height == tied->height)
            glTexSubImage2D(tied->target, 0, 0, 0, image->width, image->height, GL_RGBA, GL_UNSIGNED_BYTE,
                            image->pixels);
        else
            host_glTexImage2D(tied->target, 0, tied->internal_format, image->width, image->height, 0, GL_RGBA,
                              GL_UNSIGNED_BYTE, image->pixels);
        setPixelStore(0, &saved);
        tied->width = image->width;
        tied->height = image->height;
        tied->generation = image->generation;
    }
    pthread_mutex_unlock(&image->lock);
}

// The textures of the current context's share group that have an older frame than their surface: the one bound to
// target (with texture its name), or all of them with target 0.
static void updateSurfaceTextures(CGLContextObj context, GLenum target, GLuint texture) {
    if (!GL_BOUND_HERE())
        return;
    pthread_mutex_lock(&g_surfaceTexturesMutex);
    for (size_t i = 0; i < atomic_load(&g_surfaceTextureCount); i++) {
        struct surface_texture *tied = &g_surfaceTextures[i];
        if (tied->share_group != context->share_group || tied->generation == tied->image->generation)
            continue;
        if (target != 0) {
            if (tied->texture == texture && bindingTarget(tied->target) == target)
                updateSurfaceTexture(tied);
            continue;
        }
        GLenum binding = bindingTarget(tied->target);
        GLint previous = 0;
        glGetIntegerv(binding == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_BINDING_CUBE_MAP : textureBindingQuery(binding),
                      &previous);
        host_glBindTexture(binding, tied->texture);
        updateSurfaceTexture(tied);
        host_glBindTexture(binding, (GLuint) previous);
    }
    pthread_mutex_unlock(&g_surfaceTexturesMutex);
}

static void updateCurrentSurfaceTextures(CGLContextObj context) {
    if (atomic_load_explicit(&g_surfaceTextureCount, memory_order_relaxed) == 0)
        return;
    struct context_scope scope;
    if (enterContext(context, &scope, 0) != kCGLNoError)
        return;
    updateSurfaceTextures(context, 0, 0);
    leaveContext(context, &scope);
}

// Ties the texture that context has bound to target to the frames of source, which has just given it pixels.
static void tieSurfaceTexture(CGLContextObj context, GLenum target, GLint internalFormat, CGLContextObj source,
                              unsigned char *pixels, GLsizei width, GLsizei height) {
    GLenum binding = bindingTarget(target);
    GLint texture = 0;
    glGetIntegerv(binding == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_BINDING_CUBE_MAP : textureBindingQuery(binding), &texture);
    if (texture == 0) {
        free(pixels);
        return;
    }
    // from now on the draw calls note what they do, for captureSurfaceImage()
    atomic_fetch_or_explicit(&gl_note_draws, GL_NOTE_WINDOWS, memory_order_relaxed);
    pthread_mutex_lock(&g_surfaceTexturesMutex);
    struct surface_image *image = source->surface_image;
    if (image == NULL) {
        image = calloc(1, sizeof(*image));
        if (image != NULL) {
            pthread_mutex_init(&image->lock, NULL);
            atomic_init(&image->references, 1);
            source->surface_image = image;
        }
    }
    size_t count = atomic_load(&g_surfaceTextureCount);
    if (count == g_surfaceTextureCapacity) {
        size_t capacity = count != 0 ? count * 2 : 8;
        struct surface_texture *grown = realloc(g_surfaceTextures, capacity * sizeof(*grown));
        if (grown != NULL) {
            g_surfaceTextures = grown;
            g_surfaceTextureCapacity = capacity;
        }
    }
    if (image == NULL || count == g_surfaceTextureCapacity) {
        free(pixels);
    } else {
        pthread_mutex_lock(&image->lock);
        free(image->pixels);
        image->pixels = pixels;
        image->on_gpu = 0;
        image->width = width;
        image->height = height;
        image->generation++;
        source->surface_stale = 1;
        // The contexts that share with this one are on its display.
        if (context->egl_display != source->egl_display)
            image->cpu_only = 1;
        atomic_fetch_add(&image->references, 1);
        g_surfaceTextures[count] = (struct surface_texture) {
            context->share_group, (GLuint) texture, target, internalFormat, image, image->generation, width, height
        };
        atomic_store(&g_surfaceTextureCount, count + 1);
        pthread_mutex_unlock(&image->lock);
    }
    pthread_mutex_unlock(&g_surfaceTexturesMutex);
}

static CGLContextObj contextWithCopies(void) {
    if (atomic_load_explicit(&g_bindingCount, memory_order_relaxed) == 0 || t_readingBack)
        return NULL;
    return CGLGetCurrentContext();
}

// Notes rendering into the textures specified from surfaces that are color
// attachments of the draw framebuffer of context, which is current.
#ifdef __ppc__
static void noteDrawFramebuffer(CGLContextObj context) {
}
#else
static void noteDrawFramebuffer(CGLContextObj context) {
    if (atomic_load_explicit(&g_bindingCount, memory_order_relaxed) == 0 || t_readingBack
        || !sharesBinding(context))
        return;
    GLint framebuffer = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
    if (framebuffer == 0)
        return;
    if (context->max_color_attachments == 0) {
        GLint max = 0;
        glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &max);
        context->max_color_attachments = max < 1 ? 1 : max > CGL_MAX_NOTED_ATTACHMENTS ? CGL_MAX_NOTED_ATTACHMENTS : max;
    }
    GLuint textures[CGL_MAX_NOTED_ATTACHMENTS];
    int count = 0;
    for (GLint i = 0; i < context->max_color_attachments; i++) {
        GLint type = GL_NONE, name = 0;
        host_glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i,
                                                   GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
        if (type != GL_TEXTURE)
            continue;
        host_glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i,
                                                   GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
        if (name != 0)
            textures[count++] = (GLuint) name;
    }
    if (count == 0)
        return;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; i++) {
        struct surface_binding *binding = &g_surfaceBindings[i];
        if (!sharesTextures(binding->context, context))
            continue;
        for (int j = 0; j < count; j++) {
            if (binding->texture == textures[j]) {
                binding->dirty = 1;
                binding->rendered = ++g_renderSerial;
                // A copy is newer than the surface until it is written
                // back, which it is unless the CPU has written the surface
                // since the copy last matched it.
                if (binding->imported)
                    binding->unflushed = 1;
                else if (IOSurfaceGetSeed(binding->surface) == binding->seed)
                    _IOSurfaceGPUDidWrite(binding->surface);
                break;
            }
        }
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
}
#endif

// Copies the textures that context shares and that may have been rendered
// into since their last copy (only texture, unless it is 0) into their
// surfaces. context is current.
#ifdef __ppc__
static void writeBackRendered(CGLContextObj context, GLuint texture) {
}
#else
static void writeBackRendered(CGLContextObj context, GLuint texture) {
    for (;;) {
        struct surface_binding binding;
        int found = 0;
        pthread_mutex_lock(&g_surfaceBindingsMutex);
        for (size_t i = 0; i < g_surfaceBindingCount && !found; i++) {
            struct surface_binding *candidate = &g_surfaceBindings[i];
            if (candidate->imported || !candidate->dirty || !sharesTextures(candidate->context, context)
                || (texture != 0 && candidate->texture != texture))
                continue;
            candidate->dirty = 0;
            binding = *candidate;
            CFRetain(binding.surface);
            found = 1;
        }
        pthread_mutex_unlock(&g_surfaceBindingsMutex);
        if (!found)
            return;
        if (IOSurfaceGetSeed(binding.surface) == binding.seed)
            copyBindingToSurface(context, &binding);
        CFRelease(binding.surface);
    }
}
#endif

// Rendering into the memory or the GPU buffer of surfaces through textures
// that context, which is current, shares has been submitted: the surfaces'
// contents have changed. The rendering is finished first where
// mustFinishBeforeReport says so, once per call and with the bindings
// unlocked, so that other threads' GL calls are not held up for the frame.
#define MAX_REPORTED_SURFACES 16
#ifdef __ppc__
static void reportMemoryWrites(CGLContextObj context) {
}
#else
static void reportMemoryWrites(CGLContextObj context) {
    int finished = 0;
    int software = contextIsSoftware(context);
    for (;;) {
        IOSurfaceRef surfaces[MAX_REPORTED_SURFACES];
        int buffers[MAX_REPORTED_SURFACES];
        size_t count = 0;
        int finish = 0;
        pthread_mutex_lock(&g_surfaceBindingsMutex);
        for (size_t i = 0; i < g_surfaceBindingCount && count < MAX_REPORTED_SURFACES; i++) {
            struct surface_binding *binding = &g_surfaceBindings[i];
            if (!binding->unflushed || !sharesTextures(binding->context, context))
                continue;
            // Bindings of the same surface are reported once.
            for (size_t j = i; j < g_surfaceBindingCount; j++) {
                if (g_surfaceBindings[j].surface == binding->surface
                    && g_surfaceBindings[j].gpuBuffer == binding->gpuBuffer
                    && sharesTextures(g_surfaceBindings[j].context, context))
                    g_surfaceBindings[j].unflushed = 0;
            }
            finish |= mustFinishBeforeReport(binding, software);
            surfaces[count] = (IOSurfaceRef) CFRetain(binding->surface);
            buffers[count++] = binding->gpuBuffer;
        }
        pthread_mutex_unlock(&g_surfaceBindingsMutex);
        if (count == 0)
            return;
        if (finish && !finished) {
            host_glFinish();
            finished = 1;
        }
        for (size_t i = 0; i < count; i++) {
            if (buffers[i])
                _IOSurfaceGPUDidWriteBuffer(surfaces[i]);
            else {
                // Consumers on other threads wait for this fence; the finish
                // above, where it was made, has done the work already.
                if (!finished)
                    recordFlushFence(context, surfaces[i]);
                _IOSurfaceGPUDidWriteMemory(surfaces[i]);
            }
            CFRelease(surfaces[i]);
        }
    }
}
#endif

static void writeBackCurrentContext(void) {
    CGLContextObj context = contextWithCopies();
    if (context == NULL)
        return;
    noteDrawFramebuffer(context);
    writeBackRendered(context, 0);
    reportMemoryWrites(context);
}

// Set while glTexImage2D specifies a texture from its surface again, whose
// contents are then not the rendering's.
static __thread int t_respecifying;

static void writeBackTexture(CGLContextObj context, GLuint texture) {
    if (atomic_load_explicit(&g_bindingCount, memory_order_relaxed) == 0 || t_readingBack || t_respecifying)
        return;
    noteDrawFramebuffer(context);
    writeBackRendered(context, texture);
}

// Whether a texture that context shares uses its surface's memory or GPU
// buffer.
static int textureImported(CGLContextObj context, GLuint texture) {
    int imported = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount && !imported; i++) {
        imported = g_surfaceBindings[i].imported && g_surfaceBindings[i].texture == texture
            && sharesTextures(g_surfaceBindings[i].context, context);
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    return imported;
}

// Writes the texture, which context shares and which is current, back into
// its surface and drops its bindings, as it is deleted, so that the surface
// is released as on macOS. A texture that uses the surface's memory or GPU
// buffer has its rendering finished first: no later lock of the surface
// waits for a context without textures on it.
static void releaseTextureBindings(CGLContextObj context, GLuint texture) {
    writeBackRendered(context, texture);
    if (textureImported(context, texture))
        host_glFinish();
    GLuint unused[8];
    int unusedCount = 0;
    pthread_mutex_lock(&g_surfaceBindingsMutex);
    for (size_t i = 0; i < g_surfaceBindingCount; ) {
        struct surface_binding *binding = &g_surfaceBindings[i];
        if (binding->texture != texture || !sharesTextures(binding->context, context)) {
            i++;
            continue;
        }
        GLuint shadow = binding->shadow;
        removeSurfaceBinding(i);
        int used = 0;
        for (size_t j = 0; j < g_surfaceBindingCount && !used; j++)
            used = g_surfaceBindings[j].shadow == shadow && sharesTextures(g_surfaceBindings[j].context, context);
        for (int j = 0; j < unusedCount && !used; j++)
            used = unused[j] == shadow;
        if (shadow != 0 && !used && unusedCount < (int) (sizeof(unused) / sizeof(unused[0])))
            unused[unusedCount++] = shadow;
    }
    pthread_mutex_unlock(&g_surfaceBindingsMutex);
    if (unusedCount > 0)
        host_glDeleteTextures(unusedCount, unused);
}

// Single-buffered contexts
//
// A pixel format without kCGLPFADoubleBuffer gives a context no back buffer:
// it draws into the front buffer, and glFlush() and glFinish() are all it
// takes for that to be seen (Apple's Technical Q&A QA1158; a flush of the
// drawable is a glFlush() for such a context). Window surfaces of the host are
// double buffered, so for it GL_FRONT is the host's back buffer, and a flush
// after drawing swaps and puts the buffers' contents, which a swap loses, back.

static int hasWindowDrawable(CGLContextObj context) {
    EGLSurface surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    return surface != EGL_NO_SURFACE && surface != context->fallback_pbuffer && !isBufferSurface(context, surface);
}

// The current context, if it is single buffered and draws to a window.
static CGLContextObj singleBufferedWindow(void) {
    CGLContextObj context = CGLGetCurrentContext();
    return context && context->single_buffered && hasWindowDrawable(context) ? context : NULL;
}

// Before a call that draws, with GL_NOTE_WINDOWS.
static void noteDrawing(void) {
    CGLContextObj context = CGLGetCurrentContext();
    // no query here: a list of vertices may be called between glBegin and glEnd
    if (context == NULL)
        return;
    if (context->draw_framebuffer != 0)
        return;
    context->back_undefined = 0;
    context->surface_stale = 1;
    if (context->single_buffered)
        context->front_dirty = 1;
}

// What the generated gl* functions call around a draw call, once gl_note_draws is set.
void gl_before_draw(int notes, enum gl_draw_kind kind) {
    if ((notes & GL_NOTE_WINDOWS) && kind != GL_DRAWS_BEGIN)
        noteDrawing();
    if ((notes & GL_NOTE_COMBINE3) && (kind == GL_DRAWS_PRIMITIVES || kind == GL_DRAWS_BEGIN))
        combine3_before_primitives(kind == GL_DRAWS_BEGIN);
}

void gl_after_draw(int notes, enum gl_draw_kind kind) {
    if ((notes & GL_NOTE_COMBINE3) && (kind == GL_DRAWS_PRIMITIVES || kind == GL_DRAWS_END))
        combine3_after_primitives(kind == GL_DRAWS_END);
}

// The framebuffer and renderbuffers that keep the contents over a swap. EXT_framebuffer_object lets a program of a
// compatibility context bind names that it never generated, 1, 2 and so on, so ours there are not names that the
// host hands out from the bottom but come from a range of their own, and are made by binding them. A core context
// has no such programs, and takes only generated names.
#define KEPT_FIRST_NAME 0x7ffe0000u

static struct {
    void (*GenFramebuffers)(GLsizei, GLuint *);
    void (*GenRenderbuffers)(GLsizei, GLuint *);
    void (*BindRenderbuffer[2])(GLenum, GLuint);
    void (*DeleteFramebuffers)(GLsizei, const GLuint *);
    void (*DeleteRenderbuffers)(GLsizei, const GLuint *);
    void (*RenderbufferStorageMultisample)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
    void (*FramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint);
    void (*BlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
} g_keep;

static void loadKeepFunctions(void) {
#define LOAD(field, name) g_keep.field = (__typeof__(g_keep.field)) gl_native_symbol(name);
    LOAD(GenFramebuffers, "glGenFramebuffers")
    LOAD(GenRenderbuffers, "glGenRenderbuffers")
    LOAD(BindRenderbuffer[0], "glBindRenderbuffer")
    LOAD(BindRenderbuffer[1], "glBindRenderbufferEXT")
    LOAD(DeleteFramebuffers, "glDeleteFramebuffers")
    LOAD(DeleteRenderbuffers, "glDeleteRenderbuffers")
    LOAD(RenderbufferStorageMultisample, "glRenderbufferStorageMultisample")
    LOAD(FramebufferRenderbuffer, "glFramebufferRenderbuffer")
    LOAD(BlitFramebuffer, "glBlitFramebuffer")
#undef LOAD
}

static void bindKeptFramebuffer(CGLContextObj context, GLenum target, GLuint framebuffer) {
    if (context->kept.extension)
        host_glBindFramebufferEXT(target, framebuffer);
    else
        host_glBindFramebuffer(target, framebuffer);
}

// Copies the window's buffers to the context's renderbuffers, or back.
static void copyKept(CGLContextObj context, GLbitfield mask, int restore) {
    GLint width = context->kept.width, height = context->kept.height;
    bindKeptFramebuffer(context, GL_READ_FRAMEBUFFER, restore ? context->kept.framebuffer : 0);
    bindKeptFramebuffer(context, GL_DRAW_FRAMEBUFFER, restore ? 0 : context->kept.framebuffer);
    g_keep.BlitFramebuffer(0, 0, width, height, 0, 0, width, height, mask, GL_NEAREST);
}

static void makeKeptNames(CGLContextObj context) {
    static atomic_uint next = KEPT_FIRST_NAME;
    struct cgl_profile_strings *strings = currentProfileStrings();
    context->kept.extension = !(strings && strings->core);
    if (context->kept.extension) {
        context->kept.framebuffer = atomic_fetch_add(&next, 1);
        context->kept.renderbuffers[0] = atomic_fetch_add(&next, 1);
        context->kept.renderbuffers[1] = atomic_fetch_add(&next, 1);
    } else {
        g_keep.GenFramebuffers(1, &context->kept.framebuffer);
        g_keep.GenRenderbuffers(2, context->kept.renderbuffers);
    }
}

// Renderbuffers are objects of the share group, which outlive the context: they are deleted with it current. Called
// for a context that is about to be destroyed.
static void deleteKept(CGLContextObj context) {
    if (!context->kept.framebuffer)
        return;
    CGLContextObj previous = CGLGetCurrentContext();
    if (previous != context && CGLSetCurrentContext(context) != kCGLNoError) {
        // its drawable may be gone
        CGLClearDrawable(context);
        if (CGLSetCurrentContext(context) != kCGLNoError)
            return;
    }
    int acquired = gl_acquire_binding();
    if (acquired) {
        g_keep.DeleteFramebuffers(1, &context->kept.framebuffer);
        g_keep.DeleteRenderbuffers(2, context->kept.renderbuffers);
        context->kept.framebuffer = 0;
        if (acquired == 2)
            gl_release_transient();
    }
    if (previous != context)
        CGLSetCurrentContext(previous);
}

// Swaps the window's surface and gives the back buffer (and the depth and
// stencil buffers, which a swap leaves undefined too) what it had.
static void swapKeepingContents(CGLContextObj context, EGLSurface surface) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, loadKeepFunctions);
    ensure_host_gl();

    EGLint width = 0, height = 0, red = 8, alpha = 0, depth = 0, stencil = 0, samples = 0;
    p_eglQuerySurface(context->egl_display, surface, EGL_WIDTH, &width);
    p_eglQuerySurface(context->egl_display, surface, EGL_HEIGHT, &height);
    p_eglGetConfigAttrib(context->egl_display, context->egl_config, EGL_RED_SIZE, &red);
    p_eglGetConfigAttrib(context->egl_display, context->egl_config, EGL_ALPHA_SIZE, &alpha);
    p_eglGetConfigAttrib(context->egl_display, context->egl_config, EGL_DEPTH_SIZE, &depth);
    p_eglGetConfigAttrib(context->egl_display, context->egl_config, EGL_STENCIL_SIZE, &stencil);
    p_eglGetConfigAttrib(context->egl_display, context->egl_config, EGL_SAMPLES, &samples);
    GLbitfield mask = GL_COLOR_BUFFER_BIT | (depth ? GL_DEPTH_BUFFER_BIT : 0) | (stencil ? GL_STENCIL_BUFFER_BIT : 0);

    struct gl_errors saved;
    saveGLErrors(&saved);
    GLint draw_framebuffer = 0, read_framebuffer = 0, renderbuffer = 0, draw = GL_BACK, read = GL_BACK;
    host_glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_framebuffer);
    host_glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_framebuffer);
    host_glGetIntegerv(GL_RENDERBUFFER_BINDING, &renderbuffer);
    GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST), srgb = glIsEnabled(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);
    if (!context->kept.framebuffer)
        makeKeptNames(context);
    bindKeptFramebuffer(context, GL_DRAW_FRAMEBUFFER, 0);
    bindKeptFramebuffer(context, GL_READ_FRAMEBUFFER, 0);
    host_glGetIntegerv(GL_DRAW_BUFFER, &draw);
    host_glGetIntegerv(GL_READ_BUFFER, &read);
    host_glDrawBuffer(GL_BACK);
    host_glReadBuffer(GL_BACK);

    if (width != context->kept.width || height != context->kept.height) {
        context->kept.width = width;
        context->kept.height = height;
        bindKeptFramebuffer(context, GL_DRAW_FRAMEBUFFER, context->kept.framebuffer);
        g_keep.BindRenderbuffer[context->kept.extension](GL_RENDERBUFFER, context->kept.renderbuffers[0]);
        g_keep.RenderbufferStorageMultisample(GL_RENDERBUFFER, samples,
            red > 8 ? GL_RGB10_A2 : alpha ? GL_RGBA8 : GL_RGB8, width, height);
        g_keep.FramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
            context->kept.renderbuffers[0]);
        if (depth || stencil) {
            g_keep.BindRenderbuffer[context->kept.extension](GL_RENDERBUFFER, context->kept.renderbuffers[1]);
            g_keep.RenderbufferStorageMultisample(GL_RENDERBUFFER, samples,
                stencil ? GL_DEPTH24_STENCIL8 : depth > 16 ? GL_DEPTH_COMPONENT24 : GL_DEPTH_COMPONENT16,
                width, height);
            g_keep.FramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER,
                stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                context->kept.renderbuffers[1]);
        }
    }

    copyKept(context, mask, 0);
    // never wait for the display: a program may flush many times a frame
    p_eglSwapInterval(context->egl_display, 0);
    postWindowWillFirstSwap(surface);
    if (swapWindowSurface(context->egl_display, surface, NULL))
        postWindowDidSwap(surface);
    copyKept(context, mask, 1);

    bindKeptFramebuffer(context, GL_DRAW_FRAMEBUFFER, 0);
    bindKeptFramebuffer(context, GL_READ_FRAMEBUFFER, 0);
    host_glDrawBuffer((GLenum) draw);
    host_glReadBuffer((GLenum) read);
    bindKeptFramebuffer(context, GL_DRAW_FRAMEBUFFER, (GLuint) draw_framebuffer);
    bindKeptFramebuffer(context, GL_READ_FRAMEBUFFER, (GLuint) read_framebuffer);
    g_keep.BindRenderbuffer[context->kept.extension](GL_RENDERBUFFER, (GLuint) renderbuffer);
    if (scissor)
        glEnable(GL_SCISSOR_TEST);
    if (srgb)
        glEnable(GL_FRAMEBUFFER_SRGB);
    restoreGLErrors(&saved);
}

// Shows what was drawn since the last time, if anything. The caller holds the context's binding.
static void presentSingleBuffered(CGLContextObj context) {
    if (!context->front_dirty || context->drawable_hidden || !hasWindowDrawable(context))
        return;
    context->front_dirty = 0;
    swapKeepingContents(context, atomic_load_explicit(&context->egl_surface, memory_order_acquire));
}

static void presentCurrentSingleBuffered(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context && context->single_buffered && GL_BOUND_HERE())
        presentSingleBuffered(context);
}

// A hidden drawable is not swapped: on some window systems that shows it.
CGL_EXPORT void _CGLSetDrawableHidden(CGLContextObj context, int hidden) {
    if (context)
        context->drawable_hidden = hidden;
}

// The current context, if it is double buffered, draws to a window and has the window's buffers bound. The host does
// not always answer GL_TRUE to GL_DOUBLEBUFFER for such a context (NVIDIA's driver on Wayland answers GL_FALSE),
// although every window surface it gets here has a back buffer.
static int doubleBufferedWindow(void) {
    CGLContextObj context = CGLGetCurrentContext();
    GLint framebuffer = 0;
    if (cgl_gles_mode || !context || !context->pixel_format || context->single_buffered || !hasWindowDrawable(context))
        return 0;
    host_glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
    return framebuffer == 0;
}

// The host's answer says "back" where the context has its front buffer.
static void singleBufferedState(GLenum pname, GLint *params) {
    if (pname == GL_DOUBLEBUFFER) {
        *params = GL_FALSE;
        return;
    }
    GLint framebuffer = 0;
    host_glGetIntegerv(pname == GL_DRAW_BUFFER ? GL_DRAW_FRAMEBUFFER_BINDING : GL_READ_FRAMEBUFFER_BINDING,
        &framebuffer);
    if (framebuffer != 0)
        return;
    if (*params == GL_BACK)
        *params = GL_FRONT;
    else if (*params == GL_BACK_LEFT)
        *params = GL_FRONT_LEFT;
}

void override_glGetBooleanv(GLenum pname, GLboolean *params) {
    GLuint apple;
    int handled = appleVertexArrayValue(pname, &apple);
    if (handled) {
        if (handled > 0)
            *params = apple != 0;
        return;
    }
    const GLint *value = applePixelStoreValue(pname);
    if (value != NULL) {
        *params = *value != 0;
        return;
    }
    if ((pname == GL_DOUBLEBUFFER) && singleBufferedWindow()) {
        *params = GL_FALSE;
        return;
    }
    host_glGetBooleanv(pname, params);
    if (pname == GL_DOUBLEBUFFER && doubleBufferedWindow())
        *params = GL_TRUE;
}

// The buffer of the host that stands for the one a single-buffered context named: the front buffers are the host's back
// buffers, and there are no back buffers (GL_COLOR_ATTACHMENT0 gets the host to raise GL_INVALID_OPERATION, the error
// of naming a buffer that is not there).
static GLenum singleBufferedBuffer(GLenum mode, GLenum binding) {
    GLint framebuffer = 0;
    if (!singleBufferedWindow())
        return mode;
    host_glGetIntegerv(binding, &framebuffer);
    if (framebuffer != 0)
        return mode;
    switch (mode) {
    case GL_FRONT:
    case GL_FRONT_AND_BACK:
    case GL_LEFT:
        return GL_BACK;
    case GL_FRONT_LEFT:
        return GL_BACK_LEFT;
    case GL_FRONT_RIGHT:
        return GL_BACK_RIGHT;
    case GL_BACK:
    case GL_BACK_LEFT:
    case GL_BACK_RIGHT:
        return GL_COLOR_ATTACHMENT0;
    default:
        return mode;
    }
}

void override_glDrawBuffer(GLenum mode) {
    host_glDrawBuffer(singleBufferedBuffer(mode, GL_DRAW_FRAMEBUFFER_BINDING));
}

void override_glReadBuffer(GLenum mode) {
    host_glReadBuffer(singleBufferedBuffer(mode, GL_READ_FRAMEBUFFER_BINDING));
}

static int awaitsFirstSwap(EGLSurface surface) {
    int awaits = 0;
    pthread_mutex_lock(&g_windowsMutex);
    for (struct _CGLWindow *window = g_windows; window != NULL && !awaits; window = window->next)
        awaits = window->surface == surface && !window->swapped;
    pthread_mutex_unlock(&g_windowsMutex);
    return awaits;
}

// Drawing into the front buffer of a double-buffered context is seen without a swap, so glFlush() and glFinish()
// announce such a window like its first swap, before the host's call brings the drawing to it.
static void announceFrontBufferDrawing(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (cgl_gles_mode || !context || context->single_buffered || !GL_BOUND_HERE() || !hasWindowDrawable(context))
        return;
    EGLSurface surface = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    if (!awaitsFirstSwap(surface))
        return;
    GLint framebuffer = 0, buffer = GL_NONE;
    host_glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
    host_glGetIntegerv(GL_DRAW_BUFFER, &buffer);
    if (framebuffer != 0)
        return;
    switch (buffer) {
    case GL_FRONT:
    case GL_FRONT_LEFT:
    case GL_FRONT_RIGHT:
    case GL_FRONT_AND_BACK:
    case GL_LEFT:
    case GL_RIGHT:
        postWindowWillFirstSwap(surface);
    }
}

static void flushCurrent(void) {
    writeBackCurrentContext();
    announceFrontBufferDrawing();
    host_glFlush();
    readBackCurrentOffScreen();
    captureCurrentSurfaceImage();
    presentCurrentSingleBuffered();
}

static void handOverAfterFlush(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context != NULL)
        releaseWantedBindingUnlocked(context);
}

void override_glFlush(void) {
    flushCurrent();
    handOverAfterFlush();
}

static void finishCurrent(void) {
    writeBackCurrentContext();
    presentCurrentSingleBuffered();
    announceFrontBufferDrawing();
    host_glFinish();
    readBackCurrentOffScreen();
    captureCurrentSurfaceImage();
}

void override_glFinish(void) {
    finishCurrent();
    handOverAfterFlush();
}

// The copies are made before the fence, so waiting for it covers them.
GLsync override_glFenceSync(GLenum condition, GLbitfield flags) {
    writeBackCurrentContext();
    return host_glFenceSync(condition, flags);
}

enum apple_fence_backend {
    APPLE_FENCE_UNKNOWN, APPLE_FENCE_SYNC, APPLE_FENCE_NV, APPLE_FENCE_FINISH,
};

struct apple_fence {
    struct apple_fence *next;
    GLuint name;
    GLboolean set, pending;
    GLsync sync;
    GLuint nv;
};

static enum apple_fence_backend fenceBackend(CGLContextObj context) {
    if (context->fence_backend == APPLE_FENCE_UNKNOWN) {
        const char *version = (const char *) host_glGetString(GL_VERSION);
        int major = 0, minor = 0;
        if (version)
            sscanf(version, "%d.%d", &major, &minor);
        pthread_once(&image_functions_once, load_image_functions);
        if (major > 3 || (major == 3 && minor >= 2) || has_gl_extension(major, "GL_ARB_sync"))
            context->fence_backend = APPLE_FENCE_SYNC;
        else if (has_gl_extension(major, "GL_NV_fence"))
            context->fence_backend = APPLE_FENCE_NV;
        else
            context->fence_backend = APPLE_FENCE_FINISH;
    }
    return context->fence_backend;
}

static void clearFence(struct apple_fence *fence) {
    if (fence->sync)
        host_glDeleteSync(fence->sync);
    if (fence->nv)
        host_glDeleteFencesNV(1, &fence->nv);
    fence->sync = NULL;
    fence->nv = 0;
    fence->pending = GL_FALSE;
}

static int startFence(enum apple_fence_backend backend, struct apple_fence *fence) {
    switch (backend) {
    case APPLE_FENCE_SYNC:
        fence->sync = host_glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        if (!fence->sync)
            return 0;
        break;
    case APPLE_FENCE_NV:
        host_glGenFencesNV(1, &fence->nv);
        if (!fence->nv)
            return 0;
        host_glSetFenceNV(fence->nv, GL_ALL_COMPLETED_NV);
        break;
    default:
        host_glFlush();
        break;
    }
    fence->set = fence->pending = GL_TRUE;
    return 1;
}

static GLboolean waitFence(struct apple_fence *fence, GLboolean finish) {
    if (!fence->pending)
        return GL_TRUE;
    if (fence->sync) {
        GLenum status;
        do {
            status = host_glClientWaitSync(fence->sync, GL_SYNC_FLUSH_COMMANDS_BIT, finish ? 1000000000 : 0);
        } while (finish && status == GL_TIMEOUT_EXPIRED);
        if (status == GL_TIMEOUT_EXPIRED)
            return GL_FALSE;
        // a sync that cannot be waited for would stay unfinished forever
        if (status == GL_WAIT_FAILED)
            host_glFinish();
    } else if (fence->nv) {
        if (finish)
            host_glFinishFenceNV(fence->nv);
        else {
            host_glFlush();
            if (!host_glTestFenceNV(fence->nv))
                return GL_FALSE;
        }
    } else {
        host_glFinish();
    }
    clearFence(fence);
    return GL_TRUE;
}

static void deleteAppleFences(CGLContextObj context) {
    if (!context->apple_fences)
        return;
    struct context_scope scope;
    int entered = enterContext(context, &scope, 1) == kCGLNoError;
    if (!entered) {
        // A window drawable may already be gone. A viewless context can still delete shareable syncs.
        CGLClearDrawable(context);
        entered = enterContext(context, &scope, 1) == kCGLNoError;
    }
    while (context->apple_fences) {
        struct apple_fence *fence = context->apple_fences;
        context->apple_fences = fence->next;
        // If EGL cannot make the context current, the driver releases its remaining resources
        // when the relevant context or share group is destroyed.
        if (entered)
            clearFence(fence);
        free(fence);
    }
    if (entered)
        leaveContext(context, &scope);
}

static struct apple_fence **fenceLink(CGLContextObj context, GLuint name) {
    struct apple_fence **link = &context->apple_fences;
    while (*link && (*link)->name != name)
        link = &(*link)->next;
    return link;
}

static CGLContextObj fenceContext(void) {
    CGLContextObj context = gl_tls_bound;
    if (context && context->in_begin) {
        raiseGLError(GL_INVALID_OPERATION);
        return NULL;
    }
    return context;
}

void override_glGenFencesAPPLE(GLsizei n, GLuint *names) {
    CGLContextObj context = fenceContext();
    if (!context || n == 0)
        return;
    if (n < 0) {
        raiseGLError(GL_INVALID_VALUE);
        return;
    }
    struct apple_fence *old_head = context->apple_fences;
    GLuint next = context->next_fence;
    for (GLsizei i = 0; i < n; i++) {
        while (!next || *fenceLink(context, next))
            next++;
        struct apple_fence *fence = calloc(1, sizeof(*fence));
        if (!fence) {
            while (context->apple_fences != old_head) {
                fence = context->apple_fences;
                context->apple_fences = fence->next;
                free(fence);
            }
            raiseGLError(GL_OUT_OF_MEMORY);
            return;
        }
        fence->name = next++;
        fence->next = context->apple_fences;
        context->apple_fences = fence;
    }
    context->next_fence = next;
    struct apple_fence *fence = context->apple_fences;
    for (GLsizei i = n; i > 0; i--, fence = fence->next)
        names[i - 1] = fence->name;
}

void override_glDeleteFencesAPPLE(GLsizei n, const GLuint *names) {
    CGLContextObj context = fenceContext();
    if (!context)
        return;
    if (n < 0) {
        raiseGLError(GL_INVALID_VALUE);
        return;
    }
    for (GLsizei i = 0; i < n; i++) {
        if (!names[i])
            continue;
        struct apple_fence **link = fenceLink(context, names[i]);
        if (*link) {
            struct apple_fence *fence = *link;
            *link = fence->next;
            clearFence(fence);
            free(fence);
        }
    }
}

// A limit: macOS compiles the set and finish calls into a display list, here they are executed at once.
void override_glSetFenceAPPLE(GLuint name) {
    CGLContextObj context = fenceContext();
    if (!context)
        return;
    struct apple_fence **link = fenceLink(context, name);
    struct apple_fence *fence = *link;
    if (!fence && !(fence = calloc(1, sizeof(*fence)))) {
        raiseGLError(GL_OUT_OF_MEMORY);
        return;
    }
    struct apple_fence replacement = { .next = fence->next, .name = name };
    writeBackCurrentContext();
    if (!startFence(fenceBackend(context), &replacement)) {
        if (!*link)
            free(fence);
        return;
    }
    clearFence(fence);
    *fence = replacement;
    *link = fence;
}

GLboolean override_glIsFenceAPPLE(GLuint name) {
    CGLContextObj context = fenceContext();
    struct apple_fence *fence = context ? *fenceLink(context, name) : NULL;
    return fence && fence->set;
}

static GLboolean checkFence(CGLContextObj context, GLuint name, GLboolean finish) {
    struct apple_fence *fence = *fenceLink(context, name);
    if (!fence || !fence->set) {
        raiseGLError(GL_INVALID_OPERATION);
        return GL_TRUE;
    }
    return waitFence(fence, finish);
}

GLboolean override_glTestFenceAPPLE(GLuint name) {
    CGLContextObj context = fenceContext();
    return context ? checkFence(context, name, GL_FALSE) : GL_TRUE;
}

void override_glFinishFenceAPPLE(GLuint name) {
    CGLContextObj context = fenceContext();
    if (context)
        checkFence(context, name, GL_TRUE);
}

static GLboolean validFenceObject(CGLContextObj context, GLenum object, GLuint name) {
    switch (object) {
    case GL_TEXTURE: return name == 0 || host_glIsTexture(name);
    case GL_VERTEX_ARRAY: return name == 0 || (context->profile != 0
        ? host_glIsVertexArray(name) : vertex_exists(context->vertex_group, name));
    case GL_DRAW_PIXELS_APPLE: return GL_TRUE;
    // QUIRK: buffer objects and renderbuffers are accepted, although the extension does not list them. Not documented.
    // Evidence: black-box observation on macOS 10.14.4, 26.7.3 and 27.3 (tier 2). Test: opengl_apple_fence.
    case GL_BUFFER_OBJECT_APPLE: return host_glIsBuffer(name);
    case GL_RENDERBUFFER: return host_glIsRenderbuffer(name);
    default: return GL_FALSE;
    }
}

static GLboolean checkFenceObject(GLenum object, GLuint name, GLboolean finish) {
    CGLContextObj context = fenceContext();
    if (!context)
        return GL_TRUE;
    if (object == GL_FENCE_APPLE)
        return checkFence(context, name, finish);
    if (!validFenceObject(context, object, name)) {
        raiseGLError(GL_INVALID_OPERATION);
        return GL_TRUE;
    }
    // Which draws use the object is not recorded, so both calls wait for everything that was issued: the test never says
    // that the object is free while it is not, and a program that polls never does so forever.
    struct apple_fence fence = {0};
    writeBackCurrentContext();
    if (startFence(fenceBackend(context), &fence))
        waitFence(&fence, GL_TRUE);
    else
        host_glFinish();
    return GL_TRUE;
}

GLboolean override_glTestObjectAPPLE(GLenum object, GLuint name) {
    return checkFenceObject(object, name, GL_FALSE);
}

void override_glFinishObjectAPPLE(GLenum object, GLint name) {
    checkFenceObject(object, (GLuint) name, GL_TRUE);
}

static void noteCurrentDrawFramebuffer(GLenum target) {
    CGLContextObj context = contextWithCopies();
    if (context != NULL && target != GL_READ_FRAMEBUFFER)
        noteDrawFramebuffer(context);
}

// Single-buffered contexts need it, and each is created, which sets the flag, before it can bind anything. A source of
// surface textures may have bound its framebuffer before the flag was set: it then counts as the window's until the
// next binding.
static void trackDrawFramebuffer(GLenum target, GLuint framebuffer) {
    if (!(atomic_load_explicit(&gl_note_draws, memory_order_relaxed) & GL_NOTE_WINDOWS))
        return;
    CGLContextObj context = CGLGetCurrentContext();
    if (context != NULL && target != GL_READ_FRAMEBUFFER)
        context->draw_framebuffer = framebuffer;
}

// deleting the bound framebuffer binds the window's
static void trackDeletedFramebuffers(GLsizei n, const GLuint *framebuffers) {
    if (!(atomic_load_explicit(&gl_note_draws, memory_order_relaxed) & GL_NOTE_WINDOWS))
        return;
    CGLContextObj context = CGLGetCurrentContext();
    for (GLsizei i = 0; context != NULL && i < n; i++)
        if (framebuffers[i] == context->draw_framebuffer)
            context->draw_framebuffer = 0;
}

void override_glBindFramebuffer(GLenum target, GLuint framebuffer) {
    trackDrawFramebuffer(target, framebuffer);
    noteCurrentDrawFramebuffer(target);
    host_glBindFramebuffer(target, framebuffer);
}

void override_glBindFramebufferEXT(GLenum target, GLuint framebuffer) {
    trackDrawFramebuffer(target, framebuffer);
    noteCurrentDrawFramebuffer(target);
    host_glBindFramebufferEXT(target, framebuffer);
}

void override_glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers) {
    trackDeletedFramebuffers(n, framebuffers);
    noteCurrentDrawFramebuffer(GL_DRAW_FRAMEBUFFER);
    host_glDeleteFramebuffers(n, framebuffers);
}

void override_glDeleteFramebuffersEXT(GLsizei n, const GLuint *framebuffers) {
    trackDeletedFramebuffers(n, framebuffers);
    noteCurrentDrawFramebuffer(GL_DRAW_FRAMEBUFFER);
    host_glDeleteFramebuffersEXT(n, framebuffers);
}

// Gives a texture that holds a copy of its surface, which was just bound to
// target in context (the current one), the contents that the memory got since
// the copy was made: written by the CPU, by another texture or by another
// process.
//
// On macOS the surface is the storage of the texture. The macOS software
// renderer shows such writes from the next glBindTexture of the texture on
// (observed on macOS 26.7.3 through rectangle textures, for writes of the
// same and of another process), so binding is where the copy is renewed.
// Whoever writes a surface need not tell the process that samples it, and
// that process need not call CGLTexImageIOSurface2D again.
// Test: opengl_iosurface_cpu_writes.
#ifndef __ppc__ // no binding exists on ppc
static void refreshBoundTexture(CGLContextObj context, GLenum target, GLuint texture) {
    struct surface_binding binding;
    int noted = 0;
    for (;;) {
        int stale = 0;
        pthread_mutex_lock(&g_surfaceBindingsMutex);
        for (size_t i = 0; i < g_surfaceBindingCount; i++) {
            struct surface_binding *candidate = &g_surfaceBindings[i];
            if (candidate->texture != texture || candidate->target != target
                || !sharesTextures(candidate->context, context))
                continue;
            // One that uses the surface's memory has every write; one that
            // uses its GPU buffer gets the memory's in _IOSurfaceGPUWillUse.
            if (candidate->imported && !candidate->gpuBuffer)
                break;
            uint32_t seed = IOSurfaceGetSeed(candidate->surface);
            uint64_t memoryVersion = _IOSurfaceGetMemoryVersion(candidate->surface);
            stale = memoryVersion != candidate->memoryVersion
                || (candidate->gpuBuffer && seed != candidate->seed);
            // Rendering into the texture that the surface does not have yet
            // is newer, unless the surface was written since the texture
            // last matched it (as for a write-back).
            if (!stale || (candidate->dirty && seed == candidate->seed)) {
                stale = 0;
                break;
            }
            if (noted) {
                candidate->seed = seed;
                candidate->memoryVersion = memoryVersion;
                candidate->dirty = 0;
                binding = *candidate;
                CFRetain(binding.surface);
            }
            break;
        }
        pthread_mutex_unlock(&g_surfaceBindingsMutex);
        if (!stale)
            return;
        if (noted)
            break;
        // The texture may be the one that is being rendered into.
        noteDrawFramebuffer(context);
        noted = 1;
    }

    if (binding.gpuBuffer)
        _IOSurfaceGPUWillUse(binding.surface);
    if (!binding.imported && rectangleMatchesShadow(&binding)) {
        void *pixels;
        GLint rowLength;
        size_t rowBytes, pixelBytes;
        if (binding.shadow != 0)
            gpuCopy(context, binding.shadow, GL_TEXTURE_2D, binding.texture, binding.target, binding.width,
                    binding.height, binding.gpuBuffer);
        else if (planeForTransfer(binding.surface, binding.plane, binding.width, binding.height, binding.format,
                                  binding.type, &pixels, &rowLength, &rowBytes, &pixelBytes) == kCGLNoError) {
            // Rendering that other contexts of this process flushed into the
            // memory is waited for, as when the texture was specified.
            waitForFlushedWork(binding.surface);
            uploadSurfacePlane(binding.surface, target, binding.internalFormat, binding.width, binding.height,
                               binding.format, binding.type, pixels, rowLength, rowBytes, 1);
        }
    }
    CFRelease(binding.surface);
}
#endif

void override_glBindTexture(GLenum target, GLuint texture) {
    host_glBindTexture(target, texture);
#ifndef __ppc__
    if (texture != 0 && !t_inIOSurfaceCall) {
        CGLContextObj context = contextWithCopies();
        if (context != NULL)
            refreshBoundTexture(context, target, texture);
    }
#endif
    if (texture != 0 && atomic_load_explicit(&g_surfaceTextureCount, memory_order_relaxed) != 0) {
        CGLContextObj current = CGLGetCurrentContext();
        if (current != NULL)
            updateSurfaceTextures(current, target, texture);
    }
}

static void forgetMipmapChains(GLsizei n, const GLuint *textures);

void override_glDeleteTextures(GLsizei n, const GLuint *textures) {
    if (n > 0 && textures != NULL) {
        forgetMipmapChains(n, textures);
        CGLContextObj current = CGLGetCurrentContext();
        for (GLsizei i = 0; current != NULL && i < n; i++) {
            if (textures[i] != 0) {
                forgetSurfaceTexture(current->share_group, textures[i], 0);
                forgetTextureRanges(current, textures[i], 0);
            }
        }
    }
    CGLContextObj context = contextWithCopies();
    if (context != NULL && n > 0 && textures != NULL) {
        noteDrawFramebuffer(context);
        for (GLsizei i = 0; i < n; i++) {
            if (textures[i] != 0)
                releaseTextureBindings(context, textures[i]);
        }
    }
    host_glDeleteTextures(n, textures);
}

void override_glStencilOpSeparateATI(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass) {
    host_glStencilOpSeparate(face, sfail, dpfail, dppass);
}

void override_glStencilFuncSeparateATI(GLenum front, GLenum back, GLint ref, GLuint mask) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context && context->profile != 0) {
        raiseGLError(GL_INVALID_OPERATION);
        return;
    }
    // Submit only the invalid command so that neither face changes, even in a display list.
    if (front < GL_NEVER || front > GL_ALWAYS)
        host_glStencilFuncSeparate(GL_FRONT, front, ref, mask);
    else if (back < GL_NEVER || back > GL_ALWAYS)
        host_glStencilFuncSeparate(GL_BACK, back, ref, mask);
    else {
        host_glStencilFuncSeparate(GL_FRONT, front, ref, mask);
        host_glStencilFuncSeparate(GL_BACK, back, ref, mask);
    }
}

// GL_APPLE_vertex_array_object: the host's array objects cannot stand in for these, as drivers refuse arrays in client
// memory while one is bound, and that is what programs of that time set. The host stays at its default object, and
// vertex_state.c keeps the objects and sets the host's arrays when one is bound.

static struct vertex_state *currentVertexState(void) {
    CGLContextObj context = gl_tls_bound;
    return context && context->vertex_state && !context->in_begin ? context->vertex_state : NULL;
}

static CGLContextObj appleVertexContext(void) {
    CGLContextObj context = gl_tls_bound;
    if (!context)
        return NULL;
    if (context->profile != 0 || context->in_begin || cgl_gles_mode) {
        raiseGLError(GL_INVALID_OPERATION);
        return NULL;
    }
    return context;
}

static void setElement(CGLContextObj context, const struct vertex_element *element) {
    if (context->vertex_state)
        vertex_set_element(context->vertex_state, element);
    else
        context->default_element = *element;
}

static int enableElement(GLenum array, GLboolean enabled) {
    if (array != GL_ELEMENT_ARRAY_APPLE)
        return 0;
    CGLContextObj context = appleVertexContext();
    if (context) {
        struct vertex_element element = currentElement(context);
        element.enabled = enabled;
        setElement(context, &element);
    }
    return 1;
}

GLboolean override_glIsEnabled(GLenum array) {
    CGLContextObj context = gl_tls_bound;
    if (array != GL_ELEMENT_ARRAY_APPLE || !context || context->profile != 0 || cgl_gles_mode)
        return host_glIsEnabled(array);
    return appleVertexContext() ? currentElement(context).enabled : GL_FALSE;
}

void override_glGetPointerv(GLenum name, GLvoid **value) {
    CGLContextObj context = gl_tls_bound;
    if (name != GL_ELEMENT_ARRAY_POINTER_APPLE || !context || cgl_gles_mode) {
        host_glGetPointerv(name, value);
        return;
    }
    if (appleVertexContext())
        *value = (GLvoid *) currentElement(context).pointer;
}

void override_glElementPointerAPPLE(GLenum type, const GLvoid *pointer) {
    CGLContextObj context = appleVertexContext();
    if (!context)
        return;
    if (type != GL_UNSIGNED_BYTE && type != GL_UNSIGNED_SHORT && type != GL_UNSIGNED_INT) {
        raiseGLError(GL_INVALID_ENUM);
        return;
    }
    struct vertex_element element = currentElement(context);
    element.type = type;
    element.pointer = pointer;
    setElement(context, &element);
}

static void drawElementArray(GLenum mode, GLuint start, GLuint end, const GLint *first, const GLsizei *count,
                             GLsizei primcount, int ranged, int multi) {
    CGLContextObj context = appleVertexContext();
    if (!context)
        return;
    struct vertex_element element = currentElement(context);
    // With no draw to submit, the modes of the legacy profile are checked here; macOS reports a wrong one first.
    if (!element.enabled) {
        raiseGLError(mode > GL_POLYGON ? GL_INVALID_ENUM : GL_INVALID_OPERATION);
        return;
    }
    int invalid_value = primcount < 0 || (ranged && start > end) || (!multi && (*first < 0 || *count < 0));
    if (invalid_value) {
        raiseGLError(mode > GL_POLYGON ? GL_INVALID_ENUM : GL_INVALID_VALUE);
        return;
    }
    int submitted = 0;
    for (GLsizei i = 0; i < primcount; i++) {
        if (first[i] < 0 || count[i] <= 0)
            continue;
        const void *indices = vertex_element_offset(&element, first[i]);
        if (ranged)
            host_glDrawRangeElements(mode, start, end, count[i], element.type, indices);
        else
            host_glDrawElements(mode, count[i], element.type, indices);
        submitted = 1;
    }
    if (!submitted && mode > GL_POLYGON)
        raiseGLError(GL_INVALID_ENUM);
}

void override_glDrawElementArrayAPPLE(GLenum mode, GLint first, GLsizei count) {
    drawElementArray(mode, 0, 0, &first, &count, 1, 0, 0);
}

void override_glDrawRangeElementArrayAPPLE(GLenum mode, GLuint start, GLuint end, GLint first, GLsizei count) {
    drawElementArray(mode, start, end, &first, &count, 1, 1, 0);
}

void override_glMultiDrawElementArrayAPPLE(GLenum mode, const GLint *first, const GLsizei *count, GLsizei primcount) {
    drawElementArray(mode, 0, 0, first, count, primcount, 0, 1);
}

void override_glMultiDrawRangeElementArrayAPPLE(GLenum mode, GLuint start, GLuint end, const GLint *first,
                                               const GLsizei *count, GLsizei primcount) {
    drawElementArray(mode, start, end, first, count, primcount, 1, 1);
}

void override_glGenVertexArraysAPPLE(GLsizei n, GLuint *arrays) {
    CGLContextObj context = appleVertexContext();
    if (context && (n < 0 || (n > 0 && !vertex_gen(context->vertex_group, n, arrays))))
        raiseGLError(n < 0 ? GL_INVALID_VALUE : GL_OUT_OF_MEMORY);
}

void override_glBindVertexArrayAPPLE(GLuint array) {
    CGLContextObj context = appleVertexContext();
    if (!context)
        return;
    if (!context->vertex_state && array) {
        atomic_fetch_or_explicit(&g_bufferStateUsed, VERTEX_STATE_USED, memory_order_relaxed);
        context->vertex_state = vertex_state_create(context->vertex_group);
        if (!context->vertex_state) {
            raiseGLError(GL_OUT_OF_MEMORY);
            return;
        }
        vertex_set_element(context->vertex_state, &context->default_element);
    }
    if (context->vertex_state && !vertex_bind(context->vertex_state, array))
        raiseGLError(GL_OUT_OF_MEMORY);
}

void override_glDeleteVertexArraysAPPLE(GLsizei n, const GLuint *arrays) {
    CGLContextObj context = appleVertexContext();
    if (!context)
        return;
    if (n < 0)
        raiseGLError(GL_INVALID_VALUE);
    else if (n > 0)
        vertex_delete(context->vertex_group, context->vertex_state, n, arrays);
}

GLboolean override_glIsVertexArrayAPPLE(GLuint array) {
    CGLContextObj context = appleVertexContext();
    return context && array ? vertex_exists(context->vertex_group, array) : GL_FALSE;
}

void override_glVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_VERTEX_ARRAY, size, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glVertexPointer(size, type, stride, pointer);
}

void override_glVertexPointerEXT(GLint size, GLenum type, GLsizei stride, GLsizei count, const GLvoid *pointer) {
    if (count < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        override_glVertexPointer(size, type, stride, pointer);
}

void override_glNormalPointer(GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_NORMAL_ARRAY, 0, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glNormalPointer(type, stride, pointer);
}

void override_glNormalPointerEXT(GLenum type, GLsizei stride, GLsizei count, const GLvoid *pointer) {
    if (count < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        override_glNormalPointer(type, stride, pointer);
}

void override_glColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_COLOR_ARRAY, size, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glColorPointer(size, type, stride, pointer);
}

void override_glColorPointerEXT(GLint size, GLenum type, GLsizei stride, GLsizei count, const GLvoid *pointer) {
    if (count < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        override_glColorPointer(size, type, stride, pointer);
}

void override_glIndexPointer(GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_INDEX_ARRAY, 0, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glIndexPointer(type, stride, pointer);
}

void override_glIndexPointerEXT(GLenum type, GLsizei stride, GLsizei count, const GLvoid *pointer) {
    if (count < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        override_glIndexPointer(type, stride, pointer);
}

void override_glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_TEXTURE_COORD_ARRAY, size, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glTexCoordPointer(size, type, stride, pointer);
}

void override_glTexCoordPointerEXT(GLint size, GLenum type, GLsizei stride, GLsizei count, const GLvoid *pointer) {
    if (count < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        override_glTexCoordPointer(size, type, stride, pointer);
}

void override_glEdgeFlagPointer(GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_EDGE_FLAG_ARRAY, 0, GL_FLOAT, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glEdgeFlagPointer(stride, pointer);
}

void override_glEdgeFlagPointerEXT(GLsizei stride, GLsizei count, const GLboolean *pointer) {
    if (count < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        override_glEdgeFlagPointer(stride, pointer);
}

void override_glSecondaryColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_SECONDARY_COLOR_ARRAY, size, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glSecondaryColorPointer(size, type, stride, pointer);
}

void override_glFogCoordPointer(GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_pointer(state, GL_FOG_COORD_ARRAY, 0, type, stride, pointer) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glFogCoordPointer(type, stride, pointer);
}

void override_glEnableClientState(GLenum array) {
    if (enableElement(array, GL_TRUE))
        return;
    host_glEnableClientState(array);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_enable(state, array, GL_TRUE);
}

void override_glDisableClientState(GLenum array) {
    if (enableElement(array, GL_FALSE))
        return;
    host_glDisableClientState(array);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_enable(state, array, GL_FALSE);
}

void override_glEnableVertexAttribArray(GLuint index) {
    host_glEnableVertexAttribArray(index);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_attrib_enable(state, index, GL_TRUE);
}

void override_glDisableVertexAttribArray(GLuint index) {
    host_glDisableVertexAttribArray(index);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_attrib_enable(state, index, GL_FALSE);
}

void override_glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_attrib_pointer(state, index, size, type, normalized, stride, pointer, GL_FALSE) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glVertexAttribPointer(index, size, type, normalized, stride, pointer);
}

void override_glVertexAttribIPointer(GLuint index, GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
    struct vertex_state *state = currentVertexState();
    GLenum error = state ? vertex_attrib_pointer(state, index, size, type, GL_FALSE, stride, pointer, GL_TRUE) : GL_NO_ERROR;
    if (error)
        raiseGLError(error);
    else
        host_glVertexAttribIPointer(index, size, type, stride, pointer);
}

void override_glClientActiveTexture(GLenum texture) {
    host_glClientActiveTexture(texture);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_client_texture(state, texture);
}

void override_glInterleavedArrays(GLenum format, GLsizei stride, const GLvoid *pointer) {
    host_glInterleavedArrays(format, stride, pointer);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_interleaved(state, format, stride, pointer);
}

void override_glBindBuffer(GLenum target, GLuint buffer) {
    host_glBindBuffer(target, buffer);
    struct vertex_state *state = currentVertexState();
    if (state)
        vertex_bind_buffer(state, target, buffer);
}

void override_glDeleteBuffers(GLsizei n, const GLuint *buffers) {
    // Before the host frees the names: another context of the share group may get them for new buffers at once.
    unsigned features = atomic_load_explicit(&g_bufferStateUsed, memory_order_relaxed);
    if (features && n > 0) {
        CGLContextObj context = gl_tls_bound;
        if (context && !context->in_begin) {
            if (features & VERTEX_STATE_USED)
                vertex_delete_buffers(context->vertex_group, context->vertex_state, n, buffers);
            if (features & BUFFER_PARAMETERS_USED)
                forgetAppleBufferParameters(context->share_group, n, buffers);
        }
    }
    host_glDeleteBuffers(n, buffers);
}

struct apple_buffer_parameters {
    struct apple_buffer_parameters *next;
    uint64_t group;
    GLuint buffer;
    unsigned disabled;
};

static pthread_mutex_t g_bufferParametersLock = PTHREAD_MUTEX_INITIALIZER;
static struct apple_buffer_parameters *g_bufferParameters;

static struct apple_buffer_parameters **bufferParametersLink(uint64_t group, GLuint name) {
    struct apple_buffer_parameters **link = &g_bufferParameters;
    while (*link && ((*link)->group != group || (*link)->buffer != name))
        link = &(*link)->next;
    return link;
}

static void removeBufferParameters(struct apple_buffer_parameters **link) {
    struct apple_buffer_parameters *entry = *link;
    *link = entry->next;
    free(entry);
}

static void forgetAppleBufferParameters(uint64_t group, GLsizei n, const GLuint *names) {
    pthread_mutex_lock(&g_bufferParametersLock);
    if (names) {
        for (GLsizei i = 0; i < n; i++) {
            struct apple_buffer_parameters **link = bufferParametersLink(group, names[i]);
            if (*link)
                removeBufferParameters(link);
        }
    } else {
        struct apple_buffer_parameters **link = &g_bufferParameters;
        while (*link) {
            if ((*link)->group == group)
                removeBufferParameters(link);
            else
                link = &(*link)->next;
        }
    }
    pthread_mutex_unlock(&g_bufferParametersLock);
}

static GLenum appleBufferBinding(GLenum target) {
    switch (target) {
    case GL_ARRAY_BUFFER: return GL_ARRAY_BUFFER_BINDING;
    case GL_ELEMENT_ARRAY_BUFFER: return GL_ELEMENT_ARRAY_BUFFER_BINDING;
    case GL_PIXEL_PACK_BUFFER: return GL_PIXEL_PACK_BUFFER_BINDING;
    case GL_PIXEL_UNPACK_BUFFER: return GL_PIXEL_UNPACK_BUFFER_BINDING;
    // QUIRK: not in the extension, which is older than uniform buffers. Not documented. Evidence: black-box observation
    // on macOS 10.14.4, 26.7.3 and 27.3 (tier 2). Test: opengl_apple_flush_buffer_range.
    case GL_UNIFORM_BUFFER: return GL_UNIFORM_BUFFER_BINDING;
    default: return 0;
    }
}

static GLuint boundAppleBuffer(GLenum binding) {
    GLint name = 0;
    host_glGetIntegerv(binding, &name);
    return (GLuint) name;
}

static unsigned appleBufferParameterBit(GLenum name) {
    return name == GL_BUFFER_SERIALIZED_MODIFY_APPLE ? 1 : name == GL_BUFFER_FLUSHING_UNMAP_APPLE ? 2 : 0;
}

static unsigned disabledBufferParameters(uint64_t group, GLuint name) {
    pthread_mutex_lock(&g_bufferParametersLock);
    struct apple_buffer_parameters *entry = *bufferParametersLink(group, name);
    unsigned disabled = entry ? entry->disabled : 0;
    pthread_mutex_unlock(&g_bufferParametersLock);
    return disabled;
}

void override_glBufferParameteriAPPLE(GLenum target, GLenum pname, GLint parameter) {
    CGLContextObj context = appleVertexContext();
    if (!context)
        return;
    unsigned bit = appleBufferParameterBit(pname);
    GLenum binding = appleBufferBinding(target);
    if (!binding || !bit) {
        raiseGLError(GL_INVALID_ENUM);
        return;
    }
    GLuint name = boundAppleBuffer(binding);
    if (!name) {
        raiseGLError(GL_INVALID_OPERATION);
        return;
    }
    pthread_mutex_lock(&g_bufferParametersLock);
    struct apple_buffer_parameters **link = bufferParametersLink(context->share_group, name);
    if (!parameter && !*link) {
        struct apple_buffer_parameters *entry = calloc(1, sizeof(*entry));
        if (!entry) {
            pthread_mutex_unlock(&g_bufferParametersLock);
            raiseGLError(GL_OUT_OF_MEMORY);
            return;
        }
        entry->group = context->share_group;
        entry->buffer = name;
        *link = entry;
        atomic_fetch_or_explicit(&g_bufferStateUsed, BUFFER_PARAMETERS_USED, memory_order_relaxed);
    }
    if (*link) {
        if (parameter)
            (*link)->disabled &= ~bit;
        else
            (*link)->disabled |= bit;
        if (!(*link)->disabled)
            removeBufferParameters(link);
    }
    pthread_mutex_unlock(&g_bufferParametersLock);
}

void override_glGetBufferParameteriv(GLenum target, GLenum pname, GLint *value) {
    unsigned bit = appleBufferParameterBit(pname);
    CGLContextObj context = gl_tls_bound;
    if (!bit || !context || context->profile != 0 || cgl_gles_mode) {
        host_glGetBufferParameteriv(target, pname, value);
        return;
    }
    if (!appleVertexContext())
        return;
    GLenum binding = appleBufferBinding(target);
    if (!binding) {
        raiseGLError(GL_INVALID_ENUM);
        return;
    }
    GLuint name = boundAppleBuffer(binding);
    if (!name)
        raiseGLError(GL_INVALID_OPERATION);
    else
        *value = !(disabledBufferParameters(context->share_group, name) & bit);
}

static GLint64 hostBufferSize(GLenum target);

void override_glFlushMappedBufferRangeAPPLE(GLenum target, GLintptr offset, GLsizeiptr length) {
    if (!appleVertexContext())
        return;
    if (!appleBufferBinding(target)) {
        raiseGLError(GL_INVALID_ENUM);
        return;
    }
    GLint mapped = GL_FALSE;
    if (boundAppleBuffer(appleBufferBinding(target)))
        host_glGetBufferParameteriv(target, GL_BUFFER_MAPPED, &mapped);
    if (!mapped) {
        raiseGLError(GL_INVALID_OPERATION);
        return;
    }
    GLint64 size = hostBufferSize(target);
    if (offset < 0 || length < 0 || offset > size || length > size - offset)
        raiseGLError(GL_INVALID_VALUE);
    // All writes become visible on unmap. Leave the host mapping open and let
    // unmap commit the whole range, including bytes outside this hint.
}

static int hasMapBufferRange(CGLContextObj context) {
    if (!context->map_buffer_range) {
        const char *version = (const char *) host_glGetString(GL_VERSION);
        int major = 0;
        if (version)
            sscanf(version, "%d", &major);
        int supported = major >= 3 || has_gl_extension(major, "GL_ARB_map_buffer_range");
        context->map_buffer_range = supported ? 1 : -1;
    }
    return context->map_buffer_range > 0;
}

GLvoid *override_glMapBuffer(GLenum target, GLenum access) {
    if ((atomic_load_explicit(&g_bufferStateUsed, memory_order_relaxed) & BUFFER_PARAMETERS_USED)
        && access == GL_WRITE_ONLY) {
        CGLContextObj context = gl_tls_bound;
        GLenum binding = appleBufferBinding(target);
        if (context && !context->profile && !context->in_begin && !cgl_gles_mode && binding) {
            GLuint name = boundAppleBuffer(binding);
            if (name && (disabledBufferParameters(context->share_group, name) & 1) && hasMapBufferRange(context)) {
                GLint64 size = hostBufferSize(target);
                if (size > 0 && size <= INTPTR_MAX)
                    return host_glMapBufferRange(target, 0, (GLsizeiptr) size,
                                                 GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
            }
        }
    }
    return host_glMapBuffer(target, access);
}

void override_glBegin(GLenum mode) {
    host_glBegin(mode);
    CGLContextObj context = gl_tls_bound;
    if (context && context->profile == 0 && mode <= GL_POLYGON)
        context->in_begin = 1;
}

// A list may hold a glBegin without its glEnd.
void override_glEndList(void) {
    host_glEndList();
    CGLContextObj context = gl_tls_bound;
    if (context)
        context->in_begin = 0;
}

void override_glEnd(void) {
    host_glEnd();
    CGLContextObj context = gl_tls_bound;
    if (context)
        context->in_begin = 0;
}

// QUIRK: a mipmap chain whose levels are not all compressed or all uncompressed is complete. The host driver calls
// it incomplete, and a texture that is incomplete is not sampled at all, so an application that compresses the big
// levels of a texture and leaves the last few (smaller than a compression block) uncompressed gets a white
// surface. Not documented. Evidence: black-box observation on macOS 10.14.4 (tier 2), Apple Software Renderer,
// DXT3 levels followed by RGBA levels sampled with a mipmap filter; the same chain is incomplete on the host
// driver. The levels that differ from the base level are kept (they can be read back) but taken out of the chain
// for sampling, by lowering GL_TEXTURE_MAX_LEVEL to the last level that has the format of the base level.
// Test: tests/src/opengl_mixed_mipmap_chain.c
struct mipmap_chain {
    GLuint texture;
    uint32_t defined;     // levels specified by glTexImage2D and glCompressedTexImage2D
    uint32_t compressed;  // of those, the compressed ones
    int clamped;          // GL_TEXTURE_MAX_LEVEL was lowered by this framework
};

#define MIPMAP_CHAIN_LEVELS 16

static pthread_mutex_t g_mipmapChainMutex = PTHREAD_MUTEX_INITIALIZER;
static struct mipmap_chain *g_mipmapChains;
static size_t g_mipmapChainCount, g_mipmapChainCapacity;

static struct mipmap_chain *mipmapChainOf(GLuint texture, int create) {
    for (size_t i = 0; i < g_mipmapChainCount; i++) {
        if (g_mipmapChains[i].texture == texture)
            return &g_mipmapChains[i];
    }
    if (!create)
        return NULL;
    if (g_mipmapChainCount == g_mipmapChainCapacity) {
        size_t capacity = g_mipmapChainCapacity ? g_mipmapChainCapacity * 2 : 64;
        struct mipmap_chain *grown = realloc(g_mipmapChains, capacity * sizeof(*grown));
        if (!grown)
            return NULL;
        g_mipmapChains = grown;
        g_mipmapChainCapacity = capacity;
    }
    struct mipmap_chain *chain = &g_mipmapChains[g_mipmapChainCount++];
    memset(chain, 0, sizeof(*chain));
    chain->texture = texture;
    return chain;
}

static void forgetMipmapChains(GLsizei n, const GLuint *textures) {
    pthread_mutex_lock(&g_mipmapChainMutex);
    for (GLsizei k = 0; k < n; k++) {
        for (size_t i = 0; i < g_mipmapChainCount; i++) {
            if (g_mipmapChains[i].texture == textures[k]) {
                g_mipmapChains[i] = g_mipmapChains[--g_mipmapChainCount];
                break;
            }
        }
    }
    pthread_mutex_unlock(&g_mipmapChainMutex);
}

// A level of the texture bound to GL_TEXTURE_2D was specified, compressed or not
static void noteMipmapLevel(GLenum target, GLint level, int compressed) {
    if (target != GL_TEXTURE_2D || level < 0 || level >= MIPMAP_CHAIN_LEVELS)
        return;
    GLint texture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    if (texture == 0)
        return;

    pthread_mutex_lock(&g_mipmapChainMutex);
    struct mipmap_chain *chain = mipmapChainOf((GLuint) texture, 1);
    if (!chain) {
        pthread_mutex_unlock(&g_mipmapChainMutex);
        return;
    }
    chain->defined |= 1u << level;
    if (compressed)
        chain->compressed |= 1u << level;
    else
        chain->compressed &= ~(1u << level);

    // the first level that is not of the kind of level 0
    int limit = -1;
    if (chain->defined & 1u) {
        uint32_t base = chain->compressed & 1u;
        for (int l = 1; l < MIPMAP_CHAIN_LEVELS; l++) {
            if ((chain->defined >> l & 1u) && (chain->compressed >> l & 1u) != base) {
                limit = l - 1;
                break;
            }
        }
    }
    int lower = limit >= 0 ? limit + 1 : 0;
    int changed = chain->clamped != lower;
    chain->clamped = lower;
    pthread_mutex_unlock(&g_mipmapChainMutex);

    if (changed)
        host_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, limit >= 0 ? limit : 1000);
}

static GLenum host3DcFormat(void) {
    CGLContextObj context = gl_tls_bound;
    if (!context || context->in_begin || cgl_gles_mode)
        return 0;
    if (context->format_3dc < 0) {
        const char *extensions = context->profile == 0 ? (const char *) host_glGetString(GL_EXTENSIONS) : NULL;
        int ati, latc;
        if (context->profile == 0) {
            const char *version = (const char *) host_glGetString(GL_VERSION);
            int major = 0, minor = 0;
            if (version)
                sscanf(version, "%d.%d", &major, &minor);
            context->compressed_pixel_buffers = major > 2 || (major == 2 && minor >= 1)
                || host_list_has(extensions, "GL_ARB_pixel_buffer_object")
                || host_list_has(extensions, "GL_EXT_pixel_buffer_object");
            ati = host_list_has(extensions, "GL_ATI_texture_compression_3dc");
            latc = host_list_has(extensions, "GL_EXT_texture_compression_latc");
            context->compressed_pixel_storage = host_list_has(extensions, "GL_ARB_compressed_texture_pixel_storage");
        } else {
            pthread_once(&image_functions_once, load_image_functions);
            ati = has_gl_extension(3, "GL_ATI_texture_compression_3dc");
            latc = has_gl_extension(3, "GL_EXT_texture_compression_latc");
            context->compressed_pixel_buffers = 1;
            context->compressed_pixel_storage = has_gl_extension(3, "GL_ARB_compressed_texture_pixel_storage");
        }
        context->format_3dc = ati ? APPLE_3DC_FORMAT : latc ? GL_COMPRESSED_LUMINANCE_ALPHA_LATC2_EXT : 0;
    }
    return context->format_3dc;
}

static GLenum translated3DcFormat(GLenum format) {
    if (format == APPLE_3DC_FORMAT) {
        GLenum host = host3DcFormat();
        if (host)
            return host;
    }
    return format;
}

// Use tightly packed blocks even when the host exposes compressed pixel storage.
static GLint saveCompressedBlockSize(GLenum pname) {
    CGLContextObj context = gl_tls_bound;
    GLint size = 0;
    if (context->compressed_pixel_storage) {
        host_glGetIntegerv(pname, &size);
        if (size)
            host_glPixelStorei(pname, 0);
    }
    return size;
}

static GLuint compressedBufferBinding(int pack) {
    CGLContextObj context = gl_tls_bound;
    if (!context->compressed_pixel_buffers)
        return 0;
    GLint buffer = 0;
    host_glGetIntegerv(pack ? GL_PIXEL_PACK_BUFFER_BINDING : GL_PIXEL_UNPACK_BUFFER_BINDING, &buffer);
    return (GLuint) buffer;
}

static GLint64 hostBufferSize(GLenum target) {
    GLint size = 0;
    host_glGetBufferParameteriv(target, GL_BUFFER_SIZE, &size);
    if (size >= 0 && size != INT_MAX)
        return size;
    const char *version = (const char *) host_glGetString(GL_VERSION);
    int major = 0, minor = 0;
    if (version)
        sscanf(version, "%d.%d", &major, &minor);
    if (major < 3 || (major == 3 && minor < 2))
        return size;
    GLint64 wide = 0;
    host_glGetBufferParameteri64v(target, GL_BUFFER_SIZE, &wide);
    return wide;
}

static int compressedBufferHolds(GLenum target, const void *offset, GLsizei length) {
    GLint mapped = GL_FALSE;
    host_glGetBufferParameteriv(target, GL_BUFFER_MAPPED, &mapped);
    if (mapped)
        return 0;
    GLint64 size = hostBufferSize(target);
    uint64_t start = (uintptr_t) offset;
    return size >= 0 && start <= (uint64_t) size && start <= INTPTR_MAX
        && (uint64_t) length <= (uint64_t) size - start;
}

struct compressed_3dc {
    GLuint buffer;
    void *bytes;
};

static int prepare3DcUpload(struct compressed_3dc *stage, GLsizei width, GLsizei height,
                            GLsizei imageSize, const void **data) {
    if (imageSize <= 0 || width <= 0 || height <= 0)
        return 1;
    uint64_t blocks = (((uint64_t) width + 3) / 4) * (((uint64_t) height + 3) / 4);
    if (blocks * 16 != (uint64_t) imageSize)
        return 1;
    GLuint buffer = compressedBufferBinding(0);
    if (buffer && !compressedBufferHolds(GL_PIXEL_UNPACK_BUFFER, *data, imageSize))
        return raiseGLError(GL_INVALID_OPERATION);
    if (!buffer && !*data)
        return 1;
    stage->bytes = malloc((size_t) imageSize);
    if (!stage->bytes)
        return raiseGLError(GL_OUT_OF_MEMORY);
    if (buffer) {
        host_glGetBufferSubData(GL_PIXEL_UNPACK_BUFFER, (GLintptr) (uintptr_t) *data, imageSize, stage->bytes);
        exchange3DcBlocks(stage->bytes, stage->bytes, imageSize);
        host_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        stage->buffer = buffer;
    } else {
        exchange3DcBlocks(stage->bytes, *data, imageSize);
    }
    *data = stage->bytes;
    return 1;
}

static void finish3DcUpload(const struct compressed_3dc *stage) {
    if (stage->buffer)
        host_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, stage->buffer);
    free(stage->bytes);
}

void override_glCompressedTexImage2D(GLenum target, GLint level, GLenum internalFormat, GLsizei width, GLsizei height,
                                    GLint border, GLsizei imageSize, const GLvoid *data) {
    GLenum hostFormat = internalFormat == APPLE_3DC_FORMAT ? host3DcFormat() : 0;
    if (hostFormat) {
        struct compressed_3dc stage = {0};
        if (!prepare3DcUpload(&stage, width, height, imageSize, &data))
            return;
        GLint block = saveCompressedBlockSize(GL_UNPACK_COMPRESSED_BLOCK_SIZE);
        host_glCompressedTexImage2D(target, level, hostFormat, width, height, border, imageSize, data);
        if (block)
            host_glPixelStorei(GL_UNPACK_COMPRESSED_BLOCK_SIZE, block);
        finish3DcUpload(&stage);
    } else {
        host_glCompressedTexImage2D(target, level, internalFormat, width, height, border, imageSize, data);
    }
    noteMipmapLevel(target, level, 1);
}

void override_glCompressedTexImage2DARB(GLenum target, GLint level, GLenum internalFormat, GLsizei width,
                                       GLsizei height, GLint border, GLsizei imageSize, const GLvoid *data) {
    override_glCompressedTexImage2D(target, level, internalFormat, width, height, border, imageSize, data);
}

void override_glCompressedTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width,
                                       GLsizei height, GLenum format, GLsizei imageSize, const GLvoid *data) {
    GLenum hostFormat = format == APPLE_3DC_FORMAT ? host3DcFormat() : 0;
    if (hostFormat) {
        struct compressed_3dc stage = {0};
        if (!prepare3DcUpload(&stage, width, height, imageSize, &data))
            return;
        GLint block = saveCompressedBlockSize(GL_UNPACK_COMPRESSED_BLOCK_SIZE);
        host_glCompressedTexSubImage2D(target, level, x, y, width, height, hostFormat, imageSize, data);
        if (block)
            host_glPixelStorei(GL_UNPACK_COMPRESSED_BLOCK_SIZE, block);
        finish3DcUpload(&stage);
    } else {
        host_glCompressedTexSubImage2D(target, level, x, y, width, height, format, imageSize, data);
    }
}

static int matchesHost3DcFormat(GLenum format, GLenum hostFormat) {
    // Drivers may report LATC2 as the internal format even for an ATI upload.
    return hostFormat && (format == hostFormat || format == GL_COMPRESSED_LUMINANCE_ALPHA_LATC2_EXT);
}

void override_glGetCompressedTexImage(GLenum target, GLint level, GLvoid *data) {
    GLenum hostFormat = host3DcFormat();
    GLint format = 0;
    if (hostFormat && (target == GL_TEXTURE_1D || target == GL_TEXTURE_2D || target == GL_TEXTURE_3D
        || target == GL_TEXTURE_1D_ARRAY || target == GL_TEXTURE_2D_ARRAY
        || (target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z)))
        host_glGetTexLevelParameteriv(target, level, GL_TEXTURE_INTERNAL_FORMAT, &format);
    if (!matchesHost3DcFormat((GLenum) format, hostFormat)) {
        host_glGetCompressedTexImage(target, level, data);
        return;
    }
    GLint size = 0;
    host_glGetTexLevelParameteriv(target, level, GL_TEXTURE_COMPRESSED_IMAGE_SIZE, &size);
    GLuint buffer = compressedBufferBinding(1);
    if (buffer && size > 0 && !compressedBufferHolds(GL_PIXEL_PACK_BUFFER, data, size)) {
        raiseGLError(GL_INVALID_OPERATION);
        return;
    }
    if (!buffer || size <= 0) {
        GLint block = saveCompressedBlockSize(GL_PACK_COMPRESSED_BLOCK_SIZE);
        host_glGetCompressedTexImage(target, level, data);
        if (block)
            host_glPixelStorei(GL_PACK_COMPRESSED_BLOCK_SIZE, block);
        if (!buffer && data && size > 0)
            exchange3DcBlocks(data, data, size);
        return;
    }
    void *bytes = malloc((size_t) size);
    if (!bytes) {
        raiseGLError(GL_OUT_OF_MEMORY);
        return;
    }
    host_glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    GLint block = saveCompressedBlockSize(GL_PACK_COMPRESSED_BLOCK_SIZE);
    host_glGetCompressedTexImage(target, level, bytes);
    if (block)
        host_glPixelStorei(GL_PACK_COMPRESSED_BLOCK_SIZE, block);
    host_glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
    exchange3DcBlocks(bytes, bytes, size);
    host_glBufferSubData(GL_PIXEL_PACK_BUFFER, (GLintptr) (uintptr_t) data, size, bytes);
    free(bytes);
}

void override_glGetTexLevelParameteriv(GLenum target, GLint level, GLenum name, GLint *value) {
    if (name != GL_TEXTURE_INTERNAL_FORMAT) {
        host_glGetTexLevelParameteriv(target, level, name, value);
        return;
    }
    GLint format = -1;
    host_glGetTexLevelParameteriv(target, level, name, &format);
    if (format != -1) {
        if (format == GL_COMPRESSED_LUMINANCE_ALPHA_LATC2_EXT && matchesHost3DcFormat(format, host3DcFormat()))
            format = APPLE_3DC_FORMAT;
        *value = format;
    }
}

void override_glGetTexLevelParameterfv(GLenum target, GLint level, GLenum name, GLfloat *value) {
    if (name != GL_TEXTURE_INTERNAL_FORMAT) {
        host_glGetTexLevelParameterfv(target, level, name, value);
        return;
    }
    GLint format = -1;
    override_glGetTexLevelParameteriv(target, level, name, &format);
    if (format != -1)
        *value = (GLfloat) format;
}

// GL_APPLE_ycbcr_422: pixels in GL_YCBCR_422_APPLE are 16-bit values that hold a pixel's luma and, in turn, Cb (even
// pixels) and Cr (odd pixels) of the pair. GL_UNSIGNED_SHORT_8_8_APPLE has the luma in the high byte and
// GL_UNSIGNED_SHORT_8_8_REV_APPLE in the low byte. Few hosts take the format, so an image of it goes through a buffer of
// BGRA bytes: the program's image is converted to it before an upload, and from it after a readback. The extension
// leaves the conversion to the implementation. Uploads take BT.601 studio range here, as CoreVideo's 4:2:2 buffers do
// and as macOS does.
// https://registry.khronos.org/OpenGL/extensions/APPLE/APPLE_ycbcr_422.txt
//
// GL_APPLE_rgb_422: the same with GL_RGB_422_APPLE, but nothing is converted. G holds the luma, B Cb and R Cr, for a
// shader of the program to work with.
// https://registry.khronos.org/OpenGL/extensions/APPLE/APPLE_rgb_422.txt

// The pixel store state that a transfer uses
struct transfer_state {
    struct pixel_store store;
    GLint swapBytes, imageHeight, skipImages;
};

static void saveTransferState(int pack, int dimensions, struct transfer_state *state) {
    memset(state, 0, sizeof(*state));
    savePixelStore(pack, &state->store);
    if (!cgl_gles_mode)
        host_glGetIntegerv(pack ? GL_PACK_SWAP_BYTES : GL_UNPACK_SWAP_BYTES, &state->swapBytes);
    if (dimensions == 3) {
        host_glGetIntegerv(pack ? GL_PACK_IMAGE_HEIGHT : GL_UNPACK_IMAGE_HEIGHT, &state->imageHeight);
        host_glGetIntegerv(pack ? GL_PACK_SKIP_IMAGES : GL_UNPACK_SKIP_IMAGES, &state->skipImages);
    }
}

static void setTransferState(int pack, int dimensions, const struct transfer_state *state) {
    setPixelStore(pack, &state->store);
    if (!cgl_gles_mode)
        host_glPixelStorei(pack ? GL_PACK_SWAP_BYTES : GL_UNPACK_SWAP_BYTES, state->swapBytes);
    if (dimensions == 3) {
        host_glPixelStorei(pack ? GL_PACK_IMAGE_HEIGHT : GL_UNPACK_IMAGE_HEIGHT, state->imageHeight);
        host_glPixelStorei(pack ? GL_PACK_SKIP_IMAGES : GL_UNPACK_SKIP_IMAGES, state->skipImages);
    }
}

// A transfer that goes through a buffer of the framework. Zero it, call beginPixelStage, give the host bytes (if it is
// not NULL) in place of the program's pixels, and call endPixelStage or finishRead.
struct pixel_stage {
    uint8_t *bytes;  // the image as the host reads or writes it, without gaps
    int pack, dimensions, lumaFirst, raw, failed;
    size_t plainRow;  // bytes of a row that is only copied (GL_APPLE_row_bytes), 0 for the packed formats
    int pitched;      // the host got the row bytes as a row length
    size_t width, height, depth;
    struct pixel_layout layout;
    struct transfer_state saved;
    struct gl_errors errors;
};

// Makes glGetError return error, in addition to what it has to return already. Returns 0. There is no harmless call that
// raises GL_OUT_OF_MEMORY, so a buffer that cannot be had is reported as GL_INVALID_OPERATION.
static int raiseGLError(GLenum error) {
    if (error == GL_INVALID_ENUM)
        host_glGetIntegerv(0, &(GLint) { 0 });
    else if (error == GL_INVALID_VALUE)
        glGenTextures(-1, NULL);
    else
        glUniform1i(-2, 0);
    return 0;
}

// Copies the image between bytes and memory, where its first row is
static void copyStageRows(const struct pixel_stage *stage, uint8_t *memory) {
    uint8_t *bytes = stage->bytes;
    size_t stride = stage->plainRow ? stage->plainRow : stage->width * 4;
    for (size_t z = 0; z < stage->depth; z++) {
        for (size_t y = 0; y < stage->height; y++, bytes += stride) {
            uint8_t *row = memory + z * stage->layout.image + y * stage->layout.row;
            if (stage->plainRow)
                memcpy(stage->pack ? row : bytes, stage->pack ? bytes : row, stride);
            else if (stage->raw && stage->pack)
                packRaw422Row(row, bytes, stage->width, stage->lumaFirst);
            else if (stage->raw)
                unpackRaw422Row(bytes, row, stage->width, stage->lumaFirst);
            else if (stage->pack)
                // QUIRK: readbacks give full-range values, although uploads take studio range: a red pixel is read as
                // luma 76 and not 81. Not documented (the extension leaves both conversions open). Evidence: black-box
                // observation on macOS 10.14.4, 26.7.3 (Apple Software Renderer) and 27.3 (also an Apple GPU), tier 2,
                // glReadPixels and glGetTexImage. Test: opengl_apple_ycbcr_422 (readback values). What is written back
                // into a surface keeps the range that the surface's video format has, as the Apple GPU does.
                pack422Row(row, bytes, stage->width, stage->lumaFirst, !t_readingBack);
            else
                unpack422Row(bytes, row, stage->width, stage->lumaFirst);
        }
    }
}

// Copies between bytes and the program's image at pixels, which is an offset if a pixel buffer object is bound
static int copyStage(const struct pixel_stage *stage, const void *pixels) {
    if (!stage->saved.store.buffer) {
        copyStageRows(stage, (uint8_t *) pixels + stage->layout.offset);
        return 1;
    }
    GLenum target = stage->pack ? GL_PIXEL_PACK_BUFFER : GL_PIXEL_UNPACK_BUFFER;
    GLintptr offset = (GLintptr) ((uintptr_t) pixels + stage->layout.offset);
    size_t length = stage->layout.end - stage->layout.offset;
    uint8_t *copy = malloc(length);
    if (!copy)
        return 0;
    // for a readback, too: the bytes between the rows stay as they are
    glGetBufferSubData(target, offset, (GLsizeiptr) length, copy);
    copyStageRows(stage, copy);
    if (stage->pack)
        glBufferSubData(target, offset, (GLsizeiptr) length, copy);
    free(copy);
    return 1;
}

// Whether the image is inside the bound pixel buffer object, at an offset that suits its type, and the object not mapped
static int pixelBufferHolds(const struct pixel_stage *stage, const void *pixels, size_t datum) {
    GLenum target = stage->pack ? GL_PIXEL_PACK_BUFFER : GL_PIXEL_UNPACK_BUFFER;
    GLint size = 0, mapped = GL_FALSE;
    glGetBufferParameteriv(target, GL_BUFFER_SIZE, &size);
    glGetBufferParameteriv(target, GL_BUFFER_MAPPED, &mapped);
    size_t end;
    // a size of 2 GB or more does not fit in size; the transfer from the object checks it then
    return !mapped && (uintptr_t) pixels % datum == 0
        && !__builtin_add_overflow((uintptr_t) pixels, stage->layout.end, &end)
        && (size < 0 || size == INT_MAX || end <= (size_t) size);
}

// Whether a transfer has to go through beginPixelStage. Programs that do not use what it is for pay only for this.
static int usesPixelStage(int pack, GLenum format, GLenum type) {
    if (needsPixelStage(format, type))
        return 1;
    const GLint *rowBytes = rowBytesOfContext(pack);
    return rowBytes != NULL && *rowBytes != 0;
}

// Prepares a transfer of an image that usesPixelStage names: for an upload, converts it. Changes format and type to what
// the host gets. Returns 0 if the call is an error, which has been raised; the host is not to be called then. Images that
// need no buffer (there are no pixels, or a size that the host is to reject) leave bytes NULL.
static int beginPixelStage(struct pixel_stage *stage, int pack, int dimensions, GLsizei width, GLsizei height,
                           GLsizei depth, GLenum *format, GLenum *type, const void *pixels) {
    CGLContextObj context = CGLGetCurrentContext();
    if (!context)
        return 0;
    stage->pack = pack;
    stage->dimensions = dimensions;
    size_t datum = pixelDatumSize(*type), pixelBytes = pixelSize(*format, *type);
    int packed = needsPixelStage(*format, *type);
    if (packed) {
        // The errors are those of macOS (black-box observation on 10.14.4, 26.7.3 and 27.3), where core contexts do not
        // have GL_YCBCR_422_APPLE. An unknown type is GL_INVALID_ENUM and one that does not go with the format
        // GL_INVALID_OPERATION.
        if ((*format == GL_YCBCR_422_APPLE && context->profile != 0) || datum == 0)
            return raiseGLError(GL_INVALID_ENUM);
        if ((*format != GL_YCBCR_422_APPLE && *format != GL_RGB_422_APPLE) || !packed422Type(*type)
            || (*format == GL_RGB_422_APPLE && width > 0 && width % 2 != 0))
            return raiseGLError(GL_INVALID_OPERATION);
    } else if (dimensions == 1 || pixelBytes == 0) {
        return 1;  // one row has no pitch, and the host decides on a format unknown here
    }

    saveTransferState(pack, dimensions, &stage->saved);
    const struct pixel_store *store = &stage->saved.store;
    struct transfer_state tight = { .store = { .alignment = 1 } };
    if (packed) {
#ifdef __BIG_ENDIAN__
        stage->lumaFirst = *type == GL_UNSIGNED_SHORT_8_8_APPLE;
#else
        stage->lumaFirst = *type != GL_UNSIGNED_SHORT_8_8_APPLE;
#endif
        if (stage->saved.swapBytes)
            stage->lumaFirst = !stage->lumaFirst;
        stage->raw = *format == GL_RGB_422_APPLE;
        *format = GL_BGRA;
        *type = GL_UNSIGNED_BYTE;
    } else if ((size_t) store->rowBytes % pixelBytes == 0) {
        host_glPixelStorei(pack ? GL_PACK_ROW_LENGTH : GL_UNPACK_ROW_LENGTH, store->rowBytes / (GLint) pixelBytes);
        host_glPixelStorei(pack ? GL_PACK_ALIGNMENT : GL_UNPACK_ALIGNMENT, 1);
        stage->pitched = 1;
        return 1;
    } else {
        tight.swapBytes = stage->saved.swapBytes;
    }
    // (no alignment can be read between glBegin and glEnd, where the host's call is the error)
    if (width <= 0 || height <= 0 || depth <= 0 || store->alignment <= 0 || (!pixels && !store->buffer))
        return 1;

    stage->width = (size_t) width;
    stage->height = (size_t) height;
    stage->depth = (size_t) depth;
    struct pixel_layout bytes;
    if (!pixelLayout(&stage->layout, stage->width, stage->height, stage->depth, pixelBytes, (size_t) store->rowBytes,
                     (size_t) store->rowLength, (size_t) stage->saved.imageHeight, (size_t) store->alignment,
                     (size_t) store->skipPixels, dimensions > 1 ? (size_t) store->skipRows : 0,
                     (size_t) stage->saved.skipImages)
        || !pixelLayout(&bytes, stage->width, stage->height, stage->depth, packed ? 4 : pixelBytes, 0, 0, 0, 1, 0, 0, 0)
        || (store->buffer && !pixelBufferHolds(stage, pixels, datum))
        || !(stage->bytes = malloc(bytes.end)))
        return raiseGLError(GL_INVALID_OPERATION);
    stage->plainRow = packed ? 0 : bytes.row;
    if (!pack && !copyStage(stage, pixels)) {
        free(stage->bytes);
        return raiseGLError(GL_INVALID_OPERATION);
    }
    if (pack)
        saveGLErrors(&stage->errors);
    setTransferState(pack, dimensions, &tight);
    return 1;
}

static void endPixelStage(struct pixel_stage *stage) {
    if (stage->pitched) {
        host_glPixelStorei(stage->pack ? GL_PACK_ROW_LENGTH : GL_UNPACK_ROW_LENGTH, stage->saved.store.rowLength);
        host_glPixelStorei(stage->pack ? GL_PACK_ALIGNMENT : GL_UNPACK_ALIGNMENT, stage->saved.store.alignment);
    }
    if (!stage->bytes)
        return;
    setTransferState(stage->pack, stage->dimensions, &stage->saved);
    free(stage->bytes);
}

// After the host was to read an image back: hands it to the program. Returns 1 if the same call is to be made again:
// it failed, which has to be found out with glGetError, and raises its error once more for the program.
static int finishRead(struct pixel_stage *stage, void *pixels) {
    if (stage->bytes && !stage->failed) {
        stage->failed = host_glGetError() != GL_NO_ERROR;
        restoreGLErrors(&stage->errors);
        if (stage->failed)
            return 1;
        setTransferState(1, stage->dimensions, &stage->saved);
        if (!copyStage(stage, pixels))
            raiseGLError(GL_INVALID_OPERATION);
    }
    endPixelStage(stage);
    return 0;
}

static int isProxyTexture(GLenum target) {
    return target == GL_PROXY_TEXTURE_1D || target == GL_PROXY_TEXTURE_2D || target == GL_PROXY_TEXTURE_3D
        || target == GL_PROXY_TEXTURE_RECTANGLE || target == GL_PROXY_TEXTURE_CUBE_MAP
        || target == GL_PROXY_TEXTURE_1D_ARRAY || target == GL_PROXY_TEXTURE_2D_ARRAY;
}

// GL_RGB_RAW_422_APPLE leaves it to the implementation how the values are kept. They are kept as GL_RGB8, which is also
// what macOS' software renderer says it uses.
static GLint hostInternalFormat(GLint internalFormat) {
    return internalFormat == GL_RGB_RAW_422_APPLE ? GL_RGB8 : internalFormat;
}

// Makes an upload of an image of width x height x depth pixels, call being the host's function with pixels as its last
// argument.
#define STAGED_UPLOAD(dimensions, width, height, depth, call) \
    do { \
        struct pixel_stage stage; \
        stage.bytes = NULL; \
        stage.pitched = 0; \
        if (usesPixelStage(0, format, type)) { \
            memset(&stage, 0, sizeof(stage)); \
            if (!beginPixelStage(&stage, 0, dimensions, width, height, depth, &format, &type, pixels)) \
                return; \
            if (stage.bytes) \
                pixels = stage.bytes; \
        } \
        call; \
        endPixelStage(&stage); \
    } while (0)

// The same for a readback
#define STAGED_READ(dimensions, width, height, depth, call) \
    do { \
        struct pixel_stage stage; \
        void *image = pixels; \
        memset(&stage, 0, sizeof(stage)); \
        if (!beginPixelStage(&stage, 1, dimensions, width, height, depth, &format, &type, pixels)) \
            return; \
        if (stage.bytes) \
            pixels = stage.bytes; \
        do \
            call; \
        while (finishRead(&stage, image)); \
    } while (0)

void override_glTexImage1D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLint border,
                           GLenum format, GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(1, isProxyTexture(target) ? 0 : width, 1, 1,
                  host_glTexImage1D(target, level, hostInternalFormat(translated3DcFormat(internalFormat)), width, border, format, type,
                                    pixels));
}

void override_glTexImage3D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height,
                           GLsizei depth, GLint border, GLenum format, GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(3, isProxyTexture(target) ? 0 : width, height, depth,
                  host_glTexImage3D(target, level, hostInternalFormat(internalFormat), width, height, depth, border,
                                    format, type, pixels));
}

void override_glTexSubImage1D(GLenum target, GLint level, GLint x, GLsizei width, GLenum format, GLenum type,
                              const GLvoid *pixels) {
    STAGED_UPLOAD(1, width, 1, 1, host_glTexSubImage1D(target, level, x, width, format, type, pixels));
}

void override_glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height,
                              GLenum format, GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(2, width, height, 1,
                  host_glTexSubImage2D(target, level, x, y, width, height, format, type, pixels));
}

void override_glTexSubImage3D(GLenum target, GLint level, GLint x, GLint y, GLint z, GLsizei width, GLsizei height,
                              GLsizei depth, GLenum format, GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(3, width, height, depth,
                  host_glTexSubImage3D(target, level, x, y, z, width, height, depth, format, type, pixels));
}

void override_glDrawPixels(GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(2, width, height, 1, host_glDrawPixels(width, height, format, type, pixels));
}

void override_glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
                           GLvoid *pixels) {
    if (usesPixelStage(1, format, type))
        STAGED_READ(2, width, height, 1, host_glReadPixels(x, y, width, height, format, type, pixels));
    else
        host_glReadPixels(x, y, width, height, format, type, pixels);
}

void override_glGetTexImage(GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pixels) {
    if (!usesPixelStage(1, format, type)) {
        host_glGetTexImage(target, level, format, type, pixels);
        return;
    }
    // A bad target or level is an error of these queries already, and leaves the sizes 0.
    GLint width = 0, height = 0, depth = 0;
    glGetTexLevelParameteriv(target, level, GL_TEXTURE_WIDTH, &width);
    if (width == 0)
        return;
    glGetTexLevelParameteriv(target, level, GL_TEXTURE_HEIGHT, &height);
    glGetTexLevelParameteriv(target, level, GL_TEXTURE_DEPTH, &depth);
    STAGED_READ(target == GL_TEXTURE_1D ? 1 : target == GL_TEXTURE_3D || target == GL_TEXTURE_2D_ARRAY ? 3 : 2,
                width, height, depth, host_glGetTexImage(target, level, format, type, pixels));
}

void override_glCopyTexImage2D(GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width,
                               GLsizei height, GLint border) {
    host_glCopyTexImage2D(target, level, (GLenum) hostInternalFormat(translated3DcFormat(internalFormat)), x, y, width, height,
                          border);
}

// The imaging subset (GL_ARB_imaging) takes the packed formats as well. Hosts without it have none of these functions.

void override_glColorTable(GLenum target, GLenum internalFormat, GLsizei width, GLenum format, GLenum type,
                           const GLvoid *pixels) {
    STAGED_UPLOAD(1, width, 1, 1, host_glColorTable(target, internalFormat, width, format, type, pixels));
}

void override_glColorSubTable(GLenum target, GLsizei start, GLsizei width, GLenum format, GLenum type,
                              const GLvoid *pixels) {
    STAGED_UPLOAD(1, width, 1, 1, host_glColorSubTable(target, start, width, format, type, pixels));
}

void override_glConvolutionFilter1D(GLenum target, GLenum internalFormat, GLsizei width, GLenum format, GLenum type,
                                    const GLvoid *pixels) {
    STAGED_UPLOAD(1, width, 1, 1, host_glConvolutionFilter1D(target, internalFormat, width, format, type, pixels));
}

void override_glConvolutionFilter2D(GLenum target, GLenum internalFormat, GLsizei width, GLsizei height, GLenum format,
                                    GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(2, width, height, 1,
                  host_glConvolutionFilter2D(target, internalFormat, width, height, format, type, pixels));
}

void override_glSeparableFilter2D(GLenum target, GLenum internalFormat, GLsizei width, GLsizei height, GLenum format,
                                  GLenum type, const GLvoid *row, const GLvoid *column) {
    if (!usesPixelStage(0, format, type)) {
        host_glSeparableFilter2D(target, internalFormat, width, height, format, type, row, column);
        return;
    }
    struct pixel_stage rows = { 0 }, columns = { 0 };
    GLenum columnFormat = format, columnType = type;
    // The second stage finds the pixel store state that the first has set, so the first ends before it.
    uint8_t *converted = NULL;
    if (!beginPixelStage(&rows, 0, 1, width, 1, 1, &format, &type, row))
        return;
    if (rows.bytes) {
        converted = rows.bytes;
        setTransferState(0, 1, &rows.saved);
    }
    if (beginPixelStage(&columns, 0, 1, height, 1, 1, &columnFormat, &columnType, column)) {
        host_glSeparableFilter2D(target, internalFormat, width, height, format, type, converted ? converted : row,
                                 columns.bytes ? columns.bytes : column);
        endPixelStage(&columns);
    }
    free(converted);
}

static void getSeparableFilterPart(GLenum target, GLenum format, GLenum type, GLsizei length, GLvoid *pixels, int column,
                                   GLvoid *other) {
    STAGED_READ(1, length, 1, 1,
                host_glGetSeparableFilter(target, format, type, column ? other : pixels, column ? pixels : other, NULL));
}

void override_glGetSeparableFilter(GLenum target, GLenum format, GLenum type, GLvoid *row, GLvoid *column,
                                   GLvoid *span) {
    if (!usesPixelStage(1, format, type)) {
        host_glGetSeparableFilter(target, format, type, row, column, span);
        return;
    }
    // One filter at a time; the other goes where nobody reads it.
    GLint width = 0, height = 0;
    glGetConvolutionParameteriv(target, GL_CONVOLUTION_WIDTH, &width);
    glGetConvolutionParameteriv(target, GL_CONVOLUTION_HEIGHT, &height);
    void *other = calloc((size_t) (width > height ? width : height) + 1, 4);
    if (!other) {
        raiseGLError(GL_INVALID_OPERATION);
        return;
    }
    getSeparableFilterPart(target, format, type, width, row, 0, other);
    getSeparableFilterPart(target, format, type, height, column, 1, other);
    free(other);
}

void override_glGetColorTable(GLenum target, GLenum format, GLenum type, GLvoid *pixels) {
    if (!usesPixelStage(1, format, type)) {
        host_glGetColorTable(target, format, type, pixels);
        return;
    }
    GLint width = 0;
    glGetColorTableParameteriv(target, GL_COLOR_TABLE_WIDTH, &width);
    STAGED_READ(1, width, 1, 1, host_glGetColorTable(target, format, type, pixels));
}

void override_glGetConvolutionFilter(GLenum target, GLenum format, GLenum type, GLvoid *pixels) {
    if (!usesPixelStage(1, format, type)) {
        host_glGetConvolutionFilter(target, format, type, pixels);
        return;
    }
    GLint width = 0, height = 1;
    glGetConvolutionParameteriv(target, GL_CONVOLUTION_WIDTH, &width);
    if (target == GL_CONVOLUTION_2D)
        glGetConvolutionParameteriv(target, GL_CONVOLUTION_HEIGHT, &height);
    STAGED_READ(2, width, height, 1, host_glGetConvolutionFilter(target, format, type, pixels));
}

void override_glGetHistogram(GLenum target, GLboolean reset, GLenum format, GLenum type, GLvoid *pixels) {
    if (!usesPixelStage(1, format, type)) {
        host_glGetHistogram(target, reset, format, type, pixels);
        return;
    }
    GLint width = 0;
    glGetHistogramParameteriv(target, GL_HISTOGRAM_WIDTH, &width);
    STAGED_READ(1, width, 1, 1, host_glGetHistogram(target, reset, format, type, pixels));
}

void override_glGetMinmax(GLenum target, GLboolean reset, GLenum format, GLenum type, GLvoid *pixels) {
    if (usesPixelStage(1, format, type))
        STAGED_READ(1, 2, 1, 1, host_glGetMinmax(target, reset, format, type, pixels));
    else
        host_glGetMinmax(target, reset, format, type, pixels);
}

// GL_APPLE_client_storage lets the implementation keep using the application's memory for a texture instead of copying
// it. Copying is allowed, and is what the host does, so the switch for it has no effect besides being kept.
// https://registry.khronos.org/OpenGL/extensions/APPLE/APPLE_client_storage.txt
void override_glPixelStorei(GLenum name, GLint value) {
    GLint *state = (GLint *) applePixelStoreValue(name);
    if (state == NULL) {
        host_glPixelStorei(name, value);
    } else if (name == GL_UNPACK_CLIENT_STORAGE_APPLE) {
        *state = value != 0;
    } else if (value < 0) {
        raiseGLError(GL_INVALID_VALUE);
    } else {
        *state = value;
        if (value != 0)
            atomic_store_explicit(&g_rowBytesUsed, 1, memory_order_relaxed);
    }
}

// GL_APPLE_row_bytes has its names for glPixelStorei only, so the host gets them here and raises GL_INVALID_ENUM.
void override_glPixelStoref(GLenum name, GLfloat value) {
    if (name == GL_UNPACK_CLIENT_STORAGE_APPLE)
        override_glPixelStorei(name, value != 0);
    else
        host_glPixelStoref(name, value);
}

// Core contexts have no client attributes; their calls are errors of the host.
void override_glPushClientAttrib(GLbitfield mask) {
    CGLContextObj context = gl_tls_bound;
    if (context && context->profile == 0 && !context->in_begin && context->client_attrib_depth < CGL_CLIENT_ATTRIB_STACK_DEPTH) {
        int level = context->client_attrib_depth;
        struct vertex_snapshot *snapshot = NULL;
        if ((mask & GL_CLIENT_VERTEX_ARRAY_BIT) && context->vertex_state) {
            snapshot = vertex_save(context->vertex_state);
            if (!snapshot) {
                raiseGLError(GL_OUT_OF_MEMORY);
                return;
            }
        }
        context->client_attribs[level].vertex = snapshot;
        context->client_attribs[level].element = context->default_element;
        context->client_attribs[level].host_vertex = !snapshot && (mask & GL_CLIENT_VERTEX_ARRAY_BIT);
        context->client_attribs[level].saved = (mask & GL_CLIENT_PIXEL_STORE_BIT) != 0;
        context->client_attribs[level].store = context->apple_pixel_store;
        context->client_attrib_depth++;
        if (snapshot)
            mask &= ~GL_CLIENT_VERTEX_ARRAY_BIT;
    }
    host_glPushClientAttrib(mask);
}

void override_glPopClientAttrib(void) {
    CGLContextObj context = gl_tls_bound;
    host_glPopClientAttrib();
    if (context && !context->in_begin && context->client_attrib_depth > 0) {
        int level = --context->client_attrib_depth;
        if (context->client_attribs[level].saved)
            context->apple_pixel_store = context->client_attribs[level].store;
        struct vertex_snapshot *snapshot = context->client_attribs[level].vertex;
        if (snapshot) {
            if (!vertex_restore(context->vertex_state, snapshot))
                raiseGLError(GL_OUT_OF_MEMORY);
            vertex_snapshot_destroy(snapshot);
        } else if (context->client_attribs[level].host_vertex) {
            // The host saved these arrays before the first nonzero Apple binding.
            if (context->vertex_state)
                vertex_recapture(context->vertex_state);
            setElement(context, &context->client_attribs[level].element);
        }
    }
}

// GL_APPLE_texture_range: a program names the memory that a texture comes from, and how it likes the texture to be
// stored. The host copies textures, so these are only kept, for the texture that is bound to the target. Texture 0 is
// one of each context's own. Textures without an entry have the initial values; that of the storage hint is not in the
// extension's text, and is GL_STORAGE_PRIVATE_APPLE on macOS 10.14.4, 26.7.3 and 27.3 (black-box observation).
// https://registry.khronos.org/OpenGL/extensions/APPLE/APPLE_texture_range.txt
struct texture_range {
    struct texture_range *next;
    CGLContextObj context;  // for texture 0
    uint64_t shareGroup;
    GLuint texture;
    GLenum target;
    GLint hint;
    GLsizei length;
    const GLvoid *pointer;
};

static _Atomic(struct texture_range *) g_textureRanges;
static pthread_mutex_t g_textureRangesMutex = PTHREAD_MUTEX_INITIALIZER;

// Drops the entries of a deleted texture, or, with texture 0, those of a context that goes away: of its own textures,
// and of its share group's if it is the last one.
static void forgetTextureRanges(CGLContextObj context, GLuint texture, int last) {
    if (atomic_load_explicit(&g_textureRanges, memory_order_relaxed) == NULL)
        return;
    pthread_mutex_lock(&g_textureRangesMutex);
    struct texture_range *kept = NULL, *next;
    for (struct texture_range *range = g_textureRanges; range != NULL; range = next) {
        next = range->next;
        if (range->shareGroup == context->share_group
            && (texture != 0 ? range->texture == texture : last || range->context == context)) {
            free(range);
        } else {
            range->next = kept;
            kept = range;
        }
    }
    g_textureRanges = kept;
    pthread_mutex_unlock(&g_textureRangesMutex);
}

static GLenum rangeBindingQuery(GLenum target) {
    switch (target) {
    case GL_TEXTURE_1D: return GL_TEXTURE_BINDING_1D;
    case GL_TEXTURE_2D: return GL_TEXTURE_BINDING_2D;
    case GL_TEXTURE_3D: return GL_TEXTURE_BINDING_3D;
    case GL_TEXTURE_RECTANGLE: return GL_TEXTURE_BINDING_RECTANGLE;
    case GL_TEXTURE_CUBE_MAP: return GL_TEXTURE_BINDING_CUBE_MAP;
    case GL_TEXTURE_1D_ARRAY: return GL_TEXTURE_BINDING_1D_ARRAY;
    case GL_TEXTURE_2D_ARRAY: return GL_TEXTURE_BINDING_2D_ARRAY;
    default: return 0;
    }
}

// Reads the values of the texture bound to target into *values, or, with the parameter that changes, sets that one from
// there. Returns 0 with an error raised if there is no such target.
static int textureRange(GLenum target, GLenum changed, struct texture_range *values) {
    CGLContextObj context = CGLGetCurrentContext();
    GLenum query = rangeBindingQuery(target);
    if (context == NULL)
        return 0;
    if (query == 0)
        return raiseGLError(GL_INVALID_ENUM);
    GLint texture = 0;
    host_glGetIntegerv(query, &texture);
    struct texture_range initial = { .context = texture == 0 ? context : NULL, .shareGroup = context->share_group,
                                     .texture = (GLuint) texture, .target = target, .hint = GL_STORAGE_PRIVATE_APPLE };
    int ok = 1;
    pthread_mutex_lock(&g_textureRangesMutex);
    struct texture_range *range = g_textureRanges;
    while (range != NULL && (range->shareGroup != initial.shareGroup || range->texture != initial.texture
                             || range->context != initial.context || range->target != target))
        range = range->next;
    if (range == NULL && changed != 0 && (range = malloc(sizeof(*range))) != NULL) {
        *range = initial;
        range->next = g_textureRanges;
        g_textureRanges = range;
    }
    if (changed == 0) {
        *values = range != NULL ? *range : initial;
    } else if (range == NULL) {
        ok = 0;
    } else if (changed == GL_TEXTURE_STORAGE_HINT_APPLE) {
        range->hint = values->hint;
    } else {
        range->length = values->length;
        range->pointer = values->pointer;
    }
    pthread_mutex_unlock(&g_textureRangesMutex);
    return ok || raiseGLError(GL_INVALID_OPERATION);
}

void override_glTextureRangeAPPLE(GLenum target, GLsizei length, const GLvoid *pointer) {
    struct texture_range values = { .length = length, .pointer = pointer };
    if (length < 0)
        raiseGLError(GL_INVALID_VALUE);
    else
        textureRange(target, GL_TEXTURE_RANGE_LENGTH_APPLE, &values);
}

void override_glGetTexParameterPointervAPPLE(GLenum target, GLenum pname, GLvoid **params) {
    struct texture_range values;
    if (pname != GL_TEXTURE_RANGE_POINTER_APPLE)
        raiseGLError(GL_INVALID_ENUM);
    else if (textureRange(target, 0, &values))
        *params = (GLvoid *) values.pointer;
}

static void setStorageHint(GLenum target, GLint hint) {
    struct texture_range values = { .hint = hint };
    if (hint != GL_STORAGE_PRIVATE_APPLE && hint != GL_STORAGE_CACHED_APPLE && hint != GL_STORAGE_SHARED_APPLE)
        raiseGLError(GL_INVALID_ENUM);
    else
        textureRange(target, GL_TEXTURE_STORAGE_HINT_APPLE, &values);
}

void override_glTexParameteri(GLenum target, GLenum pname, GLint value) {
    if (pname == GL_TEXTURE_STORAGE_HINT_APPLE)
        setStorageHint(target, value);
    else
        host_glTexParameteri(target, pname, value);
}

void override_glTexParameterf(GLenum target, GLenum pname, GLfloat value) {
    if (pname == GL_TEXTURE_STORAGE_HINT_APPLE)
        setStorageHint(target, value > 0 && value < 0x10000 ? (GLint) value : 0);
    else
        host_glTexParameterf(target, pname, value);
}

void override_glTexParameteriv(GLenum target, GLenum pname, const GLint *params) {
    if (pname == GL_TEXTURE_STORAGE_HINT_APPLE)
        setStorageHint(target, *params);
    else
        host_glTexParameteriv(target, pname, params);
}

void override_glTexParameterfv(GLenum target, GLenum pname, const GLfloat *params) {
    if (pname == GL_TEXTURE_STORAGE_HINT_APPLE)
        override_glTexParameterf(target, pname, *params);
    else
        host_glTexParameterfv(target, pname, params);
}

void override_glGetTexParameteriv(GLenum target, GLenum pname, GLint *params) {
    struct texture_range values;
    if (pname != GL_TEXTURE_STORAGE_HINT_APPLE && pname != GL_TEXTURE_RANGE_LENGTH_APPLE)
        host_glGetTexParameteriv(target, pname, params);
    else if (textureRange(target, 0, &values))
        *params = pname == GL_TEXTURE_STORAGE_HINT_APPLE ? values.hint : values.length;
}

void override_glGetTexParameterfv(GLenum target, GLenum pname, GLfloat *params) {
    struct texture_range values;
    if (pname != GL_TEXTURE_STORAGE_HINT_APPLE && pname != GL_TEXTURE_RANGE_LENGTH_APPLE)
        host_glGetTexParameterfv(target, pname, params);
    else if (textureRange(target, 0, &values))
        *params = (GLfloat) (pname == GL_TEXTURE_STORAGE_HINT_APPLE ? values.hint : values.length);
}

// QUIRK: glTexImage2D on level 0 of a texture specified from a surface
// leaves the texture the surface's, with its size and contents: rendering
// before the call stays in the surface and rendering after it reaches the
// surface. Not documented. Evidence: black-box observation on macOS 26.7.3
// (tier 2), Apple Software Renderer, rectangle textures, with and without
// pixel data and with another size; the call raises GL_INVALID_OPERATION
// there, which is not reproduced here. Test: the respecify case of
// tests/src/opengl_iosurface_writeback.m.
// The host carries the call out, so what was rendered before is written
// back first and the texture is then specified from the surface again.
static void texImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border,
                       GLenum format, GLenum type, const GLvoid *pixels) {
    CGLContextObj context = NULL;
    GLint texture = 0;
    struct surface_binding binding;
    int bound = 0;
    if (level == 0 && (target == GL_TEXTURE_2D || target == GL_TEXTURE_RECTANGLE)
        && (context = contextWithCopies()) != NULL) {
        glGetIntegerv(textureBindingQuery(target), &texture);
        if (texture != 0) {
            writeBackTexture(context, (GLuint) texture);
            bound = findSurfaceBinding(context, (GLuint) texture, &binding) && binding.target == target;
            if (bound)
                CFRetain(binding.surface);
        }
    }
    host_glTexImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
    noteMipmapLevel(target, level, 0);
    forgetRespecifiedSurfaceTexture(target, level);
    if (bound) {
        // A texture that used the surface's memory does not any more; it is
        // imported again.
        if (binding.imported) {
            finishUnflushedBindings(context, (GLuint) texture);
            pthread_mutex_lock(&g_surfaceBindingsMutex);
            for (size_t i = 0; i < g_surfaceBindingCount; i++) {
                if (g_surfaceBindings[i].context == context && g_surfaceBindings[i].texture == (GLuint) texture) {
                    removeSurfaceBinding(i);
                    break;
                }
            }
            pthread_mutex_unlock(&g_surfaceBindingsMutex);
        }
#ifndef __ppc__ // no binding exists on ppc
        t_respecifying = 1;
        CGLTexImageIOSurface2D(context, target, binding.internalFormat, binding.width, binding.height,
                               binding.format, binding.type, binding.surface, binding.plane);
        t_respecifying = 0;
#endif
        CFRelease(binding.surface);
    }
}

void override_glTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height,
                             GLint border, GLenum format, GLenum type, const GLvoid *pixels) {
    STAGED_UPLOAD(2, isProxyTexture(target) ? 0 : width, height, 1,
                  texImage2D(target, level, hostInternalFormat(translated3DcFormat(internalFormat)), width, height, border, format, type,
                             pixels));
}

CGLError CGLSetDrawableRefreshRate(CGLContextObj context, uint32_t millihertz) {
    if (context == NULL)
        return kCGLBadContext;
    context->pacer.period_ns = cgl_period_ns_from_millihertz(millihertz);
    return kCGLNoError;
}

// Whether the surface has another size than the CGS surface that it was made for
static int surfaceSizeDiffers(EGLDisplay display, EGLSurface surface, CGSConnectionID cid, CGSWindowID wid,
                              CGSSurfaceID sid) {
    CGRect bounds = CGRectNull;
    EGLint width = 0, height = 0;
    return CGSGetSurfaceBounds(cid, wid, sid, &bounds) == kCGErrorSuccess && !CGRectIsNull(bounds)
        && bounds.size.width >= 1 && bounds.size.height >= 1
        && p_eglQuerySurface(display, surface, EGL_WIDTH, &width)
        && p_eglQuerySurface(display, surface, EGL_HEIGHT, &height)
        && (width != lround(bounds.size.width) || height != lround(bounds.size.height));
}

// Makes the window surface that the context draws to again if it is to be shown otherwise after a change of the
// context's opacity (see presentsOpaque), or, with for_size, if it does not have the size of its CGS surface. EGL takes a
// surface's presentation only when the surface is made, and allows one surface for a native window, so the old one goes
// first. Only the thread that holds the context can replace the surface it draws to; elsewhere the surface keeps how it
// is shown until the context gets another one. Returns 0 if this is not that thread.
static int remakeWindowSurface(CGLContextObj context, int for_size) {
    pthread_mutex_lock(&g_bindingMutex);
    int held = threadHoldsBinding(context);
    pthread_mutex_unlock(&g_bindingMutex);
    EGLSurface old = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    if (!held)
        return 0;
    if (old == EGL_NO_SURFACE)
        return 1;

    EGLDisplay display = context->egl_display;
    struct _CGLWindow *window = NULL;
    void *native = NULL;
    EGLConfig config = context->egl_config;
    int was_opaque = 0;
    pthread_mutex_lock(&g_windowsMutex);
    for (struct _CGLWindow *w = g_windows; w != NULL; w = w->next) {
        if (w->surface == old && w->for_context) {
            window = w;
            native = w->native_window;
            config = w->config;
            was_opaque = w->opaque;
            break;
        }
    }
    pthread_mutex_unlock(&g_windowsMutex);
    CGSConnectionID cid = 0;
    CGSWindowID wid = 0;
    CGSSurfaceID sid = 0;
    if (window == NULL) {
        pthread_mutex_lock(&context->lock);
        if (context->set_surface == old) {
            cid = context->set_surface_connection;
            wid = context->set_surface_window;
            sid = context->set_surface_id;
            was_opaque = context->set_surface_opaque;
        }
        pthread_mutex_unlock(&context->lock);
        if (wid == 0)
            return 1;
        native = sid ? _CGSNativeWindowForSurfaceID(cid, wid, sid) : _CGSNativeWindowForID(cid, wid);
    }
    int opaque = presentsOpaque(display, config, context->surface_opacity);
    int resized = for_size && sid != 0 && surfaceSizeDiffers(display, old, cid, wid, sid);
    if (native == NULL || (opaque == was_opaque && !resized))
        return 1;

    makeCurrent(context, display, EGL_NO_SURFACE, EGL_NO_SURFACE, context->egl_context);
    p_eglDestroySurface(display, old);
    EGLSurface surface = createWindowSurface(display, config, (EGLNativeWindowType) native, opaque);
    if (window != NULL) {
        pthread_mutex_lock(&g_windowsMutex);
        window->surface = surface;
        window->opaque = opaque;
        pthread_mutex_unlock(&g_windowsMutex);
    } else {
        pthread_mutex_lock(&context->lock);
        context->set_surface = surface;
        context->set_surface_opaque = opaque;
        pthread_mutex_unlock(&context->lock);
    }
    // Other contexts attached to the same window draw to the new surface as well.
    pthread_mutex_lock(&g_activeContextsMutex);
    for (struct _CGLContextObject *ctx = g_activeContexts; ctx != NULL; ctx = ctx->next_active) {
        EGLSurface expected = old;
        atomic_compare_exchange_strong_explicit(&ctx->egl_surface, &expected, surface, memory_order_acq_rel,
                                                memory_order_acquire);
    }
    pthread_mutex_unlock(&g_activeContextsMutex);
    if (surface != EGL_NO_SURFACE && makeCurrent(context, display, surface, surface, context->egl_context))
        p_eglSwapInterval(display, egl_swap_interval(context));
    context->back_undefined = 1;  // nothing is drawn into the new buffers yet
    return 1;
}

// The buffers of a window's surface follow the size of the window at a swap, but not with every driver while the window
// is hidden: NVIDIA's keeps the size that the window had when the surface was made. A hidden drawable is drawn to for
// aglSurfaceTexture, which takes the whole of it.
static void followHiddenDrawable(CGLContextObj context) {
    if (context->drawable_hidden)
        context->hidden_size_pending = !remakeWindowSurface(context, 1);
}

CGLError CGLSetParameter(CGLContextObj context, CGLContextParameter parameter, const GLint *value) {
    if (!value)
        return kCGLBadAddress;

    if (!context)
        return kCGLBadContext;

    if (parameter == kCGLCPSwapInterval)
    {
        GLint v = *value;
        EGLBoolean success = EGL_TRUE;
        // EGL sets the interval of the surface current on the calling thread:
        // a context this thread holds. A context that is current here but not
        // held (parked, or given up after its last call) gets the interval
        // when it is bound again (see bindCurrentContext).
        pthread_mutex_lock(&g_bindingMutex);
        int held = threadHoldsBinding(context);
        pthread_mutex_unlock(&g_bindingMutex);
        if (held && atomic_load_explicit(&context->egl_surface, memory_order_acquire) != EGL_NO_SURFACE)
            success = p_eglSwapInterval(context->egl_display, context->paced ? 0 : v);
        if (success)
            context->swap_interval = v;
        return success ? kCGLNoError : kCGLBadValue;
    }
    if (parameter == kCGLCPSurfaceOpacity)
    {
        context->surface_opacity = (*value != 0) ? 1 : 0;
        remakeWindowSurface(context, 0);
        return kCGLNoError;
    }
    if (parameter == kCGLCPSurfaceBackingSize)
    {
        // macOS 26.7.3 takes any pair, zero and negative sizes included.
        lockContextState(context);
        context->backing_size[0] = value[0];
        context->backing_size[1] = value[1];
        pthread_mutex_unlock(&context->lock);
        return kCGLNoError;
    }
    // 280 and 284 size internal function caches of the original implementation
    // (set by SDL 1.2, among others); they have no observable effect here.
    if (parameter == 280 || parameter == 284)
        return kCGLNoError;
    fprintf(stderr, "CGLSetParameter unimplemented for parameter %d\n", parameter);
    return kCGLNoError;
}

CGLError CGLGetParameter(CGLContextObj context, CGLContextParameter parameter, GLint *value) {
    if (!value)
        return kCGLBadAddress;
    if (!context)
        return kCGLBadContext;

    if (parameter == kCGLCPSwapInterval)
    {
        *value = context->swap_interval;
        return kCGLNoError;
    }
    if (parameter == kCGLCPSurfaceOpacity)
    {
        *value = context->surface_opacity;
        return kCGLNoError;
    }
    if (parameter == kCGLCPSurfaceBackingSize)
    {
        lockContextState(context);
        value[0] = context->backing_size[0];
        value[1] = context->backing_size[1];
        pthread_mutex_unlock(&context->lock);
        return kCGLNoError;
    }
    fprintf(stderr, "CGLGetParameter unimplemented for parameter %d\n", parameter);
    return kCGLNoError;
}

// Renderer information.
//
// As on macOS there are two renderers: the host's GL implementation, described from what the host
// reports about the GL context an application would get (the GL strings and the EGL device behind the
// display, with the video memory from the IORegistry), and a software renderer that is never accelerated.

struct cgl_renderer {
    GLint renderer_id;
    GLint accelerated;
    // video memory in bytes (0 if it could not be found out)
    uint64_t video_memory;
    GLint max_samples;
    GLint gl_major;
    // the IORegistry entry ID of the renderer's GPU (0 for none)
    uint64_t registry_id;
};

struct _CGLRendererInfoObj {
    GLint count;
    GLuint display_mask;
    struct cgl_renderer renderers[2];
};

// GL_NVX_gpu_memory_info
#define CGL_GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX 0x9047

// The renderer ID that describes a renderer in the vocabulary of CGLRenderers.h: the family of the
// GPU vendor, or the software renderer.
static GLint rendererIDFor(const char *vendor, const char *renderer, int accelerated) {
    if (!accelerated)
        return kCGLRendererGenericFloatID;
    if (vendor && (strstr(vendor, "NVIDIA") || strstr(vendor, "Nouveau")))
        return kCGLRendererGeForceID;
    if (vendor && (strstr(vendor, "AMD") || strstr(vendor, "ATI")))
        return kCGLRendererATIRadeonX4000ID;
    if (vendor && strstr(vendor, "Intel"))
        return kCGLRendererIntelHD5000ID;
    if (renderer && strstr(renderer, "NVIDIA"))
        return kCGLRendererGeForceID;
    if (renderer && (strstr(renderer, "AMD") || strstr(renderer, "Radeon")))
        return kCGLRendererATIRadeonX4000ID;
    if (renderer && strstr(renderer, "Intel"))
        return kCGLRendererIntelHD5000ID;
    // a GPU from another vendor: the closest family that stands for "a recent GPU"
    return kCGLRendererGeForceID;
}

// The video memory of the GPU in megabytes, from the IORegistry: the IOAccelerator service's
// "VRAM,totalMB", which is where macOS publishes it. The registry (iokitd) also decides what is
// reported for a GPU that has no memory of its own. With several GPUs the first one that has a
// figure is taken; the registry does not say which of them the host's GL context is on.
// 0 if the registry has none.
static uint64_t registryVideoMegabytes(void) {
    io_iterator_t iterator = IO_OBJECT_NULL;
    if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOAccelerator"), &iterator) != KERN_SUCCESS)
        return 0;
    uint64_t megabytes = 0;
    CFStringRef key = CFStringCreateWithCString(NULL, "VRAM,totalMB", kCFStringEncodingUTF8);
    io_registry_entry_t service;
    while (megabytes == 0 && (service = IOIteratorNext(iterator)) != IO_OBJECT_NULL) {
        CFTypeRef value = IORegistryEntryCreateCFProperty(service, key, NULL, 0);
        if (value) {
            int64_t number = 0;
            if (CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberSInt64Type, &number) && number > 0)
                megabytes = (uint64_t) number;
            CFRelease(value);
        }
        IOObjectRelease(service);
    }
    CFRelease(key);
    IOObjectRelease(iterator);
    return megabytes;
}

// The IORegistry entry ID of the GPU: the IOAccelerator service that registryVideoMegabytes() takes
// its figure from (the first one with a figure, else the first one). 0 if the registry has none.
static uint64_t registryAcceleratorID(void) {
    io_iterator_t iterator = IO_OBJECT_NULL;
    if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOAccelerator"), &iterator) != KERN_SUCCESS)
        return 0;
    uint64_t first = 0, withFigure = 0;
    CFStringRef key = CFStringCreateWithCString(NULL, "VRAM,totalMB", kCFStringEncodingUTF8);
    io_registry_entry_t service;
    while (withFigure == 0 && (service = IOIteratorNext(iterator)) != IO_OBJECT_NULL) {
        uint64_t id = 0;
        if (IORegistryEntryGetRegistryEntryID(service, &id) == KERN_SUCCESS) {
            if (first == 0)
                first = id;
            CFTypeRef value = IORegistryEntryCreateCFProperty(service, key, NULL, 0);
            if (value) {
                withFigure = id;
                CFRelease(value);
            }
        }
        IOObjectRelease(service);
    }
    CFRelease(key);
    IOObjectRelease(iterator);
    return withFigure ? withFigure : first;
}

// Describes the renderer of the context that is current, which has the given display.
static void describeCurrentRenderer(EGLDisplay egl_display, struct cgl_renderer *out) {
    const char *vendor = (const char *) host_glGetString(GL_VENDOR);
    const char *renderer = (const char *) host_glGetString(GL_RENDERER);
    const char *version = (const char *) host_glGetString(GL_VERSION);
    int major = 0, minor = 0;
    if (version)
        sscanf(version, "%d.%d", &major, &minor);

    static const char *const software_names[] = { "llvmpipe", "lavapipe", "softpipe", "swrast", "Software Rasterizer" };
    int accelerated = 1;
    for (size_t i = 0; renderer && i < sizeof(software_names) / sizeof(software_names[0]); i++) {
        if (strstr(renderer, software_names[i]))
            accelerated = 0;
    }
    if (accelerated && softwareEGLDevice(egl_display))
        accelerated = 0;

    // the registry's figure, else what the GL driver says about its dedicated memory
    uint64_t video_memory = registryVideoMegabytes() * 1024 * 1024;
    if (video_memory == 0 && accelerated) {
        load_image_functions();
        if (has_gl_extension(major, "GL_NVX_gpu_memory_info")) {
            GLint kilobytes = 0;
            glGetIntegerv(CGL_GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX, &kilobytes);
            if (kilobytes > 0)
                video_memory = (uint64_t) kilobytes * 1024;
        }
    }

    GLint max_samples = 0;
    if (major >= 3)
        glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
    glGetError();

    out->renderer_id = rendererIDFor(vendor, renderer, accelerated);
    out->accelerated = accelerated;
    out->video_memory = video_memory;
    out->max_samples = max_samples > 0 ? max_samples : 0;
    out->gl_major = major;
    out->registry_id = accelerated ? registryAcceleratorID() : 0;
}

// Makes a context just to ask it, and puts back whatever was current. The answer for a display is kept:
// it cannot change while the display stays.
static int describeHostRenderer(struct cgl_renderer *out) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static struct cgl_renderer cached;
    static EGLDisplay cached_display = EGL_NO_DISPLAY;
    static int cached_valid;

    pthread_mutex_lock(&registration_lock);
    EGLDisplay wanted = display;
    pthread_mutex_unlock(&registration_lock);

    pthread_mutex_lock(&lock);
    if (cached_valid && cached_display == wanted) {
        *out = cached;
        pthread_mutex_unlock(&lock);
        return 1;
    }

    int ok = 0;
    CGLContextObj context = NULL;
    CGLContextObj previous = CGLGetCurrentContext();
    if (createContext(NULL, NULL, NULL, &context) == kCGLNoError) {
        CGLRetainContext(previous);
        if (CGLSetCurrentContext(context) == kCGLNoError) {
            describeCurrentRenderer(context->egl_display, out);
            ok = 1;
            CGLSetCurrentContext(previous);
        }
        CGLReleaseContext(previous);
        CGLReleaseContext(context);
    }
    if (ok) {
        cached = *out;
        cached_display = wanted;
        cached_valid = 1;
    }
    pthread_mutex_unlock(&lock);
    return ok;
}

CGLError CGLQueryRendererInfo(GLuint display_mask, CGLRendererInfoObj *rend, GLint *nrend) {
    if (!rend || !nrend)
        return kCGLBadAddress;
    *rend = NULL;
    *nrend = 0;
    // a mask without a display selects no renderer
    if (display_mask == 0)
        return kCGLBadDisplay;
    if (!native_egl_available())
        return kCGLBadRendererInfo;

    struct _CGLRendererInfoObj *info = calloc(1, sizeof(*info));
    if (!info)
        return kCGLBadAlloc;
    if (!describeHostRenderer(&info->renderers[0])) {
        free(info);
        return kCGLBadRendererInfo;
    }
    // the software renderer: no video memory, the GL version of the host
    info->renderers[1].renderer_id = kCGLRendererGenericFloatID;
    info->renderers[1].accelerated = 0;
    info->renderers[1].video_memory = 0;
    info->renderers[1].max_samples = 0;
    info->renderers[1].gl_major = info->renderers[0].gl_major;
    info->renderers[1].registry_id = 0;
    info->count = 2;
    // the renderer draws to whichever of the requested displays there are
    info->display_mask = display_mask;
    *rend = info;
    *nrend = 2;
    return kCGLNoError;
}

CGLError CGLDescribeRenderer(CGLRendererInfoObj rend, GLint rend_num, CGLRendererProperty prop, GLint *value) {
    if (!value)
        return kCGLBadAddress;
    if (!rend)
        return kCGLBadRendererInfo;
    if (prop == kCGLRPRendererCount) {
        *value = rend->count;
        return kCGLNoError;
    }
    if (rend_num < 0 || rend_num >= rend->count)
        return kCGLBadValue;

    const struct cgl_renderer *renderer = &rend->renderers[rend_num];
    uint64_t megabytes = renderer->video_memory / (1024 * 1024);
    switch ((int) prop) {
    case kCGLRPRendererID: *value = renderer->renderer_id; break;
    case kCGLRPAccelerated: *value = renderer->accelerated; break;
    case kCGLRPDisplayMask: *value = (GLint) rend->display_mask; break;
    case kCGLRPWindow: *value = 1; break;
    case kCGLRPOffScreen: *value = 1; break;
    case kCGLRPFullScreen: *value = renderer->accelerated; break;
    case kCGLRPRobust: *value = 0; break;
    case kCGLRPMPSafe: *value = 1; break;
    case kCGLRPMultiScreen: *value = 1; break;
    case kCGLRPBackingStore: *value = 1; break;
    case kCGLRPCompliant: *value = 1; break;
    case kCGLRPOnline: *value = 1; break;
    case kCGLRPGPUVertProcCapable:
    case kCGLRPGPUFragProcCapable:
    case kCGLRPAcceleratedCompute:
        *value = renderer->accelerated;
        break;
    case kCGLRPVideoMemoryMegabytes:
    case kCGLRPTextureMemoryMegabytes:
        *value = megabytes > (uint64_t) INT_MAX ? INT_MAX : (GLint) megabytes;
        break;
    case kCGLRPVideoMemory:
    case kCGLRPTextureMemory:
        // the figure in bytes, as far as an int can say it
        *value = renderer->video_memory > (uint64_t) INT_MAX ? INT_MAX : (GLint) renderer->video_memory;
        break;
    case kCGLRPMaxSampleBuffers: *value = renderer->max_samples > 0; break;
    case kCGLRPMaxSamples: *value = renderer->max_samples; break;
    case kCGLRPMajorGLVersion: *value = renderer->gl_major; break;
    case kCGLRPRegistryIDLow:
    case kCGLRPRegistryIDHigh:
        // The halves of the GPU's 64-bit IORegistry entry ID, as GLints. A renderer without a GPU
        // (the software one) has no ID, and the property is refused for it; this is Darling's
        // choice, not observed on macOS.
        if (renderer->registry_id == 0) {
            *value = 0;
            return kCGLBadProperty;
        }
        *value = (GLint) (uint32_t) (prop == kCGLRPRegistryIDLow ? renderer->registry_id : renderer->registry_id >> 32);
        break;
    default:
        *value = 0;
        return kCGLBadProperty;
    }
    return kCGLNoError;
}

CGLError CGLDestroyRendererInfo(CGLRendererInfoObj rend) {
    free(rend);
    return kCGLNoError;
}

void CGLGetVersion(GLint *majorvers, GLint *minorvers) {
    if (majorvers)
        *majorvers = 1;
    if (minorvers)
        *minorvers = 0;
}

// Global options (CGLSetOption, CGLGetOption): they are kept, and none of them changes how this implementation works;
// there is no pixel format cache or plug-in renderer to manage. Resetting the library puts the options back to their
// initial values; the contexts are not destroyed.
static pthread_mutex_t g_global_options_lock = PTHREAD_MUTEX_INITIALIZER;
static GLint g_option_format_cache_size = 5;
static GLint g_option_retain_renderers;
static GLint g_option_use_error_handler;

CGLError CGLSetOption(CGLGlobalOption pname, GLint param) {
    CGLError result = kCGLNoError;
    pthread_mutex_lock(&g_global_options_lock);
    switch (pname) {
    case kCGLGOFormatCacheSize:
        // a positive integer
        if (param > 0)
            g_option_format_cache_size = param;
        else
            result = kCGLBadValue;
        break;
    case kCGLGOClearFormatCache:
        break;
    case kCGLGORetainRenderers:
        g_option_retain_renderers = param != 0;
        break;
    case kCGLGOResetLibrary:
        if (param) {
            g_option_format_cache_size = 5;
            g_option_retain_renderers = 0;
            g_option_use_error_handler = 0;
        }
        break;
    case kCGLGOUseErrorHandler:
        g_option_use_error_handler = param != 0;
        break;
    default:
        result = kCGLBadEnumeration;
    }
    pthread_mutex_unlock(&g_global_options_lock);
    return result;
}

CGLError CGLGetOption(CGLGlobalOption pname, GLint *param) {
    if (param == NULL)
        return kCGLBadAddress;
    CGLError result = kCGLNoError;
    pthread_mutex_lock(&g_global_options_lock);
    switch (pname) {
    case kCGLGOFormatCacheSize: *param = g_option_format_cache_size; break;
    // these two always read as false
    case kCGLGOClearFormatCache:
    case kCGLGOResetLibrary: *param = 0; break;
    case kCGLGORetainRenderers: *param = g_option_retain_renderers; break;
    case kCGLGOUseErrorHandler: *param = g_option_use_error_handler; break;
    default: result = kCGLBadEnumeration;
    }
    pthread_mutex_unlock(&g_global_options_lock);
    return result;
}

// Pixel buffers and off-screen buffers
//
// A pixel buffer (CGLPBufferObj) is a drawable that is not shown: a context renders into it after CGLSetPBuffer, and
// CGLTexImagePBuffer makes its contents the image of the texture bound in a context. Each face (of a cube map) and
// mipmap level of the buffer is an EGL pbuffer surface of its own, made on the display of the first context that
// draws to it. An off-screen buffer is the drawable of a context whose rendering is copied to memory of the
// client's (CGLSetOffScreen), by every glFlush, glFinish and CGLFlushDrawable.

#define CGL_TEXTURE_RECTANGLE 0x84F5

struct _CGLPBufferObj {
    GLuint retain_count;
    GLsizei width;
    GLsizei height;
    GLenum target;
    GLenum internal_format;
    GLint max_level;
    int faces;
    pthread_mutex_t lock;
    // The display of the surfaces; EGL_NO_DISPLAY until a context draws to the buffer.
    EGLDisplay display;
    // faces * (max_level + 1) surfaces, EGL_NO_SURFACE until needed.
    EGLSurface *surfaces;
    // The face and mipmap level the last CGLSetPBuffer chose, which CGLTexImagePBuffer takes the image of.
    GLenum face;
    GLint level;
};

static GLsizei levelSize(GLsizei size, GLint level) {
    GLsizei reduced = size >> level;
    return reduced > 0 ? reduced : 1;
}

CGLError CGLCreatePBuffer(GLsizei width, GLsizei height, GLenum target, GLenum internalFormat, GLint maxDetail,
                          CGLPBufferObj *pbuffer) {
    if (pbuffer == NULL)
        return kCGLBadAddress;
    *pbuffer = NULL;
    if (target != GL_TEXTURE_2D && target != CGL_TEXTURE_RECTANGLE && target != GL_TEXTURE_CUBE_MAP)
        return kCGLBadEnumeration;
    if (internalFormat != GL_RGB && internalFormat != GL_RGBA)
        return kCGLBadEnumeration;
    if (width <= 0 || height <= 0 || width > CGL_MAX_BUFFER_SIZE || height > CGL_MAX_BUFFER_SIZE)
        return kCGLBadValue;
    if (target == GL_TEXTURE_CUBE_MAP && width != height)
        return kCGLBadValue;
    // A mipmapped buffer has the levels down to 1x1 at most.
    GLint deepest = 0;
    for (GLsizei larger = width > height ? width : height; larger > 1; larger >>= 1)
        deepest++;
    if (maxDetail < 0 || maxDetail > deepest || (target == CGL_TEXTURE_RECTANGLE && maxDetail != 0))
        return kCGLBadValue;

    CGLPBufferObj buffer = calloc(1, sizeof(*buffer));
    if (buffer == NULL)
        return kCGLBadAlloc;
    buffer->faces = target == GL_TEXTURE_CUBE_MAP ? 6 : 1;
    buffer->surfaces = malloc(sizeof(EGLSurface) * (size_t) buffer->faces * (size_t) (maxDetail + 1));
    if (buffer->surfaces == NULL) {
        free(buffer);
        return kCGLBadAlloc;
    }
    for (int i = 0; i < buffer->faces * (maxDetail + 1); i++)
        buffer->surfaces[i] = EGL_NO_SURFACE;
    buffer->retain_count = 1;
    buffer->width = width;
    buffer->height = height;
    buffer->target = target;
    buffer->internal_format = internalFormat;
    buffer->max_level = maxDetail;
    buffer->display = EGL_NO_DISPLAY;
    buffer->face = target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : 0;
    pthread_mutex_init(&buffer->lock, NULL);
    *pbuffer = buffer;
    return kCGLNoError;
}

CGLError CGLDescribePBuffer(CGLPBufferObj pbuffer, GLsizei *width, GLsizei *height, GLenum *target,
                            GLenum *internalFormat, GLint *mipmap) {
    if (pbuffer == NULL)
        return kCGLBadAddress;
    if (width)
        *width = pbuffer->width;
    if (height)
        *height = pbuffer->height;
    if (target)
        *target = pbuffer->target;
    if (internalFormat)
        *internalFormat = pbuffer->internal_format;
    if (mipmap)
        *mipmap = pbuffer->max_level;
    return kCGLNoError;
}

CGLPBufferObj CGLRetainPBuffer(CGLPBufferObj pbuffer) {
    if (pbuffer == NULL)
        return NULL;
    __sync_fetch_and_add(&pbuffer->retain_count, 1);
    return pbuffer;
}

void CGLReleasePBuffer(CGLPBufferObj pbuffer) {
    if (pbuffer == NULL || __sync_sub_and_fetch(&pbuffer->retain_count, 1) != 0)
        return;
    // Contexts drawing to the buffer hold a reference, so no surface is current by now.
    for (int i = 0; i < pbuffer->faces * (pbuffer->max_level + 1); i++)
        if (pbuffer->surfaces[i] != EGL_NO_SURFACE)
            p_eglDestroySurface(pbuffer->display, pbuffer->surfaces[i]);
    pthread_mutex_destroy(&pbuffer->lock);
    free(pbuffer->surfaces);
    free(pbuffer);
}

GLuint CGLGetPBufferRetainCount(CGLPBufferObj pbuffer) {
    return pbuffer != NULL ? pbuffer->retain_count : 0;
}

CGLError CGLDestroyPBuffer(CGLPBufferObj pbuffer) {
    if (pbuffer == NULL)
        return kCGLBadAddress;
    CGLReleasePBuffer(pbuffer);
    return kCGLNoError;
}

// The EGL config of a buffer surface for the context: its own when that makes pbuffers, else one of the display's with
// the same channel, depth and stencil sizes. The alpha channel is the pixel format's: a context of a format without
// one (on Wayland, a window format that asks for none gets a config without alpha) cannot draw into a buffer that
// has one, as EGL does not take surfaces and contexts of configs that differ in their color buffers together.
static EGLConfig bufferConfigFor(CGLContextObj context, int want_alpha) {
    EGLDisplay display = context->egl_display;
    EGLint surface_types = 0, alpha = 0, depth = 0, stencil = 0;
    p_eglGetConfigAttrib(display, context->egl_config, EGL_SURFACE_TYPE, &surface_types);
    p_eglGetConfigAttrib(display, context->egl_config, EGL_ALPHA_SIZE, &alpha);
    p_eglGetConfigAttrib(display, context->egl_config, EGL_DEPTH_SIZE, &depth);
    p_eglGetConfigAttrib(display, context->egl_config, EGL_STENCIL_SIZE, &stencil);
    if (surface_types & EGL_PBUFFER_BIT)
        return context->egl_config;
    want_alpha = want_alpha && alpha > 0;
    for (int sizes = 1; sizes >= 0; sizes--) {
        EGLint attributes[] = {
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, want_alpha ? 8 : 0,
            EGL_DEPTH_SIZE, sizes ? depth : 0, EGL_STENCIL_SIZE, sizes ? stencil : 0,
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, cgl_egl_renderable_bit(), EGL_NONE
        };
        EGLConfig found = NULL;
        EGLint count = 0;
        if (p_eglChooseConfig(display, attributes, &found, 1, &count) && count > 0)
            return found;
    }
    return NULL;
}

static EGLSurface makeBufferSurface(CGLContextObj context, GLsizei width, GLsizei height, int want_alpha) {
    EGLConfig buffer_config = bufferConfigFor(context, want_alpha);
    if (buffer_config == NULL)
        return EGL_NO_SURFACE;
    const EGLint attributes[] = { EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE };
    return p_eglCreatePbufferSurface(context->egl_display, buffer_config, attributes);
}

// The surface of a face and level of the buffer on the display of the context.
static EGLSurface pbufferSurface(CGLPBufferObj pbuffer, CGLContextObj context, int face_index, GLint level,
                                 int create, CGLError *error) {
    pthread_mutex_lock(&pbuffer->lock);
    EGLSurface surface = EGL_NO_SURFACE;
    *error = kCGLNoError;
    if (pbuffer->display != EGL_NO_DISPLAY && pbuffer->display != context->egl_display) {
        *error = kCGLBadMatch;
    } else {
        EGLSurface *slot = &pbuffer->surfaces[face_index * (pbuffer->max_level + 1) + level];
        if (*slot == EGL_NO_SURFACE && create) {
            *slot = makeBufferSurface(context, levelSize(pbuffer->width, level), levelSize(pbuffer->height, level),
                                      pbuffer->internal_format == GL_RGBA);
            if (*slot != EGL_NO_SURFACE)
                pbuffer->display = context->egl_display;
            else
                *error = kCGLBadAlloc;
        }
        surface = *slot;
    }
    pthread_mutex_unlock(&pbuffer->lock);
    return surface;
}

static void takeAlternateDrawables(CGLContextObj ctx, struct alternate_drawables *taken) {
    taken->pbuffer = ctx->pbuffer;
    taken->offscreen_surface = ctx->offscreen_surface;
    taken->scratch = ctx->offscreen_scratch;
    taken->window_surface = ctx->set_surface;
    ctx->set_surface = EGL_NO_SURFACE;
    ctx->pbuffer = NULL;
    ctx->pbuffer_surface = EGL_NO_SURFACE;
    ctx->pbuffer_face = 0;
    ctx->pbuffer_level = 0;
    ctx->pbuffer_screen = 0;
    ctx->offscreen_surface = EGL_NO_SURFACE;
    ctx->offscreen_width = ctx->offscreen_height = 0;
    ctx->offscreen_rowbytes = 0;
    ctx->offscreen_base = NULL;
    ctx->offscreen_scratch = NULL;
}

static void releaseAlternateDrawables(CGLContextObj ctx, struct alternate_drawables *taken) {
    if (taken->offscreen_surface != EGL_NO_SURFACE)
        p_eglDestroySurface(ctx->egl_display, taken->offscreen_surface);
    free(taken->scratch);
    if (taken->window_surface != EGL_NO_SURFACE)
        p_eglDestroySurface(ctx->egl_display, taken->window_surface);
    if (taken->pbuffer != NULL)
        CGLReleasePBuffer(taken->pbuffer);
    taken->window_surface = EGL_NO_SURFACE;
    taken->pbuffer = NULL;
    taken->offscreen_surface = EGL_NO_SURFACE;
    taken->scratch = NULL;
}

static int isBufferSurface(CGLContextObj context, EGLSurface surface) {
    lockContextState(context);
    int buffer = surface != EGL_NO_SURFACE && (surface == context->pbuffer_surface || surface == context->offscreen_surface);
    pthread_mutex_unlock(&context->lock);
    return buffer;
}

// What a buffer drawable sets in the context: either the pixel buffer (pbuffer, with its face, level and
// surface) or the off-screen buffer (offscreen_surface and the client's memory).
struct buffer_drawable {
    CGLPBufferObj pbuffer;
    EGLSurface surface;
    GLenum face;
    GLint level;
    GLint screen;
    int offscreen;
    GLsizei width;
    GLsizei height;
    GLint rowbytes;
    void *base;
};

// Makes the buffer the drawable of the context, in place of what it drew to before (a window surface, a fullscreen
// window, another buffer). A context that is current draws into it from now on.
static void installBufferDrawable(CGLContextObj ctx, const struct buffer_drawable *buffer) {
    struct alternate_drawables replaced;
    lockContextState(ctx);
    takeAlternateDrawables(ctx, &replaced);
    EGLSurface old_fallback = ctx->fallback_pbuffer;
    CGSConnectionID old_connection = ctx->fullscreen_connection;
    CGSWindowID old_window = ctx->fullscreen_window;
    EGLSurface old_fullscreen = ctx->fullscreen_surface;
    ctx->fallback_pbuffer = EGL_NO_SURFACE;
    ctx->fullscreen_connection = 0;
    ctx->fullscreen_window = 0;
    ctx->fullscreen_surface = EGL_NO_SURFACE;
    if (buffer->offscreen) {
        ctx->offscreen_surface = buffer->surface;
        ctx->offscreen_width = buffer->width;
        ctx->offscreen_height = buffer->height;
        ctx->offscreen_rowbytes = buffer->rowbytes;
        ctx->offscreen_base = buffer->base;
    } else {
        ctx->pbuffer = buffer->pbuffer;
        ctx->pbuffer_surface = buffer->surface;
        ctx->pbuffer_face = buffer->face;
        ctx->pbuffer_level = buffer->level;
        ctx->pbuffer_screen = buffer->screen;
    }
    atomic_store_explicit(&ctx->egl_surface, buffer->surface, memory_order_release);
    int is_current = (CGLGetCurrentContext() == ctx);
    pthread_mutex_unlock(&ctx->lock);
    if (is_current)
        setCurrentContext(ctx);
    if (old_fallback != EGL_NO_SURFACE)
        p_eglDestroySurface(ctx->egl_display, old_fallback);
    destroyFullScreen(ctx, old_connection, old_window, old_fullscreen);
    releaseAlternateDrawables(ctx, &replaced);
}

CGLError CGLSetPBuffer(CGLContextObj context, CGLPBufferObj pbuffer, GLenum face, GLint level, GLint screen) {
    if (context == NULL)
        return kCGLBadContext;
    if (pbuffer == NULL)
        return kCGLBadAddress;
    if (screen != 0)
        return kCGLBadValue;
    int face_index = 0;
    if (pbuffer->target == GL_TEXTURE_CUBE_MAP) {
        if (face < GL_TEXTURE_CUBE_MAP_POSITIVE_X || face > GL_TEXTURE_CUBE_MAP_NEGATIVE_Z)
            return kCGLBadEnumeration;
        face_index = (int) (face - GL_TEXTURE_CUBE_MAP_POSITIVE_X);
    }
    if (level < 0 || level > pbuffer->max_level)
        return kCGLBadValue;
    CGLError error;
    EGLSurface surface = pbufferSurface(pbuffer, context, face_index, level, 1, &error);
    if (surface == EGL_NO_SURFACE)
        return error;
    pthread_mutex_lock(&pbuffer->lock);
    pbuffer->face = face;
    pbuffer->level = level;
    pthread_mutex_unlock(&pbuffer->lock);
    struct buffer_drawable buffer = { .pbuffer = CGLRetainPBuffer(pbuffer), .surface = surface, .face = face,
                                      .level = level, .screen = screen };
    installBufferDrawable(context, &buffer);
    return kCGLNoError;
}

CGLError CGLGetPBuffer(CGLContextObj context, CGLPBufferObj *pbuffer, GLenum *face, GLint *level, GLint *screen) {
    if (context == NULL)
        return kCGLBadContext;
    lockContextState(context);
    if (pbuffer)
        *pbuffer = context->pbuffer;
    if (face)
        *face = context->pbuffer_face;
    if (level)
        *level = context->pbuffer_level;
    if (screen)
        *screen = context->pbuffer_screen;
    pthread_mutex_unlock(&context->lock);
    return kCGLNoError;
}

// Makes the contents of the pixel buffer, the face and level that CGLSetPBuffer chose last, the image of the texture
// bound to the buffer's target in the context: its drawable is read from the buffer for the copy.
CGLError CGLTexImagePBuffer(CGLContextObj context, CGLPBufferObj pbuffer, GLenum sourceBuffer) {
    if (context == NULL)
        return kCGLBadContext;
    if (pbuffer == NULL)
        return kCGLBadAddress;
    if (sourceBuffer != GL_FRONT && sourceBuffer != GL_BACK)
        return kCGLBadEnumeration;
    pthread_mutex_lock(&pbuffer->lock);
    GLenum face = pbuffer->face;
    GLint level = pbuffer->level;
    pthread_mutex_unlock(&pbuffer->lock);
    CGLError error;
    int face_index = pbuffer->target == GL_TEXTURE_CUBE_MAP ? (int) (face - GL_TEXTURE_CUBE_MAP_POSITIVE_X) : 0;
    EGLSurface source = pbufferSurface(pbuffer, context, face_index, level, 0, &error);
    if (source == EGL_NO_SURFACE)
        return error != kCGLNoError ? error : kCGLBadValue;

    struct context_scope scope;
    if (enterContext(context, &scope, 1) != kCGLNoError)
        return kCGLBadContext;
    EGLSurface drawable = atomic_load_explicit(&context->egl_surface, memory_order_acquire);
    CGLError result = kCGLNoError;
    if (!makeCurrent(context, context->egl_display, drawable != EGL_NO_SURFACE ? drawable : source, source,
                          context->egl_context)) {
        result = kCGLBadMatch;
    } else {
        GLint read_framebuffer = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_framebuffer);
        if (read_framebuffer != 0)
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        // A pixel buffer has one color buffer, which is the back buffer of an EGL surface: the front and the back
        // buffer name that one.
        host_glReadBuffer(GL_BACK);
        glCopyTexImage2D(pbuffer->target == GL_TEXTURE_CUBE_MAP ? face : pbuffer->target, level,
                         pbuffer->internal_format, 0, 0, levelSize(pbuffer->width, level),
                         levelSize(pbuffer->height, level), 0);
        if (read_framebuffer != 0)
            glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) read_framebuffer);
        makeCurrent(context, context->egl_display, drawable, drawable, context->egl_context);
    }
    leaveContext(context, &scope);
    return result;
}

// Makes the texture bound to target in context an image of what the drawable of the source context shows: the
// color buffer that the source draws into (the back buffer), in the size of the drawable.
//
// The behaviour follows the AGL reference (aglSurfaceTexture, 2007-10-31): the call acts like glTexImage2D (and the
// texture then follows the surface, see "Surface textures" above), the target and internal format
// are those of glTexImage2D, and the geometry of the drawable has to suit the target; a GL_TEXTURE_2D needs a
// drawable of power-of-two size, a face of a cube map one that is square. What glTexImage2D rejects is reported as
// it reports it, in the GL error of context, and nothing is textured; the call itself then returns kCGLNoError.
// GL_TEXTURE_CUBE_MAP is among the targets the reference lists, but glTexImage2D takes the six face targets and
// rejects the cube map target itself, so the faces are what this takes: the cube map target is a GL_INVALID_ENUM.
// The source has to be attached to a windowed drawable, a window or a view of one; a pixel buffer, an off-screen
// buffer and a full-screen display are not, and neither is a context without a drawable (kCGLBadDrawable: the
// reference names no code, and it is the one for a drawable that cannot be used). The reference also asks for both
// contexts to use one renderer (virtual screen); there is only one here (virtual screen 0 of every pixel format),
// so contexts of any two pixel formats qualify. The source may be of another share group, and may be context itself.
// The contents are read through the source context and uploaded through context, so that no EGL surface has to be
// usable with the configurations of both contexts.
// Private: AGL's aglSurfaceTexture is its caller.
static int isPowerOfTwo(EGLint size) {
    return size > 0 && (size & (size - 1)) == 0;
}

CGLError _CGLTexImageDrawable(CGLContextObj context, GLenum target, GLenum internalFormat, CGLContextObj source) {
    if (context == NULL || source == NULL)
        return kCGLBadContext;
    EGLint width = 0, height = 0;
    if (!windowedDrawableSize(source, &width, &height))
        return kCGLBadDrawable;

    // What glTexImage2D reports: GL_INVALID_ENUM for a target it does not take, GL_INVALID_VALUE for a size that does
    // not suit the target (the GL here would take other sizes) and for an internal format other than the RGB and RGBA
    // ones of the reference (the sized forms among them). The error is raised by glTexImage2D itself, with a
    // negative size, so that nothing is textured and the error is the GL's own.
    int cube_face = target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z;
    int target_known = target == GL_TEXTURE_2D || target == CGL_TEXTURE_RECTANGLE || cube_face;
    int format_known = internalFormat == GL_RGB || internalFormat == GL_RGBA
        || internalFormat == GL_RGB8 || internalFormat == GL_RGBA8;
    int geometry_fits = !(target == GL_TEXTURE_2D && !(isPowerOfTwo(width) && isPowerOfTwo(height)))
        && !(cube_face && width != height);
    int rejected = !target_known || !format_known || !geometry_fits;

    unsigned char *pixels = NULL;
    if (!rejected) {
        pixels = malloc((size_t) width * (size_t) height * 4);
        if (pixels == NULL)
            return kCGLBadAlloc;
    }

    struct context_scope scope;
    CGLError result = kCGLNoError;
    if (!rejected) {
        result = enterContext(source, &scope, 1);
        if (result == kCGLNoError) {
            readDrawablePixels(width, height, pixels);
            leaveContext(source, &scope);
        }
    }
    if (result == kCGLNoError) {
        result = enterContext(context, &scope, 1);
        if (result == kCGLNoError) {
            struct pixel_store saved_unpack, plain = { 0, 0, 0, 0, 1 };
            savePixelStore(0, &saved_unpack);
            setPixelStore(0, &plain);
            if (rejected)
                glTexImage2D(target, 0, GL_RGBA, -1, -1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            else
                glTexImage2D(target, 0, (GLint) internalFormat, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            setPixelStore(0, &saved_unpack);
            if (!rejected) {
                tieSurfaceTexture(context, target, (GLint) internalFormat, source, pixels, width, height);
                pixels = NULL;
            }
            leaveContext(context, &scope);
        }
    }
    free(pixels);
    return result;
}

// Sets the viewport of the context, whether or not it is current, to the rectangle from (0, 0) of the given size.
// Private: AGL gives a context a viewport of the size of its drawable where the reference says it is set.
CGLError _CGLSetViewport(CGLContextObj ctx, GLsizei width, GLsizei height) {
    if (ctx == NULL)
        return kCGLBadContext;
    struct context_scope scope;
    CGLError error = enterContext(ctx, &scope, 1);
    if (error != kCGLNoError)
        return error;
    glViewport(0, 0, width, height);
    leaveContext(ctx, &scope);
    return kCGLNoError;
}

CGLError CGLSetOffScreen(CGLContextObj ctx, GLsizei width, GLsizei height, GLint rowbytes, void *baseaddr) {
    if (ctx == NULL)
        return kCGLBadContext;
    GLint wanted = 0;
    if (ctx->pixel_format == NULL
        || CGLDescribePixelFormat(ctx->pixel_format, 0, kCGLPFAOffScreen, &wanted) != kCGLNoError || !wanted)
        return kCGLBadOffScreen;
    if (baseaddr == NULL)
        return kCGLBadAddress;
    if (width <= 0 || height <= 0 || width > CGL_MAX_BUFFER_SIZE || height > CGL_MAX_BUFFER_SIZE
        || rowbytes < width * 4)
        return kCGLBadValue;
    EGLSurface surface = makeBufferSurface(ctx, width, height, 1);
    if (surface == EGL_NO_SURFACE)
        return kCGLBadAlloc;
    struct buffer_drawable buffer = { .surface = surface, .offscreen = 1, .width = width, .height = height,
                                      .rowbytes = rowbytes, .base = baseaddr };
    installBufferDrawable(ctx, &buffer);
    // the viewport of the context is the whole off-screen area from now on
    _CGLSetViewport(ctx, width, height);
    return kCGLNoError;
}

CGLError CGLGetOffScreen(CGLContextObj ctx, GLsizei *width, GLsizei *height, GLint *rowbytes, void **baseaddr) {
    if (ctx == NULL)
        return kCGLBadContext;
    lockContextState(ctx);
    if (width)
        *width = ctx->offscreen_width;
    if (height)
        *height = ctx->offscreen_height;
    if (rowbytes)
        *rowbytes = ctx->offscreen_rowbytes;
    if (baseaddr)
        *baseaddr = ctx->offscreen_base;
    pthread_mutex_unlock(&ctx->lock);
    return kCGLNoError;
}

// Copies the rendering of the off-screen buffer of the current context into the client's memory: 32 bit pixels
// with the alpha, red, green and blue bytes in that order in memory, the top row of the image first.
//
// This layout is an inference, not an observation (the off-screen drawable is refused by the macOS releases
// available for comparison): it is that of the 32-bit QuickDraw pixel maps and of the CoreGraphics bitmaps (alpha
// first, in the order of a big-endian word) which off-screen buffers were made to share memory with.
static void readBackOffScreen(CGLContextObj context) {
    lockContextState(context);
    EGLSurface surface = context->offscreen_surface;
    GLsizei width = context->offscreen_width, height = context->offscreen_height;
    GLint rowbytes = context->offscreen_rowbytes;
    unsigned char *base = context->offscreen_base;
    if (surface == EGL_NO_SURFACE || base == NULL || surface != atomic_load_explicit(&context->egl_surface, memory_order_acquire)) {
        pthread_mutex_unlock(&context->lock);
        return;
    }
    if (context->offscreen_scratch == NULL)
        context->offscreen_scratch = malloc((size_t) width * (size_t) height * 4);
    unsigned char *scratch = context->offscreen_scratch;
    pthread_mutex_unlock(&context->lock);
    if (scratch == NULL)
        return;

    struct pixel_store saved, plain = { 0, 0, 0, 0, 1 };
    GLint read_framebuffer = 0, read_buffer = GL_BACK;
    savePixelStore(1, &saved);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_framebuffer);
    host_glGetIntegerv(GL_READ_BUFFER, &read_buffer);
    if (read_framebuffer != 0)
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    host_glReadBuffer(GL_BACK);
    setPixelStore(1, &plain);
    // BGRA components in a word whose bytes in memory are alpha, red, green, blue: alpha in the low bits of a
    // little-endian word, in the high bits of a big-endian one (packed types are in the byte order of the process).
#ifdef __BIG_ENDIAN__
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, scratch);
#else
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8, scratch);
#endif
    setPixelStore(1, &saved);
    host_glReadBuffer((GLenum) read_buffer);
    if (read_framebuffer != 0)
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) read_framebuffer);

    for (GLsizei row = 0; row < height; row++)
        memcpy(base + (size_t) row * (size_t) rowbytes, scratch + (size_t) (height - 1 - row) * (size_t) width * 4,
               (size_t) width * 4);
}

static void readBackCurrentOffScreen(void) {
    CGLContextObj context = CGLGetCurrentContext();
    if (context != NULL && context->offscreen_base != NULL && GL_BOUND_HERE())
        readBackOffScreen(context);
}
