// SPDX-License-Identifier: GPL-3.0-or-later
// Runs an x86_64 or i386 guest through FEXCore's JIT on arm64 macOS; usage and notes: PROVENANCE.md, "fex_host usage".
// x86_64 is NOT a sandbox (loads and stores are unmasked); i386 is, within its guard space (see PROVENANCE.md).

#include <FEXCore/Config/Config.h>
#include <FEXCore/Core/Context.h>
#include <FEXCore/Core/CoreState.h>
#include <FEXCore/Core/HostFeatures.h>
#include <FEXCore/Core/SignalDelegator.h>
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

extern char** environ;

namespace {

constexpr uint64_t kWindowSize = 1ull << 36; // 64 GiB of reserved, inaccessible address space
constexpr uint64_t kWindowAlign = 1ull << 32;
constexpr uint64_t kWindow32 = 1ull << 32; // an i386 guest sees 4 GiB
constexpr uint64_t kGuardBelow = 1ull << 20;
constexpr uint64_t kStack32Lo = 0xB0000000, kStack32Hi = 0xB0100000; // i386 Mach-O guest stack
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
constexpr uint64_t kBsdClass = 2ull << 24;
constexpr uint32_t kBsdExit = 1, kBsdWrite = 4, kBsdLseek = 199; // i386 `int 0x80` numbers (no class prefix)
constexpr uint64_t kMapShared = 0x1, kMapPrivate = 0x2, kMapFixed = 0x10, kMapAnon = 0x1000;

FEXCore::Context::Context* g_ctx;
FEXCore::Core::InternalThreadState* g_thread;
uint8_t* g_win;
uint64_t g_win_size = kWindowSize;
bool g_is32; // i386 guest
bool g_macho; // guest memory is owned by gmem
bool g_fds[256]; // host fds the guest opened; it may use these and the stdio fds only
uint64_t g_mmap_next = kMmapLo;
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

// NUL-terminated guest string into out; 0, EFAULT (unmapped), or ENAMETOOLONG.
int guest_path(uint64_t g, char* out, size_t cap) {
  for (size_t i = 0; i < cap; ++i) {
    if (!guest_ok(g + i, 1, GMEM_PROT_READ)) return EFAULT;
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
    if (at > kMmapHi || len > kMmapHi - at) return ENOMEM;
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
  memcpy(v, p, 4);
  return true;
}

struct SysResult {
  int err;
  uint64_t ret;
};

// One Darwin BSD call, arguments already in x86_64 register order; `pc` is for the unsupported-call message.
SysResult bsd_call(uint64_t nr, const uint64_t* a, uint64_t pc) {
  const uint64_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4], a5 = a[5];
  int64_t ret = 0;
  int err = 0;
  int fd;
  ssize_t n;
  // flat guests keep the original surface: exit, write and mprotect
  if (!g_macho && nr != kSysExit && nr != kSysWrite && nr != kSysMprotect)
    die("unsupported guest syscall 0x%llx at rip 0x%llx", (unsigned long long)(kBsdClass | nr), (unsigned long long)pc);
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
    n = !a2 ? 0 : guest_ok(a1, a2, GMEM_PROT_READ) ? write(fd, guest_ptr(a1, a2), a2) : (errno = EFAULT, -1);
    if (n < 0) err = errno; else ret = n;
    break;
  case kSysRead:
    if ((fd = host_fd(a0, 1)) < 0) {
      err = EBADF;
      break;
    }
    n = !a2 ? 0 : guest_ok(a1, a2, GMEM_PROT_WRITE) ? read(fd, guest_ptr(a1, a2), a2) : (errno = EFAULT, -1);
    if (n < 0) err = errno; else ret = n;
    break;
  case kSysOpen: {
    char path[1024];
    if ((err = guest_path(a0, path, sizeof path))) break;
    fd = open(path, static_cast<int>(a1), static_cast<mode_t>(a2));
    if (fd < 0) {
      err = errno;
    } else if (static_cast<size_t>(fd) >= sizeof g_fds) {
      close(fd);
      err = EMFILE;
    } else {
      g_fds[fd] = true;
      ret = fd;
    }
    break;
  }
  case kSysClose:
    if ((fd = host_fd(a0, 0)) < 0) {
      err = EBADF; // the stdio fds are the harness's own
      break;
    }
    g_fds[fd] = false;
    if (close(fd) != 0) err = errno;
    break;
  case kSysGetpid: ret = getpid(); break;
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
    ret = static_cast<int64_t>(at);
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
    // only select(0, 0, 0, 0, &tv): the sleep libSystem's nanosleep is built on
    if (a0 || a1 || a2 || a3 || !a4) die("unsupported guest select at rip 0x%llx (only a pure timeout)", (unsigned long long)pc);
    if (!guest_ok(a4, 16, GMEM_PROT_READ)) {
      err = EFAULT;
      break;
    }
    int64_t tvw[2];
    memcpy(tvw, guest_ptr(a4, 16), sizeof tvw);
    struct timeval tv;
    tv.tv_sec = static_cast<time_t>(tvw[0]);
    tv.tv_usec = static_cast<suseconds_t>(static_cast<int32_t>(tvw[1]));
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
  default: die("unsupported guest syscall 0x%llx at rip 0x%llx", (unsigned long long)(kBsdClass | nr), (unsigned long long)pc);
  }
  return {err, static_cast<uint64_t>(ret)};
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
    uint32_t a[4] = {};
    unsigned nargs = nr == kBsdLseek ? 4 : nr == kBsdWrite ? 3 : nr == kBsdExit ? 1 : 0;
    int err = 0;
    for (unsigned i = 0; i < nargs && !err; ++i) {
      if (!fetch32(esp + 4 + 4 * i, &a[i])) err = EFAULT;
    }
    uint64_t ret = 0;
    switch (nr) {
    case kBsdExit:
      if (err) break;
      if (a[0] > 255 || a[0] == 70) die("guest exit status %u is out of range or reserved", a[0]);
      report_and_exit(static_cast<int>(a[0]));
    case kBsdWrite: {
      if (err) break;
      if (a[0] != 1 && a[0] != 2) {
        err = EBADF;
        break;
      }
      void* p = guest_ptr(a[1], a[2]);
      if (a[2] && gmem_check(reinterpret_cast<uint64_t>(p), a[2], GMEM_PROT_READ) != 0) {
        err = EFAULT;
        break;
      }
      ssize_t n = write(static_cast<int>(a[0]), p, a[2]);
      if (n < 0) {
        err = errno;
      } else {
        ret = static_cast<uint64_t>(n);
      }
      break;
    }
    case kBsdLseek: {
      if (err) break;
      if (a[0] != 1 && a[0] != 2) {
        err = EBADF;
        break;
      }
      off_t r = lseek(static_cast<int>(a[0]), static_cast<off_t>((static_cast<uint64_t>(a[2]) << 32) | a[1]), static_cast<int>(a[3]));
      if (r < 0) {
        err = errno;
      } else {
        ret = static_cast<uint64_t>(r);
      }
      break;
    }
    default: die("unsupported guest syscall 0x%x at eip 0x%llx", nr, (unsigned long long)s.rip);
    }
    uint32_t fl = g_ctx->ReconstructCompactedEFLAGS(g_thread, false, nullptr, 0);
    if (err) {
      fl |= 1u;
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(err);
    } else {
      fl &= ~1u;
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(ret);
      if (nr == kBsdLseek) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);
    }
    g_ctx->SetFlagsFromCompactedEFLAGS(g_thread, fl);
    s.rip += 2; // step over the 2-byte `int 0x80`
  }

  void HandleSyscall(FEXCore::Core::CpuStateFrame* Frame) override {
    auto& s = Frame->State;
    const uint64_t nr = s.gregs[FEXCore::X86State::REG_RAX];
    const uint64_t a[6] = {s.gregs[FEXCore::X86State::REG_RDI], s.gregs[FEXCore::X86State::REG_RSI], s.gregs[FEXCore::X86State::REG_RDX],
                           s.gregs[FEXCore::X86State::REG_R10], s.gregs[FEXCore::X86State::REG_R8], s.gregs[FEXCore::X86State::REG_R9]};
    ++g_syscalls;
    if ((nr >> 24) != 2) die("unsupported guest syscall 0x%llx at rip 0x%llx", (unsigned long long)nr, (unsigned long long)s.rip);
    const SysResult r = bsd_call(nr & 0xffffff, a, s.rip);
    set_carry(r.err != 0);
    s.gregs[FEXCore::X86State::REG_RAX] = r.err ? static_cast<uint64_t>(r.err) : r.ret;
    s.rip += 2; // step over the 2-byte `syscall`, the HLE contract Darling's adapter follows
  }

  FEXCore::HLE::ExecutableRangeInfo QueryGuestExecutableRange(FEXCore::Core::InternalThreadState*, uint64_t) override {
    return {0, g_win_size, true};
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

// A host fault while running translated code, or a runaway guest (SIGALRM): fatal, exit 70.
void on_signal(int sig, siginfo_t* si, void* uc) {
  if (sig == SIGALRM) {
    put("fex_host: guest ran too long (alarm)\n");
    _exit(70);
  }
  const auto* ctx = static_cast<ucontext_t*>(uc);
  const uint64_t pc = ctx->uc_mcontext->__ss.__pc;
  if (sig == SIGILL) {
    put("fex_host: host illegal instruction at pc ");
    puthex(pc);
    put("\n");
    _exit(70);
  }
  const uint64_t addr = reinterpret_cast<uint64_t>(si->si_addr);
  const uint64_t g = addr - reinterpret_cast<uint64_t>(g_win);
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

// Guest argv and the start vector for an x86_64 Mach-O: strings at the top of the stack, then
// [argc][argv..., 0][envp..., 0][apple..., 0] as the Darwin dyld start contract lays them out (no mach_header word).
void build_start(const char* exe, int argc, char** argv) {
  uint64_t top = kStack64Hi;
  auto put = [&](const char* str) -> uint64_t {
    const size_t n = strlen(str) + 1;
    if (n > kStartBudget || kStack64Hi - top > kStartBudget - n) die("arguments and environment exceed %llu bytes", (unsigned long long)kStartBudget);
    top -= n;
    memcpy(g_win + top, str, n);
    return top;
  };
  std::vector<uint64_t> av, ev, pv;
  for (int i = 0; i < argc; i++) av.push_back(put(argv[i]));
  for (char** e = environ; *e; e++) ev.push_back(put(*e));
  char real[PATH_MAX];
  std::string ap = std::string("executable_path=") + (realpath(exe, real) ? real : exe);
  pv.push_back(put(ap.c_str()));
  const size_t words = 1 + av.size() + 1 + ev.size() + 1 + pv.size() + 1;
  const uint64_t sp0 = (top & ~15ull) - ((words * 8 + 15) & ~15ull);
  if (kStack64Hi - sp0 > kStartBudget) die("arguments and environment exceed %llu bytes", (unsigned long long)kStartBudget);
  uint64_t* v = reinterpret_cast<uint64_t*>(g_win + sp0);
  size_t k = 0;
  v[k++] = av.size();
  g_start.argv = sp0 + 8 * k;
  for (uint64_t a : av) v[k++] = a;
  v[k++] = 0;
  g_start.envp = sp0 + 8 * k;
  for (uint64_t a : ev) v[k++] = a;
  v[k++] = 0;
  g_start.apple = sp0 + 8 * k;
  for (uint64_t a : pv) v[k++] = a;
  v[k++] = 0;
  g_start.argc = av.size();
  // entered as main(argc, argv, envp, apple) after a call: rsp is 8 mod 16 and holds the return address, the glue
  g_start.sp = sp0 - 8;
  *reinterpret_cast<uint64_t*>(g_win + g_start.sp) = kGlue;
}

// Return address for main: exit(eax). mov edi,eax; mov eax,0x2000001; syscall; ud2 (public x86-64 encodings).
void map_glue() {
  static const uint8_t code[] = {0x89, 0xc7, 0xb8, 0x01, 0x00, 0x00, 0x02, 0x0f, 0x05, 0x0f, 0x0b};
  long r = gmem_map(reinterpret_cast<uint64_t>(g_win) + kGlue, GMEM_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map start glue failed (%ld)", r);
  memcpy(g_win + kGlue, code, sizeof code);
  if (gmem_protect(reinterpret_cast<uint64_t>(g_win) + kGlue, GMEM_PAGE, GMEM_PROT_READ) < 0) die("protect start glue failed");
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
  if (!g_is32) { // the binder is 64-bit only; i386 images have no dependencies to bind here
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
  } else if (img.ndeps) {
    die("i386 guests with dependencies are not supported");
  }
  const uint64_t lo = g_is32 ? kStack32Lo : kStack64Lo, hi = g_is32 ? kStack32Hi : kStack64Hi;
  r = gmem_map(base + lo, hi - lo, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map stack failed (%ld)", r);
  if (!g_is32) {
    map_glue();
    build_start(path, g_gargc, g_gargv);
    fprintf(stderr, "fex_host: window 0x%llx\n", (unsigned long long)base);
  }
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
  if (g_gargc > 1 && !(macho && !g_is32)) die("guest arguments are for x86_64 Mach-O guests only");
  if (g_libsystem && !(macho && !g_is32)) die("--libsystem is for x86_64 Mach-O guests only");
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
    sp = (g_is32 ? kStack32Hi : kStack64Hi) - 0x1000;
    if (!g_is32) sp = g_start.sp;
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
  if (macho && !g_is32) { // main(argc, argv, envp, apple)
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
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGSEGV, &sa, nullptr);
  sigaction(SIGBUS, &sa, nullptr);
  sigaction(SIGILL, &sa, nullptr);
  sigaction(SIGALRM, &sa, nullptr);
  alarm(g_alarm); // a runaway guest exits 70 instead of hanging

  g_ctx->ExecuteThread(g_thread);
  die("guest stopped without exit");
}
