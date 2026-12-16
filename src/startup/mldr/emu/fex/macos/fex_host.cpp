// SPDX-License-Identifier: GPL-3.0-or-later
// Runs an x86_64 or i386 guest through FEXCore's JIT on arm64 macOS; usage and notes: PROVENANCE.md, "fex_host usage".
// x86_64 is NOT a sandbox (loads and stores are unmasked); i386 is, within its guard space (see PROVENANCE.md).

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
#include <fcntl.h>
#include <string>
#include <vector>
#include <algorithm>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

extern "C" {
#include "binder.h"
#include "gmem.h"
#include "macho_map.h"
}
#include "fex_mem_emu.h"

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
constexpr uint64_t kMmapLo = 0x300000000, kMmapHi = 0x800000000;         // guest mmap area, bump allocated
constexpr uint64_t kStartBudget = 0x40000;                               // argv, envp and apple strings plus vectors
constexpr uint64_t kGuestLoad = 0x10000;
constexpr uint64_t kStackLo = 0x100000, kStackHi = 0x200000;
constexpr size_t kHostPage = 0x4000;

// BSD call numbers; x86_64 adds the class prefix 2 << 24, i386 uses them as they are.
constexpr uint64_t kSysExit = 1, kSysRead = 3, kSysWrite = 4, kSysOpen = 5, kSysClose = 6, kSysGetpid = 20, kSysMunmap = 73,
                   kSysMprotect = 74, kSysSelect = 93, kSysMmap = 197, kSysLseek = 199;
constexpr uint64_t kSysUnlink = 10, kSysChdir = 12, kSysGetuid = 24, kSysGeteuid = 25, kSysAccess = 33, kSysKill = 37, kSysGetppid = 39,
                   kSysDup = 41, kSysPipe = 42, kSysGetegid = 43, kSysGetgid = 47, kSysIoctl = 54, kSysDup2 = 90, kSysFcntl = 92,
                   kSysGettimeofday = 116, kSysPread = 153, kSysPwrite = 154, kSysStat = 338, kSysFstat = 339, kSysLstat = 340, kSysOpenat = 463;
constexpr uint32_t kFionread = 0x4004667f, kFionbio = 0x8004667e, kFioclex = 0x20006601, kFionclex = 0x20006602, kTiocgwinsz = 0x40087468;
constexpr uint64_t kBsdClass = 2ull << 24;
constexpr uint64_t kTrapSwtchPri = (1ull << 24) | 59; // the one Mach trap forwarded (sched_yield); x86_64 class 1, i386 -59
constexpr uint64_t kMapShared = 0x1, kMapPrivate = 0x2, kMapFixed = 0x10, kMapAnon = 0x1000;

FEXCore::Context::Context* g_ctx;
FEXCore::Core::InternalThreadState* g_thread;
uint8_t* g_win;
uint64_t g_win_size = kWindowSize;
bool g_is32; // i386 guest
bool g_macho; // guest memory is owned by gmem
bool g_fds[256]; // host fds the guest opened; it may use these and the stdio fds only
bool g_stdio_dup[256]; // guest fds that share a stdio fd's file description: no flag changes through them
uint64_t g_mmap_next = kMmapLo, g_mmap_hi = kMmapHi;
int g_gargc;
char** g_gargv; // guest argv, argv[0] first
const char* g_libsystem; // file bound for /usr/lib/libSystem.B.dylib
unsigned g_alarm = 10;
struct StartState { uint64_t sp, argc, argv, envp, apple; } g_start;
uint64_t g_blocks; // block compilations the JIT ran
uint64_t g_syscalls;

