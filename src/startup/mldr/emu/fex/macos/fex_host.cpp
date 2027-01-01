// SPDX-License-Identifier: GPL-3.0-or-later
// Runs an x86_64 or i386 guest through FEXCore's JIT on arm64 macOS; usage and notes: PROVENANCE.md, "fex_host usage".
// Both x86_64 and i386 are confined to their guest windows (64 GiB / 4 GiB) with PROT_NONE guards.

#include <FEXCore/Config/Config.h>
#include <FEXCore/Core/Context.h>
#include <FEXCore/Core/CoreState.h>
#include <FEXCore/Core/HostFeatures.h>
#include <FEXCore/Core/SignalDelegator.h>
#include <FEXCore/Utils/ArchHelpers/Arm64.h>
#include <FEXCore/Core/X86Enums.h>
#include <FEXCore/Debug/InternalThreadState.h>
#include <FEXCore/HLE/SyscallHandler.h>
#include <FEXCore/Utils/GuestBase.h>
#include <FEXCore/Utils/LogManager.h>

#include <cerrno>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <cstddef>
#include <utility>
#include <fcntl.h>
#include <mutex>
#include <string>
#include <vector>
#include <algorithm>
#include <mach/clock.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <termios.h>
#include <unistd.h>

extern "C" ssize_t __getdirentries64(int fd, void* buf, size_t nbytes, int64_t* position);
extern "C" mach_port_t mach_reply_port(void);

extern "C" {
#include "binder.h"
#include "gmem.h"
#include "guest_commpage.h"
#include "host/ha_clock.h"
#include "host/ha_cpu.h"
#include "guest_sys.h"
#include "macho_map.h"
}
#include "fex_mem_emu.h"
#include "host/ha_fault.h"

extern char** environ;

namespace {

constexpr uint64_t kWindowSize = 1ull << 36; // 64 GiB of reserved, inaccessible address space
constexpr uint64_t kWindowAlign = 1ull << 32;
constexpr uint64_t kWindow32 = 1ull << 32; // an i386 guest sees 4 GiB
constexpr uint64_t kGuardBelow = 1ull << 20;
constexpr uint64_t kStack32Lo = 0xB0000000, kStack32Hi = 0xB0100000; // i386 Mach-O guest stack
constexpr uint64_t kGlue32 = 0x7f000000;                              // i386 Mach-O start glue page
constexpr uint64_t kMmap32Lo = 0x40000000, kMmap32Hi = 0x7f000000;    // i386 guest mmap area
constexpr uint64_t kStack64Lo = 0x200000000, kStack64Hi = 0x200100000; // x86_64 Mach-O guest stack
constexpr uint64_t kGlue = 0x1f0000000;                               // x86_64 Mach-O start glue page
constexpr uint64_t kMmapLo = 0x300000000, kMmapHi = 0x800000000;         // guest mmap area, first-fit allocated (winalloc)
constexpr uint64_t kStartBudget = 0x40000;                               // argv, envp and apple strings plus vectors
constexpr uint64_t kGuestLoad = 0x10000;
constexpr uint64_t kStackLo = 0x100000, kStackHi = 0x200000;
constexpr size_t kHostPage = 0x4000;

// BSD call numbers; x86_64 adds the class prefix 2 << 24, i386 uses them as they are.
constexpr uint64_t kSysExit = 1, kSysRead = 3, kSysWrite = 4, kSysOpen = 5, kSysClose = 6, kSysGetpid = 20, kSysMunmap = 73,
                   kSysMprotect = 74, kSysSelect = 93, kSysMmap = 197, kSysLseek = 199;
constexpr uint64_t kSysUnlink = 10, kSysChdir = 12, kSysGetuid = 24, kSysGeteuid = 25, kSysAccess = 33, kSysKill = 37, kSysGetppid = 39,
                   kSysDup = 41, kSysPipe = 42, kSysGetegid = 43, kSysGetgid = 47, kSysIoctl = 54, kSysReadlink = 58, kSysUmask = 60,
                   kSysDup2 = 90, kSysFcntl = 92, kSysGettimeofday = 116, kSysGetrusage = 117, kSysReadv = 120, kSysWritev = 121,
                   kSysRename = 128, kSysMkdir = 136, kSysRmdir = 137, kSysUtimes = 138, kSysFutimes = 139,
                   kSysPread = 153, kSysPwrite = 154, kSysGetrlimit = 194, kSysFtruncate = 201, kSysIssetugid = 327,
                   kSysStat = 338, kSysFstat = 339, kSysLstat = 340, kSysGetdirentries64 = 344, kSysOpenat = 463, kSysGetentropy = 500;
constexpr uint64_t kBsdClass = 2ull << 24;
constexpr uint64_t kTrapSwtchPri = (1ull << 24) | 59; // the one Mach trap forwarded (sched_yield); x86_64 class 1, i386 -59

// i386 Darwin `int $0x81` Mach trap numbers (negative eax, LE 32-bit ABI following clean-room M5 design in ppc_host.c).
// Note: -3 (mach_absolute_time), -10 (vm_allocate), and -12 (vm_deallocate) are private libSystem/harness conventions
// rather than stock XNU i386 ABI (where -3 is kern_invalid and -10/-12 are 64-bit _kernelrpc_mach_vm_*_trap).
constexpr int32_t kTrapMachAbsTime = -3;
constexpr int32_t kTrapVmAllocate = -10;
constexpr int32_t kTrapVmDeallocate = -12;
constexpr int32_t kTrapPortAllocate = -16;
constexpr int32_t kTrapPortDeallocate = -18;
constexpr int32_t kTrapPortModRefs = -19;
constexpr int32_t kTrapPortInsertRight = -21;
constexpr int32_t kTrapReplyPort = -26;
constexpr int32_t kTrapThreadSelf = -27;
constexpr int32_t kTrapTaskSelf = -28;
constexpr int32_t kTrapHostSelf = -29;
constexpr int32_t kTrapMachMsg = -31;
constexpr int32_t kTrapSemSignal = -33;
constexpr int32_t kTrapSemSignalAll = -34;
constexpr int32_t kTrapSemWait = -36;
constexpr int32_t kTrapSemTimedWait = -38;
constexpr int32_t kTrapSwtchPri32 = -59;
constexpr int32_t kTrapTimebaseInfo = -89;

constexpr uint32_t kMachMsgMax = 8192;
constexpr uint32_t kMachMaxDesc = 16;
constexpr uint32_t kMachOptAllowed = MACH_SEND_MSG | MACH_RCV_MSG | MACH_SEND_TIMEOUT | MACH_RCV_TIMEOUT;
constexpr uint32_t kGuestMinFixedAddr = 4u * 4096u; // lowest guest MAP_FIXED address (guest policy, not the host page)
constexpr int32_t kMigTaskGetSpecialPort = 3409;
constexpr int32_t kMigSemCreate = 3418;
constexpr int32_t kMigSemDestroy = 3419;
constexpr int32_t kMigHostGetClockService = 206;
constexpr int32_t kMigClockGetTime = 1000;
constexpr int32_t kMigErrBadId = -303;

static_assert(sizeof(mach_msg_header_t) == 24, "mach_msg_header_t must be 24 bytes");
static_assert(sizeof(mach_msg_port_descriptor_t) == 12, "mach_msg_port_descriptor_t must be 12 bytes");
static_assert(sizeof(NDR_record_t) == 8 && offsetof(NDR_record_t, int_rep) == 4, "NDR_record_t layout mismatch");
static_assert(sizeof(mach_timebase_info_data_t) == 8, "mach_timebase_info_data_t must be 8 bytes");
static_assert(sizeof(mach_timespec_t) == 8, "mach_timespec_t must be 8 bytes");

constexpr size_t kMaxDylibs = 8;

struct DylibMap {
  char guest[MACHO_NAME_MAX];
  const char* host;
};

mach_port_t g_host_port;
std::vector<mach_port_t> g_clock_ports;
std::vector<mach_port_t> g_thread_ports;

FEXCore::Context::Context* g_ctx;
FEXCore::Core::InternalThreadState* g_thread;
uint8_t* g_win;
guest_commpage_clock g_clock; // of the commpage; g_comm_rw is null without one (a flat image)
uint8_t* g_comm_rw;
struct timezone g_zone; // the host's, read once at start (guest_zone.h)
void refresh_times() {
  if (g_comm_rw) guest_commpage_refresh(g_comm_rw, &g_clock);
}
uint64_t g_win_size = kWindowSize;
bool g_is32; // i386 guest
bool g_macho; // guest memory is owned by gmem
guest_sys g_sys;
int g_gargc;
char** g_gargv; // guest argv, argv[0] first
const char* g_libsystem; // file bound for /usr/lib/libSystem.B.dylib
DylibMap g_dylibs[kMaxDylibs];
size_t g_ndylibs;
macho_image g_loaded[kMaxDylibs];
const char* g_loaded_guest[kMaxDylibs];
int g_loading[kMaxDylibs]; // 1 = loading, 2 = linked
size_t g_nloaded;
unsigned g_alarm = 10;
struct StartState { uint64_t sp, argc, argv, envp, apple; } g_start;
std::vector<uint32_t> g_init_fns32;
uint64_t g_init_entry32;
uint64_t g_init_sp32;
std::vector<uint64_t> g_init_fns64;
uint64_t g_init_entry64;
uint64_t g_blocks; // block compilations the JIT ran
uint64_t g_syscalls;

#ifdef FEX_SANDBOX_CANARY_TEST
constexpr uint64_t kCanaryOff = 0x200000;
constexpr uint64_t kCanaryMagic = 0x53414e44424f5821ULL;
volatile uint64_t* g_canary;
static void check_canary_abort() {
  if (g_canary && *g_canary != kCanaryMagic) {
    (void)!write(2, "fex_host: SANDBOX_BREACH\n", 25);
    _exit(71);
  }
}
#endif

[[noreturn]] void die(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void die(const char* fmt, ...) {
#ifdef FEX_SANDBOX_CANARY_TEST
  check_canary_abort();
#endif
  va_list ap;
  va_start(ap, fmt);
  fputs("fex_host: ", stderr);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  va_end(ap);
  fflush(stdout);
  _exit(70);
}

[[noreturn]] void report_and_exit(int status) {
#ifdef FEX_SANDBOX_CANARY_TEST
  check_canary_abort();
#endif
  fprintf(stderr, "fex_host: translated_blocks=%llu guest_syscalls=%llu\n", (unsigned long long)g_blocks,
          (unsigned long long)g_syscalls);
  fflush(stdout);
  _exit(status);
}

void* guest_ptr(uint64_t g, uint64_t len) { return guest_sys_ptr(&g_sys, g, len); }
bool guest_ok(uint64_t g, uint64_t len, unsigned access) { return guest_sys_ok(&g_sys, g, len, access); }
int host_fd(uint64_t fd, unsigned stdio) { return guest_sys_host_fd(&g_sys, fd, stdio); }
bool in_window(uint64_t g, uint64_t len) { return guest_sys_in_window(&g_sys, g, len); }

// FEX caches translations by guest address and never sees our maps: drop them for the pages that changed. The unique
// lock is what InvalidateCodeBuffersCodeRange requires; one guest thread, so g_thread is the only per-thread cache.
void fex_invalidate(uint64_t addr, uint64_t len) {
  const uint64_t lo = addr & ~(GMEM_PAGE - 1), hi = (addr + len + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);
  std::unique_lock lk(g_ctx->GetCodeInvalidationMutex());
  g_ctx->InvalidateCodeBuffersCodeRange(lo, hi - lo);
  g_ctx->InvalidateThreadCachedCodeRange(g_thread, lo, hi - lo);
}

// Pins a guest range around a host access to it: 4K permissions checked, mixed 16K host pages raised and counted. Not ok
// means the range no longer allows the access (another thread changed it since guest_ok), so the caller reports EFAULT.
struct GuestMemAccess {
  uint64_t addr, len;
  bool ok = true;
  GuestMemAccess(uint64_t g, uint64_t n, unsigned access)
      : addr(g_macho && n ? reinterpret_cast<uint64_t>(g_win) + guest_sys_xlate(&g_sys, g, n) : 0), len(g_macho ? n : 0) {
    if (len) ok = gmem_pin(addr, len, access) == 0;
  }
  ~GuestMemAccess() {
    if (len && ok) gmem_unpin(addr, len);
  }
};

// The same for several ranges at once; pins count, so ranges may share host pages.
struct MultiGuestMemAccess {
  std::vector<std::pair<uint64_t, uint64_t>> pinned;
  bool add(uint64_t g, uint64_t n, unsigned access) {
    if (!g_macho || !n) return true;
    const uint64_t a = reinterpret_cast<uint64_t>(g_win) + guest_sys_xlate(&g_sys, g, n);
    if (gmem_pin(a, n, access) != 0) return false;
    pinned.push_back({a, n});
    return true;
  }
  ~MultiGuestMemAccess() {
    for (const auto& r : pinned) gmem_unpin(r.first, r.second);
  }
};

class Delegator final : public FEXCore::SignalDelegator {}; // FEXCore only needs the object, we install our own handlers

bool fetch16(uint64_t g, uint16_t* v) {
  const void* p = guest_ptr(g, 2);
  GuestMemAccess ma(g, 2, GMEM_PROT_READ);
  if (!ma.ok) return false;
  memcpy(v, p, 2);
  return true;
}

bool fetch32(uint64_t g, uint32_t* v) {
  const void* p = guest_ptr(g, 4);
  GuestMemAccess ma(g, 4, GMEM_PROT_READ);
  if (!ma.ok) return false;
  memcpy(v, p, 4);
  return true;
}

struct SysResult {
  int err;
  uint64_t ret;
  uint64_t ret2; // second result register (pipe)
};

// The guest's int fd argument: the low 32 bits, as the kernel reads an int.
uint64_t fdarg(uint64_t a) { return static_cast<uint32_t>(a); }

// The x86_64 guest's struct stat is the host's 144-byte 64-bit-inode one; these offsets are the public struct stat layout.
static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_ino) == 8 && offsetof(struct stat, st_atimespec) == 32 &&
              offsetof(struct stat, st_birthtimespec) == 80 && offsetof(struct stat, st_size) == 96 && offsetof(struct stat, st_blksize) == 112 &&
              offsetof(struct stat, st_qspare) == 128, "host struct stat is not the x86_64 Darwin layout");

static_assert(IOV_MAX == 1024, "unexpected host IOV_MAX");
static_assert(sizeof(struct rusage) == 144 && offsetof(struct rusage, ru_stime) == 16 && offsetof(struct rusage, ru_maxrss) == 32 &&
              offsetof(struct rusage, ru_nivcsw) == 136, "host struct rusage is not the x86_64 Darwin layout");
static_assert(sizeof(struct rlimit) == 16 && offsetof(struct rlimit, rlim_cur) == 0 &&
              offsetof(struct rlimit, rlim_max) == 8, "host struct rlimit is not the Darwin 64-bit rlim_t layout");
static_assert(TIOCGETA == GS_TIOCGETA_64 && sizeof(struct termios) == 72 &&
              sizeof(((struct termios*)nullptr)->c_cc) == 20, "unexpected host termios layout");
constexpr uint64_t kRu32Size = 72;

// Copies under a pin; false (and nothing copied) if the range no longer allows it.
bool write_guest_mem(uint64_t g, const void* src, size_t n) {
  GuestMemAccess ma(g, n, GMEM_PROT_WRITE);
  if (ma.ok) memcpy(guest_ptr(g, n), src, n);
  return ma.ok;
}

bool read_guest_mem(uint64_t g, void* dst, size_t n) {
  GuestMemAccess ma(g, n, GMEM_PROT_READ);
  if (ma.ok) memcpy(dst, guest_ptr(g, n), n);
  return ma.ok;
}

