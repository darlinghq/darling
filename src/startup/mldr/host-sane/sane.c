/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "darling-native-sane.h"

#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/*
 * The declarations of the SANE 1.x interface used here, written from the SANE standard. They replace
 * <sane/sane.h> so that building needs no SANE development package.
 */
typedef int SANE_Int;
typedef int SANE_Word;
typedef void *SANE_Handle;

typedef struct {
    const char *name;
    const char *vendor;
    const char *model;
    const char *type;
} SANE_Device;

typedef struct {
    SANE_Word min;
    SANE_Word max;
    SANE_Word quant;
} SANE_Range;

typedef struct {
    const char *name;
    const char *title;
    const char *desc;
    int type;
    int unit;
    SANE_Int size;
    SANE_Int cap;
    int constraint_type;
    union {
        const char *const *string_list;
        const SANE_Word *word_list;
        const SANE_Range *range;
    } constraint;
} SANE_Option_Descriptor;

enum { SANE_ACTION_GET_VALUE = 0, SANE_ACTION_SET_VALUE = 1 };

static struct {
    int (*init)(SANE_Int *version, void *authorize);
    void (*exit)(void);
    int (*get_devices)(const SANE_Device ***devices, int local_only);
    int (*open)(const char *name, SANE_Handle *handle);
    void (*close)(SANE_Handle handle);
    const SANE_Option_Descriptor *(*get_option_descriptor)(SANE_Handle handle, SANE_Int option);
    int (*control_option)(SANE_Handle handle, SANE_Int option, int action, void *value, SANE_Int *info);
    int (*start)(SANE_Handle handle);
    int (*get_parameters)(SANE_Handle handle, DarlingSANEParameters *parameters);
    int (*read)(SANE_Handle handle, unsigned char *data, SANE_Int max_length, SANE_Int *length);
    void (*cancel)(SANE_Handle handle);
    const char *(*strstatus)(int status);
} sane;

_Static_assert(sizeof(DarlingSANEParameters) == 6 * sizeof(int), "SANE_Parameters is six ints");

#define MAX_HANDLES 8

static pthread_once_t load_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int loaded;
static int init_count;
static SANE_Handle handles[MAX_HANDLES];
static const SANE_Device **devices;

/*
 * Backends read from scanners and from their own reader threads through pipes and sockets. Cancelling a scan closes
 * the reading end while the writer may still be at work, and SIGPIPE would then end the application. It is blocked
 * around the calls into libsane; threads that a backend starts meanwhile inherit the mask and get EPIPE instead.
 */
typedef struct {
    sigset_t mask;
    int was_pending;
} PipeShield;

static void shield_pipe(PipeShield *shield)
{
    sigset_t pipe, pending;
    sigemptyset(&pipe);
    sigaddset(&pipe, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipe, &shield->mask);
    shield->was_pending = sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE) == 1;
}

static void unshield_pipe(PipeShield *shield)
{
    if (!shield->was_pending) {
        sigset_t pipe;
        const struct timespec now = { 0, 0 };
        sigemptyset(&pipe);
        sigaddset(&pipe, SIGPIPE);
        sigtimedwait(&pipe, NULL, &now);
    }
    pthread_sigmask(SIG_SETMASK, &shield->mask, NULL);
}

/* Makes a call into libsane with the shield up. */
#define SHIELDED(statement) \
    do { \
        PipeShield shield; \
        shield_pipe(&shield); \
        statement; \
        unshield_pipe(&shield); \
    } while (0)

/*
 * Backends with reader threads cancel them asynchronously. The first pthread_exit() or pthread_cancel() of a process
 * has glibc load the unwinder under the dynamic loader's lock; a reader cancelled in there leaves the lock held, and
 * the next dlclose() hangs. A thread that just exits gets this done while there is no backend.
 */
static void *leave_thread(void *argument)
{
    pthread_exit(argument);
}

static void load_unwinder(void)
{
    pthread_t thread;
    if (pthread_create(&thread, NULL, leave_thread, NULL) == 0) {
        pthread_join(thread, NULL);
    }
}