[[noreturn]] void die(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void die(const char* fmt, ...) {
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
  fprintf(stderr, "fex_host: translated_blocks=%llu guest_syscalls=%llu\n", (unsigned long long)g_blocks,
          (unsigned long long)g_syscalls);
  fflush(stdout);
  _exit(status);
}

// Guest address -> host pointer if [g, g+len) lies in the window, else dies: a window check, not a length clamp.
void* guest_ptr(uint64_t g, uint64_t len) {
  if (g >= g_win_size || len > g_win_size - g) {
    die("guest address range 0x%llx+0x%llx is outside the guest window", (unsigned long long)g, (unsigned long long)len);
  }
  return g_win + g;
}

// [g, g+len) mapped with `access` in a gmem window; flat guests have no page table, the host decides.
bool guest_ok(uint64_t g, uint64_t len, unsigned access) {
  void* p = guest_ptr(g, len);
  return !g_macho || len == 0 || gmem_check(reinterpret_cast<uint64_t>(p), len, access) == 0;
}

// Host fd for guest fd `fd`: a stdio fd whose bit is set in `stdio`, or one the guest opened; -1 otherwise.
int host_fd(uint64_t fd, unsigned stdio) {
  if (fd < 3) return (stdio >> fd) & 1 ? static_cast<int>(fd) : -1;
  return fd < sizeof g_fds && g_fds[fd] ? static_cast<int>(fd) : -1;
}

// Temporarily raises mixed 16K host pages around valid 4K-checked host accesses to guest memory.
struct GuestMemAccess {
  uint64_t addr, len;
  explicit GuestMemAccess(uint64_t g, uint64_t n)
      : addr(g_macho && n ? reinterpret_cast<uint64_t>(g_win) + g : 0), len(g_macho ? n : 0) {
    if (len) (void)gmem_host_sync(addr, len, 1);
  }
  ~GuestMemAccess() {
    if (len) (void)gmem_host_sync(addr, len, 0);
  }
};

// NUL-terminated guest string into out; 0, EFAULT (unmapped), or ENAMETOOLONG.
int guest_path(uint64_t g, char* out, size_t cap) {
  for (size_t i = 0; i < cap; ++i) {
    if (!guest_ok(g + i, 1, GMEM_PROT_READ)) return EFAULT;
    GuestMemAccess ma(g + i, 1);
    out[i] = *static_cast<char*>(guest_ptr(g + i, 1));
    if (!out[i]) return 0;
  }
  return ENAMETOOLONG;
}

bool in_window(uint64_t g, uint64_t len) { return g < g_win_size && len <= g_win_size - g; }

// Darwin mmap on the guest's 4K pages: addresses are bump allocated in the mmap area unless MAP_FIXED. Returns errno.
int guest_mmap(uint64_t addr, uint64_t len, uint64_t prot, uint64_t flags, int64_t fd, int64_t off, uint64_t* ret) {
  const uint64_t kinds = kMapShared | kMapPrivate;
  if (!g_macho || len == 0 || (prot & ~7ull) || (flags & ~(kinds | kMapFixed | kMapAnon)) || __builtin_popcountll(flags & kinds) != 1) return EINVAL;
  if (len > g_win_size) return ENOMEM;
  const bool shared = flags & kMapShared;
  const uint64_t unit = shared ? GMEM_HOST_PAGE : GMEM_PAGE; // gmem maps shared files in whole host pages only
  len = (len + unit - 1) & ~(unit - 1);
  if ((prot & 2) && (prot & 4)) return EACCES; // W+X would need the host to execute guest pages
  int hfd = -1;
  if (!(flags & kMapAnon) && (hfd = host_fd(static_cast<uint64_t>(fd), 0)) < 0) return EBADF;
  if (!(flags & kMapAnon) && (off < 0 || (off & static_cast<int64_t>(unit - 1)))) return EINVAL;
  if (hfd >= 0) { // what the host mmap would refuse for this fd, checked while the old range still exists
    struct stat st;
    int fl = fcntl(hfd, F_GETFL);
    if (fl < 0 || fstat(hfd, &st) != 0) return EBADF;
    if (!S_ISREG(st.st_mode)) return ENODEV;
    if ((fl & O_ACCMODE) == O_WRONLY || ((flags & kMapShared) && (prot & 2) && (fl & O_ACCMODE) != O_RDWR)) return EACCES;
  }
  uint64_t at = (g_mmap_next + unit - 1) & ~(unit - 1);
  if (flags & kMapFixed) {
    // Everything gmem could refuse is checked before the old mapping goes; X never reaches the host, so no W+X union.
    if (addr & (unit - 1)) return EINVAL;
    if (!in_window(addr, len)) return ENOMEM;
    at = addr;
    gmem_unmap(reinterpret_cast<uint64_t>(g_win) + at, len);
  } else {
    if (at > g_mmap_hi || len > g_mmap_hi - at) return ENOMEM;
    g_mmap_next = at + len;
  }
  const unsigned gprot = static_cast<unsigned>(prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0); // X never reaches the host
  const unsigned gflags = (flags & kMapShared ? GMEM_MAP_SHARED : GMEM_MAP_PRIVATE) | (flags & kMapAnon ? GMEM_MAP_ANON : 0);
  long r = gmem_map(reinterpret_cast<uint64_t>(g_win) + at, len, gprot, gflags, hfd, static_cast<long>(off));
  if (r < 0) return r == GMEM_EWXUNION ? EACCES : static_cast<int>(-r);
  *ret = at;
  return 0;
}

class Delegator final : public FEXCore::SignalDelegator {}; // FEXCore only needs the object, we install our own handlers

// Guest dword at g: dies outside the window, false when the 4K page is not readable.
bool fetch32(uint64_t g, uint32_t* v) {
  const void* p = guest_ptr(g, 4);
  if (gmem_check(reinterpret_cast<uint64_t>(p), 4, GMEM_PROT_READ) != 0) return false;
  GuestMemAccess ma(g, 4);
  memcpy(v, p, 4);
  return true;
}

struct SysResult {
  int err;
  uint64_t ret;
  uint64_t ret2; // second result register (pipe)
};

// fd 0 to 2, or a guest fd duplicated from one: its file description is the harness's own stdio.
bool shares_stdio(uint64_t fd) { return fd < 3 || (fd < sizeof g_stdio_dup && g_stdio_dup[fd]); }

// True if `path` (relative to dirfd, or the cwd) names an entry of /dev/fd, directly or through symlinks: opening one shares a stdio description.
bool opens_dev_fd(const char* path, int dirfd, int depth = 0) {
  char full[2048], dir[PATH_MAX], res[PATH_MAX], link[1024], tgt[2048];
  if (path[0] != '/' && dirfd != AT_FDCWD) {
    if (fcntl(dirfd, F_GETPATH, dir) != 0) return false;
    snprintf(full, sizeof full, "%s/%s", dir, path);
  } else {
    snprintf(full, sizeof full, "%s", path);
  }
  const char* slash = strrchr(full, '/');
  const int dlen = slash ? static_cast<int>(slash - full) + 1 : 0; // the directory part, with its slash
  snprintf(dir, sizeof dir, "%.*s", dlen ? dlen : 1, dlen ? full : ".");
  if (realpath(dir, res) && strcmp(res, "/dev/fd") == 0) return true;
  if (depth >= 8) return true; // the kernel follows up to 32 hops: a chain this long is refused, not trusted
  const ssize_t n = readlink(full, link, sizeof link - 1);
  if (n <= 0) return false;
  link[n] = 0;
  if (link[0] == '/') snprintf(tgt, sizeof tgt, "%s", link); else snprintf(tgt, sizeof tgt, "%.*s%s", dlen, full, link);
  return opens_dev_fd(tgt, AT_FDCWD, depth + 1);
}

// Records a new host fd as the guest's; the fd is closed and EMFILE returned when the table has no slot for it.
int own_fd(int hfd, uint64_t* ret) {
  if (static_cast<size_t>(hfd) >= sizeof g_fds) {
    close(hfd);
    return EMFILE;
  }
  g_fds[hfd] = true;
  g_stdio_dup[hfd] = false;
  *ret = static_cast<uint64_t>(hfd);
  return 0;
}

// The guest's int fd argument: the low 32 bits, as the kernel reads an int.
uint64_t fdarg(uint64_t a) { return static_cast<uint32_t>(a); }

// The x86_64 guest's struct stat is the host's 144-byte 64-bit-inode one; these offsets are the public struct stat layout.
static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_ino) == 8 && offsetof(struct stat, st_atimespec) == 32 &&
              offsetof(struct stat, st_birthtimespec) == 80 && offsetof(struct stat, st_size) == 96 && offsetof(struct stat, st_blksize) == 112 &&
              offsetof(struct stat, st_qspare) == 128, "host struct stat is not the x86_64 Darwin layout");