// Guest timeval to host: two longs of the guest's width; false if not readable.
bool get_timeval(uint64_t g, struct timeval* tv) {
  const uint64_t tvlen = g_is32 ? 8 : 16;
  if (!guest_ok(g, tvlen, GMEM_PROT_READ)) return false;
  if (g_is32) {
    int32_t tvw[2];
    if (!read_guest_mem(g, tvw, sizeof tvw)) return false;
    tv->tv_sec = static_cast<time_t>(tvw[0]);
    tv->tv_usec = static_cast<suseconds_t>(tvw[1]);
  } else {
    int64_t tvw[2];
    if (!read_guest_mem(g, tvw, sizeof tvw)) return false;
    tv->tv_sec = static_cast<time_t>(tvw[0]);
    tv->tv_usec = static_cast<suseconds_t>(static_cast<int32_t>(tvw[1]));
  }
  return true;
}

// Host timeval to the guest's: two longs of the guest's width (the caller checked the range).
bool put_timeval(uint64_t g, const struct timeval& tv) {
  if (g_is32) {
    const int32_t w[2] = {static_cast<int32_t>(tv.tv_sec), static_cast<int32_t>(tv.tv_usec)};
    return write_guest_mem(g, w, sizeof w);
  }
  const int64_t w[2] = {tv.tv_sec, tv.tv_usec}; // tv_usec is an int: the high half of its slot is zero
  return write_guest_mem(g, w, sizeof w);
}

// The i386 guest's 108-byte struct stat (64-bit inode): the host's fields in order, 32-bit time_t, 8-byte fields 4-aligned.
constexpr uint64_t kSt32Size = 108, kSt32Dev = 0, kSt32Mode = 4, kSt32Nlink = 6, kSt32Ino = 8, kSt32Uid = 16, kSt32Gid = 20, kSt32Rdev = 24,
                   kSt32Atime = 28, kSt32Mtime = 36, kSt32Ctime = 44, kSt32Btime = 52, kSt32Size64 = 60, kSt32Blocks = 68,
                   kSt32Blksize = 76, kSt32Flags = 80, kSt32Gen = 84, kSt32Lspare = 88, kSt32Qspare = 92;

// Copies a host struct stat to guest memory at g: EFAULT if the guest range is not writable.
int put_stat(uint64_t g, const struct stat& st) {
  if (!g_is32) {
    if (!guest_ok(g, sizeof st, GMEM_PROT_WRITE)) return EFAULT;
    return write_guest_mem(g, &st, sizeof st) ? 0 : EFAULT;
  }
  uint8_t b[kSt32Size] = {};
  auto put = [&](uint64_t off, uint64_t v, size_t n) { memcpy(b + off, &v, n); }; // little endian
  auto ts = [&](uint64_t off, const struct timespec& t) {
    put(off, static_cast<uint32_t>(t.tv_sec), 4);
    put(off + 4, static_cast<uint32_t>(t.tv_nsec), 4);
  };
  put(kSt32Dev, static_cast<uint32_t>(st.st_dev), 4);
  put(kSt32Mode, st.st_mode, 2);
  put(kSt32Nlink, st.st_nlink, 2);
  put(kSt32Ino, st.st_ino, 8);
  put(kSt32Uid, st.st_uid, 4);
  put(kSt32Gid, st.st_gid, 4);
  put(kSt32Rdev, static_cast<uint32_t>(st.st_rdev), 4);
  ts(kSt32Atime, st.st_atimespec);
  ts(kSt32Mtime, st.st_mtimespec);
  ts(kSt32Ctime, st.st_ctimespec);
  ts(kSt32Btime, st.st_birthtimespec);
  put(kSt32Size64, static_cast<uint64_t>(st.st_size), 8);
  put(kSt32Blocks, static_cast<uint64_t>(st.st_blocks), 8);
  put(kSt32Blksize, static_cast<uint32_t>(st.st_blksize), 4);
  put(kSt32Flags, st.st_flags, 4);
  put(kSt32Gen, st.st_gen, 4);
  put(kSt32Lspare, static_cast<uint32_t>(st.st_lspare), 4);
  put(kSt32Qspare, static_cast<uint64_t>(st.st_qspare[0]), 8);
  put(kSt32Qspare + 8, static_cast<uint64_t>(st.st_qspare[1]), 8);
  if (!guest_ok(g, sizeof b, GMEM_PROT_WRITE)) return EFAULT;
  return write_guest_mem(g, b, sizeof b) ? 0 : EFAULT;
}

// One Darwin BSD call, arguments already in x86_64 register order; `pc` is for the unsupported-call message.
SysResult bsd_call(uint64_t nr, const uint64_t* a, uint64_t pc) {
  const uint64_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4], a5 = a[5];
  uint64_t ret = 0, ret2 = 0;
  int err = 0;
  int fd;
  ssize_t n;
  // flat guests keep the original surface: exit, write and mprotect
  if (!g_macho && nr != kSysExit && nr != kSysWrite && nr != kSysMprotect)
    die("unsupported guest syscall 0x%llx at %s 0x%llx", (unsigned long long)(g_is32 ? nr : (kBsdClass | nr)), g_is32 ? "eip" : "rip", (unsigned long long)pc);
  switch (nr) {
  case kSysExit:
    // 70 is the harness's own failure status, so a guest may not exit with it
    if (a0 > 255 || a0 == 70) die("guest exit status %llu is out of range or reserved", (unsigned long long)a0);
    report_and_exit(static_cast<int>(a0));
  case kSysWrite:
    if ((fd = host_fd(a0, 6)) < 0) { // stdout and stderr, and files the guest opened
      err = EBADF;
      break;
    }
    if (!a2) n = 0;
    else if (!guest_ok(a1, a2, GMEM_PROT_READ)) { n = -1; errno = EFAULT; }
    else {
      GuestMemAccess ma(a1, a2, GMEM_PROT_READ);
      if (!ma.ok) { n = -1; errno = EFAULT; }
      else n = write(fd, guest_ptr(a1, a2), a2);
    }
    if (n < 0) err = errno; else ret = n;
    break;
  case kSysRead:
    if ((fd = host_fd(a0, 1)) < 0) {
      err = EBADF;
      break;
    }
    if (!a2) n = 0;
    else if (!guest_ok(a1, a2, GMEM_PROT_WRITE)) { n = -1; errno = EFAULT; }
    else {
      GuestMemAccess ma(a1, a2, GMEM_PROT_WRITE);
      if (!ma.ok) { n = -1; errno = EFAULT; }
      else n = read(fd, guest_ptr(a1, a2), a2);
    }
    if (n < 0) err = errno; else ret = n;
    break;
  case kSysOpen: {
    char path[1024];
    if ((err = guest_sys_path(&g_sys, a0, path, sizeof path))) break;
    err = guest_sys_open(&g_sys, path, static_cast<int>(a1), static_cast<mode_t>(a2), &ret);
    break;
  }
  case kSysClose:
    err = guest_sys_close(&g_sys, a0);
    break;
  case kSysGetpid: ret = getpid(); break;
  case kSysGetuid: ret = getuid(); break;
  case kSysGeteuid: ret = geteuid(); break;
  case kSysGetgid: ret = getgid(); break;
  case kSysGetegid: ret = getegid(); break;
  case kSysGetppid: ret = getppid(); break;
  case kTrapSwtchPri: sched_yield(); break;
  case kSysOpenat: {
    char path[1024];
    if ((err = guest_sys_path(&g_sys, a1, path, sizeof path))) break;
    err = guest_sys_openat(&g_sys, a0, path, static_cast<int>(a2), static_cast<mode_t>(a3), &ret);
    break;
  }
  case kSysUnlink: case kSysChdir: case kSysAccess: case kSysRmdir: {
    char path[1024];
    if ((err = guest_sys_path(&g_sys, a0, path, sizeof path))) break;
    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    const int r = nr == kSysUnlink ? unlink(path) : nr == kSysChdir ? chdir(path) :
                  nr == kSysRmdir ? rmdir(path) : access(path, static_cast<int>(a1));
    if (r != 0) err = errno;
    break;
  }
  case kSysMkdir: {
    char path[1024];
    if ((err = guest_sys_path(&g_sys, a0, path, sizeof path))) break;
    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    if (mkdir(path, static_cast<mode_t>(a1)) != 0) err = errno;
    break;
  }
  case kSysRename: {
    char from[1024], to[1024];
    if ((err = guest_sys_path(&g_sys, a0, from, sizeof from)) ||
        (err = guest_sys_path(&g_sys, a1, to, sizeof to))) break;
    if (guest_sys_opens_dev_fd(from, AT_FDCWD, 0) || guest_sys_opens_dev_fd(to, AT_FDCWD, 0)) { err = EACCES; break; }
    if (rename(from, to) != 0) err = errno;
    break;
  }
  case kSysReadlink: {
    char path[1024];
    if ((err = guest_sys_path(&g_sys, a0, path, sizeof path))) break;
    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    if (!a2) {
      n = readlink(path, nullptr, 0);
    } else if (!a1 || !in_window(a1, a2) || !guest_ok(a1, a2, GMEM_PROT_WRITE)) {
      err = EFAULT;
      break;
    } else {
      GuestMemAccess ma(a1, a2, GMEM_PROT_WRITE);
      if (!ma.ok) {
        err = EFAULT;
        break;
      }
      n = readlink(path, static_cast<char*>(guest_ptr(a1, a2)), static_cast<size_t>(a2));
    }
    if (n < 0) err = errno; else ret = static_cast<uint64_t>(n);
    break;
  }
  case kSysUmask:
    ret = static_cast<uint32_t>(umask(static_cast<mode_t>(a0)));
    break;
  case kSysFtruncate:
    if ((fd = host_fd(fdarg(a0), 0)) < 0) {
      err = EBADF;
      break;
    }
    if (guest_sys_shares_stdio(&g_sys, fdarg(a0))) {
      err = EBADF;
      break;
    }
    if (ftruncate(fd, static_cast<off_t>(a1)) != 0) err = errno;
    break;
  case kSysIssetugid:
    ret = static_cast<uint64_t>(issetugid());
    break;
  case kSysGetentropy: {
    if (a1 > 256) {
      err = EINVAL; // live macOS 26 returns EINVAL for buflen > 256 (man 2 getentropy says EIO)
      break;
    }
    if (!a1) break;
    if (!a0 || !in_window(a0, a1) || !guest_ok(a0, a1, GMEM_PROT_WRITE)) {
      err = EFAULT;
      break;
    }
    uint8_t buf[256];
    if (getentropy(buf, static_cast<size_t>(a1)) != 0) err = errno;
    else if (!write_guest_mem(a0, buf, static_cast<size_t>(a1))) err = EFAULT;
    break;
  }
  case kSysKill:
    err = guest_sys_kill(&g_sys, static_cast<int32_t>(a0), static_cast<int32_t>(a1), a2, g_is32 ? "eip" : "rip", pc);
    break;
  case kSysDup:
    err = guest_sys_dup(&g_sys, a0, &ret);
    break;
  case kSysDup2:
    err = guest_sys_dup2(&g_sys, a0, a1, &ret);
    break;
  case kSysPipe:
    err = guest_sys_pipe(&g_sys, &ret, &ret2);
    break;
  case kSysPread: case kSysPwrite: {
    const bool rd = nr == kSysPread;
    if ((fd = host_fd(fdarg(a0), rd ? 1 : 6)) < 0) {
      err = EBADF;
      break;
    }
    if (!a2) n = 0;
    else if (!guest_ok(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ)) { n = -1; errno = EFAULT; }
    else {
      GuestMemAccess ma(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ);
      if (!ma.ok) { err = EFAULT; break; }
      n = rd ? pread(fd, guest_ptr(a1, a2), a2, static_cast<off_t>(a3)) : pwrite(fd, guest_ptr(a1, a2), a2, static_cast<off_t>(a3));
    }
    if (n < 0) err = errno; else ret = n;
    break;
  }
  case kSysStat: case kSysLstat: case kSysFstat: {
    struct stat st;
    if (nr == kSysFstat) {
      if ((fd = host_fd(fdarg(a0), 7)) < 0) {
        err = EBADF;
        break;
      }
      if (fstat(fd, &st) != 0) err = errno; else err = put_stat(a1, st);
      break;
    }
    char path[1024];
    if ((err = guest_sys_path(&g_sys, a0, path, sizeof path))) break;
    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    if ((nr == kSysStat ? stat(path, &st) : lstat(path, &st)) != 0) err = errno; else err = put_stat(a1, st);
    break;
  }
  case kSysGettimeofday: {
    // The third argument receives the guest's absolute time; a flat image has no clock for it.
    if (a2 && !g_comm_rw) die("unsupported guest gettimeofday with a third argument at %s 0x%llx", g_is32 ? "eip" : "rip", (unsigned long long)pc);
    struct timeval tv;
    const int32_t tz[2] = {g_zone.tz_minuteswest, g_zone.tz_dsttime};
    uint64_t now = 0;
    if ((err = a2 ? guest_commpage_gettimeofday(&g_clock, &tv, &now) : guest_tod(&tv) ? errno : 0)) break;
    // As macOS: tv, tz, then the third value, and what was written before a bad pointer stays. guest_ok ends the guest on
    // an address outside the window, which write_guest_mem alone would answer with EFAULT.
    if (a0 && !(guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE) && put_timeval(a0, tv))) err = EFAULT;
    else if (a1 && !(guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && write_guest_mem(a1, tz, sizeof tz))) err = EFAULT;
    else if (a2 && !(guest_ok(a2, 8, GMEM_PROT_WRITE) && write_guest_mem(a2, &now, sizeof now))) err = EFAULT;
    break;
  }
  case kSysIoctl: {
    const uint32_t cmd = static_cast<uint32_t>(a1);
    if ((g_is32 && cmd == GS_TIOCGETA_64) || (!g_is32 && cmd == GS_TIOCGETA_32))
      die("unsupported guest ioctl 0x%x at %s 0x%llx", cmd, g_is32 ? "eip" : "rip", (unsigned long long)pc);
    err = guest_sys_ioctl_check(&g_sys, a0, cmd, g_is32 ? "eip" : "rip", pc, &fd);
    if (err) break;
    if (cmd == GS_TIOCGETA_32) {
      struct termios t {};
      if (ioctl(fd, TIOCGETA, &t) != 0) {
        err = errno;
        break;
      }
      uint8_t out[44] = {};
      auto put32 = [&](size_t off, unsigned long v) {
        const uint32_t v32 = static_cast<uint32_t>(v);
        memcpy(out + off, &v32, 4);
      };
      put32(0, t.c_iflag);
      put32(4, t.c_oflag);
      put32(8, t.c_cflag);
      put32(12, t.c_lflag);
      memcpy(out + 16, t.c_cc, 20);
      put32(36, t.c_ispeed);
      put32(40, t.c_ospeed);
      if (!a2 || !in_window(a2, sizeof out) || !guest_ok(a2, sizeof out, GMEM_PROT_WRITE)) err = EFAULT;
      else if (!write_guest_mem(a2, out, sizeof out)) err = EFAULT;
      break;
    }
    if (cmd == GS_TIOCGETA_64) {
      struct termios t {};
      if (ioctl(fd, TIOCGETA, &t) != 0) {
        err = errno;
        break;
      }
      if (!a2 || !in_window(a2, sizeof t) || !guest_ok(a2, sizeof t, GMEM_PROT_WRITE)) err = EFAULT;
      else if (!write_guest_mem(a2, &t, sizeof t)) err = EFAULT;
      break;
    }
    const uint32_t len = (cmd >> 16) & 0x1fff;
    const bool in = cmd & 0x80000000u, out = cmd & 0x40000000u;
    uint8_t tmp[16] = {};
    if (len > sizeof tmp) die("ioctl argument too large");
    if (in) {
      if (!guest_ok(a2, len, GMEM_PROT_READ)) {
        err = EFAULT;
        break;
      }
      if (!read_guest_mem(a2, tmp, len)) {
        err = EFAULT;
        break;
      }
    }
    if (ioctl(fd, cmd, tmp) != 0) {
      err = errno;
    } else if (out) {
      if (!guest_ok(a2, len, GMEM_PROT_WRITE)) err = EFAULT;
      else if (!write_guest_mem(a2, tmp, len)) err = EFAULT;
    }
    break;
  }
  case kSysFcntl: {
    const int cmd = static_cast<int>(a1);
    err = guest_sys_fcntl_check(&g_sys, a0, cmd, a2, g_is32 ? "eip" : "rip", pc, &fd, &ret);
    if (!err && cmd == F_GETPATH) {
      char path[1024];
      if (fcntl(fd, F_GETPATH, path) != 0) {
        err = errno;
      } else if (!guest_ok(a2, strlen(path) + 1, GMEM_PROT_WRITE)) {
        err = EFAULT;
      } else {
        const size_t plen = strlen(path) + 1;
        if (!write_guest_mem(a2, path, plen)) err = EFAULT;
      }
    }
    break;
  }
  case kSysLseek: {
    if ((fd = host_fd(a0, 7)) < 0) {
      err = EBADF;
      break;
    }
    off_t r = lseek(fd, static_cast<off_t>(a1), static_cast<int>(a2));
    if (r < 0) err = errno; else ret = r;
    break;
  }
  case kSysMmap: {
    err = guest_sys_mmap(&g_sys, a0, a1, a2, a3, static_cast<int32_t>(a4), static_cast<int64_t>(a5), &ret);
    break;
  }
  case kSysMunmap: {
    err = guest_sys_munmap(&g_sys, a0, a1);
    break;
  }
  case kSysReadv: case kSysWritev: {
    const bool rd = nr == kSysReadv;
    if ((fd = host_fd(fdarg(a0), rd ? 1 : 6)) < 0) {
      err = EBADF;
      break;
    }
    const int32_t iovcnt = static_cast<int32_t>(a2);
    if (iovcnt <= 0 || iovcnt > IOV_MAX) {
      err = EINVAL;
      break;
    }
    const uint64_t elem_sz = g_is32 ? 8 : 16;
    const uint64_t arr_sz = static_cast<uint64_t>(iovcnt) * elem_sz;
    if (!a1 || !in_window(a1, arr_sz) || !guest_ok(a1, arr_sz, GMEM_PROT_READ)) {
      err = EFAULT;
      break;
    }
    std::vector<uint8_t> raw(arr_sz);
    if (!read_guest_mem(a1, raw.data(), arr_sz)) {
      err = EFAULT;
      break;
    }
    std::vector<struct iovec> iov(static_cast<size_t>(iovcnt));
    std::vector<std::pair<uint64_t, uint64_t>> ranges(static_cast<size_t>(iovcnt));
    const size_t limit = g_is32 ? static_cast<size_t>(INT32_MAX) : static_cast<size_t>(SSIZE_MAX);
    size_t total = 0;
    for (int32_t idx = 0; idx < iovcnt; ++idx) {
      uint64_t base = 0, len = 0;
      if (g_is32) {
        uint32_t w[2];
        memcpy(w, raw.data() + static_cast<size_t>(idx) * 8, sizeof w);
        base = w[0];
        len = w[1];
      } else {
        uint64_t w[2];
        memcpy(w, raw.data() + static_cast<size_t>(idx) * 16, sizeof w);
        base = w[0];
        len = w[1];
      }
      if (len > limit - total) {
        err = EINVAL;
        break;
      }
      total += static_cast<size_t>(len);
      ranges[static_cast<size_t>(idx)] = {base, len};
    }
    if (err) break;
    MultiGuestMemAccess mma;
    const unsigned prot = rd ? GMEM_PROT_WRITE : GMEM_PROT_READ;
    for (int32_t idx = 0; idx < iovcnt; ++idx) {
      const uint64_t base = ranges[static_cast<size_t>(idx)].first;
      const uint64_t len = ranges[static_cast<size_t>(idx)].second;
      if (len == 0) {
        iov[static_cast<size_t>(idx)] = {nullptr, 0};
        continue;
      }
      if (!base || !in_window(base, len) || !guest_ok(base, len, prot)) {
        err = EFAULT;
        break;
      }
      iov[static_cast<size_t>(idx)] = {guest_ptr(base, len), static_cast<size_t>(len)};
      if (!mma.add(base, len, prot)) {
        err = EFAULT;
        break;
      }
    }
    if (err) break;
    n = rd ? ::readv(fd, iov.data(), iovcnt) : ::writev(fd, iov.data(), iovcnt);
    if (n < 0) err = errno; else ret = static_cast<uint64_t>(n);
    break;
  }
  case kSysGetrusage: {
    const uint64_t rusize = g_is32 ? kRu32Size : sizeof(struct rusage);
    if (!a1 || !in_window(a1, rusize) || !guest_ok(a1, rusize, GMEM_PROT_WRITE)) {
      err = EFAULT;
      break;
    }
    struct rusage ru;
    if (getrusage(static_cast<int>(a0), &ru) != 0) {
      err = errno;
      break;
    }
    if (!g_is32) {
      if (!write_guest_mem(a1, &ru, sizeof ru)) err = EFAULT;
    } else {
      if (!put_timeval(a1, ru.ru_utime) || !put_timeval(a1 + 8, ru.ru_stime)) err = EFAULT;
      const int32_t fields[14] = {
          static_cast<int32_t>(ru.ru_maxrss),  static_cast<int32_t>(ru.ru_ixrss),
          static_cast<int32_t>(ru.ru_idrss),   static_cast<int32_t>(ru.ru_isrss),
          static_cast<int32_t>(ru.ru_minflt),  static_cast<int32_t>(ru.ru_majflt),
          static_cast<int32_t>(ru.ru_nswap),   static_cast<int32_t>(ru.ru_inblock),
          static_cast<int32_t>(ru.ru_oublock), static_cast<int32_t>(ru.ru_msgsnd),
          static_cast<int32_t>(ru.ru_msgrcv),  static_cast<int32_t>(ru.ru_nsignals),
          static_cast<int32_t>(ru.ru_nvcsw),   static_cast<int32_t>(ru.ru_nivcsw),
      };
      static_assert(sizeof fields == 56 && 16 + sizeof fields == kRu32Size, "i386 rusage tail size mismatch");
      if (!write_guest_mem(a1 + 16, fields, sizeof fields)) err = EFAULT;
    }
    break;
  }
  case kSysUtimes: case kSysFutimes: {
    char path[1024];
    if (nr == kSysFutimes) {
      if ((fd = host_fd(fdarg(a0), 0)) < 0 || guest_sys_shares_stdio(&g_sys, fdarg(a0))) {
        err = EBADF;
        break;
      }
    } else {
      if ((err = guest_sys_path(&g_sys, a0, path, sizeof path))) break;
      if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    }
    struct timeval tv[2];
    const struct timeval* tvp = nullptr;
    if (a1) {
      const uint64_t tvsz = g_is32 ? 8 : 16;
      if (!in_window(a1, 2 * tvsz) || !guest_ok(a1, 2 * tvsz, GMEM_PROT_READ) || !get_timeval(a1, &tv[0]) || !get_timeval(a1 + tvsz, &tv[1])) {
        err = EFAULT;
        break;
      }
      tvp = tv;
    }
    if ((nr == kSysFutimes ? futimes(fd, tvp) : utimes(path, tvp)) != 0) err = errno;
    break;
  }
  case kSysGetrlimit: {
    if (!a1 || !in_window(a1, sizeof(struct rlimit)) || !guest_ok(a1, sizeof(struct rlimit), GMEM_PROT_WRITE)) {
      err = EFAULT;
      break;
    }
    struct rlimit rl;
    if (getrlimit(static_cast<int>(a0), &rl) != 0) {
      err = errno;
      break;
    }
    if (!write_guest_mem(a1, &rl, sizeof rl)) err = EFAULT;
    break;
  }
  case kSysGetdirentries64: {
    if ((fd = host_fd(fdarg(a0), 0)) < 0 || guest_sys_shares_stdio(&g_sys, fdarg(a0))) {
      err = EBADF;
      break;
    }
    if (a2 == 0 || a2 > static_cast<uint64_t>(INT_MAX)) {
      err = EINVAL;
      break;
    }
    if (!a1 || !in_window(a1, a2) || !guest_ok(a1, a2, GMEM_PROT_WRITE) ||
        !a3 || !in_window(a3, sizeof(int64_t)) || !guest_ok(a3, sizeof(int64_t), GMEM_PROT_WRITE)) {
      err = EFAULT;
      break;
    }
    int64_t pos = 0;
    {
      GuestMemAccess ma(a1, a2, GMEM_PROT_WRITE);
      if (!ma.ok) {
        err = EFAULT;
        break;
      }
      n = __getdirentries64(fd, guest_ptr(a1, a2), static_cast<size_t>(a2), &pos);
    }
    if (n < 0) {
      err = errno;
    } else if (!write_guest_mem(a3, &pos, sizeof pos)) {
      err = EFAULT;
    } else {
      ret = static_cast<uint64_t>(n);
    }
    break;
  }
  case kSysSelect: {
    // only select(0, 0, 0, 0, &tv): the sleep libSystem's nanosleep is built on; tv is two longs of the guest's width
    if (a0 || a1 || a2 || a3 || !a4) die("unsupported guest select at %s 0x%llx (only a pure timeout)", g_is32 ? "eip" : "rip", (unsigned long long)pc);
    struct timeval tv;
    if (!get_timeval(a4, &tv)) {
      err = EFAULT;
      break;
    }
    if (select(0, nullptr, nullptr, nullptr, &tv) != 0) err = errno;
    break;
  }
  case kSysMprotect: {
    err = guest_sys_mprotect(&g_sys, a0, a1, a2);
    // The host page is 16 KiB: a 4 KiB guest subrange cannot be protected by the host.
    if (err && !g_macho)
      fprintf(stderr, "fex_host: host mprotect(guest 0x%llx, 0x%llx) failed: %s (host page is 0x%zx)\n",
              (unsigned long long)a0, (unsigned long long)a1, strerror(err), kHostPage);
    break;
  }
  default: die("unsupported guest syscall 0x%llx at %s 0x%llx", (unsigned long long)(g_is32 ? nr : (kBsdClass | nr)), g_is32 ? "eip" : "rip", (unsigned long long)pc);
  }
  return {err, ret, ret2};
}

