// SPDX-License-Identifier: GPL-3.0-or-later
// Runs an x86_64 or i386 guest through FEXCore's JIT on arm64 macOS; guest syscalls are Darwin (see mkguest.py).
// Usage: fex_host [--mode i386|x86_64] IMAGE (flat x86_64, or a Mach-O mapped through gmem; default x86_64).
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
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

extern "C" {
#include "gmem.h"
#include "macho_map.h"
}

namespace {

constexpr uint64_t kWindowSize = 1ull << 36; // 64 GiB of reserved, inaccessible address space
constexpr uint64_t kWindowAlign = 1ull << 32;
constexpr uint64_t kWindow32 = 1ull << 32; // an i386 guest sees 4 GiB
constexpr uint64_t kGuardBelow = 1ull << 20;
constexpr uint64_t kStack32Lo = 0xB0000000, kStack32Hi = 0xB0100000; // i386 Mach-O guest stack
constexpr uint64_t kStack64Lo = 0x200000000, kStack64Hi = 0x200100000; // x86_64 Mach-O guest stack
constexpr uint64_t kGuestLoad = 0x10000;
constexpr uint64_t kStackLo = 0x100000, kStackHi = 0x200000;
constexpr size_t kHostPage = 0x4000;

constexpr uint64_t kSysExit = 0x2000001, kSysWrite = 0x2000004, kSysMprotect = 0x200004a;
constexpr uint32_t kBsdExit = 1, kBsdWrite = 4, kBsdLseek = 199; // i386 `int 0x80` numbers (no class prefix)

FEXCore::Context::Context* g_ctx;
FEXCore::Core::InternalThreadState* g_thread;
uint8_t* g_win;
uint64_t g_win_size = kWindowSize;
bool g_is32; // i386 guest
bool g_gmem; // the window is owned by gmem (Mach-O mode), so protections go through gmem_protect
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

// Guest address -> host pointer if [g, g+len) lies in the window, else dies.
void* guest_ptr(uint64_t g, uint64_t len) {
  if (g >= g_win_size || len > g_win_size - g) {
    die("guest address range 0x%llx+0x%llx is outside the guest window", (unsigned long long)g, (unsigned long long)len);
  }
  return g_win + g;
}

class Delegator final : public FEXCore::SignalDelegator {}; // FEXCore only needs the object, we install our own handlers

// Guest dword at g: dies outside the window, false when the 4K page is not readable.
bool fetch32(uint64_t g, uint32_t* v) {
  const void* p = guest_ptr(g, 4);
  if (gmem_check(reinterpret_cast<uint64_t>(p), 4, GMEM_PROT_READ) != 0) return false;
  memcpy(v, p, 4);
  return true;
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
    if (g_is32) return HandleSyscall32(Frame);
    auto& s = Frame->State;
    const uint64_t nr = s.gregs[FEXCore::X86State::REG_RAX];
    const uint64_t a0 = s.gregs[FEXCore::X86State::REG_RDI], a1 = s.gregs[FEXCore::X86State::REG_RSI],
                   a2 = s.gregs[FEXCore::X86State::REG_RDX];
    ++g_syscalls;
    int64_t ret = 0;
    int err = 0;
    switch (nr) {
    case kSysExit:
      // 70 is the harness's own failure status, so a guest may not exit with it
      if (a0 > 255 || a0 == 70) die("guest exit status %llu is out of range or reserved", (unsigned long long)a0);
      report_and_exit(static_cast<int>(a0));
    case kSysWrite: {
      if (a0 != 1 && a0 != 2) {
        err = EBADF; // only stdout and stderr are served
        break;
      }
      ssize_t n = write(static_cast<int>(a0), guest_ptr(a1, a2), a2);
      if (n < 0) {
        err = errno;
      } else {
        ret = n;
      }
      break;
    }
    case kSysMprotect: {
      if (g_gmem) {
        // gmem keeps 4 KiB protections inside the 16 KiB host pages; a raw host mprotect would bypass its tracking.
        // Darwin mprotect: length 0 succeeds, other lengths round up to the 4 KiB page.
        if (a1 == 0) break;
        if (a1 > UINT64_MAX - 0xfff) {
          err = EINVAL;
          break;
        }
        uint64_t len = (a1 + 0xfff) & ~uint64_t{0xfff};
        long r = gmem_protect(reinterpret_cast<uint64_t>(guest_ptr(a0, len)), len, static_cast<unsigned>(a2));
        // gmem's private W+X refusal has no errno; Darwin refuses W+X with EACCES.
        if (r == GMEM_EWXUNION) err = EACCES;
        else if (r < 0) err = static_cast<int>(-r);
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
    default: die("unsupported guest syscall 0x%llx at rip 0x%llx", (unsigned long long)nr, (unsigned long long)s.rip);
    }
    uint32_t fl = g_ctx->ReconstructCompactedEFLAGS(g_thread, false, nullptr, 0);
    if (err) {
      fl |= 1u; // CF
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint64_t>(err);
    } else {
      fl &= ~1u;
      s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint64_t>(ret);
    }
    g_ctx->SetFlagsFromCompactedEFLAGS(g_thread, fl);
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
  g_gmem = true;
  static struct macho_image img;
  macho_die_status = 70; // a refused image is a harness failure, not a guest exit status
  macho_map_image_as(g_is32 ? &macho_arch_i386 : &macho_arch_x86_64_fex, reinterpret_cast<uint64_t>(g_win), path, &img);
  const uint64_t lo = g_is32 ? kStack32Lo : kStack64Lo, hi = g_is32 ? kStack32Hi : kStack64Hi;
  r = gmem_map(reinterpret_cast<uint64_t>(g_win) + lo, hi - lo, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
  if (r < 0) die("map stack failed (%ld)", r);
  return img.entry;
}

} // namespace

int main(int argc, char** argv) {
  const char* image = nullptr;
  const char* mode = "x86_64";
  if (argc == 2) {
    image = argv[1];
  } else if (argc == 4 && strcmp(argv[1], "--mode") == 0) {
    mode = argv[2];
    image = argv[3];
  }
  if (!image || (strcmp(mode, "i386") != 0 && strcmp(mode, "x86_64") != 0)) die("usage: fex_host [--mode i386|x86_64] IMAGE");
  g_is32 = strcmp(mode, "i386") == 0;
  const bool macho = is_macho(image);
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
  alarm(10); // a runaway guest exits 70 instead of hanging

  g_ctx->ExecuteThread(g_thread);
  die("guest stopped without exit");
}
