// Copyright (C) 2026 Lubos Dolezel
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>

struct __SecKey;
typedef void (^CertificateCompletion)(struct __SecKey *, CFArrayRef, CFErrorRef);
typedef void (*IssueCertificate)(CFTypeRef, CFDictionaryRef, CertificateCompletion);

int main(void)
{
    void *framework = dlopen("/System/Library/PrivateFrameworks/DeviceIdentity.framework/DeviceIdentity",
        RTLD_NOW | RTLD_LOCAL);
    if (!framework) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }
    bool (*supported)(void) = dlsym(framework, "DeviceIdentityIsSupported");
    IssueCertificate issue = dlsym(framework, "DeviceIdentityIssueClientCertificateWithCompletion");
    if (!supported || !issue)
        return 1;
    if (supported()) {
        puts("SKIP DeviceIdentity is available on this hardware");
        return 77;
    }

    dispatch_semaphore_t completed = dispatch_semaphore_create(0);
    pthread_t caller = pthread_self();
    __block bool refusal = false;
    issue(NULL, NULL, ^(struct __SecKey *key, CFArrayRef certificates, CFErrorRef error) {
        refusal = !pthread_equal(caller, pthread_self()) && key == NULL && certificates == NULL && error
            && CFErrorGetCode(error) == -25
            && CFEqual(CFErrorGetDomain(error), CFSTR("com.apple.MobileActivation.ErrorDomain"));
        dispatch_semaphore_signal(completed);
    });
    if (dispatch_semaphore_wait(completed, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC)) != 0
            || !refusal) {
        fputs("FAIL asynchronous DeviceIdentity refusal\n", stderr);
        return 1;
    }
    dispatch_release(completed);
    puts("PASS asynchronous DeviceIdentity refusal without key or certificates");
    return 0;
}