// Flags: CF set on error, cleared otherwise (the Darwin convention of both guest widths).
void set_carry(bool on) {
  uint32_t fl = g_ctx->ReconstructCompactedEFLAGS(g_thread, false, nullptr, 0);
  g_ctx->SetFlagsFromCompactedEFLAGS(g_thread, on ? fl | 1u : fl & ~1u);
}

bool guest_ok_safe(uint64_t g, uint64_t len, unsigned access) {
  return in_window(g, len) && guest_ok(g, len, access);
}

bool port_has_send(mach_port_t p) {
  if (p == MACH_PORT_NULL) return false;
  mach_port_type_t ptype = 0;
  return mach_port_type(mach_task_self(), p, &ptype) == KERN_SUCCESS && (ptype & MACH_PORT_TYPE_SEND);
}

void sweep_kobject_ports() {
  if (g_host_port != MACH_PORT_NULL && !port_has_send(g_host_port)) g_host_port = MACH_PORT_NULL;
  g_clock_ports.erase(std::remove_if(g_clock_ports.begin(), g_clock_ports.end(),
                                     [](mach_port_t p) { return !port_has_send(p); }),
                      g_clock_ports.end());
  g_thread_ports.erase(std::remove_if(g_thread_ports.begin(), g_thread_ports.end(),
                                      [](mach_port_t p) { return !port_has_send(p); }),
                       g_thread_ports.end());
}

bool is_clock_port(mach_port_t p) {
  return p != MACH_PORT_NULL && std::find(g_clock_ports.begin(), g_clock_ports.end(), p) != g_clock_ports.end();
}

bool is_thread_port(mach_port_t p) {
  return p != MACH_PORT_NULL && std::find(g_thread_ports.begin(), g_thread_ports.end(), p) != g_thread_ports.end();
}

kern_return_t validate_mach_msg_buf(const uint8_t* buf, uint32_t size, bool is_rcv) {
  if (size < 24) return is_rcv ? MACH_RCV_TOO_LARGE : MACH_SEND_MSG_TOO_SMALL;
  mach_msg_header_t h;
  memcpy(&h, buf, sizeof h);
  if (is_rcv && (h.msgh_size < 24 || h.msgh_size > size)) return MACH_RCV_TOO_LARGE;
  const uint32_t eff_size = is_rcv ? h.msgh_size : size;
  if (h.msgh_bits & MACH_MSGH_BITS_COMPLEX) {
    if (eff_size < 28) return is_rcv ? MACH_RCV_INVALID_DATA : MACH_SEND_MSG_TOO_SMALL;
    uint32_t ndesc = 0;
    memcpy(&ndesc, buf + 24, 4);
    if (ndesc > kMachMaxDesc || ndesc > (eff_size - 28u) / 12u)
      return is_rcv ? MACH_RCV_INVALID_DATA : MACH_SEND_INVALID_DATA;
    for (uint32_t i = 0; i < ndesc; ++i) {
      const uint32_t off = 28u + i * 12u;
      if (buf[off + 11] != MACH_MSG_PORT_DESCRIPTOR)
        return is_rcv ? MACH_RCV_INVALID_TYPE : MACH_SEND_INVALID_TYPE;
    }
  }
  return KERN_SUCCESS;
}

// Post-receive copyout header layout; omitting the 8-byte mach_msg_trailer_t is intentional (minimal copy).
kern_return_t reply_mig_scalar(uint32_t msg_addr, const mach_msg_header_t& req, int32_t rcode,
                               const void* extra, size_t extra_len) {
  uint8_t rep[48] = {};
  mach_msg_header_t rh = {};
  rh.msgh_bits = MACH_MSGH_BITS(0, MACH_MSG_TYPE_PORT_SEND_ONCE);
  rh.msgh_size = static_cast<mach_msg_size_t>(36 + extra_len);
  rh.msgh_remote_port = MACH_PORT_NULL;
  rh.msgh_local_port = req.msgh_local_port;
  const uint32_t reply_id_u = static_cast<uint32_t>(req.msgh_id) + 100u;
  memcpy(&rh.msgh_id, &reply_id_u, 4);
  memcpy(rep, &rh, sizeof rh);
  rep[24 + offsetof(NDR_record_t, int_rep)] = 1; // LE int_rep
  memcpy(rep + 32, &rcode, 4);
  if (extra && extra_len) memcpy(rep + 36, extra, extra_len);
  return write_guest_mem(msg_addr, rep, rh.msgh_size) ? KERN_SUCCESS : MACH_RCV_INVALID_DATA;
}

kern_return_t reply_mig_port(uint32_t msg_addr, const mach_msg_header_t& req, mach_port_t port) {
  uint8_t rep[40] = {};
  mach_msg_header_t rh = {};
  rh.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(0, MACH_MSG_TYPE_PORT_SEND_ONCE);
  rh.msgh_size = 40;
  rh.msgh_remote_port = MACH_PORT_NULL;
  rh.msgh_local_port = req.msgh_local_port;
  const uint32_t reply_id_u = static_cast<uint32_t>(req.msgh_id) + 100u;
  memcpy(&rh.msgh_id, &reply_id_u, 4);
  memcpy(rep, &rh, sizeof rh);
  const uint32_t ndesc = 1;
  memcpy(rep + 24, &ndesc, 4);
  mach_msg_port_descriptor_t d = {};
  d.name = port;
  d.disposition = MACH_MSG_TYPE_PORT_SEND;
  d.type = MACH_MSG_PORT_DESCRIPTOR;
  memcpy(rep + 28, &d, sizeof d);
  return write_guest_mem(msg_addr, rep, sizeof rep) ? KERN_SUCCESS : MACH_RCV_INVALID_DATA;
}

// The guest never saw the right this reply carries if the reply fails: drop it again.
kern_return_t reply_mig_new_port(uint32_t msg_addr, const mach_msg_header_t& req, mach_port_t port) {
  const kern_return_t kr = reply_mig_port(msg_addr, req, port);
  if (kr != KERN_SUCCESS) {
    mach_port_deallocate(mach_task_self(), port);
    sweep_kobject_ports();
  }
  return kr;
}