// Host timeval to the guest's: two longs of the guest's width (the caller checked the range).
void put_timeval(uint64_t g, const struct timeval& tv) {
  if (g_is32) {
    const int32_t w[2] = {static_cast<int32_t>(tv.tv_sec), static_cast<int32_t>(tv.tv_usec)};
    GuestMemAccess ma(g, sizeof w);
    memcpy(guest_ptr(g, sizeof w), w, sizeof w);
  } else {
    const int64_t w[2] = {tv.tv_sec, tv.tv_usec}; // tv_usec is an int: the high half of its slot is zero
    GuestMemAccess ma(g, sizeof w);
    memcpy(guest_ptr(g, sizeof w), w, sizeof w);
  }
}

// The i386 guest's 108-byte struct stat (64-bit inode): the host's fields in order, 32-bit time_t, 8-byte fields 4-aligned.
constexpr uint64_t kSt32Size = 108, kSt32Dev = 0, kSt32Mode = 4, kSt32Nlink = 6, kSt32Ino = 8, kSt32Uid = 16, kSt32Gid = 20, kSt32Rdev = 24,
                   kSt32Atime = 28, kSt32Mtime = 36, kSt32Ctime = 44, kSt32Btime = 52, kSt32Size64 = 60, kSt32Blocks = 68,
                   kSt32Blksize = 76, kSt32Flags = 80, kSt32Gen = 84, kSt32Lspare = 88, kSt32Qspare = 92;