static void load_library(void)
{
    void *library = dlopen("libsane.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!library) {
        return;
    }
#define LOAD(function) \
    do { \
        sane.function = (__typeof__(sane.function))dlsym(library, "sane_" #function); \
        if (!sane.function) { \
            dlclose(library); \
            return; \
        } \
    } while (0)
    LOAD(init);
    LOAD(exit);
    LOAD(get_devices);
    LOAD(open);
    LOAD(close);
    LOAD(get_option_descriptor);
    LOAD(control_option);
    LOAD(start);
    LOAD(get_parameters);
    LOAD(read);
    LOAD(cancel);
    LOAD(strstatus);
#undef LOAD
    load_unwinder();
    loaded = 1;
}

static void copy_string(char *out, uint32_t size, const char *in)
{
    if (!out || size == 0) {
        return;
    }
    size_t length = in ? strnlen(in, size - 1) : 0;
    if (length) {
        memcpy(out, in, length);
    }
    out[length] = 0;
}

static SANE_Handle lookup(int32_t handle)
{
    if (handle < 1 || handle > MAX_HANDLES) {
        return NULL;
    }
    return handles[handle - 1];
}

static const SANE_Option_Descriptor *descriptor(int32_t handle, int32_t option)
{
    SANE_Handle device = lookup(handle);
    return device && option > 0 ? sane.get_option_descriptor(device, option) : NULL;
}

int32_t darling_sane_available(void)
{
    pthread_once(&load_once, load_library);
    return loaded;
}

int32_t darling_sane_init(void)
{
    if (!darling_sane_available()) {
        return DARLING_SANE_UNSUPPORTED;
    }
    int status = DARLING_SANE_GOOD;
    pthread_mutex_lock(&lock);
    if (init_count == 0) {
        SANE_Int version = 0;
        SHIELDED(status = sane.init(&version, NULL));
    }
    if (status == DARLING_SANE_GOOD) {
        init_count++;
    }
    pthread_mutex_unlock(&lock);
    return status;
}

void darling_sane_exit(void)
{
    pthread_mutex_lock(&lock);
    if (init_count > 0 && --init_count == 0) {
        SHIELDED(sane.exit());
        memset(handles, 0, sizeof(handles));
        devices = NULL;
    }
    pthread_mutex_unlock(&lock);
}

int32_t darling_sane_get_devices(int32_t *count)
{
    if (!count || init_count == 0) {
        return DARLING_SANE_INVAL;
    }
    *count = 0;
    pthread_mutex_lock(&lock);
    int status;
    SHIELDED(status = sane.get_devices(&devices, 0));
    if (status != DARLING_SANE_GOOD) {
        devices = NULL;
    }
    while (devices && devices[*count]) {
        (*count)++;
    }
    pthread_mutex_unlock(&lock);
    return status;
}

int32_t darling_sane_get_device(int32_t index, char *name, char *vendor, char *model, uint32_t size)
{
    int32_t status = DARLING_SANE_INVAL;
    pthread_mutex_lock(&lock);
    for (int32_t i = 0; devices && index >= 0 && devices[i]; i++) {
        if (i == index) {
            copy_string(name, size, devices[i]->name);
            copy_string(vendor, size, devices[i]->vendor);
            copy_string(model, size, devices[i]->model);
            status = DARLING_SANE_GOOD;
            break;
        }
    }
    pthread_mutex_unlock(&lock);
    return status;
}

int32_t darling_sane_open(const char *name, int32_t *handle)
{
    if (!name || !handle || init_count == 0) {
        return DARLING_SANE_INVAL;
    }
    *handle = 0;
    int32_t status = DARLING_SANE_NO_MEM;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < MAX_HANDLES; i++) {
        if (!handles[i]) {
            SHIELDED(status = sane.open(name, &handles[i]));
            if (status == DARLING_SANE_GOOD) {
                *handle = i + 1;
            } else {
                handles[i] = NULL;
            }
            break;
        }
    }
    pthread_mutex_unlock(&lock);
    return status;
}

void darling_sane_close(int32_t handle)
{
    pthread_mutex_lock(&lock);
    SANE_Handle device = lookup(handle);
    if (device) {
        SHIELDED(sane.close(device));
        handles[handle - 1] = NULL;
    }
    pthread_mutex_unlock(&lock);
}

int32_t darling_sane_find_option(int32_t handle, const char *name, DarlingSANEOption *option)
{
    SANE_Handle device = lookup(handle);
    SANE_Int count = 0;
    if (!device || !name || !option
        || sane.control_option(device, 0, SANE_ACTION_GET_VALUE, &count, NULL) != DARLING_SANE_GOOD) {
        return DARLING_SANE_INVAL;
    }
    for (SANE_Int i = 1; i < count; i++) {
        const SANE_Option_Descriptor *found = sane.get_option_descriptor(device, i);
        if (!found || !found->name || strcmp(found->name, name) != 0) {
            continue;
        }
        memset(option, 0, sizeof(*option));
        option->index = i;
        option->type = found->type;
        option->unit = found->unit;
        option->size = found->size;
        option->cap = found->cap;
        option->constraint = found->constraint_type;
        if (found->constraint_type == DARLING_SANE_CONSTRAINT_RANGE && found->constraint.range) {
            option->min = found->constraint.range->min;
            option->max = found->constraint.range->max;
            option->quant = found->constraint.range->quant;
        } else if (found->constraint_type == DARLING_SANE_CONSTRAINT_WORD_LIST && found->constraint.word_list) {
            int32_t words = found->constraint.word_list[0];
            option->word_count = words > DARLING_SANE_MAX_WORDS ? DARLING_SANE_MAX_WORDS : words;
            for (int32_t w = 0; w < option->word_count; w++) {
                option->words[w] = found->constraint.word_list[w + 1];
            }
        }
        return DARLING_SANE_GOOD;
    }
    return DARLING_SANE_UNSUPPORTED;
}