// Intercepts kobject MIG calls to task_self, host_self, thread_self, and clock_serv_t so host 7-arg mach_msg() never hits EXC_GUARD on macOS 26.1.
kern_return_t handle_task_mig32(uint32_t msg_addr, uint32_t option, uint32_t send_size, uint32_t rcv_size,
                                uint32_t rcv_name, const uint8_t* hbuf) {
  mach_msg_header_t h;
  memcpy(&h, hbuf, sizeof h);
  const bool can_reply = (option & MACH_RCV_MSG) && h.msgh_local_port != MACH_PORT_NULL && rcv_name == h.msgh_local_port;
  if (h.msgh_id == kMigTaskGetSpecialPort) {
    if ((h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || send_size != 36 || !can_reply || rcv_size < 40 ||
        hbuf[24 + offsetof(NDR_record_t, int_rep)] != 1)
      return KERN_INVALID_ARGUMENT;
    int32_t which = 0;
    memcpy(&which, hbuf + 32, 4);
    // Whitelist only TASK_HOST_PORT; never expose live host bootstrap/read/access ports.
    if (which != TASK_HOST_PORT)
      return reply_mig_scalar(msg_addr, h, KERN_INVALID_ARGUMENT, nullptr, 0);
    sweep_kobject_ports();
    const mach_port_t hp = mach_host_self();
    g_host_port = hp;
    return reply_mig_new_port(msg_addr, h, hp);
  }
  if (h.msgh_id == kMigSemCreate) {
    if ((h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || send_size != 40 || !can_reply || rcv_size < 40 ||
        hbuf[24 + offsetof(NDR_record_t, int_rep)] != 1)
      return KERN_INVALID_ARGUMENT;
    sweep_kobject_ports();
    int32_t policy = 0, value = 0;
    memcpy(&policy, hbuf + 32, 4);
    memcpy(&value, hbuf + 36, 4);
    semaphore_t sem = MACH_PORT_NULL;
    kern_return_t kr = semaphore_create(mach_task_self(), &sem, policy, value);
    if (kr != KERN_SUCCESS) return reply_mig_scalar(msg_addr, h, kr, nullptr, 0);
    const kern_return_t rr = reply_mig_port(msg_addr, h, sem);
    if (rr != KERN_SUCCESS) semaphore_destroy(mach_task_self(), sem);
    return rr;
  }
  if (h.msgh_id == kMigSemDestroy) {
    if (!(h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || send_size != 40 || !can_reply || rcv_size < 36)
      return KERN_INVALID_ARGUMENT;
    uint32_t ndesc = 0;
    memcpy(&ndesc, hbuf + 24, 4);
    if (ndesc != 1) return KERN_INVALID_ARGUMENT;
    mach_msg_port_descriptor_t d;
    memcpy(&d, hbuf + 28, sizeof d);
    if (d.disposition != MACH_MSG_TYPE_COPY_SEND && d.disposition != MACH_MSG_TYPE_MOVE_SEND)
      return KERN_INVALID_ARGUMENT;
    if (d.disposition == MACH_MSG_TYPE_COPY_SEND && d.name != MACH_PORT_NULL) {
      // Host semaphore_destroy() consumes one send right even on failure; retain +1 so COPY_SEND keeps the caller's right.
      kern_return_t mr = mach_port_mod_refs(mach_task_self(), d.name, MACH_PORT_RIGHT_SEND, 1);
      if (mr != KERN_SUCCESS)
        return reply_mig_scalar(msg_addr, h, mr == KERN_INVALID_RIGHT ? MACH_SEND_INVALID_RIGHT : mr, nullptr, 0);
    }
    kern_return_t kr = semaphore_destroy(mach_task_self(), d.name);
    sweep_kobject_ports();
    return reply_mig_scalar(msg_addr, h, kr, nullptr, 0);
  }
  if (can_reply && rcv_size >= 36) return reply_mig_scalar(msg_addr, h, kMigErrBadId, nullptr, 0);
  return KERN_NOT_SUPPORTED;
}

kern_return_t handle_host_mig32(uint32_t msg_addr, uint32_t option, uint32_t send_size, uint32_t rcv_size,
                                uint32_t rcv_name, const uint8_t* hbuf) {
  mach_msg_header_t h;
  memcpy(&h, hbuf, sizeof h);
  const bool can_reply = (option & MACH_RCV_MSG) && h.msgh_local_port != MACH_PORT_NULL && rcv_name == h.msgh_local_port;
  if (h.msgh_id == kMigHostGetClockService) {
    if ((h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || send_size != 36 || !can_reply || rcv_size < 40 ||
        hbuf[24 + offsetof(NDR_record_t, int_rep)] != 1)
      return KERN_INVALID_ARGUMENT;
    sweep_kobject_ports();
    clock_id_t cid = 0;
    memcpy(&cid, hbuf + 32, 4);
    clock_serv_t cs = MACH_PORT_NULL;
    kern_return_t kr = host_get_clock_service(g_host_port, cid, &cs);
    if (kr == KERN_SUCCESS && !is_clock_port(cs)) g_clock_ports.push_back(cs);
    return kr == KERN_SUCCESS ? reply_mig_new_port(msg_addr, h, cs) : reply_mig_scalar(msg_addr, h, kr, nullptr, 0);
  }
  if (can_reply && rcv_size >= 36) return reply_mig_scalar(msg_addr, h, kMigErrBadId, nullptr, 0);
  return KERN_NOT_SUPPORTED;
}

kern_return_t handle_thread_mig32(uint32_t msg_addr, uint32_t option, uint32_t rcv_size,
                                  uint32_t rcv_name, const uint8_t* hbuf) {
  mach_msg_header_t h;
  memcpy(&h, hbuf, sizeof h);
  const bool can_reply = (option & MACH_RCV_MSG) && h.msgh_local_port != MACH_PORT_NULL && rcv_name == h.msgh_local_port;
  if (can_reply && rcv_size >= 36) return reply_mig_scalar(msg_addr, h, kMigErrBadId, nullptr, 0);
  return KERN_NOT_SUPPORTED;
}

kern_return_t handle_clock_mig32(uint32_t msg_addr, uint32_t option, uint32_t send_size, uint32_t rcv_size,
                                 uint32_t rcv_name, const uint8_t* hbuf) {
  mach_msg_header_t h;
  memcpy(&h, hbuf, sizeof h);
  const bool can_reply = (option & MACH_RCV_MSG) && h.msgh_local_port != MACH_PORT_NULL && rcv_name == h.msgh_local_port;
  if (h.msgh_id == kMigClockGetTime) {
    if ((h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || send_size != 24 || !can_reply || rcv_size < 44)
      return KERN_INVALID_ARGUMENT;
    mach_timespec_t mts = {};
    kern_return_t kr = clock_get_time(h.msgh_remote_port, &mts);
    return kr == KERN_SUCCESS ? reply_mig_scalar(msg_addr, h, kr, &mts, sizeof mts)
                              : reply_mig_scalar(msg_addr, h, kr, nullptr, 0);
  }
  if (can_reply && rcv_size >= 36) return reply_mig_scalar(msg_addr, h, kMigErrBadId, nullptr, 0);
  return KERN_NOT_SUPPORTED;
}

kern_return_t handle_vm_allocate32(const uint32_t* args) {
  if (!g_macho) return KERN_NOT_SUPPORTED;
  if (args[0] != mach_task_self()) return KERN_INVALID_TASK;
  if ((args[3] & ~1u) != 0) return KERN_INVALID_ARGUMENT;
  const unsigned need = (args[3] & 1u) ? GMEM_PROT_WRITE : (GMEM_PROT_READ | GMEM_PROT_WRITE);
  if (!guest_ok_safe(args[1], 4, need)) return KERN_INVALID_ADDRESS;
  if (args[2] == 0) return KERN_SUCCESS;
  const uint64_t rlen = (static_cast<uint64_t>(args[2]) + GMEM_PAGE - 1) & ~static_cast<uint64_t>(GMEM_PAGE - 1);
  uint64_t at = 0;
  uint32_t req = 0;
  if (!(args[3] & 1u)) {
    if (!read_guest_mem(args[1], &req, 4)) return KERN_MEMORY_ERROR;
    if (req < kGuestMinFixedAddr || (req & (GMEM_PAGE - 1))) return KERN_INVALID_ADDRESS;
    if (!in_window(req, rlen)) return KERN_NO_SPACE;
  }
  const int e = guest_sys_vm_alloc(&g_sys, (args[3] & 1u) != 0, req, rlen, 0, &at);
  if (e) return e == ENOMEM || e == EEXIST ? KERN_NO_SPACE : e == EINVAL ? KERN_INVALID_ADDRESS : KERN_FAILURE;
  const uint32_t out = static_cast<uint32_t>(at);
  // QUIRK: the macOS trap gives 0xa for an unwritable result word, as here; it keeps the mapping, we do not. Evidence:
  // black-box, macOS 26.1 (tier 2). Test: mt_run.sh closed_rcv.
  if (!write_guest_mem(args[1], &out, 4)) {
    (void)guest_sys_vm_free(&g_sys, at, rlen); // unmaps, runs the hook and gives the range back
    return KERN_MEMORY_ERROR;
  }
  return KERN_SUCCESS;
}

kern_return_t handle_vm_deallocate32(const uint32_t* args) {
  if (!g_macho) return KERN_NOT_SUPPORTED;
  if (args[0] != mach_task_self()) return KERN_INVALID_TASK;
  if (args[2] == 0) return KERN_SUCCESS;
  const uint64_t rlen = (static_cast<uint64_t>(args[2]) + GMEM_PAGE - 1) & ~static_cast<uint64_t>(GMEM_PAGE - 1);
  if ((args[1] & (GMEM_PAGE - 1)) || !in_window(args[1], rlen)) return KERN_INVALID_ADDRESS;
  const int e = guest_sys_vm_free(&g_sys, args[1], rlen); // runs the invalidate hook itself
  return e == EIO ? KERN_FAILURE : e ? KERN_INVALID_ADDRESS : KERN_SUCCESS;
}

kern_return_t handle_mach_msg32(const uint32_t* args) {
  const uint32_t msg_addr = args[0], option = args[1], send_size = args[2];
  const uint32_t rcv_size = args[3], rcv_name = args[4], timeout = args[5], notify = args[6];
  if ((option & ~kMachOptAllowed) != 0) return KERN_INVALID_ARGUMENT;
  if (notify != MACH_PORT_NULL) return MACH_SEND_INVALID_NOTIFY;
  const uint32_t eff_send = (option & MACH_SEND_MSG) ? send_size : 0;
  const uint32_t eff_rcv = (option & MACH_RCV_MSG) ? rcv_size : 0;
  if (option & MACH_SEND_MSG) {
    if (eff_send < 24) return MACH_SEND_MSG_TOO_SMALL;
    if (eff_send > kMachMsgMax) return MACH_SEND_TOO_LARGE;
    if (!guest_ok_safe(msg_addr, eff_send, GMEM_PROT_READ)) return MACH_SEND_INVALID_DATA;
  }
  if (option & MACH_RCV_MSG) {
    if (eff_rcv < 24 || eff_rcv > kMachMsgMax) return MACH_RCV_INVALID_DATA;
    if (!guest_ok_safe(msg_addr, eff_rcv, GMEM_PROT_WRITE)) return MACH_RCV_INVALID_DATA;
  }
  alignas(8) uint8_t hbuf[kMachMsgMax] = {};
  if (option & MACH_SEND_MSG) {
    // QUIRK: 0x10000002 for a send buffer that cannot be read (black-box, macOS 26.1, tier 2). No test.
    if (!read_guest_mem(msg_addr, hbuf, eff_send)) return MACH_SEND_INVALID_DATA;
    const kern_return_t vkr = validate_mach_msg_buf(hbuf, eff_send, false);
    if (vkr != KERN_SUCCESS) return vkr;
    mach_msg_header_t h;
    memcpy(&h, hbuf, sizeof h);
    h.msgh_size = eff_send;
    memcpy(hbuf, &h, sizeof h);
    if (h.msgh_remote_port == mach_task_self())
      return handle_task_mig32(msg_addr, option, eff_send, eff_rcv, rcv_name, hbuf);
    if (g_host_port != MACH_PORT_NULL && h.msgh_remote_port == g_host_port)
      return handle_host_mig32(msg_addr, option, eff_send, eff_rcv, rcv_name, hbuf);
    if (is_thread_port(h.msgh_remote_port))
      return handle_thread_mig32(msg_addr, option, eff_rcv, rcv_name, hbuf);
    if (is_clock_port(h.msgh_remote_port))
      return handle_clock_mig32(msg_addr, option, eff_send, eff_rcv, rcv_name, hbuf);
  }
  const kern_return_t kr = mach_msg(reinterpret_cast<mach_msg_header_t*>(hbuf), static_cast<mach_msg_option_t>(option),
                                    eff_send, eff_rcv, rcv_name, timeout, MACH_PORT_NULL);
  if ((option & MACH_RCV_MSG) && kr == KERN_SUCCESS) {
    const kern_return_t vkr = validate_mach_msg_buf(hbuf, eff_rcv, true);
    if (vkr != KERN_SUCCESS) {
      mach_msg_destroy(reinterpret_cast<mach_msg_header_t*>(hbuf));
      sweep_kobject_ports();
      return vkr;
    }
    mach_msg_header_t h;
    memcpy(&h, hbuf, sizeof h);
    // Omitting the 8-byte mach_msg_trailer_t on receive is intentional (minimal copy).
    // QUIRK: 0x10004008, and the message is gone (black-box, macOS 26.1, tier 2). Test: mt_run.sh closed_rcv.
    if (!write_guest_mem(msg_addr, hbuf, h.msgh_size)) { // the guest cannot learn the names, so give the rights back
      mach_msg_destroy(reinterpret_cast<mach_msg_header_t*>(hbuf));
      sweep_kobject_ports();
      return MACH_RCV_INVALID_DATA;
    }
  }
  if (option & MACH_SEND_MSG) sweep_kobject_ports();
  return kr;
}

uint64_t handle_mach_trap32(int32_t trap_no, const uint32_t* args, uint64_t pc) {
  switch (trap_no) {
  case kTrapMachAbsTime:
    return mach_absolute_time();
  case kTrapVmAllocate:
    return static_cast<uint32_t>(handle_vm_allocate32(args));
  case kTrapVmDeallocate:
    return static_cast<uint32_t>(handle_vm_deallocate32(args));
  case kTrapPortAllocate: {
    if (!guest_ok_safe(args[2], 4, GMEM_PROT_WRITE)) return static_cast<uint32_t>(KERN_INVALID_ADDRESS);
    sweep_kobject_ports();
    mach_port_t name = MACH_PORT_NULL;
    const kern_return_t kr = mach_port_allocate(args[0], args[1], &name);
    if (kr == KERN_SUCCESS) {
      const uint32_t v = static_cast<uint32_t>(name);
      // QUIRK: 0xa, as for vm_allocate (black-box, macOS 26.1, tier 2). Test: mt_run.sh closed_rcv.
      if (!write_guest_mem(args[2], &v, 4)) {
        mach_port_mod_refs(args[0], name, args[1], -1);
        return static_cast<uint32_t>(KERN_MEMORY_ERROR);
      }
    }
    return static_cast<uint32_t>(kr);
  }
  case kTrapPortDeallocate: {
    const kern_return_t kr = mach_port_deallocate(args[0], args[1]);
    if (kr == KERN_SUCCESS && args[0] == mach_task_self()) sweep_kobject_ports();
    return static_cast<uint32_t>(kr);
  }
  case kTrapPortModRefs: {
    const kern_return_t kr = mach_port_mod_refs(args[0], args[1], args[2], static_cast<mach_port_delta_t>(args[3]));
    if (kr == KERN_SUCCESS && args[0] == mach_task_self() && args[2] == MACH_PORT_RIGHT_SEND)
      sweep_kobject_ports();
    return static_cast<uint32_t>(kr);
  }
  case kTrapPortInsertRight:
    return static_cast<uint32_t>(mach_port_insert_right(args[0], args[1], args[2], args[3]));
  case kTrapReplyPort:
    sweep_kobject_ports();
    return static_cast<uint32_t>(mach_reply_port());
  case kTrapThreadSelf: {
    sweep_kobject_ports();
    const mach_port_t tp = mach_thread_self();
    if (!is_thread_port(tp)) g_thread_ports.push_back(tp);
    return static_cast<uint32_t>(tp);
  }
  case kTrapTaskSelf:
    return static_cast<uint32_t>(mach_task_self());
  case kTrapHostSelf: {
    sweep_kobject_ports();
    const mach_port_t hp = mach_host_self();
    g_host_port = hp;
    return static_cast<uint32_t>(hp);
  }
  case kTrapMachMsg:
    return static_cast<uint32_t>(handle_mach_msg32(args));
  case kTrapSemSignal:
    return static_cast<uint32_t>(semaphore_signal(args[0]));
  case kTrapSemSignalAll:
    return static_cast<uint32_t>(semaphore_signal_all(args[0]));
  case kTrapSemWait:
    return static_cast<uint32_t>(semaphore_wait(args[0]));
  case kTrapSemTimedWait: {
    const mach_timespec_t to = {args[1], static_cast<clock_res_t>(args[2])};
    return static_cast<uint32_t>(semaphore_timedwait(args[0], to));
  }
  case kTrapSwtchPri32:
    sched_yield();
    return 0;
  case kTrapTimebaseInfo: {
    if (!guest_ok_safe(args[0], 8, GMEM_PROT_WRITE)) return static_cast<uint32_t>(KERN_INVALID_ADDRESS);
    mach_timebase_info_data_t tb = {};
    const kern_return_t kr = mach_timebase_info(&tb);
    // QUIRK: the macOS trap returns 0 when the copy fails (black-box, macOS 26.1, tier 2). No test.
    if (kr == KERN_SUCCESS) write_guest_mem(args[0], &tb, sizeof tb);
    return static_cast<uint32_t>(kr);
  }
  default:
    die("unsupported guest mach trap %d at eip 0x%llx", trap_no, (unsigned long long)pc);
  }
}

class Syscalls final : public FEXCore::HLE::SyscallHandler {
public:
  // i386 Darwin `int 0x80` (args from esp+4, return to eip+2) or `sysenter` (args from ecx+4, return to edx with
  // esp=ecx). Prefixed forms fail closed via the opcode check. eax = BSD number, 64-bit args as two dwords (low first),
  // result in eax (edx = high half), error = CF plus errno.
  void HandleSyscall32(FEXCore::Core::CpuStateFrame* Frame) {
    auto& s = Frame->State;
    uint16_t op = 0;
    if (!fetch16(static_cast<uint32_t>(s.rip), &op))
      die("cannot read 32-bit syscall opcode at eip 0x%llx", (unsigned long long)s.rip);
    bool is_sysenter = false;
    bool is_mach_trap = false;
    if (op == 0x340F) is_sysenter = true;
    else if (op == 0x81CD) is_mach_trap = true;
    else if (op != 0x80CD) die("unexpected 32-bit syscall opcode 0x%04x at eip 0x%llx", op, (unsigned long long)s.rip);
    const uint32_t nr = static_cast<uint32_t>(s.gregs[FEXCore::X86State::REG_RAX]);
    const uint64_t esp = static_cast<uint32_t>(s.gregs[is_sysenter ? FEXCore::X86State::REG_RCX : FEXCore::X86State::REG_RSP]);
    // Save edx before a 64-bit return (lseek, pipe) overwrites REG_RDX.
    const uint32_t ret_eip = is_sysenter ? static_cast<uint32_t>(s.gregs[FEXCore::X86State::REG_RDX]) : 0;
    ++g_syscalls;
    if (is_mach_trap) {
      const int32_t trap_no = static_cast<int32_t>(nr);
      unsigned nwords;
      switch (trap_no) {
      case kTrapMachAbsTime: case kTrapReplyPort: case kTrapThreadSelf: case kTrapTaskSelf: case kTrapHostSelf:
        nwords = 0;
        break;
      case kTrapSemSignal: case kTrapSemSignalAll: case kTrapSemWait: case kTrapSwtchPri32: case kTrapTimebaseInfo:
        nwords = 1;
        break;
      case kTrapPortDeallocate:
        nwords = 2;
        break;
      case kTrapVmDeallocate: case kTrapPortAllocate: case kTrapSemTimedWait:
        nwords = 3;
        break;
      case kTrapVmAllocate: case kTrapPortModRefs: case kTrapPortInsertRight:
        nwords = 4;
        break;
      case kTrapMachMsg:
        nwords = 7;
        break;
      default:
        die("unsupported guest mach trap %d at eip 0x%llx", trap_no, (unsigned long long)s.rip);
      }
      uint32_t w[7] = {};
      uint64_t ret = static_cast<uint32_t>(KERN_INVALID_ADDRESS);
      bool ok = true;
      for (unsigned i = 0; i < nwords && ok; ++i) {
        if (!fetch32(esp + 4 + 4 * i, &w[i])) ok = false;
      }
      if (ok) {
        ret = handle_mach_trap32(trap_no, w, s.rip);
      } else if (trap_no == kTrapMachMsg) {
        ret = static_cast<uint32_t>(MACH_SEND_INVALID_DATA);
      }
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(ret);
      if (trap_no == kTrapMachAbsTime) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);
      s.rip += 2; // step over the 2-byte `int 0x81`
      return;
    }
    // stack words per call; a number outside this table is refused before any argument is read
    unsigned nwords;
    switch (nr) {
    case kSysExit: case kSysClose: case kSysUnlink: case kSysChdir: case kSysDup: case kSysUmask: case kSysRmdir: nwords = 1; break;
    case kSysGetpid: case kSysGetuid: case kSysGeteuid: case kSysGetgid: case kSysGetegid: case kSysGetppid: case kSysPipe:
    case kSysIssetugid:
      nwords = 0;
      break;
    case kSysMunmap: case kSysAccess: case kSysDup2: case kSysStat: case kSysFstat: case kSysLstat:
    case kSysGetrusage: case kSysUtimes: case kSysFutimes: case kSysGetrlimit:
    case kSysRename: case kSysMkdir: case kSysGetentropy:
      nwords = 2;
      break;
    case kSysRead: case kSysWrite: case kSysOpen: case kSysMprotect: case kSysKill: case kSysIoctl: case kSysFcntl: case kSysGettimeofday:
    case kSysReadv: case kSysWritev: case kSysReadlink: case kSysFtruncate:
      nwords = 3;
      break;
    case kSysLseek: case kSysOpenat: case kSysGetdirentries64: nwords = 4; break;
    case kSysSelect: case kSysPread: case kSysPwrite: nwords = 5; break;
    case kSysMmap: nwords = 7; break;
    default: die("unsupported guest syscall 0x%x at eip 0x%llx", nr, (unsigned long long)s.rip);
    }
    uint32_t w[7] = {};
    int err = 0;
    for (unsigned i = 0; i < nwords && !err; ++i) {
      if (!fetch32(esp + 4 + 4 * i, &w[i])) err = EFAULT;
    }
    uint64_t ret = 0, ret2 = 0;
    if (!err) {
      uint64_t a[6] = {w[0], w[1], w[2], w[3], w[4], w[5]};
      if (nr == kSysLseek) { // fd, offset (two words), whence
        a[1] = static_cast<uint64_t>(w[1]) | static_cast<uint64_t>(w[2]) << 32;
        a[2] = w[3];
      } else if (nr == kSysFtruncate) { // fd, length (two words)
        a[1] = static_cast<uint64_t>(w[1]) | static_cast<uint64_t>(w[2]) << 32;
      } else if (nr == kSysPread || nr == kSysPwrite) { // fd, buf, nbyte, offset (two words)
        a[3] = static_cast<uint64_t>(w[3]) | static_cast<uint64_t>(w[4]) << 32;
      } else if (nr == kSysMmap) { // addr, len, prot, flags, fd, offset (two words)
        a[4] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(w[4])));
        a[5] = static_cast<uint64_t>(w[5]) | static_cast<uint64_t>(w[6]) << 32;
      }
      const SysResult r = bsd_call(nr, a, s.rip);
      err = r.err;
      ret = r.ret;
      ret2 = r.ret2;
    }
    set_carry(err != 0);
    if (err) {
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(err);
    } else {
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(ret);
      if (nr == kSysLseek) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);
      if (nr == kSysPipe) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret2);
    }
    if (is_sysenter) {
      s.rip = ret_eip;
      s.gregs[FEXCore::X86State::REG_RSP] = esp;
    } else {
      s.rip += 2; // step over the 2-byte `int 0x80`
    }
  }

  void HandleSyscall(FEXCore::Core::CpuStateFrame* Frame) override {
#ifdef FEX_SANDBOX_CANARY_TEST
    const uint64_t rax = Frame->State.gregs[FEXCore::X86State::REG_RAX];
    if (!g_is32 && rax == (kBsdClass | kSysExit))
      fprintf(stderr, "fex_host: guest thread slot 8 = 0x%llx\n", (unsigned long long)reinterpret_cast<const uint64_t*>(ha_cpu_thread_id())[8]);
#endif
    // At entry and on return: the host may have slept since the guest last called, or inside the call.
    struct Times {
      Times() { refresh_times(); }
      ~Times() { refresh_times(); }
    } times;
    if (g_is32) return HandleSyscall32(Frame);
    auto& s = Frame->State;
    const uint64_t nr = s.gregs[FEXCore::X86State::REG_RAX];
    const uint64_t a[6] = {s.gregs[FEXCore::X86State::REG_RDI], s.gregs[FEXCore::X86State::REG_RSI], s.gregs[FEXCore::X86State::REG_RDX],
                           s.gregs[FEXCore::X86State::REG_R10], s.gregs[FEXCore::X86State::REG_R8], s.gregs[FEXCore::X86State::REG_R9]};
    ++g_syscalls;
    if ((nr >> 24) != 2 && nr != kTrapSwtchPri) die("unsupported guest syscall 0x%llx at rip 0x%llx", (unsigned long long)nr, (unsigned long long)s.rip);
    const SysResult r = bsd_call(nr == kTrapSwtchPri ? nr : nr & 0xffffff, a, s.rip);
    set_carry(r.err != 0);
    s.gregs[FEXCore::X86State::REG_RAX] = r.err ? static_cast<uint64_t>(r.err) : r.ret;
    if (!r.err && nr == (kBsdClass | kSysPipe)) s.gregs[FEXCore::X86State::REG_RDX] = r.ret2;
    s.rip += 2; // step over the 2-byte `syscall`, the HLE contract Darling's adapter follows
  }

  // One mapped page at a time: the decoder must not read an unmapped or PROT_NONE page through the host pointer (it
  // would take a SIGBUS), so a branch whose target is not mapped yet ends the block instead. The guest changes this
  // only through calls that invalidate (every map, unmap and mprotect), and the invalidation resets the decoder's cache:
  // without it a block cached as not executable would keep faulting after code is mapped there. Takes no win_lock: FEX
  // calls it while compiling.
  FEXCore::HLE::ExecutableRangeInfo QueryGuestExecutableRange(FEXCore::Core::InternalThreadState*, uint64_t Address) override {
    if (!g_macho) return {0, g_win_size, true};
    const uint64_t page = Address & ~(GMEM_PAGE - 1);
    if (!in_window(page, GMEM_PAGE)) return {page, 0, true};
    const long q = gmem_query(reinterpret_cast<uint64_t>(g_win) + page);
    return {page, q > 0 ? GMEM_PAGE : 0, true}; // gmem never passes X: any readable page runs
  }
  // Pages the guest can write get their instructions checked before they run: a store, a read() or a host write
  // changes them with no map or protect call to hook. FEX calls InvalidateGuestCodeRange from running JIT code
  // (no code-invalidation lock held there), from MonoBackpatcherWrite after it released the mutex, and from
  // RemoveCustomIREntrypoint (unused here) holding only the custom-IR mutex; none holds the mutex fex_invalidate takes.
  void InvalidateGuestCodeRange(FEXCore::Core::InternalThreadState*, uint64_t Start, uint64_t Length) override { fex_invalidate(Start, Length); }
  bool NeedsCodeValidation(uint64_t Start, uint64_t Length) override {
    if (!g_macho) return false;
    for (uint64_t p = Start & ~(GMEM_PAGE - 1); p < Start + Length; p += GMEM_PAGE) {
      const long q = in_window(p, 1) ? gmem_query(reinterpret_cast<uint64_t>(g_win) + p) : 0;
      if (q > 0 && (q & GMEM_PROT_WRITE)) return true;
    }
    return false;
  }
  bool CanReadGuestCode(uint64_t Start, uint64_t Length) override {
    if (!g_macho) return true;
    if (!Length) return in_window(Start, 0);
    if (!in_window(Start, Length)) return false;
    const uint64_t base = reinterpret_cast<uint64_t>(g_win);
    if (gmem_check(base + Start, Length, GMEM_PROT_READ) != 0) return false;
    for (uint64_t p = Start & ~(kHostPage - 1), end = (Start + Length - 1) & ~(kHostPage - 1); p <= end; p += kHostPage) {
      unsigned u = 0, inter = 0;
      if (gmem_host_prot(base + p, &u, &inter) != 0 || !(inter & GMEM_PROT_READ)) return false;
    }
    return true;
  }
  bool GuardedCodeViews(uint64_t GuestHostPage, const uint8_t* Views[4]) override {
    static uint8_t guard_copy[kHostPage];
    if (!g_macho || (GuestHostPage & (kHostPage - 1)) || !in_window(GuestHostPage, kHostPage)) return false;
    const uint64_t hp = reinterpret_cast<uint64_t>(g_win) + GuestHostPage;
    unsigned u = 0, inter = 0;
    if (gmem_host_prot(hp, &u, &inter) != 0 || u == inter || (inter & GMEM_PROT_READ)) return false;
    if (gmem_host_sync(hp, kHostPage, 1) != 0) return false;
    for (unsigned k = 0; k < 4; ++k) {
      const uint64_t p = hp + k * GMEM_PAGE;
      const long q = gmem_query(p);
      if (q > 0 && (q & GMEM_PROT_READ)) {
        memcpy(guard_copy + k * GMEM_PAGE, reinterpret_cast<const void*>(p), GMEM_PAGE);
        Views[k] = guard_copy + k * GMEM_PAGE;
      } else {
        Views[k] = nullptr;
      }
    }
    (void)gmem_host_sync(hp, kHostPage, 0);
    return true;
  }
  std::optional<FEXCore::ExecutableFileSectionInfo> LookupExecutableFileSection(FEXCore::Core::InternalThreadState*, uint64_t) override {
    return std::nullopt;
  }
  void PostCompile() override { ++g_blocks; }
};