// Copies a host struct stat to guest memory at g: EFAULT if the guest range is not writable.
int put_stat(uint64_t g, const struct stat& st) {
  if (!g_is32) {
    if (!guest_ok(g, sizeof st, GMEM_PROT_WRITE)) return EFAULT;
    GuestMemAccess ma(g, sizeof st);
    memcpy(guest_ptr(g, sizeof st), &st, sizeof st);
    return 0;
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
  GuestMemAccess ma(g, sizeof b);
  memcpy(guest_ptr(g, sizeof b), b, sizeof b);
  return 0;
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
    else { GuestMemAccess ma(a1, a2); n = write(fd, guest_ptr(a1, a2), a2); }
    if (n < 0) err = errno; else ret = n;
    break;
  case kSysRead:
    if ((fd = host_fd(a0, 1)) < 0) {
      err = EBADF;
      break;
    }
    if (!a2) n = 0;
    else if (!guest_ok(a1, a2, GMEM_PROT_WRITE)) { n = -1; errno = EFAULT; }
    else { GuestMemAccess ma(a1, a2); n = read(fd, guest_ptr(a1, a2), a2); }
    if (n < 0) err = errno; else ret = n;
    break;
  case kSysOpen: {
    char path[1024];
    if ((err = guest_path(a0, path, sizeof path))) break;
    if (opens_dev_fd(path, AT_FDCWD)) { // a /dev/fd entry shares one of the harness's own descriptions
      err = EACCES;
      break;
    }
    fd = open(path, static_cast<int>(a1), static_cast<mode_t>(a2));
    if (fd < 0) err = errno; else err = own_fd(fd, &ret);
    break;
  }
  case kSysClose:
    if ((fd = host_fd(a0, 0)) < 0) {
      err = EBADF; // the stdio fds are the harness's own
      break;
    }
    g_fds[fd] = false;
    g_stdio_dup[fd] = false;
    if (close(fd) != 0) err = errno;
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
    if ((err = guest_path(a1, path, sizeof path))) break;
    int dirfd = AT_FDCWD; // Darwin's AT_FDCWD is -2; an absolute path ignores the directory fd
    if (path[0] != '/' && static_cast<int32_t>(a0) != AT_FDCWD && (dirfd = host_fd(fdarg(a0), 0)) < 0) {
      err = EBADF;
      break;
    }
    if (opens_dev_fd(path, dirfd)) {
      err = EACCES;
      break;
    }
    fd = openat(dirfd, path, static_cast<int>(a2), static_cast<mode_t>(a3));
    if (fd < 0) err = errno; else err = own_fd(fd, &ret);
    break;
  }
  case kSysUnlink: case kSysChdir: case kSysAccess: {
    char path[1024];
    if ((err = guest_path(a0, path, sizeof path))) break;
    const int r = nr == kSysUnlink ? unlink(path) : nr == kSysChdir ? chdir(path) : access(path, static_cast<int>(a1));
    if (r != 0) err = errno;
    break;
  }
  case kSysKill: {
    // A guest may probe any pid (signal 0) but signal only itself; the harness is not a sandbox, this just keeps kill(-1, sig) off the host.
    if (a2 != 1) die("unsupported guest kill without POSIX semantics at %s 0x%llx", g_is32 ? "eip" : "rip", (unsigned long long)pc);
    const int32_t pid = static_cast<int32_t>(a0), sig = static_cast<int32_t>(a1);
    if (sig < 0 || sig >= 32) err = EINVAL;
    else if (sig != 0 && pid != getpid()) err = EPERM;
    else if (kill(pid, sig) != 0) err = errno;
    break;
  }
  case kSysDup:
    if ((fd = host_fd(fdarg(a0), 7)) < 0) {
      err = EBADF;
      break;
    }
    {
      const bool alias = shares_stdio(fdarg(a0));
      fd = dup(fd);
      if (fd < 0) err = errno; else if (!(err = own_fd(fd, &ret))) g_stdio_dup[fd] = alias;
    }
    break;
  case kSysDup2: {
    const uint64_t to = fdarg(a1);
    // the target must be a guest fd or an unused number: it may not replace a host fd the guest did not open
    if ((fd = host_fd(fdarg(a0), 7)) < 0 || to < 3 || to >= sizeof g_fds || (!g_fds[to] && fcntl(static_cast<int>(to), F_GETFD) != -1)) {
      err = EBADF;
      break;
    }
    const bool alias = shares_stdio(fdarg(a0));
    if (dup2(fd, static_cast<int>(to)) < 0) err = errno; else { g_fds[to] = true; g_stdio_dup[to] = alias; ret = to; }
    break;
  }
  case kSysPipe: {
    int p[2];
    if (pipe(p) != 0) {
      err = errno;
      break;
    }
    if ((err = own_fd(p[0], &ret))) {
      close(p[1]);
      break;
    }
    if ((err = own_fd(p[1], &ret2))) {
      g_fds[p[0]] = false;
      close(p[0]);
    }
    break;
  }
  case kSysPread: case kSysPwrite: {
    const bool rd = nr == kSysPread;
    if ((fd = host_fd(fdarg(a0), rd ? 1 : 6)) < 0) {
      err = EBADF;
      break;
    }
    if (!a2) n = 0;
    else if (!guest_ok(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ)) { n = -1; errno = EFAULT; }
    else {
      GuestMemAccess ma(a1, a2);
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
    if ((err = guest_path(a0, path, sizeof path))) break;
    if ((nr == kSysStat ? stat(path, &st) : lstat(path, &st)) != 0) err = errno; else err = put_stat(a1, st);
    break;
  }
  case kSysGettimeofday: {
    if (a2) die("unsupported guest gettimeofday with a third argument at %s 0x%llx", g_is32 ? "eip" : "rip", (unsigned long long)pc);
    struct timeval tv;
    int32_t tz[2];
    const uint64_t tvlen = g_is32 ? 8 : 16;
    if ((a0 && !guest_ok(a0, tvlen, GMEM_PROT_WRITE)) || (a1 && !guest_ok(a1, sizeof tz, GMEM_PROT_WRITE))) {
      err = EFAULT;
      break;
    }
    struct timezone htz;
    if (gettimeofday(&tv, &htz) != 0) {
      err = errno;
      break;
    }
    if (a0) put_timeval(a0, tv);
    if (a1) {
      tz[0] = htz.tz_minuteswest;
      tz[1] = htz.tz_dsttime;
      GuestMemAccess ma(a1, sizeof tz);
      memcpy(guest_ptr(a1, sizeof tz), tz, sizeof tz);
    }
    break;
  }
  case kSysIoctl: {
    // Only the plain fd controls below; the number encodes direction and argument size (IOC_VOID, IOC_OUT, IOC_IN).
    const uint32_t cmd = static_cast<uint32_t>(a1);
    // FIONBIO sets O_NONBLOCK on the description; FIOCLEX and FIONCLEX are F_SETFD, refused on stdio too
    if ((fd = host_fd(fdarg(a0), cmd == kFioclex || cmd == kFionclex ? 0 : 7)) < 0 || (cmd == kFionbio && shares_stdio(fdarg(a0)))) {
      err = EBADF;
      break;
    }
    if (cmd != kFionread && cmd != kFionbio && cmd != kFioclex && cmd != kFionclex && cmd != kTiocgwinsz)
      die("unsupported guest ioctl 0x%x at %s 0x%llx", cmd, g_is32 ? "eip" : "rip", (unsigned long long)pc);
    const uint32_t len = (cmd >> 16) & 0x1fff;
    const bool in = cmd & 0x80000000u, out = cmd & 0x40000000u;
    uint8_t tmp[16] = {};
    if (len > sizeof tmp) die("ioctl argument too large");
    if (in) {
      if (!guest_ok(a2, len, GMEM_PROT_READ)) {
        err = EFAULT;
        break;
      }
      GuestMemAccess ma(a2, len);
      memcpy(tmp, guest_ptr(a2, len), len);
    }
    if (ioctl(fd, cmd, tmp) != 0) {
      err = errno;
    } else if (out) {
      if (!guest_ok(a2, len, GMEM_PROT_WRITE)) err = EFAULT;
      else { GuestMemAccess ma(a2, len); memcpy(guest_ptr(a2, len), tmp, len); }
    }
    break;
  }
  case kSysFcntl: {
    const int cmd = static_cast<int>(a1);
    if (cmd != F_DUPFD && cmd != F_DUPFD_CLOEXEC && cmd != F_GETFD && cmd != F_SETFD && cmd != F_GETFL && cmd != F_SETFL && cmd != F_GETPATH)
      die("unsupported guest fcntl command %d at %s 0x%llx", cmd, g_is32 ? "eip" : "rip", (unsigned long long)pc);
    // the harness's own stdio descriptions (fd 0 to 2 and guest dups of them) keep their flags
    if ((fd = host_fd(fdarg(a0), cmd == F_SETFD || cmd == F_SETFL ? 0 : 7)) < 0 || (cmd == F_SETFL && shares_stdio(fdarg(a0)))) {
      err = EBADF;
      break;
    }
    if (cmd == F_GETPATH) {
      char path[1024];
      if (fcntl(fd, F_GETPATH, path) != 0) {
        err = errno;
      } else if (!guest_ok(a2, strlen(path) + 1, GMEM_PROT_WRITE)) {
        err = EFAULT;
      } else {
        const size_t plen = strlen(path) + 1;
        GuestMemAccess ma(a2, plen);
        memcpy(guest_ptr(a2, plen), path, plen);
      }
      break;
    }
    const int r = fcntl(fd, cmd, static_cast<int>(a2));
    if (r < 0) err = errno;
    else if (cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {
      const bool alias = shares_stdio(fdarg(a0));
      if (!(err = own_fd(r, &ret))) g_stdio_dup[r] = alias;
    }
    else ret = static_cast<uint64_t>(r);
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
    uint64_t at = 0;
    err = guest_mmap(a0, a1, a2, a3, static_cast<int32_t>(a4), static_cast<int64_t>(a5), &at);
    ret = at;
    break;
  }
  case kSysMunmap: {
    if ((a0 & (GMEM_PAGE - 1)) || a1 == 0 || !in_window(a0, (a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1))) {
      err = EINVAL;
      break;
    }
    long r = gmem_unmap(reinterpret_cast<uint64_t>(g_win) + a0, (a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1));
    if (r < 0) err = static_cast<int>(-r);
    break;
  }
  case kSysSelect: {
    // only select(0, 0, 0, 0, &tv): the sleep libSystem's nanosleep is built on; tv is two longs of the guest's width
    if (a0 || a1 || a2 || a3 || !a4) die("unsupported guest select at %s 0x%llx (only a pure timeout)", g_is32 ? "eip" : "rip", (unsigned long long)pc);
    const uint64_t tvlen = g_is32 ? 8 : 16;
    if (!guest_ok(a4, tvlen, GMEM_PROT_READ)) {
      err = EFAULT;
      break;
    }
    struct timeval tv;
    if (g_is32) {
      int32_t tvw[2];
      { GuestMemAccess ma(a4, tvlen); memcpy(tvw, guest_ptr(a4, tvlen), sizeof tvw); }
      tv.tv_sec = static_cast<time_t>(tvw[0]);
      tv.tv_usec = static_cast<suseconds_t>(tvw[1]);
    } else {
      int64_t tvw[2];
      { GuestMemAccess ma(a4, tvlen); memcpy(tvw, guest_ptr(a4, tvlen), sizeof tvw); }
      tv.tv_sec = static_cast<time_t>(tvw[0]);
      tv.tv_usec = static_cast<suseconds_t>(static_cast<int32_t>(tvw[1]));
    }
    if (select(0, nullptr, nullptr, nullptr, &tv) != 0) err = errno;
    break;
  }
  case kSysMprotect: {
    if (g_macho) { // gmem keeps 4K page semantics; X never reaches the host
      if ((a2 & ~7ull) || ((a2 & 2) && (a2 & 4))) {
        err = EINVAL;
        break;
      }
      const uint64_t plen = (a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1); // Darwin rounds up; length 0 succeeds
      if ((a0 & (GMEM_PAGE - 1)) || plen < a1) {
        err = EINVAL;
        break;
      }
      if (!plen) break;
      if (!in_window(a0, plen)) {
        err = ENOMEM;
        break;
      }
      long r = gmem_protect(reinterpret_cast<uint64_t>(g_win) + a0, plen, static_cast<unsigned>(a2 & 3) | (a2 & 4 ? GMEM_PROT_READ : 0));
      if (r < 0) err = static_cast<int>(-r);
      break;
    }
    // The host page is 16 KiB: a 4 KiB guest subrange cannot be protected by the host.
    if (mprotect(guest_ptr(a0, a1), a1, static_cast<int>(a2)) != 0) {
      err = errno;
      fprintf(stderr, "fex_host: host mprotect(guest 0x%llx, 0x%llx) failed: %s (host page is 0x%zx)\n",
              (unsigned long long)a0, (unsigned long long)a1, strerror(err), kHostPage);
    }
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

class Syscalls final : public FEXCore::HLE::SyscallHandler {
public:
  // i386 Darwin `int 0x80`: eax = BSD number, arguments from esp+4 (64-bit ones as two dwords, low first),
  // result in eax (edx = high half), error = CF plus errno in eax. Convention details: mkguest.py.
  void HandleSyscall32(FEXCore::Core::CpuStateFrame* Frame) {
    auto& s = Frame->State;
    const uint32_t nr = static_cast<uint32_t>(s.gregs[FEXCore::X86State::REG_RAX]);
    const uint64_t esp = static_cast<uint32_t>(s.gregs[FEXCore::X86State::REG_RSP]);
    ++g_syscalls;
    // stack words per call; a number outside this table is refused before any argument is read
    unsigned nwords;
    switch (nr) {
    case kSysExit: case kSysClose: case kSysUnlink: case kSysChdir: case kSysDup: nwords = 1; break;
    case kSysGetpid: case kSysGetuid: case kSysGeteuid: case kSysGetgid: case kSysGetegid: case kSysGetppid: case kSysPipe: nwords = 0; break;
    case kSysMunmap: case kSysAccess: case kSysDup2: case kSysStat: case kSysFstat: case kSysLstat: nwords = 2; break;
    case kSysRead: case kSysWrite: case kSysOpen: case kSysMprotect: case kSysKill: case kSysIoctl: case kSysFcntl: case kSysGettimeofday:
      nwords = 3;
      break;
    case kSysLseek: case kSysOpenat: nwords = 4; break;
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
    s.rip += 2; // step over the 2-byte `int 0x80`
  }

  void HandleSyscall(FEXCore::Core::CpuStateFrame* Frame) override {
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

  FEXCore::HLE::ExecutableRangeInfo QueryGuestExecutableRange(FEXCore::Core::InternalThreadState*, uint64_t) override {
    return {0, g_win_size, true};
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

// Darwin reports a protection fault as BUS_ADRALN too. A plain load or store never faults on alignment, so it is a retry after a backpatch.
bool is_plain_ldst(uint32_t i) {
  return (i & 0x3B000000) == 0x39000000 || (i & 0x3B200000) == 0x38000000 || (i & 0x3B200C00) == 0x38200800 || (i & 0x3A000000) == 0x28000000;
}

bool is_mixed_page(uint64_t addr) {
  unsigned u = 0, inter = 0;
  return gmem_host_prot(addr, &u, &inter) == 0 && u != inter;
}

// A host fault while running translated code, or a runaway guest (SIGALRM): fatal, exit 70.
void on_signal(int sig, siginfo_t* si, void* uc) {
  if (sig == SIGALRM) {
    put("fex_host: guest ran too long (alarm)\n");
    _exit(70);
  }
  auto* ctx = static_cast<ucontext_t*>(uc);
  const uint64_t pc = ctx->uc_mcontext->__ss.__pc;
  const uint64_t addr = reinterpret_cast<uint64_t>(si->si_addr);
  const uint64_t base = reinterpret_cast<uint64_t>(g_win);
  if ((sig == SIGSEGV || sig == SIGBUS) && g_ctx && g_ctx->IsAddressInCodeBuffer(g_thread, pc)) {
    bool mixed = false;
    if (g_macho && addr >= base && addr - base < g_win_size) {
      mixed = is_mixed_page(addr);
      if (!mixed && (addr & (kHostPage - 1)) >= kHostPage - 32 && addr - base + kHostPage < g_win_size)
        mixed = is_mixed_page(addr + kHostPage);
    }
    if (mixed) {
      const uint32_t insn = *reinterpret_cast<const uint32_t*>(pc);
      const EmuResult res = emu_mixed_access(insn, &ctx->uc_mcontext->__ss, &ctx->uc_mcontext->__ns);
      if (res == EmuResult::kEmulated) return;
      if (res == EmuResult::kNotDecoded) {
        put("fex_host: unsupported arm64 insn ");
        puthex(insn);
        put(" on mixed 4K page\n");
      }
    } else if (sig == SIGBUS && si->si_code == BUS_ADRALN && !is_plain_ldst(*reinterpret_cast<const uint32_t*>(pc))) {
      // x86 allows misaligned accesses; the JIT's atomic ones (stlr, ldapr) fault on them, as on Linux where FEX backpatches or emulates them.
      static_assert(offsetof(__darwin_arm_thread_state64, __sp) == 31 * sizeof(uint64_t), "x0..x30 and sp must be contiguous");
      auto* gprs = reinterpret_cast<uint64_t*>(&ctx->uc_mcontext->__ss.__x[0]);
      if (auto skip = FEXCore::ArchHelpers::Arm64::HandleUnalignedAccess(g_thread, FEXCore::ArchHelpers::Arm64::UnalignedHandlerType::HalfBarrier, pc, gprs)) {
        ctx->uc_mcontext->__ss.__pc = pc + *skip;
        return;
      }
    }
  }
  if (sig == SIGILL) {
    put("fex_host: host illegal instruction at pc ");
    puthex(pc);
    put("\n");
    _exit(70);
  }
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

// Return address for main: exit(eax). x86_64: mov edi,eax; mov eax,0x2000001; syscall; ud2.
// i386: push eax; push eax (the dummy return slot); mov eax,1; int 0x80; ud2 (public encodings).
void map_glue() {
  static const uint8_t code64[] = {0x89, 0xc7, 0xb8, 0x01, 0x00, 0x00, 0x02, 0x0f, 0x05, 0x0f, 0x0b};
  static const uint8_t code32[] = {0x50, 0x50, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xcd, 0x80, 0x0f, 0x0b};
  static_assert(sizeof code32 == sizeof code64, "both glues are copied with one length");
  const uint64_t glue = g_is32 ? kGlue32 : kGlue;
  long r = gmem_map(reinterpret_cast<uint64_t>(g_win) + glue, GMEM_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map start glue failed (%ld)", r);
  memcpy(g_win + glue, g_is32 ? code32 : code64, sizeof code64);
  if (gmem_protect(reinterpret_cast<uint64_t>(g_win) + glue, GMEM_PAGE, GMEM_PROT_READ) < 0) die("protect start glue failed");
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
  static struct macho_image img, libs[MACHO_MAX_DEPS];
  const struct macho_image* lib_ptrs[MACHO_MAX_DEPS];
  macho_die_status = 70; // a refused image is a harness failure, not a guest exit status
  const struct macho_arch* arch = g_is32 ? &macho_arch_i386 : &macho_arch_x86_64_fex;
  const uint64_t base = reinterpret_cast<uint64_t>(g_win);
  macho_map_image_as(arch, base, path, &img);
  for (int i = 0; i < img.ndeps; i++) {
    for (int j = 0; j < i; j++) {
      if (strcmp(img.deps[i], img.deps[j]) == 0) die("duplicate dependency %s", img.deps[i]);
    }
    if (strcmp(img.deps[i], "/usr/lib/libSystem.B.dylib") != 0 || !g_libsystem) die("no mapping for dependency %s", img.deps[i]);
    if (access(g_libsystem, R_OK) != 0) die("cannot open --libsystem %s: %s", g_libsystem, strerror(errno));
    macho_map_image_as(arch, base, g_libsystem, &libs[i]);
    binder_link(&libs[i], nullptr, 0);
    lib_ptrs[i] = &libs[i];
    report_span("libsystem", libs[i]);
  }
  binder_link(&img, lib_ptrs, img.ndeps);
  report_span("exe", img);
  g_mmap_next = g_is32 ? kMmap32Lo : kMmapLo;
  g_mmap_hi = g_is32 ? kMmap32Hi : kMmapHi;
  const uint64_t lo = g_is32 ? kStack32Lo : kStack64Lo, hi = g_is32 ? kStack32Hi : kStack64Hi;
  r = gmem_map(base + lo, hi - lo, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map stack failed (%ld)", r);
  map_glue();
  build_start(path, g_gargc, g_gargv);
  if (gmem_set_strict(1) < 0) die("gmem_set_strict failed");
  fprintf(stderr, "fex_host: window 0x%llx\n", (unsigned long long)base);
  return img.entry;
}

} // namespace

int main(int argc, char** argv) {
  const char* image = nullptr;
  const char* mode = "x86_64";
  int i = 1;
  for (; i < argc && argv[i][0] == '-' && argv[i][1] == '-'; i += 2) {
    if (i + 1 >= argc) die("usage: fex_host [--mode i386|x86_64] [--libsystem DYLIB] [--alarm SECONDS] IMAGE [GUEST ARGS...]");
    if (strcmp(argv[i], "--mode") == 0) {
      mode = argv[i + 1];
    } else if (strcmp(argv[i], "--libsystem") == 0) {
      g_libsystem = argv[i + 1];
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
  if (!image || (strcmp(mode, "i386") != 0 && strcmp(mode, "x86_64") != 0)) die("usage: fex_host [--mode i386|x86_64] [--libsystem DYLIB] [--alarm SECONDS] IMAGE [GUEST ARGS...]");
  g_is32 = strcmp(mode, "i386") == 0;
  const bool macho = is_macho(image);
  g_macho = macho;
  if (g_gargc > 1 && !macho) die("guest arguments are for Mach-O guests only");
  if (g_libsystem && !macho) die("--libsystem is for Mach-O guests only");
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
    sp = g_start.sp;
  } else {
    // Guest window: reserve, align to 4 GiB, keep inaccessible until the image and stack are mapped.
    void* raw = mmap(nullptr, kWindowSize + kWindowAlign, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (raw == MAP_FAILED) die("reserve guest window: %s", strerror(errno));
    g_win = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(raw) + kWindowAlign - 1) & ~(kWindowAlign - 1));
    FEXCore::GuestBase = reinterpret_cast<uint64_t>(g_win);
    load_image(image);
  }

  LogMan::Throw::InstallHandler([](const char* msg) { die("FEXCore assert: %s", msg); });
  LogMan::Msg::InstallHandler([](LogMan::DebugLevels, const char* msg) { fprintf(stderr, "fex_host: FEXCore: %s\n", msg); });

  FEXCore::Config::Initialize();
  FEXCore::Config::Load();
  FEXCore::Config::Set(FEXCore::Config::CONFIG_IS64BIT_MODE, g_is32 ? "0" : "1");

  auto ctx = FEXCore::Context::Context::CreateNewContext(host_features());
  g_ctx = ctx.get();
  static Delegator delegator;
  static Syscalls syscalls;
  g_ctx->SetSignalDelegator(&delegator);
  g_ctx->SetSyscallHandler(&syscalls);
  if (!g_ctx->InitCore()) die("FEXCore InitCore failed");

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

  static FEXCore::Core::CPUState::gdt_segment gdt[32];
  auto* frame = g_thread->CurrentFrame;
  frame->State.segment_arrays[FEXCore::Core::CPUState::SEGMENT_ARRAY_INDEX_GDT] = &gdt[0];
  frame->State.segment_arrays[FEXCore::Core::CPUState::SEGMENT_ARRAY_INDEX_LDT] = &gdt[0];
  frame->State.cs_idx = FEXCore::Core::CPUState::DEFAULT_USER_CS << 3;
  auto* cs = FEXCore::Core::CPUState::GetSegmentFromIndex(frame->State, frame->State.cs_idx);
  FEXCore::Core::CPUState::SetGDTBase(cs, 0);
  FEXCore::Core::CPUState::SetGDTLimit(cs, 0xFFFFFu);
  frame->State.cs_cached = FEXCore::Core::CPUState::CalculateGDTBase(*cs);
  cs->L = g_is32 ? 0 : 1; // L=1 D=0 is a 64-bit code segment, L=0 D=1 a 32-bit one
  cs->D = g_is32 ? 1 : 0;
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
