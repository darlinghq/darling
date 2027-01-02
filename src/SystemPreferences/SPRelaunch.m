/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import "SPRelaunch.h"
#include <errno.h>
#include <fcntl.h>
#include <mach/machine.h>
#include <signal.h>
#include <spawn.h>
#include <string.h>
#include <sys/spawn.h>
#include <sys/sysctl.h>
#include <unistd.h>

#if defined(__i386__) || defined(__x86_64__)
#ifndef PRIVATE
#define PRIVATE
#define SP_UNDEF_PRIVATE
#endif
#include <i386/cpu_capabilities.h>
#ifdef SP_UNDEF_PRIVATE
#undef PRIVATE
#undef SP_UNDEF_PRIVATE
#endif
#include <darling/commpage_caps.h>
#endif

NSString * const SPRelaunchArgument = @"--reopen-preference-pane";
extern char **environ;

static const struct {
    SPArchitecture architecture;
    cpu_type_t cpu;
} processors[] = {
    { SPArchX86_64, CPU_TYPE_X86_64 },
    { SPArchARM64, CPU_TYPE_ARM64 },
    { SPArchI386, CPU_TYPE_I386 },
    { SPArchPowerPC, CPU_TYPE_POWERPC },
};

static SPArchitecture ArchitectureForCPU(cpu_type_t cpu)
{
    for (unsigned i = 0; i < sizeof(processors) / sizeof(processors[0]); ++i)
        if (cpu == processors[i].cpu)
            return processors[i].architecture;
    return SPArchNone;
}

static cpu_type_t CPUForArchitecture(SPArchitecture architecture)
{
    for (unsigned i = 0; i < sizeof(processors) / sizeof(processors[0]); ++i)
        if (architecture == processors[i].architecture)
            return processors[i].cpu;
    return 0;
}

SPArchitecture SPRunningArchitecture(void)
{
#if defined(__x86_64__)
    return SPArchX86_64;
#elif defined(__i386__)
    return SPArchI386;
#elif defined(__arm64__)
    return SPArchARM64;
#elif defined(__ppc__)
    return SPArchPowerPC;
#else
#error Unsupported System Preferences architecture
#endif
}

static SPArchitecture NativeArchitecture(void)
{
#if defined(__x86_64__) || defined(__i386__)
    return (*(const uint64_t *)_COMM_PAGE_CPU_CAPABILITIES64 & kIsTranslated) ? SPArchARM64 : SPArchX86_64;
#elif defined(__ppc__)
    char machine[32];
    size_t size = sizeof(machine);
    if (sysctlbyname("hw.machine", machine, &size, NULL, 0) == 0 &&
        (strcmp(machine, "arm64") == 0 || strcmp(machine, "aarch64") == 0))
        return SPArchARM64;
    return SPArchX86_64;
#else
    // GUESS: the arm64 sysctls describe the guest, so assume a native arm64 host.
    return SPArchARM64;
#endif
}

static unsigned RunnableArchitectures(SPArchitecture native64)
{
    unsigned runnable = native64 | SPRunningArchitecture();
#if defined(__i386__) || defined(__x86_64__)
    uint64_t capabilities = *(const uint64_t *)_COMM_PAGE_CPU_CAPABILITIES64;
    runnable |= SPArchX86_64 | SPArchI386;
    if (capabilities & DARLING_COMMPAGE_CAP_ARM64_GUEST)
        runnable |= SPArchARM64;
    if (capabilities & DARLING_COMMPAGE_CAP_PPC_GUEST)
        runnable |= SPArchPowerPC;
#elif defined(__ppc__)
    if (native64 == SPArchX86_64)
        runnable |= SPArchI386;
#else
    // GUESS: the ARM commpage has no Darling guest capability bits. The
    // installed loader and its backend determine whether Intel slices run.
    runnable |= SPArchX86_64 | SPArchI386;
#ifdef SP_PPC_SLICE
    runnable |= SPArchPowerPC;
#endif
#endif
    return runnable;
}

static unsigned ArchitectureMask(NSArray *architectures)
{
    unsigned mask = 0;
    for (NSNumber *cpu in architectures)
        mask |= ArchitectureForCPU([cpu intValue]);
    return mask;
}

SPArchitecture SPChooseBundleArchitecture(NSArray *paneArchitectures, NSBundle *application)
{
    SPArchitecture running = SPRunningArchitecture();
    SPArchitecture native64 = NativeArchitecture();
    return SPChoosePaneArchitecture(ArchitectureMask(paneArchitectures), running,
        ArchitectureMask([application executableArchitectures]), native64, RunnableArchitectures(native64));
}