// Called by the dispatcher (on the host stack, guest registers spilled) for a synchronous guest fault such as #UD.
void sync_fault(void*, FEXCore::Core::CpuStateFrame* f) {
  const auto& d = f->SynchronousFaultData;
  die("guest exception: trap %u signal %u si_code %u at guest rip 0x%llx (translated_blocks=%llu)", d.TrapNo, d.Signal,
      d.si_code, (unsigned long long)f->State.rip, (unsigned long long)g_blocks);
}

// Async-signal-safe output: raw write(2) of a string and of a hex number.
void put(const char* m) { (void)!write(2, m, strlen(m)); }
void puthex(uint64_t v) {
  char b[19] = "0x";
  int n = 2, started = 0;
  for (int sh = 60; sh >= 0; sh -= 4) {
    unsigned d = (v >> sh) & 0xf;
    if (d || started || sh == 0) b[n++] = "0123456789abcdef"[d], started = 1;
  }
  (void)!write(2, b, static_cast<size_t>(n));
}

bool is_mixed_page(uint64_t addr) {
  unsigned u = 0, inter = 0;
  return gmem_host_prot(addr, &u, &inter) == 0 && u != inter;
}

// The fault last retried, per thread. A second one with no gmem change between would repeat forever: a shared file
// mapping truncated under its pages faults like a protection fault.
struct Retry {
  uint64_t pc, addr, changes;
};
pthread_key_t g_retry_key;

// The next page counts too where an access can reach into it. Read before the checks: a change still in progress is then
// one the checks wait for, so an unchanged count means the protection they saw is the one the retry ran under.
uint64_t changes_near(uint64_t addr) {
  const bool spill = (addr & (kHostPage - 1)) >= kHostPage - 32;
  return gmem_changes(addr) + (spill ? gmem_changes(addr + kHostPage) : 0);
}