int32_t darling_sane_option_string(int32_t handle, int32_t option, int32_t item, char *value, uint32_t size)
{
    const SANE_Option_Descriptor *found = descriptor(handle, option);
    if (!found || item < 0 || found->constraint_type != DARLING_SANE_CONSTRAINT_STRING_LIST
        || !found->constraint.string_list) {
        return DARLING_SANE_INVAL;
    }
    for (int32_t i = 0; found->constraint.string_list[i]; i++) {
        if (i == item) {
            copy_string(value, size, found->constraint.string_list[i]);
            return DARLING_SANE_GOOD;
        }
    }
    return DARLING_SANE_EOF;
}

int32_t darling_sane_get_value(int32_t handle, int32_t option, int32_t *value)
{
    const SANE_Option_Descriptor *found = descriptor(handle, option);
    /* One word only: vector options are larger and strings have their own call. */
    if (!found || !value || found->type == DARLING_SANE_TYPE_STRING || found->size != sizeof(SANE_Word)) {
        return DARLING_SANE_INVAL;
    }
    int status;
    SHIELDED(status = sane.control_option(lookup(handle), option, SANE_ACTION_GET_VALUE, value, NULL));
    return status;
}

int32_t darling_sane_set_value(int32_t handle, int32_t option, int32_t value, int32_t *info)
{
    const SANE_Option_Descriptor *found = descriptor(handle, option);
    if (!found || found->type == DARLING_SANE_TYPE_STRING || found->size != sizeof(SANE_Word)) {
        return DARLING_SANE_INVAL;
    }
    int status;
    SHIELDED(status = sane.control_option(lookup(handle), option, SANE_ACTION_SET_VALUE, &value, info));
    return status;
}

int32_t darling_sane_get_string(int32_t handle, int32_t option, char *value, uint32_t size)
{
    const SANE_Option_Descriptor *found = descriptor(handle, option);
    if (!found || found->type != DARLING_SANE_TYPE_STRING || found->size <= 0) {
        return DARLING_SANE_INVAL;
    }
    char *buffer = calloc(1, (size_t)found->size + 1);
    if (!buffer) {
        return DARLING_SANE_NO_MEM;
    }
    int status;
    SHIELDED(status = sane.control_option(lookup(handle), option, SANE_ACTION_GET_VALUE, buffer, NULL));
    if (status == DARLING_SANE_GOOD) {
        copy_string(value, size, buffer);
    }
    free(buffer);
    return status;
}

int32_t darling_sane_set_string(int32_t handle, int32_t option, const char *value, int32_t *info)
{
    const SANE_Option_Descriptor *found = descriptor(handle, option);
    if (!found || !value || found->type != DARLING_SANE_TYPE_STRING || found->size <= 0
        || strlen(value) >= (size_t)found->size) {
        return DARLING_SANE_INVAL;
    }
    /* The backend may write up to the option's size back into the buffer. */
    char *buffer = calloc(1, (size_t)found->size);
    if (!buffer) {
        return DARLING_SANE_NO_MEM;
    }
    strcpy(buffer, value);
    int status;
    SHIELDED(status = sane.control_option(lookup(handle), option, SANE_ACTION_SET_VALUE, buffer, info));
    free(buffer);
    return status;
}

int32_t darling_sane_start(int32_t handle)
{
    SANE_Handle device = lookup(handle);
    int status = DARLING_SANE_INVAL;
    if (device) {
        SHIELDED(status = sane.start(device));
    }
    return status;
}

int32_t darling_sane_get_parameters(int32_t handle, DarlingSANEParameters *parameters)
{
    SANE_Handle device = lookup(handle);
    int status = DARLING_SANE_INVAL;
    if (device && parameters) {
        SHIELDED(status = sane.get_parameters(device, parameters));
    }
    return status;
}

int32_t darling_sane_read(int32_t handle, uint8_t *data, int32_t max_length, int32_t *length)
{
    SANE_Handle device = lookup(handle);
    if (!device || !data || !length || max_length <= 0) {
        return DARLING_SANE_INVAL;
    }
    *length = 0;
    int status;
    SHIELDED(status = sane.read(device, data, max_length, length));
    return status;
}

void darling_sane_cancel(int32_t handle)
{
    SANE_Handle device = lookup(handle);
    if (device) {
        SHIELDED(sane.cancel(device));
    }
}

void darling_sane_strstatus(int32_t status, char *text, uint32_t size)
{
    copy_string(text, size, darling_sane_available() ? sane.strstatus(status) : NULL);
}