SPArchitecture SPChooseExecutableArchitecture(NSArray *paneArchitectures, NSString *executable)
{
    NSArray *slices = nil;
    if ([executable length] != 0)
        slices = [(NSArray *)CFBundleCopyExecutableArchitecturesForURL(
            (CFURLRef)[NSURL fileURLWithPath:executable]) autorelease];
    SPArchitecture native64 = NativeArchitecture();
    return SPChoosePaneArchitecture(ArchitectureMask(paneArchitectures), SPRunningArchitecture(),
        ArchitectureMask(slices), native64, RunnableArchitectures(native64));
}

NSString *SPProcessorName(SPArchitecture architecture)
{
    switch (architecture) {
    case SPArchX86_64: return NSLocalizedString(@"64-bit Intel (x86_64)", nil);
    case SPArchARM64: return NSLocalizedString(@"64-bit ARM (arm64)", nil);
    case SPArchI386: return NSLocalizedString(@"32-bit Intel (i386)", nil);
    case SPArchPowerPC: return NSLocalizedString(@"PowerPC (ppc)", nil);
    default: return nil;
    }
}

NSString *SPProcessorNames(NSArray *architectures)
{
    NSMutableArray *names = [NSMutableArray array];
    for (NSNumber *cpu in architectures) {
        NSString *name = SPProcessorName(ArchitectureForCPU([cpu intValue]));
        if ([cpu intValue] == CPU_TYPE_POWERPC64)
            name = NSLocalizedString(@"64-bit PowerPC (ppc64)", nil);
        if (name == nil)
            name = [NSString stringWithFormat:NSLocalizedString(@"CPU type %d", nil), [cpu intValue]];
        [names addObject:name];
    }
    return [names componentsJoinedByString:@", "];
}

int SPRelaunchForPane(SPArchitecture architecture, NSString *path, NSString *anchor, NSPoint topLeft)
{
    const char *executable = [[[NSBundle mainBundle] executablePath] fileSystemRepresentation];
    const char *pane = [path fileSystemRepresentation];
    // Encode the anchor as one argument even when it contains a NUL or a leading dash.
    NSString *encodedAnchor = anchor != nil
        ? [anchor stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet alphanumericCharacterSet]]
        : @"";
    const char *anchorArgument = [encodedAnchor UTF8String];
    const char *position = [NSStringFromPoint(topLeft) UTF8String];
    if (executable == NULL || pane == NULL || anchorArgument == NULL || position == NULL)
        return EINVAL;

    // The argument records the specific bundle path, even when it came
    // from outside the catalog.
    char *argv[] = { (char *)executable, (char *)[SPRelaunchArgument UTF8String],
        (char *)pane, (char *)anchorArgument, (char *)position, NULL };
    pid_t child;
    return SPSpawnArchitecture(architecture, executable, argv, -1, &child);
}

int SPSpawnArchitecture(SPArchitecture architecture, const char *executable, char *const argv[],
    int socket, pid_t *child)
{
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_t actions;
    int error = posix_spawnattr_init(&attributes);
    if (error != 0)
        return error;
    error = posix_spawn_file_actions_init(&actions);
    if (error != 0) {
        posix_spawnattr_destroy(&attributes);
        return error;
    }

    sigset_t mask, defaults;
    sigemptyset(&mask);
    sigfillset(&defaults);
    sigdelset(&defaults, SIGKILL);
    sigdelset(&defaults, SIGSTOP);
    cpu_type_t preference = CPUForArchitecture(architecture);
    size_t used = 0;
    error = posix_spawnattr_setbinpref_np(&attributes, 1, &preference, &used);
    if (error == 0 && used != 1)
        error = EINVAL;
    if (error == 0)
        error = posix_spawnattr_setsigmask(&attributes, &mask);
    if (error == 0)
        error = posix_spawnattr_setsigdefault(&attributes, &defaults);
    if (error == 0)
        error = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
    for (int fd = STDIN_FILENO; error == 0 && fd <= STDERR_FILENO; ++fd) {
        if (fcntl(fd, F_GETFD) != -1)
            error = posix_spawn_file_actions_addinherit_np(&actions, fd);
        else if (errno != EBADF)
            error = errno;
    }

    // The helper socket is passed at fd 3. The caller places the source
    // above it so that dup2 clears close-on-exec on the destination.
    if (error == 0 && socket >= 0)
        error = posix_spawn_file_actions_adddup2(&actions, socket, 3);

    if (error == 0)
        error = posix_spawn(child, executable, &actions, &attributes, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    return error;
}