bool retry_once(uint64_t pc, uint64_t addr, uint64_t changes) {
  auto* r = static_cast<Retry*>(pthread_getspecific(g_retry_key));
  if (!r) return false;
  const Retry now {pc, addr, changes};
  if (r->pc == now.pc && r->addr == now.addr && r->changes == now.changes) return false;
  *r = now;
  return true;
}

// An atomic or ordered access across 16 bytes: FEX does it under its split-lock mutex, with the pages held raised.
bool misaligned_access(void* uc, uint64_t pc, uint64_t addr) {
  unsigned sz = 0, access = 0;
  const uint32_t insn = __atomic_load_n(reinterpret_cast<const uint32_t*>(pc), __ATOMIC_ACQUIRE);
  const bool span = g_macho && fex_mem_emu::misaligned_span(insn, &sz, &access);
  if (span && gmem_pin(addr, sz, access) != 0) return false;
  // No size to check the 4K permissions with, unless another thread patched the word first: FEX then only says so.
  if (g_macho && !span && !fex_mem_emu::plain_after_backpatch(insn) && is_mixed_page(addr)) return false;
  const auto skip = FEXCore::ArchHelpers::Arm64::HandleUnalignedAccess(g_thread, FEXCore::ArchHelpers::Arm64::UnalignedHandlerType::HalfBarrier, pc, ha_fault_gprs(uc));
  if (span) gmem_unpin(addr, sz);
  if (skip) ha_fault_set_pc(uc, pc + *skip);
  return skip.has_value();
}

// A protection fault on a guest page: emulate while the host page is mixed, retry once it no longer is (another thread
// changed it between the fault and here). False means the guest really may not do this.
bool page_access(ucontext_t* ctx, uint64_t pc, uint64_t addr, uint64_t base) {
  const uint64_t changes = changes_near(addr);
  bool mixed = is_mixed_page(addr);
  if (!mixed && (addr & (kHostPage - 1)) >= kHostPage - 32 && addr - base + kHostPage < g_win_size)
    mixed = is_mixed_page(addr + kHostPage);
  if (mixed) {
    const uint32_t insn = *reinterpret_cast<const uint32_t*>(pc);
    const EmuResult res = emu_mixed_access(insn, &ctx->uc_mcontext->__ss, &ctx->uc_mcontext->__ns);
    if (res == EmuResult::kEmulated) return true;
    if (res == EmuResult::kDenied) return false;
    if (is_mixed_page(addr)) {
      put("fex_host: unsupported arm64 insn ");
      puthex(insn);
      put(" on mixed 4K page\n");
      return false;
    }
  }
  const unsigned access = ha_fault_is_write(ctx) ? GMEM_PROT_WRITE : GMEM_PROT_READ;
  return gmem_check(addr, 1, access) == 0 && retry_once(pc, addr, changes);
}

// A host fault while running translated code, or a runaway guest (SIGALRM): fatal, exit 70.
void on_signal(int sig, siginfo_t* si, void* uc) {
  if (sig == SIGALRM) {
#ifdef FEX_SANDBOX_CANARY_TEST
    check_canary_abort();
#endif
    put("fex_host: guest ran too long (alarm)\n");
    _exit(70);
  }
  auto* ctx = static_cast<ucontext_t*>(uc);
  const uint64_t pc = ctx->uc_mcontext->__ss.__pc;
  const uint64_t addr = reinterpret_cast<uint64_t>(si->si_addr);
  const uint64_t base = reinterpret_cast<uint64_t>(g_win);
  if ((sig == SIGSEGV || sig == SIGBUS) && g_ctx && g_ctx->IsAddressInCodeBuffer(g_thread, pc)) {
    // The fault status says which it is; whether the page is mixed now says nothing about why it faulted.
    if (ha_fault_status(ctx) == HA_FAULT_ALIGN) {
      if (misaligned_access(ctx, pc, addr)) return;
    } else if (g_macho && addr >= base && addr - base < g_win_size) {
      if (page_access(ctx, pc, addr, base)) return;
    }
  }
  if (sig == SIGILL) {
#ifdef FEX_SANDBOX_CANARY_TEST
    check_canary_abort();
#endif
    put("fex_host: host illegal instruction at pc ");
    puthex(pc);
    put("\n");
    _exit(70);
  }
#ifdef FEX_SANDBOX_CANARY_TEST
  check_canary_abort();
#endif
  const uint64_t g = addr - base;
  put("fex_host: guest memory fault: signal ");
  put(sig == SIGBUS ? "SIGBUS" : "SIGSEGV");
  put(" host address ");
  puthex(addr);
  put(" = guest ");
  puthex(g);
  put(g < g_win_size ? " (inside the guest window)" : " (outside the guest window)");
  put(", pc in JIT code buffer: ");
  put(g_ctx && g_ctx->IsAddressInCodeBuffer(g_thread, pc) ? "1" : "0");
  put("\n");
  _exit(70);
}

FEXCore::HostFeatures host_features() {
  auto has = [](const char* name) {
    int v = 0;
    size_t sz = sizeof v;
    return sysctlbyname(name, &v, &sz, nullptr, 0) == 0 && v == 1;
  };
  FEXCore::HostFeatures f {};
  int64_t line = 0;
  size_t sz = sizeof line;
  if (sysctlbyname("hw.cachelinesize", &line, &sz, nullptr, 0) != 0 || sz != sizeof line || line < 16 || line > 1024)
    die("cannot read hw.cachelinesize");
  f.DCacheLineLog2 = static_cast<uint32_t>(63 - __builtin_clzll(static_cast<uint64_t>(line) / 4)); // DCacheSize() = 4 << log2
  f.SupportsAES = has("hw.optional.arm.FEAT_AES");
  f.SupportsCRC = has("hw.optional.arm.FEAT_CRC32");
  f.SupportsAtomics = has("hw.optional.arm.FEAT_LSE");
  f.SupportsRCPC = has("hw.optional.arm.FEAT_LRCPC");
  f.SupportsTSOImm9 = has("hw.optional.arm.FEAT_LRCPC2");
  f.SupportsSHA = has("hw.optional.arm.FEAT_SHA1") && has("hw.optional.arm.FEAT_SHA256");
  f.SupportsPMULL_128Bit = has("hw.optional.arm.FEAT_PMULL");
  f.SupportsFCMA = has("hw.optional.arm.FEAT_FCMA");
  f.SupportsFlagM = has("hw.optional.arm.FEAT_FlagM");
  f.SupportsFlagM2 = has("hw.optional.arm.FEAT_FlagM2");
  f.SupportsFRINTTS = has("hw.optional.arm.FEAT_FRINTTS");
  f.SupportsDotProd = has("hw.optional.arm.FEAT_DotProd");
  f.SupportsCacheMaintenanceOps = 0;
  f.SupportsMOPS = 0;
  f.ProcessFeatures.HostType = FEXCore::HostFeatures::HostTypeEnum::Linux;
  f.ProcessFeatures.Is64BitMode = !g_is32;
  f.ProcessPID = static_cast<uint32_t>(getpid());
  return f;
}

void load_image(const char* path) {
  int fd = open(path, O_RDONLY);
  if (fd < 0) die("%s: %s", path, strerror(errno));
  struct stat st;
  if (fstat(fd, &st) != 0 || st.st_size < 16 || st.st_size > (1 << 20)) die("%s: bad image size", path);
  const size_t len = static_cast<size_t>(st.st_size);
  const size_t map_len = (len + kHostPage - 1) & ~(kHostPage - 1);
  if (mprotect(g_win + kGuestLoad, map_len, PROT_READ | PROT_WRITE) != 0) die("map image: %s", strerror(errno));
  if (read(fd, g_win + kGuestLoad, len) != static_cast<ssize_t>(len)) die("%s: short read", path);
  close(fd);
  if (mprotect(g_win + kStackLo, kStackHi - kStackLo, PROT_READ | PROT_WRITE) != 0) die("map stack: %s", strerror(errno));
}

bool is_macho(const char* path) {
  int fd = open(path, O_RDONLY);
  if (fd < 0) die("%s: %s", path, strerror(errno));
  uint32_t m = 0;
  const bool got = read(fd, &m, 4) == 4;
  close(fd);
  return got && (m == 0xfeedface || m == 0xfeedfacf || m == 0xcafebabe || m == 0xbebafeca || m == 0xcafebabf || m == 0xbfbafeca);
}

void report_span(const char* what, const macho_image& img) {
  uint64_t lo = ~0ull, hi = 0;
  for (int i = 0; i < img.nsegs; i++) {
    if (!img.segs[i].mapped) continue;
    lo = std::min<uint64_t>(lo, img.segs[i].vmaddr);
    hi = std::max<uint64_t>(hi, img.segs[i].vmaddr + img.segs[i].vmsize);
  }
  fprintf(stderr, "fex_host: span %s 0x%016llx 0x%016llx\n", what, (unsigned long long)lo, (unsigned long long)hi);
}

// Guest argv and start vector: strings at the stack top, then [argc][argv.., 0][envp.., 0][apple.., 0] (no mach_header word);
// main(argc, argv, envp, apple) is entered with registers (x86_64) or a cdecl frame (i386).
void build_start(const char* exe, int argc, char** argv) {
  const uint64_t wsz = g_is32 ? 4 : 8, stack_hi = g_is32 ? kStack32Hi : kStack64Hi, glue = g_is32 ? kGlue32 : kGlue;
  uint64_t top = stack_hi;
  auto put = [&](const char* str) -> uint64_t {
    const size_t n = strlen(str) + 1;
    if (n > kStartBudget || stack_hi - top > kStartBudget - n) die("arguments and environment exceed %llu bytes", (unsigned long long)kStartBudget);
    top -= n;
    memcpy(g_win + top, str, n);
    return top;
  };
  auto store = [&](uint64_t at, uint64_t v) { memcpy(g_win + at, &v, wsz); }; // little endian: the low bytes are the word
  std::vector<uint64_t> av, ev, pv;
  for (int i = 0; i < argc; i++) av.push_back(put(argv[i]));
  for (char** e = environ; *e; e++) ev.push_back(put(*e));
  char real[PATH_MAX];
  std::string ap = std::string("executable_path=") + (realpath(exe, real) ? real : exe);
  pv.push_back(put(ap.c_str()));
  const size_t words = 1 + av.size() + 1 + ev.size() + 1 + pv.size() + 1;
  const uint64_t sp0 = (top & ~15ull) - ((words * wsz + 15) & ~15ull);
  if (stack_hi - sp0 > kStartBudget) die("arguments and environment exceed %llu bytes", (unsigned long long)kStartBudget);
  uint64_t at = sp0;
  store(at, av.size());
  at += wsz;
  g_start.argv = at;
  for (uint64_t a : av) store(at, a), at += wsz;
  store(at, 0);
  at += wsz;
  g_start.envp = at;
  for (uint64_t a : ev) store(at, a), at += wsz;
  store(at, 0);
  at += wsz;
  g_start.apple = at;
  for (uint64_t a : pv) store(at, a), at += wsz;
  store(at, 0);
  g_start.argc = av.size();
  if (g_is32) {
    // [glue][argc][argv][envp][apple] below the vector, esp + 4 16-byte aligned as at a call
    g_start.sp = ((sp0 - 32) & ~15ull) + 12;
    store(g_start.sp, glue);
    store(g_start.sp + 4, g_start.argc);
    store(g_start.sp + 8, g_start.argv);
    store(g_start.sp + 12, g_start.envp);
    store(g_start.sp + 16, g_start.apple);
  } else {
    // rsp is 8 mod 16 and holds the return address, the glue
    g_start.sp = sp0 - 8;
    store(g_start.sp, glue);
  }
}

// Collect rebased S_MOD_INIT_FUNC_POINTERS entries from a mapped i386 Mach-O image.
void collect_mod_init_funcs32(const macho_image& img, std::vector<uint32_t>& out) {
  const macho_seg* hdr_seg = nullptr;
  for (int i = 0; i < img.nsegs; ++i) {
    if (img.segs[i].mapped && img.segs[i].fileoff == 0 && img.segs[i].filesize >= 28) {
      hdr_seg = &img.segs[i];
      break;
    }
  }
  if (!hdr_seg) return;
  uint32_t hdr_top[7] = {};
  if (hdr_seg->vmsize < sizeof hdr_top || !guest_ok(hdr_seg->vmaddr, sizeof hdr_top, GMEM_PROT_READ))
    die("Mach-O header segment not readable");
  if (!read_guest_mem(hdr_seg->vmaddr, hdr_top, sizeof hdr_top)) die("Mach-O header segment not readable");
  if (hdr_top[0] != 0xfeedfaceu) return;
  const uint32_t ncmds = hdr_top[4], sizeofcmds = hdr_top[5];
  if (sizeofcmds > hdr_seg->filesize - sizeof hdr_top || sizeofcmds > hdr_seg->vmsize - sizeof hdr_top)
    die("Mach-O load commands exceed header segment");
  std::vector<uint8_t> cmds(sizeofcmds);
  if (sizeofcmds) {
    if (!guest_ok(hdr_seg->vmaddr + sizeof hdr_top, sizeofcmds, GMEM_PROT_READ))
      die("Mach-O load commands not readable");
    if (!read_guest_mem(hdr_seg->vmaddr + sizeof hdr_top, cmds.data(), sizeofcmds)) die("Mach-O load commands not readable");
  }
  uint32_t off = 0;
  for (uint32_t i = 0; i < ncmds; ++i) {
    if (sizeofcmds - off < 8) die("truncated Mach-O load command");
    uint32_t cmd = 0, cmdsize = 0;
    memcpy(&cmd, cmds.data() + off, 4);
    memcpy(&cmdsize, cmds.data() + off + 4, 4);
    if (cmdsize < 8 || cmdsize > sizeofcmds - off) die("bad Mach-O cmdsize");
    if (cmd == 1 && cmdsize >= 56) { // LC_SEGMENT
      uint32_t nsects = 0;
      memcpy(&nsects, cmds.data() + off + 48, 4);
      if (nsects > (cmdsize - 56) / 68) die("bad LC_SEGMENT nsects");
      for (uint32_t k = 0; k < nsects; ++k) {
        const uint8_t* sect = cmds.data() + off + 56 + k * 68;
        uint32_t saddr = 0, ssize = 0, sflags = 0;
        memcpy(&saddr, sect + 32, 4);
        memcpy(&ssize, sect + 36, 4);
        memcpy(&sflags, sect + 56, 4);
        if ((sflags & 0xffu) != 0x9u) continue; // S_MOD_INIT_FUNC_POINTERS
        if ((ssize & 3u) != 0) die("__mod_init_func size not 4-byte aligned");
        const uint64_t base_addr = static_cast<uint64_t>(saddr) + img.slide;
        for (uint64_t pos = 0; pos < ssize; pos += 4) {
          const uint64_t slot = base_addr + pos;
          if (!guest_ok(slot, 4, GMEM_PROT_READ)) die("__mod_init_func slot not readable");
          uint32_t fn = 0;
          if (!read_guest_mem(slot, &fn, 4)) die("__mod_init_func slot not readable");
          bool exec_ok = false;
          for (int si = 0; si < img.nsegs; ++si) {
            const auto& s = img.segs[si];
            if (s.mapped && (s.prot & 4) && fn >= s.vmaddr && fn < s.vmaddr + s.vmsize) {
              exec_ok = true;
              break;
            }
          }
          if (!exec_ok) die("__mod_init_func entry 0x%x not inside an executable segment", fn);
          out.push_back(fn);
        }
      }
    }
    off += cmdsize;
  }
}

