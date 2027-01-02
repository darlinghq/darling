// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these IOKit HID functions must be able to load: IOKit.framework exports them. No HID
// device or event system is reachable, so the functions are stubs; the ones that create an event or a service
// return NULL, the others do nothing, and none may crash.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

static const char *const functions[] = {
    "IOHIDEventCreate",
    "IOHIDEventCreateButtonEvent",
    "IOHIDEventCreateDigitizerFingerEvent",
    "IOHIDEventCreateDockSwipeEvent",
    "IOHIDEventCreateForceEvent",
    "IOHIDEventCreateGameControllerEvent",
    "IOHIDEventCreateKeyboardEvent",
    "IOHIDEventCreateMouseEvent",
    "IOHIDEventCreateQuaternionOrientationEvent",
    "IOHIDEventCreateRelativePointerEvent",
    "IOHIDEventCreateRotationEvent",
    "IOHIDEventCreateScaleEvent",
    "IOHIDEventCreateTranslationEvent",
    "IOHIDEventCreateVelocityEvent",
    "IOHIDEventSetDoubleValue",
    "IOHIDEventSetEventFlags",
    "IOHIDEventSetFloatValue",
    "IOHIDEventSetIntegerValue",
    "IOHIDEventSetPhase",
    "IOHIDEventSetScrollMomentum",
    "IOHIDEventSystemClientDispatchEvent",
    "_IOHIDEventSystemAddService",
    "_IOHIDEventSystemRemoveService",
    "_IOHIDServiceCreateVirtual",
    "_IOHIDServiceDispatchEvent",
    "_IOHIDServiceGetSenderID",
    NULL
};

int main(void)
{
    void *library = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_NOW);
    int failures = 0;

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; functions[i]; i++) {
        void *function = dlsym(library, functions[i]);

        if (!function) {
            fprintf(stderr, "FAIL: %s is not exported\n", functions[i]);
            failures++;
        }
    }
    void *(*create)(void) = (void *(*)(void))dlsym(library, "IOHIDEventCreateKeyboardEvent");
    if (create && create() != NULL) {
        fprintf(stderr, "FAIL: the keyboard event stub returned a value\n");
        failures++;
    }

    // IOHIDEventCreate, IOHIDEventSetEventFlags and IOHIDEventSetPhase work on a real event. Event type 6 is the
    // scroll type (kIOHIDEventTypeScroll); 512 bytes is larger than any event data layout.
    void *(*create_event)(CFAllocatorRef, CFIndex, uint32_t, uint64_t, uint32_t) =
        (void *(*)(CFAllocatorRef, CFIndex, uint32_t, uint64_t, uint32_t))dlsym(library, "IOHIDEventCreate");
    void (*set_flags)(void *, uint32_t) = (void (*)(void *, uint32_t))dlsym(library, "IOHIDEventSetEventFlags");
    void (*set_phase)(void *, uint8_t) = (void (*)(void *, uint8_t))dlsym(library, "IOHIDEventSetPhase");
    uint32_t (*get_flags)(void *) = (uint32_t (*)(void *))dlsym(library, "IOHIDEventGetEventFlags");
    uint8_t (*get_phase)(void *) = (uint8_t (*)(void *))dlsym(library, "IOHIDEventGetPhase");
    uint32_t (*get_type)(void *) = (uint32_t (*)(void *))dlsym(library, "IOHIDEventGetType");
    void *event = create_event ? create_event(kCFAllocatorDefault, 512, 6, 1234, 0) : NULL;
    if (!event || !set_flags || !set_phase || !get_flags || !get_phase || !get_type) {
        fprintf(stderr, "FAIL: IOHIDEventCreate did not return an event\n");
        failures++;
    } else {
        set_flags(event, 0x1);
        if (get_flags(event) != 0x1 || get_type(event) != 6) {
            fprintf(stderr, "FAIL: IOHIDEventSetEventFlags did not set the flags\n");
            failures++;
        }
        set_phase(event, 2);
        if (get_phase(event) != 2 || (get_flags(event) & 0x1) != 0x1) {
            fprintf(stderr, "FAIL: IOHIDEventSetPhase did not set the phase and keep the other flags\n");
            failures++;
        }
        set_phase(event, 0);
        if (get_phase(event) != 0 || get_flags(event) != 0x1) {
            fprintf(stderr, "FAIL: IOHIDEventSetPhase did not clear the phase\n");
            failures++;
        }
        CFRelease(event);
    }
    if (failures) {
        return 1;
    }
    printf("PASS: IOKit HID event functions\n");
    return 0;
}