// Collect rebased S_MOD_INIT_FUNC_POINTERS (0x9) or S_INIT_FUNC_OFFSETS (0x16) entries from a mapped x86_64 Mach-O image.
void collect_mod_init_funcs64(const macho_image& img, std::vector<uint64_t>& out) {
  const macho_seg* hdr_seg = nullptr;
  for (int i = 0; i < img.nsegs; ++i) {
    if (img.segs[i].mapped && img.segs[i].fileoff == 0 && img.segs[i].filesize >= 32) {
      hdr_seg = &img.segs[i];
      break;
    }
  }
  if (!hdr_seg) return;
  uint32_t hdr_top[8] = {};
  if (hdr_seg->vmsize < sizeof hdr_top || !guest_ok(hdr_seg->vmaddr, sizeof hdr_top, GMEM_PROT_READ))
    die("Mach-O header segment not readable");
  if (!read_guest_mem(hdr_seg->vmaddr, hdr_top, sizeof hdr_top)) die("Mach-O header segment not readable");
  if (hdr_top[0] != 0xfeedfacfu) return;
  const uint32_t ncmds = hdr_top[4], sizeofcmds = hdr_top[5];
  if (sizeofcmds > hdr_seg->filesize - sizeof hdr_top || sizeofcmds > hdr_seg->vmsize - sizeof hdr_top)
    die("Mach-O load commands exceed header segment");
  std::vector<uint8_t> cmds(sizeofcmds);
  if (sizeofcmds) {
    if (!guest_ok(hdr_seg->vmaddr + sizeof hdr_top, sizeofcmds, GMEM_PROT_READ))
      die("Mach-O load commands not readable");
    if (!read_guest_mem(hdr_seg->vmaddr + sizeof hdr_top, cmds.data(), sizeofcmds)) die("Mach-O load commands not readable");
  }
  uint32_t off = 0;
  for (uint32_t i = 0; i < ncmds; ++i) {
    if (sizeofcmds - off < 8) die("truncated Mach-O load command");
    uint32_t cmd = 0, cmdsize = 0;
    memcpy(&cmd, cmds.data() + off, 4);
    memcpy(&cmdsize, cmds.data() + off + 4, 4);
    if (cmdsize < 8 || cmdsize > sizeofcmds - off) die("bad Mach-O cmdsize");
    if (cmd == 0x19 && cmdsize >= 72) { // LC_SEGMENT_64
      uint32_t nsects = 0;
      memcpy(&nsects, cmds.data() + off + 64, 4);
      if (nsects > (cmdsize - 72) / 80) die("bad LC_SEGMENT_64 nsects");
      for (uint32_t k = 0; k < nsects; ++k) {
        const uint8_t* sect = cmds.data() + off + 72 + k * 80;
        uint64_t saddr = 0, ssize = 0;
        uint32_t sflags = 0;
        memcpy(&saddr, sect + 32, 8);
        memcpy(&ssize, sect + 40, 8);
        memcpy(&sflags, sect + 64, 4);
        const uint32_t stype = sflags & 0xffu;
        if (stype != 0x9u && stype != 0x16u) continue; // S_MOD_INIT_FUNC_POINTERS / S_INIT_FUNC_OFFSETS
        const uint64_t esz = stype == 0x9u ? 8u : 4u;
        if ((ssize & (esz - 1)) != 0) die("__mod_init_func size not aligned");
        if (saddr > UINT64_MAX - img.slide) die("__mod_init_func address overflow");
        const uint64_t base_addr = saddr + img.slide;
        if (!in_window(base_addr, ssize)) die("__mod_init_func outside guest window");
        for (uint64_t pos = 0; pos < ssize; pos += esz) {
          const uint64_t slot = base_addr + pos;
          if (!guest_ok(slot, esz, GMEM_PROT_READ)) die("__mod_init_func slot not readable");
          uint64_t fn = 0;
          if (stype == 0x9u) {
            if (!read_guest_mem(slot, &fn, 8)) die("__mod_init_func slot not readable");
          } else {
            uint32_t rel = 0;
            if (!read_guest_mem(slot, &rel, 4)) die("__mod_init_func slot not readable");
            fn = hdr_seg->vmaddr + rel;
          }
          bool exec_ok = false;
          for (int si = 0; si < img.nsegs; ++si) {
            const auto& s = img.segs[si];
            if (s.mapped && (s.prot & 4) && fn >= s.vmaddr && fn < s.vmaddr + s.vmsize) {
              exec_ok = true;
              break;
            }
          }
          if (!exec_ok) die("__mod_init_func entry 0x%llx not inside an executable segment", (unsigned long long)fn);
          out.push_back(fn);
        }
      }
    }
    off += cmdsize;
  }
}

// Return address for main: exit(eax). x86_64: mov edi,eax; mov eax,0x2000001; syscall; ud2.
// i386: push eax; push eax (the dummy return slot); mov eax,1; int 0x80; ud2 (public encodings).
// When a Mach-O has __mod_init_func entries, offset 0x100 holds an init trampoline that calls each
// constructor with (argc, argv, envp, apple) and then jumps to img_entry with g_start.sp restored.
void map_glue(uint64_t img_entry) {
  static const uint8_t code64[] = {0x89, 0xc7, 0xb8, 0x01, 0x00, 0x00, 0x02, 0x0f, 0x05, 0x0f, 0x0b};
  static const uint8_t code32[] = {0x50, 0x50, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xcd, 0x80, 0x0f, 0x0b};
  static_assert(sizeof code32 == sizeof code64, "both glues are copied with one length");
  const uint64_t glue = g_is32 ? kGlue32 : kGlue;
  long r = gmem_map(reinterpret_cast<uint64_t>(g_win) + glue, GMEM_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map start glue failed (%ld)", r);
  memcpy(g_win + glue, g_is32 ? code32 : code64, sizeof code64);
  if (g_is32 && !g_init_fns32.empty()) {
    constexpr uint64_t kTrampOff = 0x100;
    std::vector<uint8_t> tramp;
    auto push_imm32 = [&](uint32_t v) {
      tramp.push_back(0x68);
      const size_t at = tramp.size();
      tramp.resize(at + 4);
      memcpy(tramp.data() + at, &v, 4);
    };
    for (uint32_t fn : g_init_fns32) {
      push_imm32(static_cast<uint32_t>(g_start.apple));
      push_imm32(static_cast<uint32_t>(g_start.envp));
      push_imm32(static_cast<uint32_t>(g_start.argv));
      push_imm32(static_cast<uint32_t>(g_start.argc));
      tramp.push_back(0xb8); // mov eax, fn
      const size_t at = tramp.size();
      tramp.resize(at + 4);
      memcpy(tramp.data() + at, &fn, 4);
      tramp.push_back(0xff); // call eax
      tramp.push_back(0xd0);
      tramp.push_back(0x83); // add esp, 16
      tramp.push_back(0xc4);
      tramp.push_back(0x10);
    }
    tramp.push_back(0x83); // add esp, 12 -> restores g_start.sp
    tramp.push_back(0xc4);
    tramp.push_back(0x0c);
    tramp.push_back(0xe9); // jmp img_entry
    const uint64_t next_eip = glue + kTrampOff + tramp.size() + 4;
    const int32_t rel = static_cast<int32_t>(static_cast<uint32_t>(img_entry) - static_cast<uint32_t>(next_eip));
    const size_t at = tramp.size();
    tramp.resize(at + 4);
    memcpy(tramp.data() + at, &rel, 4);
    if (kTrampOff + tramp.size() > GMEM_PAGE) die("too many __mod_init_func entries (%zu)", g_init_fns32.size());
    memcpy(g_win + glue + kTrampOff, tramp.data(), tramp.size());
    g_init_entry32 = glue + kTrampOff;
    g_init_sp32 = g_start.sp - 12;
  } else if (!g_is32 && !g_init_fns64.empty()) {
    // Entry rsp is g_start.sp (8 mod 16). sub rsp, 40 aligns rsp to 0 mod 16 before every call rax.
    constexpr uint64_t kTrampOff = 0x100;
    std::vector<uint8_t> tramp;
    auto emit = [&](std::initializer_list<uint8_t> bytes) { tramp.insert(tramp.end(), bytes); };
    auto emit_u64 = [&](uint64_t v) {
      const size_t at = tramp.size();
      tramp.resize(at + 8);
      memcpy(tramp.data() + at, &v, 8);
    };
    emit({0x48, 0x83, 0xec, 0x28});             // sub rsp, 40
    emit({0x48, 0x89, 0x3c, 0x24});             // mov [rsp+0], rdi
    emit({0x48, 0x89, 0x74, 0x24, 0x08});       // mov [rsp+8], rsi
    emit({0x48, 0x89, 0x54, 0x24, 0x10});       // mov [rsp+16], rdx
    emit({0x48, 0x89, 0x4c, 0x24, 0x18});       // mov [rsp+24], rcx
    for (uint64_t fn : g_init_fns64) {
      emit({0x48, 0x8b, 0x3c, 0x24});           // mov rdi, [rsp+0]
      emit({0x48, 0x8b, 0x74, 0x24, 0x08});     // mov rsi, [rsp+8]
      emit({0x48, 0x8b, 0x54, 0x24, 0x10});     // mov rdx, [rsp+16]
      emit({0x48, 0x8b, 0x4c, 0x24, 0x18});     // mov rcx, [rsp+24]
      emit({0x48, 0xb8});                       // movabs rax, fn
      emit_u64(fn);
      emit({0xff, 0xd0});                       // call rax
    }
    emit({0x48, 0x8b, 0x3c, 0x24});             // mov rdi, [rsp+0]
    emit({0x48, 0x8b, 0x74, 0x24, 0x08});       // mov rsi, [rsp+8]
    emit({0x48, 0x8b, 0x54, 0x24, 0x10});       // mov rdx, [rsp+16]
    emit({0x48, 0x8b, 0x4c, 0x24, 0x18});       // mov rcx, [rsp+24]
    emit({0x48, 0x83, 0xc4, 0x28});             // add rsp, 40
    emit({0x48, 0xb8});                         // movabs rax, img_entry
    emit_u64(img_entry);
    emit({0xff, 0xe0});                         // jmp rax
    if (kTrampOff + tramp.size() > GMEM_PAGE) die("too many __mod_init_func entries (%zu)", g_init_fns64.size());
    memcpy(g_win + glue + kTrampOff, tramp.data(), tramp.size());
    g_init_entry64 = glue + kTrampOff;
  }
  if (gmem_protect(reinterpret_cast<uint64_t>(g_win) + glue, GMEM_PAGE, GMEM_PROT_READ) < 0) die("protect start glue failed");
}

void add_dylib_map(const char* guest, const char* host, bool from_libsystem) {
  const char* opt = from_libsystem ? "--libsystem" : "--dylib";
  if (!guest[0] || guest[0] != '/') die("%s guest path must be absolute: '%s'", opt, guest);
  const size_t glen = strlen(guest);
  if (glen >= MACHO_NAME_MAX) die("%s guest path too long: '%s'", opt, guest);
  if (!host[0]) die("%s host path must not be empty for %s", opt, guest);
  for (size_t j = 0; j < g_ndylibs; ++j)
    if (strcmp(g_dylibs[j].guest, guest) == 0) die("duplicate --dylib mapping for %s", guest);
  if (g_ndylibs >= kMaxDylibs) die("too many --dylib mappings (max %zu)", kMaxDylibs);
  if (access(host, R_OK) != 0) die("cannot open %s %s: %s", opt, host, strerror(errno));
  memcpy(g_dylibs[g_ndylibs].guest, guest, glen + 1);
  g_dylibs[g_ndylibs].host = host;
  ++g_ndylibs;
}

void parse_dylib_arg(const char* spec) {
  const char* eq = strchr(spec, '=');
  if (!eq) die("--dylib expects GUEST_PATH=HOST_PATH, got '%s'", spec);
  const size_t glen = static_cast<size_t>(eq - spec);
  if (glen == 0 || glen >= MACHO_NAME_MAX) die("--dylib guest path must be 1 to %d bytes in '%s'", MACHO_NAME_MAX - 1, spec);
  char guest[MACHO_NAME_MAX];
  memcpy(guest, spec, glen);
  guest[glen] = '\0';
  add_dylib_map(guest, eq + 1, false);
}

const DylibMap* lookup_dylib_map(const char* guest) {
  for (size_t i = 0; i < g_ndylibs; ++i)
    if (strcmp(g_dylibs[i].guest, guest) == 0) return &g_dylibs[i];
  return nullptr;
}

void check_dylib_clear(const char* guest, const macho_image& img) {
  const uint64_t stack_lo = g_is32 ? kStack32Lo : kStack64Lo;
  const uint64_t stack_hi = g_is32 ? kStack32Hi : kStack64Hi;
  const uint64_t mmap_lo = g_is32 ? kMmap32Lo : kMmapLo;
  const uint64_t mmap_hi = g_is32 ? kMmap32Hi : kMmapHi;
  const uint64_t glue_lo = g_is32 ? kGlue32 : kGlue;
  const uint64_t glue_hi = glue_lo + GMEM_PAGE;
  for (int i = 0; i < img.nsegs; ++i) {
    if (!img.segs[i].mapped) continue;
    const uint64_t lo = img.segs[i].vmaddr;
    const uint64_t hi = (lo + img.segs[i].vmsize + GMEM_PAGE - 1) & ~(static_cast<uint64_t>(GMEM_PAGE) - 1);
    if (lo < stack_hi && hi > stack_lo) die("dylib %s overlaps guest stack", guest);
    if (lo < mmap_hi && hi > mmap_lo) die("dylib %s overlaps guest mmap arena", guest);
    if (lo < glue_hi && hi > glue_lo) die("dylib %s overlaps guest glue page", guest);
  }
}

void load_image_deps(const macho_arch* arch, uint64_t base, const macho_image& img,
                     const macho_image** dep_ptrs, int* ndep_ptrs);

size_t load_dylib(const macho_arch* arch, uint64_t base, const char* guest, const char* host) {
  for (size_t k = 0; k < g_nloaded; ++k) {
    if (strcmp(g_loaded_guest[k], guest) == 0) {
      if (g_loading[k] == 1) die("cyclic dependency %s", guest);
      return k;
    }
  }
  if (g_nloaded >= kMaxDylibs) die("too many loaded dylibs (max %zu)", kMaxDylibs);
  const size_t idx = g_nloaded++;
  g_loaded_guest[idx] = guest;
  g_loading[idx] = 1;
  macho_map_image_as(arch, base, host, &g_loaded[idx]);
  check_dylib_clear(guest, g_loaded[idx]);
  const macho_image* my_deps[MACHO_MAX_DEPS];
  int nmy_deps = 0;
  load_image_deps(arch, base, g_loaded[idx], my_deps, &nmy_deps);
  binder_link(&g_loaded[idx], my_deps, nmy_deps);
  if (g_is32) collect_mod_init_funcs32(g_loaded[idx], g_init_fns32);
  else collect_mod_init_funcs64(g_loaded[idx], g_init_fns64);
  g_loading[idx] = 2;
  report_span(strcmp(guest, "/usr/lib/libSystem.B.dylib") == 0 ? "libsystem" : guest, g_loaded[idx]);
  return idx;
}

void load_image_deps(const macho_arch* arch, uint64_t base, const macho_image& img,
                     const macho_image** dep_ptrs, int* ndep_ptrs) {
  int n = 0;
  for (int i = 0; i < img.ndeps; ++i) {
    const char* dep = img.deps[i];
    for (int j = 0; j < i; ++j)
      if (strcmp(dep, img.deps[j]) == 0) die("duplicate dependency %s", dep);
    const DylibMap* m = lookup_dylib_map(dep);
    if (!m) {
      // Keep the g_libsystem fallback to preserve x86guest/probes.py's anchor.
      if (strcmp(dep, "/usr/lib/libSystem.B.dylib") != 0 || !g_libsystem) die("no mapping for dependency %s", dep);
    }
    const size_t idx = load_dylib(arch, base, m ? m->guest : "/usr/lib/libSystem.B.dylib", m ? m->host : g_libsystem);
    dep_ptrs[n++] = &g_loaded[idx];
  }
  *ndep_ptrs = n;
}

// Maps a Mach-O into a gmem window and its stack; returns the entry address (guest). The 4 GiB (i386) or 64 GiB
// window has PROT_NONE space on both sides, so anything the JIT addresses past it faults.
uint64_t load_macho(const char* path) {
  const uint64_t size = g_is32 ? kWindow32 : kWindowSize;
  void* raw = mmap(nullptr, size + 2 * kWindowAlign, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
  if (raw == MAP_FAILED) die("reserve guest window: %s", strerror(errno));
  // PROT_NONE space of at least 1 MiB below and at least 4 GiB - 1 MiB above the window (rationale: PROVENANCE.md)
  g_win = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(raw) + kGuardBelow + kWindowAlign - 1) & ~(kWindowAlign - 1));
  g_win_size = size;
  FEXCore::GuestBase = reinterpret_cast<uint64_t>(g_win);
  if (munmap(g_win, size) != 0) die("release guest window: %s", strerror(errno));
  long r = gmem_init(reinterpret_cast<uint64_t>(g_win), size);
  if (r < 0) die("gmem_init failed (%ld)", r);
  // The commpage slot, before any image: one that overlaps it fails to map. publish_commpage() fills it.
  g_sys.slot = g_is32 ? GUEST_COMMPAGE32 : GUEST_COMMPAGE64_SLOT;
  g_sys.slot_len = GUEST_COMMPAGE_SLOT_LEN;
  g_sys.alias = g_is32 ? 0 : GUEST_COMMPAGE64;
  r = gmem_map(reinterpret_cast<uint64_t>(g_win) + g_sys.slot, g_sys.slot_len, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map the commpage failed (%ld)", r);
  static struct macho_image img;
  const struct macho_image* lib_ptrs[MACHO_MAX_DEPS];
  int nlibs = 0;
  macho_die_status = 70; // a refused image is a harness failure, not a guest exit status
  const struct macho_arch* arch = g_is32 ? &macho_arch_i386 : &macho_arch_x86_64_fex;
  const uint64_t base = reinterpret_cast<uint64_t>(g_win);
  g_sys.win = g_win;
  g_sys.win_size = size;
  g_sys.use_gmem = true;
  g_sys.allow_shared_fixed = true;
  if (guest_sys_win_init(&g_sys, g_is32 ? kMmap32Lo : kMmapLo, g_is32 ? kMmap32Hi : kMmapHi)) die("guest_sys_win_init failed");
  if (guest_sys_hits_slot(&g_sys, g_is32 ? kMmap32Lo : kMmapLo, g_is32 ? kMmap32Hi - kMmap32Lo : kMmapHi - kMmapLo))
    die("the commpage slot lies in the mmap area"); // "anywhere" would hand it out
  g_sys.invalidate = fex_invalidate;
  g_sys.die_fn = die;
  g_nloaded = 0;
  g_init_fns32.clear();
  g_init_entry32 = 0;
  g_init_sp32 = 0;
  g_init_fns64.clear();
  g_init_entry64 = 0;
  macho_map_image_as(arch, base, path, &img);
  // the image is mapped without the allocator: an i386 executable can sit inside the mmap area
  int e = 0;
  for (int i = 0; i < img.nsegs; ++i)
    if (img.segs[i].mapped && (e = guest_sys_win_reserve(&g_sys, img.segs[i].vmaddr, img.segs[i].vmsize)) != 0) die("main image: cannot reserve the segment at 0x%llx (%d)", (unsigned long long)img.segs[i].vmaddr, e);
  load_image_deps(arch, base, img, lib_ptrs, &nlibs);
  binder_link(&img, lib_ptrs, nlibs);
  report_span("exe", img);
  if (g_is32) collect_mod_init_funcs32(img, g_init_fns32);
  else collect_mod_init_funcs64(img, g_init_fns64);
  const uint64_t lo = g_is32 ? kStack32Lo : kStack64Lo, hi = g_is32 ? kStack32Hi : kStack64Hi;
  r = gmem_map(base + lo, hi - lo, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map stack failed (%ld)", r);
  build_start(path, g_gargc, g_gargv);
  map_glue(img.entry);
  if (gmem_set_strict(1) < 0) die("gmem_set_strict failed");
  fprintf(stderr, "fex_host: window 0x%llx\n", (unsigned long long)base);
  return (g_is32 && g_init_entry32) ? g_init_entry32 : (!g_is32 && g_init_entry64) ? g_init_entry64 : img.entry;
}

// The commpage of a Mach-O guest, once FEX answers CPUID; read-only from here on.
void publish_commpage() {
  const auto id = [](uint32_t leaf) { return g_ctx->RunCPUIDFunction(leaf, 0); };
  const auto one = id(1);
  const guest_commpage_cpu cpu {one.ebx, one.ecx, one.edx, id(7).ebx, id(0x80000001u).edx};
  guest_commpage_host host {};
  if (guest_commpage_read_host(&host) != 0) die("cannot read the CPU counts and memory size");
  guest_commpage_fill(g_win + g_sys.slot, g_is32, &cpu, &host);
  // The clock. CPUID 15h: ECX is the counter's frequency, EBX the factor FEX scales the guest's counter by.
  const auto tsc = g_ctx->RunCPUIDFunction(0x15, 0);
  const uint64_t freq = ha_clock_frequency();
  if (tsc.ecx != freq || __builtin_popcount(tsc.ebx) != 1) die("unexpected guest counter frequency");
  if (const char* why = guest_commpage_check_host(freq)) die("%s", why);
  const uint64_t now = ha_clock_ticks();
  guest_commpage_clock_init(&g_clock, freq, __builtin_ctz(tsc.ebx), now);
  guest_commpage_put_clock(g_win + g_sys.slot, &g_clock);
  if (!(g_comm_rw = guest_commpage_alias(g_win + g_sys.slot, g_sys.slot_len))) die("cannot alias the commpage");
  if (!guest_commpage_first_times(g_comm_rw, &g_clock)) die("cannot read the host clocks for the commpage");
#ifdef FEX_SANDBOX_CANARY_TEST
  // Continuous minus absolute time and boot time: only a refresh can give the guest right ones now (fex_sandbox.sh).
  memset(g_comm_rw + 0xc0, 0, 16);
  fputs("fex_host: canary build: spoiled the commpage times\n", stderr);
#endif
  if (gmem_protect(reinterpret_cast<uint64_t>(g_win) + g_sys.slot, g_sys.slot_len, GMEM_PROT_READ) < 0) die("protect the commpage failed");
}

} // namespace

int main(int argc, char** argv) {
  const char* image = nullptr;
  const char* mode = "x86_64";
  int i = 1;
  for (; i < argc && argv[i][0] == '-' && argv[i][1] == '-'; i += 2) {
    if (i + 1 >= argc) die("usage: fex_host [--mode i386|x86_64] [--libsystem DYLIB] [--dylib GUEST_PATH=HOST_PATH]... [--alarm SECONDS] IMAGE [GUEST ARGS...]");
    if (strcmp(argv[i], "--mode") == 0) {
      mode = argv[i + 1];
    } else if (strcmp(argv[i], "--libsystem") == 0) {
      add_dylib_map("/usr/lib/libSystem.B.dylib", argv[i + 1], true);
      g_libsystem = argv[i + 1];
    } else if (strcmp(argv[i], "--dylib") == 0) {
      parse_dylib_arg(argv[i + 1]);
    } else if (strcmp(argv[i], "--alarm") == 0) {
      char* end = nullptr;
      unsigned long v = strtoul(argv[i + 1], &end, 10);
      if (!*argv[i + 1] || *end || v == 0 || v > 3600) die("--alarm wants 1 to 3600 seconds, got '%s'", argv[i + 1]);
      g_alarm = static_cast<unsigned>(v);
    } else {
      die("unknown option %s", argv[i]);
    }
  }
  if (i < argc) {
    image = argv[i];
    g_gargc = argc - i;
    g_gargv = argv + i;
  }
  if (!image || (strcmp(mode, "i386") != 0 && strcmp(mode, "x86_64") != 0)) die("usage: fex_host [--mode i386|x86_64] [--libsystem DYLIB] [--dylib GUEST_PATH=HOST_PATH]... [--alarm SECONDS] IMAGE [GUEST ARGS...]");
  g_is32 = strcmp(mode, "i386") == 0;
  const bool macho = is_macho(image);
  g_macho = macho;
  if (g_gargc > 1 && !macho) die("guest arguments are for Mach-O guests only");
  if (g_libsystem && !macho) die("--libsystem is for Mach-O guests only");
  if (g_ndylibs > 0 && !macho) die("--dylib is for Mach-O guests only");
  if (g_is32 && !macho) die("%s: a flat image is x86_64 only, i386 needs a Mach-O", image);
  int translated = 0;
  size_t tsz = sizeof translated;
  if (sysctlbyname("sysctl.proc_translated", &translated, &tsz, nullptr, 0) != 0) translated = 0;
#if defined(__arm64__)
  const char* arch = "arm64";
#else
  const char* arch = "other";
#endif
  fprintf(stderr, "fex_host: host arch=%s rosetta_translated=%d\n", arch, translated);

  fprintf(stderr, "fex_host: guest mode=%s image=%s\n", mode, macho ? "mach-o" : "flat");

  uint64_t entry = kGuestLoad, sp = kStackHi - 0x1000;
  if (macho) {
    entry = load_macho(image);
    sp = (g_is32 && g_init_sp32) ? g_init_sp32 : g_start.sp;
  } else {
    // Reserve 2 * kWindowAlign extra so PROT_NONE guards surround both ends (>= guard_below below, >= 4 GiB - guard_below above).
    uint64_t guard_below = kGuardBelow;
#ifdef FEX_SANDBOX_CANARY_TEST
    guard_below = 0x300000;
#endif
    void* raw = mmap(nullptr, kWindowSize + 2 * kWindowAlign, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (raw == MAP_FAILED) die("reserve guest window: %s", strerror(errno));
    g_win = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(raw) + guard_below + kWindowAlign - 1) & ~(kWindowAlign - 1));
#ifdef FEX_SANDBOX_CANARY_TEST
    void* cp = mmap(g_win - kCanaryOff, kHostPage, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
    if (cp == MAP_FAILED) die("map sandbox canary: %s", strerror(errno));
    g_canary = static_cast<volatile uint64_t*>(cp);
    *g_canary = kCanaryMagic;
#endif
    g_sys.win = g_win;
    g_sys.win_size = g_win_size;
    g_sys.use_gmem = false;
    g_sys.die_fn = die;
    FEXCore::GuestBase = reinterpret_cast<uint64_t>(g_win);
    load_image(image);
  }

  LogMan::Throw::InstallHandler([](const char* msg) { die("FEXCore assert: %s", msg); });
  LogMan::Msg::InstallHandler([](LogMan::DebugLevels, const char* msg) { fprintf(stderr, "fex_host: FEXCore: %s\n", msg); });

  FEXCore::Config::Initialize();
  FEXCore::Config::Load();
  FEXCore::Config::Set(FEXCore::Config::CONFIG_IS64BIT_MODE, g_is32 ? "0" : "1");
  FEXCore::Config::Set(FEXCore::Config::CONFIG_STRICTINPROCESSSPLITLOCKS, "1"); // misaligned atomics of all threads share one mutex

  auto ctx = FEXCore::Context::Context::CreateNewContext(host_features());
  g_ctx = ctx.get();
  static Delegator delegator;
  static Syscalls syscalls;
  g_ctx->SetSignalDelegator(&delegator);
  g_ctx->SetSyscallHandler(&syscalls);
  if (!g_ctx->InitCore()) die("FEXCore InitCore failed");
  if (macho) publish_commpage();
  if (guest_zone_read(&g_zone)) die("cannot read the host's time zone");

  g_thread = g_ctx->CreateThread(nullptr);
  if (!g_thread) die("FEXCore CreateThread failed");

  // Call-return stack with guard pages, as Darling's adapter and FEX's ThreadManager allocate it.
  constexpr size_t kCallRet = FEXCore::Core::InternalThreadState::CALLRET_STACK_SIZE;
  void* cr = mmap(nullptr, kCallRet + 2 * kHostPage, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (cr == MAP_FAILED || mprotect(static_cast<uint8_t*>(cr) + kHostPage, kCallRet, PROT_READ | PROT_WRITE) != 0)
    die("call-return stack: %s", strerror(errno));
  g_thread->CallRetStackBase = static_cast<uint8_t*>(cr) + kHostPage;
  // the JIT's call/return predictor pops below this pointer; FEX's ThreadManager starts it a quarter into the stack
  g_thread->CurrentFrame->State.callret_sp = reinterpret_cast<uint64_t>(g_thread->CallRetStackBase) + kCallRet / 4;

  static_assert(sizeof(FEXCore::Core::CPUState::gdt_segment) == 8, "gdt_segment must be 8 bytes");
  // LoadSegmentDescriptor indexes segment_arrays by (selector & 0xfff8), up to 8192 8-byte entries (64 KiB).
  constexpr size_t kGdtEntries = 8192;
  constexpr size_t kGdtBytes = ((kGdtEntries * sizeof(FEXCore::Core::CPUState::gdt_segment) + kHostPage - 1) / kHostPage) * kHostPage;
  void* gdt_map = mmap(nullptr, kGdtBytes + 2 * kHostPage, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (gdt_map == MAP_FAILED || mprotect(static_cast<uint8_t*>(gdt_map) + kHostPage, kGdtBytes, PROT_READ | PROT_WRITE) != 0)
    die("gdt: %s", strerror(errno));
  auto* gdt = reinterpret_cast<FEXCore::Core::CPUState::gdt_segment*>(static_cast<uint8_t*>(gdt_map) + kHostPage);
  auto* frame = g_thread->CurrentFrame;
  frame->State.segment_arrays[FEXCore::Core::CPUState::SEGMENT_ARRAY_INDEX_GDT] = gdt;
  frame->State.segment_arrays[FEXCore::Core::CPUState::SEGMENT_ARRAY_INDEX_LDT] = gdt;
  frame->State.cs_idx = FEXCore::Core::CPUState::DEFAULT_USER_CS << 3;
  auto* cs = FEXCore::Core::CPUState::GetSegmentFromIndex(frame->State, frame->State.cs_idx);
  FEXCore::Core::CPUState::SetGDTBase(cs, 0);
  FEXCore::Core::CPUState::SetGDTLimit(cs, 0xFFFFFu);
  frame->State.cs_cached = FEXCore::Core::CPUState::CalculateGDTBase(*cs);
  cs->L = g_is32 ? 0 : 1; // L=1 D=0 is a 64-bit code segment, L=0 D=1 a 32-bit one
  cs->D = g_is32 ? 1 : 0;
  if (mprotect(gdt, kGdtBytes, PROT_READ) != 0)
    die("gdt protect: %s", strerror(errno));
  frame->Pointers.SynchronousExceptionHandler = reinterpret_cast<uint64_t>(&sync_fault);

  frame->State.rip = entry;
  frame->State.gregs[FEXCore::X86State::REG_RSP] = sp;
  if (macho && !g_is32) { // main(argc, argv, envp, apple) in registers; i386 has them on the stack
    frame->State.gregs[FEXCore::X86State::REG_RDI] = g_start.argc;
    frame->State.gregs[FEXCore::X86State::REG_RSI] = g_start.argv;
    frame->State.gregs[FEXCore::X86State::REG_RDX] = g_start.envp;
    frame->State.gregs[FEXCore::X86State::REG_RCX] = g_start.apple;
  }
  g_ctx->SetFlagsFromCompactedEFLAGS(g_thread, 0x202);

  static Retry retry {};
  if (pthread_key_create(&g_retry_key, nullptr) || pthread_setspecific(g_retry_key, &retry)) die("no per-thread key");

  // Host fault handlers on an alternate stack (the guest runs on the main thread's stack via the JIT).
  static uint8_t altstack[1 << 16];
  stack_t ss {altstack, sizeof altstack, 0};
  sigaltstack(&ss, nullptr);
  struct sigaction sa {};
  sa.sa_sigaction = on_signal;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER; // NODEFER: a fault inside the emulation reports instead of killing
  sigemptyset(&sa.sa_mask);
  sigaction(SIGSEGV, &sa, nullptr);
  sigaction(SIGBUS, &sa, nullptr);
  sigaction(SIGILL, &sa, nullptr);
  sigaction(SIGALRM, &sa, nullptr);
  alarm(g_alarm); // a runaway guest exits 70 instead of hanging

  g_ctx->ExecuteThread(g_thread);
  die("guest stopped without exit");
}
