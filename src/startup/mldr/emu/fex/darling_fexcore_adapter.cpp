#include <FEXCore/Config/Config.h>
#include <FEXCore/Core/Context.h>
#include <FEXCore/Core/CoreState.h>
#include <FEXCore/Core/HostFeatures.h>
#include <FEXCore/Core/SignalDelegator.h>
#include <FEXCore/Core/X86Enums.h>
#include <FEXCore/Debug/InternalThreadState.h>
#include <FEXCore/HLE/SyscallHandler.h>
#include <FEXCore/Utils/Allocator.h>
#include <FEXCore/Utils/LogManager.h>
#include <FEXCore/Utils/SignalScopeGuards.h>

#include "Common/HostFeatures.h"

#include <cerrno>
#include <csetjmp>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <optional>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

#include "darling_fexcore_signals.h"
#include "../emu_bridge.h"
#include "../emu_callback_frames.h"
#include "../emu_signal_checks.h"
#include "../emu_smc_table.h"
#include "../emu_x87.h"

namespace {

thread_local emu_syscall_cb_t t_syscall_cb = nullptr;
thread_local emu_syscall32_cb_t t_syscall32_cb = nullptr;
thread_local jmp_buf* t_exit_jmp = nullptr;
thread_local FEXCore::Core::InternalThreadState* t_thread_state = nullptr;

// A guest may leave a callback without returning from it: a guest longjmp (libjpeg's error_exit protocol,
// for one) to a frame of the code that made the host call. The host frames of that call (the host library,
// the callback's dispatcher) are then dead. At the guest's next syscall the thread goes back to the syscall
// handler of that host call, with the guest's state as it is, and the syscall runs there; if instead an
// outer callback returns, its own dispatcher return is taken (emu_callback_frames.h decides which).
struct NestedCallback {
  emu_callback_frame frame; // first: t_callbacks is walked as a emu_callback_frame list
  jmp_buf* caller_resume; // that host call's syscall handler, null for a callback with no guest code below it
  jmp_buf* exit_env;      // the dispatcher return of this callback
  uint64_t saved_callret_sp;
  uint64_t saved_in_syscall;
  uint32_t saved_handler_refs;
  emu_syscall_cb_t prev_cb;
  emu_syscall32_cb_t prev_cb32;
  jmp_buf* prev_exit_jmp;
};
thread_local NestedCallback* t_callbacks = nullptr;
thread_local jmp_buf* t_syscall_resume = nullptr;
// setjmp value of a callback's exit_env when a callback nested in it returned in its place.
constexpr int kReturnedFromNested = 2;

// Guest code that FEX's callback entry pushes as the return address of a guest callback: the
// FEX-reserved instruction 0F 3E, which returns from HandleCallback to the host caller.
static uint8_t* g_callback_return_stub = nullptr;
static uint8_t* g_callback_tramp32 = nullptr;
static emu_low_mmap_fn_t g_low_mmap = nullptr;
static emu_low_munmap_fn_t g_low_munmap = nullptr;

static void fex_state_to_darling(
    FEXCore::Context::Context* ctx,
    FEXCore::Core::InternalThreadState* thread,
    const FEXCore::Core::CPUState& src,
    struct emu_x86_64_state* dst) {
  dst->rax = src.gregs[FEXCore::X86State::REG_RAX];
  dst->rbx = src.gregs[FEXCore::X86State::REG_RBX];
  dst->rcx = src.gregs[FEXCore::X86State::REG_RCX];
  dst->rdx = src.gregs[FEXCore::X86State::REG_RDX];
  dst->rsi = src.gregs[FEXCore::X86State::REG_RSI];
  dst->rdi = src.gregs[FEXCore::X86State::REG_RDI];
  dst->rbp = src.gregs[FEXCore::X86State::REG_RBP];
  dst->rsp = src.gregs[FEXCore::X86State::REG_RSP];
  dst->r8  = src.gregs[FEXCore::X86State::REG_R8];
  dst->r9  = src.gregs[FEXCore::X86State::REG_R9];
  dst->r10 = src.gregs[FEXCore::X86State::REG_R10];
  dst->r11 = src.gregs[FEXCore::X86State::REG_R11];
  dst->r12 = src.gregs[FEXCore::X86State::REG_R12];
  dst->r13 = src.gregs[FEXCore::X86State::REG_R13];
  dst->r14 = src.gregs[FEXCore::X86State::REG_R14];
  dst->r15 = src.gregs[FEXCore::X86State::REG_R15];
  dst->rip = src.rip;
  dst->gs_base = src.gs_cached;
  dst->fs_base = src.fs_cached;
  dst->rflags = ctx->ReconstructCompactedEFLAGS(thread, false, nullptr, 0);
  for (int i = 0; i < 16; i++) {
    dst->xmm[i][0] = src.xmm.sse.data[i][0];
    dst->xmm[i][1] = src.xmm.sse.data[i][1];
  }
}

static void darling_to_fex_state(
    FEXCore::Context::Context* ctx,
    FEXCore::Core::InternalThreadState* thread,
    const struct emu_x86_64_state* src,
    FEXCore::Core::CPUState& dst) {
  dst.gregs[FEXCore::X86State::REG_RAX] = src->rax;
  dst.gregs[FEXCore::X86State::REG_RBX] = src->rbx;
  dst.gregs[FEXCore::X86State::REG_RCX] = src->rcx;
  dst.gregs[FEXCore::X86State::REG_RDX] = src->rdx;
  dst.gregs[FEXCore::X86State::REG_RSI] = src->rsi;
  dst.gregs[FEXCore::X86State::REG_RDI] = src->rdi;
  dst.gregs[FEXCore::X86State::REG_RBP] = src->rbp;
  dst.gregs[FEXCore::X86State::REG_RSP] = src->rsp;
  dst.gregs[FEXCore::X86State::REG_R8]  = src->r8;
  dst.gregs[FEXCore::X86State::REG_R9]  = src->r9;
  dst.gregs[FEXCore::X86State::REG_R10] = src->r10;
  dst.gregs[FEXCore::X86State::REG_R11] = src->r11;
  dst.gregs[FEXCore::X86State::REG_R12] = src->r12;
  dst.gregs[FEXCore::X86State::REG_R13] = src->r13;
  dst.gregs[FEXCore::X86State::REG_R14] = src->r14;
  dst.gregs[FEXCore::X86State::REG_R15] = src->r15;
  dst.rip = src->rip;
  dst.gs_cached = src->gs_base;
  dst.fs_cached = src->fs_base;
  ctx->SetFlagsFromCompactedEFLAGS(thread, static_cast<uint32_t>(src->rflags));
  for (int i = 0; i < 16; i++) {
    dst.xmm.sse.data[i][0] = src->xmm[i][0];
    dst.xmm.sse.data[i][1] = src->xmm[i][1];
  }
}

// The registers of an i386 guest. FEXCore keeps them zero-extended to 64 bits in the same slots as the x86_64
// ones (ebx is REG_RBX and so on).
static void fex_state_to_darling32(
    FEXCore::Context::Context* ctx,
    FEXCore::Core::InternalThreadState* thread,
    const FEXCore::Core::CPUState& src,
    struct emu_i386_state* dst) {
  dst->eax = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RAX]);
  dst->ecx = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RCX]);
  dst->edx = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RDX]);
  dst->ebx = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RBX]);
  dst->esp = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RSP]);
  dst->ebp = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RBP]);
  dst->esi = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RSI]);
  dst->edi = static_cast<uint32_t>(src.gregs[FEXCore::X86State::REG_RDI]);
  dst->eip = static_cast<uint32_t>(src.rip);
  dst->eflags = ctx->ReconstructCompactedEFLAGS(thread, false, nullptr, 0);
}

static void darling_to_fex_state32(
    FEXCore::Context::Context* ctx,
    FEXCore::Core::InternalThreadState* thread,
    const struct emu_i386_state* src,
    FEXCore::Core::CPUState& dst) {
  dst.gregs[FEXCore::X86State::REG_RAX] = src->eax;
  dst.gregs[FEXCore::X86State::REG_RCX] = src->ecx;
  dst.gregs[FEXCore::X86State::REG_RDX] = src->edx;
  dst.gregs[FEXCore::X86State::REG_RBX] = src->ebx;
  dst.gregs[FEXCore::X86State::REG_RSP] = src->esp;
  dst.gregs[FEXCore::X86State::REG_RBP] = src->ebp;
  dst.gregs[FEXCore::X86State::REG_RSI] = src->esi;
  dst.gregs[FEXCore::X86State::REG_RDI] = src->edi;
  dst.rip = src->eip;
  ctx->SetFlagsFromCompactedEFLAGS(thread, src->eflags);
}

// Whether guest stack address b lies on the stack that holds a: the same mapping, and within the largest
// stack the bridge expects (two guest stacks mapped next to each other merge into one mapping, so a
// coroutine stack right above the thread's stack is still taken for it: a documented limit).
constexpr uint64_t kMaxGuestStack = 64ull << 20;
static bool same_guest_stack(uint64_t a, uint64_t b) {
  if (b - a > kMaxGuestStack) {
    return false;
  }
  FILE* maps = std::fopen("/proc/self/maps", "re");
  if (!maps) {
    return false;
  }
  bool same = false;
  unsigned long lo, hi;
  char line[512];
  while (std::fgets(line, sizeof(line), maps)) {
    if (std::sscanf(line, "%lx-%lx", &lo, &hi) == 2 && a >= lo && a < hi) {
      same = b < hi;
      break;
    }
  }
  std::fclose(maps);
  return same;
}

// The guest ABI of the process. FEXCore decodes either 64-bit or 32-bit code per process (one config bit), so
// the first entry point that runs guest code fixes it, and the entry points of the other ABI then refuse.
enum class GuestMode { X86_64, I386 };
static GuestMode g_mode = GuestMode::X86_64;

// Called as a syscall starts: if the guest left callbacks (emu_left_callback), the syscall restarts in the
// syscall handler of the outermost one's host call, with the thread state of that host call put back.
static void leave_abandoned_callbacks(FEXCore::Core::CpuStateFrame* frame) {
  const uint64_t rsp = g_mode == GuestMode::I386
                         ? static_cast<uint32_t>(frame->State.gregs[FEXCore::X86State::REG_RSP])
                         : frame->State.gregs[FEXCore::X86State::REG_RSP];
  if (!t_callbacks || rsp < t_callbacks->frame.caller_rsp) {
    return;
  }
  auto* left = reinterpret_cast<NestedCallback*>(const_cast<emu_callback_frame*>(
      emu_left_callback(&t_callbacks->frame, rsp, darling_fex::handler_altstack(), same_guest_stack)));
  if (!left) {
    return;
  }
  if (!left->caller_resume) {
    std::fprintf(stderr, "[mldr/emu] fatal: a guest callback with no guest caller was left without returning\n");
    std::abort();
  }
  frame->State.callret_sp = left->saved_callret_sp;
  frame->InSyscallInfo = left->saved_in_syscall;
  frame->SignalHandlerRefCounter = left->saved_handler_refs;
  t_syscall_cb = left->prev_cb;
  t_syscall32_cb = left->prev_cb32;
  t_exit_jmp = left->prev_exit_jmp;
  t_callbacks = reinterpret_cast<NestedCallback*>(const_cast<emu_callback_frame*>(left->frame.outer));
  longjmp(*left->caller_resume, 1);
}

static void handle_syscall32(FEXCore::Core::CpuStateFrame* frame);
static void mark_executable_range_smc(uint64_t start, uint64_t length);

class DarlingSyscallHandler final : public FEXCore::HLE::SyscallHandler {
public:
  explicit DarlingSyscallHandler(FEXCore::Context::Context* ctx)
    : CTX(ctx) {}

  void HandleSyscall(FEXCore::Core::CpuStateFrame* Frame) override {
    if (g_mode == GuestMode::I386) {
      handle_syscall32(Frame);
      return;
    }
    leave_abandoned_callbacks(Frame);

    struct emu_x86_64_state guest{};
    fex_state_to_darling(CTX, t_thread_state, Frame->State, &guest);
    const uint64_t nr = guest.rax;

    jmp_buf resume;
    jmp_buf* const prev_resume = t_syscall_resume;
    if (setjmp(resume) != 0) {
      // A callback of this host call was left: run the syscall the guest has made since, from here.
      t_syscall_resume = prev_resume;
      return;
    }
    t_syscall_resume = &resume;
    if (t_syscall_cb) {
      t_syscall_cb(&guest);
    }
    t_syscall_resume = prev_resume;

    // rt_sigreturn of a handler that ran at a syscall return already put the frame's registers in place.
    if (!guest.frame_restored) {
      Frame->State.gregs[FEXCore::X86State::REG_RAX] = guest.rax;
      Frame->State.gs_cached = guest.gs_base;
      Frame->State.fs_cached = guest.fs_base;
      for (int i = 0; i < 16; i++) {
        Frame->State.xmm.sse.data[i][0] = guest.xmm[i][0];
        Frame->State.xmm.sse.data[i][1] = guest.xmm[i][1];
      }
    }

    if (guest.unwind_thread && t_exit_jmp) {
      longjmp(*t_exit_jmp, 1);
    }

    if (!guest.frame_restored) {
      if (guest.signal_request && guest.signal_request->restart_syscall) {
        // As Linux restarts an interrupted syscall: the handler returns to the syscall instruction.
        Frame->State.gregs[FEXCore::X86State::REG_RAX] = nr;
      } else {
        // FEX's HLE handler contract: step over the 2-byte syscall instruction before
        // re-entering the dispatcher (LinuxSyscalls/Syscalls.cpp:909).
        Frame->State.rip += 2;
      }
    }
    // Each frame goes on top of the one before, saving that handler's entry registers.
    for (auto* request = guest.signal_request; request; request = request->nested) {
      darling_fex::deliver_at_syscall_return(t_thread_state, request);
    }
  }

  void MarkGuestExecutableRange(FEXCore::Core::InternalThreadState*, uint64_t Start, uint64_t Length) override {
    mark_executable_range_smc(Start, Length);
  }

  FEXCore::HLE::ExecutableRangeInfo QueryGuestExecutableRange(
      FEXCore::Core::InternalThreadState*, uint64_t) override {
    return {0, UINT64_MAX, true};
  }

  std::optional<FEXCore::ExecutableFileSectionInfo> LookupExecutableFileSection(
      FEXCore::Core::InternalThreadState*, uint64_t) override {
    return std::nullopt;
  }

private:
  FEXCore::Context::Context* CTX;
};

static std::once_flag g_ctx_once;
static fextl::unique_ptr<FEXCore::Context::Context> g_ctx;
static fextl::vector<FEXCore::Allocator::MemoryRegion> g_reserved_upper_va;
static DarlingSyscallHandler* g_syscall_handler = nullptr;

// One FEX thread per host thread, created on first use and kept until the host thread exits. The guest
// code a host thread runs (its guest thread, and any guest callback a host library makes on it) all
// executes on that one FEX thread, so its block caches stay warm between callbacks. Cost: every host
// thread that ever runs guest code keeps about 256 MB of mostly untouched reserved address space (the
// lookup cache) and a 4 MB call-return stack until it exits.
struct HostThreadEmulator {
  FEXCore::Core::InternalThreadState* thread;
  void* callret_alloc;
  size_t callret_alloc_size;
  // Guest stack for callbacks made while no guest code runs on the host thread; mapped on first use.
  void* callback_stack;
  // FEX keeps the GDT per thread; with a zeroed CPUState segment_arrays stays null and the decoder
  // dereferences null when it reads the CS descriptor. LoadSegmentDescriptor masks selectors with
  // 0xfff8 (8192 8-byte entries, 64 KiB); keep it RW for set_thread_area TLS slots and guard both ends.
  void* gdt_alloc;
  size_t gdt_alloc_size;
  FEXCore::Core::CPUState::gdt_segment* gdt;
  // Intrusive list of live FEX threads, guarded by g_threads_mutex (global lock order:
  // g_threads_mutex -> CodeInvalidationMutex -> g_smc_mutex).
  HostThreadEmulator* prev;
  HostThreadEmulator* next;
};

constexpr size_t kCallbackStackSize = 512 * 1024;

static pthread_key_t g_host_thread_key;
thread_local HostThreadEmulator* t_emulator = nullptr;
static FEXCore::ForkableUniqueMutex g_threads_mutex;
static HostThreadEmulator* g_threads_head = nullptr;
static FEXCore::ForkableUniqueMutex g_smc_mutex;
static emu_smc_table g_smc_table{};
static bool g_smc_full_logged = false;

static bool parse_hex(const char*& p, uint64_t* out) {
  uint64_t v = 0;
  bool any = false;
  while (true) {
    char c = *p;
    uint64_t d;
    if (c >= '0' && c <= '9') d = static_cast<uint64_t>(c - '0');
    else if (c >= 'a' && c <= 'f') d = static_cast<uint64_t>(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') d = static_cast<uint64_t>(c - 'A' + 10);
    else break;
    v = (v << 4) | d;
    any = true;
    ++p;
  }
  *out = v;
  return any;
}

static bool parse_maps_line(const char* line, uint64_t page, int* result) {
  const char* p = line;
  uint64_t lo = 0, hi = 0;
  if (!parse_hex(p, &lo) || *p != '-' || !parse_hex(++p, &hi) || *p != ' ') {
    return false;
  }
  if (lo > page) {
    return true;
  }
  if (page >= lo && page < hi) {
    ++p;
    int prot = 0;
    if (p[0] != '\0' && p[1] != '\0' && p[2] != '\0') {
      if (p[0] == 'r') prot |= PROT_READ;
      if (p[1] == 'w') prot |= PROT_WRITE;
      if (p[2] == 'x') prot |= PROT_EXEC;
    }
    *result = prot;
    return true;
  }
  return false;
}

// Reads /proc/self/maps without malloc (called inside CompileBlock's signal-deferred section) to find
// the current PROT_* bits of `page`, or 0 if unmapped.
static int query_page_prot(uint64_t page) {
  int fd = ::open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    return 0;
  }
  char buf[4096];
  size_t have = 0;
  int result = 0;
  bool done = false;
  bool skipping_line = false;
  while (!done) {
    ssize_t n = ::read(fd, buf + have, sizeof(buf) - 1 - have);
    if (n <= 0) {
      if (n < 0 && errno == EINTR) {
        continue;
      }
      if (!skipping_line && have > 0) {
        buf[have] = '\0';
        parse_maps_line(buf, page, &result);
      }
      break;
    }
    have += static_cast<size_t>(n);
    buf[have] = '\0';
    char* line = buf;
    if (skipping_line) {
      char* nl = static_cast<char*>(std::memchr(line, '\n', have));
      if (!nl) {
        have = 0;
        continue;
      }
      line = nl + 1;
      skipping_line = false;
    }
    while (char* nl = static_cast<char*>(std::memchr(line, '\n', static_cast<size_t>(buf + have - line)))) {
      *nl = '\0';
      if (parse_maps_line(line, page, &result)) {
        done = true;
        break;
      }
      line = nl + 1;
    }
    if (done) {
      break;
    }
    size_t rem = static_cast<size_t>(buf + have - line);
    if (rem >= sizeof(buf) - 1) {
      // A line longer than the buffer: address range and permissions fit in the prefix; skip the tail.
      if (parse_maps_line(line, page, &result)) {
        done = true;
      }
      skipping_line = true;
      have = 0;
    } else if (rem > 0) {
      std::memmove(buf, line, rem);
      have = rem;
    } else {
      have = 0;
    }
  }
  ::close(fd);
  return result;
}

static void mark_executable_range_smc(uint64_t start, uint64_t length) {
  if (length == 0) {
    return;
  }
  const uint64_t page_size = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
  const uint64_t base = start & ~(page_size - 1);
  const uint64_t max_len = UINT64_MAX - start;
  const uint64_t clamped = length > max_len ? max_len : length;
  const uint64_t end = (start + clamped) > UINT64_MAX - (page_size - 1)
                         ? (UINT64_MAX & ~(page_size - 1))
                         : ((start + clamped + page_size - 1) & ~(page_size - 1));
  for (uint64_t p = base; p < end; p += page_size) {
    std::unique_lock slk(g_smc_mutex);
    if (!emu_smc_table_lookup(&g_smc_table, p, nullptr)) {
      const int prot = query_page_prot(p);
      if (prot & PROT_WRITE) {
        if (!emu_smc_table_insert(&g_smc_table, p, prot)) {
          if (!g_smc_full_logged) {
            g_smc_full_logged = true;
            static constexpr char msg[] = "[mldr/emu] warning: SMC write-protect table full\n";
            (void)::write(STDERR_FILENO, msg, sizeof(msg) - 1);
          }
          break;
        }
        if (::mprotect(reinterpret_cast<void*>(p), page_size, prot & ~PROT_WRITE) != 0) {
          emu_smc_table_erase(&g_smc_table, p, nullptr);
        }
      }
    }
    if (p > UINT64_MAX - page_size) {
      break;
    }
  }
}

// The TLS descriptors set_thread_area manages: GDT entries 12 to 14, the range FEX also uses for a
// guest that sees a 64-bit kernel. A present descriptor has a non-zero limit.
constexpr uint32_t kFirstTlsEntry = 12;
constexpr uint32_t kTlsEntries = 3;
constexpr uint32_t kFlatLimit = 0xF'FFFFU;

static void handle_syscall32(FEXCore::Core::CpuStateFrame* frame) {
  leave_abandoned_callbacks(frame);

  HostThreadEmulator* emu = t_emulator;
  struct emu_i386_state guest{};
  fex_state_to_darling32(g_ctx.get(), t_thread_state, frame->State, &guest);
  const uint32_t nr = guest.eax;
  for (uint32_t i = 0; i < kTlsEntries; i++) {
    if (FEXCore::Core::CPUState::CalculateGDTLimit(emu->gdt[kFirstTlsEntry + i]) != 0) {
      guest.tls_present |= 1u << i;
      guest.tls_base[i] = static_cast<uint32_t>(FEXCore::Core::CPUState::CalculateGDTBase(emu->gdt[kFirstTlsEntry + i]));
    }
  }

  jmp_buf resume;
  jmp_buf* const prev_resume = t_syscall_resume;
  if (setjmp(resume) != 0) {
    t_syscall_resume = prev_resume;
    return;
  }
  t_syscall_resume = &resume;
  if (t_syscall32_cb) {
    t_syscall32_cb(&guest);
  }
  t_syscall_resume = prev_resume;

  if (!guest.frame_restored) {
    frame->State.gregs[FEXCore::X86State::REG_RAX] = guest.eax;
    if (!(guest.signal_request && guest.signal_request->restart_syscall)) {
      if (guest.ret_flags & EMU_I386_RET_EDX) {
        frame->State.gregs[FEXCore::X86State::REG_RDX] = guest.edx;
      }
      if (guest.ret_flags & EMU_I386_RET_X87_F64) {
        const uint8_t new_top = static_cast<uint8_t>((frame->State.flags[FEXCore::X86State::X87FLAG_TOP_LOC] - 1U) & 7U);
        frame->State.flags[FEXCore::X86State::X87FLAG_TOP_LOC] = new_top;
        frame->State.flags[FEXCore::X86State::X87FLAG_C1_LOC] = 0;
        frame->State.AbridgedFTW |= static_cast<uint8_t>(1U << new_top);
        if (FEXCore::Config::Get_X87REDUCEDPRECISION()()) {
          frame->State.mm[new_top][0] = guest.fpu_ret_bits;
          frame->State.mm[new_top][1] = 0;
        } else {
          const emu_x87_ext80 ext = emu_f64_bits_to_x87(guest.fpu_ret_bits);
          frame->State.mm[new_top][0] = ext.mantissa;
          frame->State.mm[new_top][1] = ext.sign_exp;
        }
      }
    }
    for (uint32_t i = 0; i < kTlsEntries; i++) {
      if (!(guest.tls_update & (1u << i))) {
        continue;
      }
      const uint32_t k = kFirstTlsEntry + i;
      auto* entry = &emu->gdt[k];
      FEXCore::Core::CPUState::SetGDTBase(entry, guest.tls_base[i]);
      FEXCore::Core::CPUState::SetGDTLimit(entry, kFlatLimit);
      const uint64_t base = FEXCore::Core::CPUState::CalculateGDTBase(*entry);
      if ((frame->State.fs_idx >> 3) == k) {
        frame->State.fs_cached = base;
      }
      if ((frame->State.gs_idx >> 3) == k) {
        frame->State.gs_cached = base;
      }
    }
  }
  if (guest.unwind_thread && t_exit_jmp) {
    longjmp(*t_exit_jmp, 1);
  }
  if (!guest.frame_restored) {
    if (guest.signal_request && guest.signal_request->restart_syscall) {
      frame->State.gregs[FEXCore::X86State::REG_RAX] = nr;
    } else {
      // `int $0x80` is two bytes and FEX leaves RIP on it, as it does for `syscall`.
      frame->State.rip += 2;
    }
  }
  for (auto* request = guest.signal_request; request; request = request->nested) {
    darling_fex::deliver_at_syscall_return(t_thread_state, request);
  }
}

static void reset_callret_sp(HostThreadEmulator* emu) {
  // The quarter-in start is FEX's default (LinuxSyscalls/ThreadManager.cpp), leaving room for underflows.
  emu->thread->CurrentFrame->State.callret_sp = emu_callret_start(
      reinterpret_cast<uint64_t>(emu->thread->CallRetStackBase), FEXCore::Core::InternalThreadState::CALLRET_STACK_SIZE);
}

static void destroy_host_thread_emulator(void* p) {
  auto* emu = static_cast<HostThreadEmulator*>(p);
  if (!emu) {
    return;
  }
  if (t_thread_state == emu->thread) {
    // Destroying a thread that is still executing guest code would free the code under it.
    std::fprintf(stderr, "[mldr/emu] fatal: host thread exits while running guest code\n");
    std::abort();
  }
  {
    auto tlk = FEXCore::MaskSignalsAndLockMutex(g_threads_mutex, ~EMU_BACKEND_SIGNALS);
    if (emu->prev) {
      emu->prev->next = emu->next;
    } else if (g_threads_head == emu) {
      g_threads_head = emu->next;
    }
    if (emu->next) {
      emu->next->prev = emu->prev;
    }
    emu->prev = emu->next = nullptr;
  }
  g_ctx->DestroyThread(emu->thread);
  ::munmap(emu->gdt_alloc, emu->gdt_alloc_size);
  ::munmap(emu->callret_alloc, emu->callret_alloc_size);
  if (emu->callback_stack) {
    if (g_mode == GuestMode::I386 && g_low_munmap) {
      g_low_munmap(emu->callback_stack, kCallbackStackSize);
    } else {
      ::munmap(emu->callback_stack, kCallbackStackSize);
    }
  }
  delete emu;
  t_emulator = nullptr;
}

static HostThreadEmulator* host_thread_emulator() {
  if (t_emulator) {
    return t_emulator;
  }

  FEXCore::Core::InternalThreadState* thread = g_ctx->CreateThread(nullptr);
  if (!thread) {
    return nullptr;
  }

  // FEX's dispatcher keeps a per-thread call-return stack and generated code writes below
  // State.callret_sp; a zero value faults at -8. Guarded allocation mirrors
  // LinuxSyscalls/ThreadManager.cpp:170-196.
  constexpr size_t kCallRetSize = FEXCore::Core::InternalThreadState::CALLRET_STACK_SIZE;
  const long ps = sysconf(_SC_PAGESIZE);
  const size_t host_page = ps > 0 ? static_cast<size_t>(ps) : 4096;
  const size_t callret_alloc_size = kCallRetSize + 2 * host_page;
  void* callret_alloc = ::mmap(nullptr, callret_alloc_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (callret_alloc == MAP_FAILED) {
    g_ctx->DestroyThread(thread);
    return nullptr;
  }
  void* callret_base = static_cast<uint8_t*>(callret_alloc) + host_page;
  if (::mprotect(callret_base, kCallRetSize, PROT_READ | PROT_WRITE) != 0) {
    ::munmap(callret_alloc, callret_alloc_size);
    g_ctx->DestroyThread(thread);
    return nullptr;
  }
  thread->CallRetStackBase = callret_base;

  static_assert(sizeof(FEXCore::Core::CPUState::gdt_segment) == 8, "gdt_segment must be 8 bytes");
  constexpr size_t kGdtEntries = 8192;
  const size_t gdt_bytes = ((kGdtEntries * sizeof(FEXCore::Core::CPUState::gdt_segment) + host_page - 1) / host_page) * host_page;
  const size_t gdt_alloc_size = gdt_bytes + 2 * host_page;
  void* gdt_alloc = ::mmap(nullptr, gdt_alloc_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (gdt_alloc == MAP_FAILED) {
    ::munmap(callret_alloc, callret_alloc_size);
    g_ctx->DestroyThread(thread);
    return nullptr;
  }
  auto* gdt = reinterpret_cast<FEXCore::Core::CPUState::gdt_segment*>(static_cast<uint8_t*>(gdt_alloc) + host_page);
  if (::mprotect(gdt, gdt_bytes, PROT_READ | PROT_WRITE) != 0) {
    ::munmap(gdt_alloc, gdt_alloc_size);
    ::munmap(callret_alloc, callret_alloc_size);
    g_ctx->DestroyThread(thread);
    return nullptr;
  }

  auto* emu = new HostThreadEmulator {thread, callret_alloc, callret_alloc_size, nullptr, gdt_alloc, gdt_alloc_size, gdt, nullptr, nullptr};

  // Mirrors the default setup in FEX's ThreadManager.cpp for a thread that inherits nothing.
  auto* frame = thread->CurrentFrame;
  frame->State.segment_arrays[FEXCore::Core::CPUState::SEGMENT_ARRAY_INDEX_GDT] = &emu->gdt[0];
  frame->State.segment_arrays[FEXCore::Core::CPUState::SEGMENT_ARRAY_INDEX_LDT] = &emu->gdt[0];
  frame->State.cs_idx = FEXCore::Core::CPUState::DEFAULT_USER_CS << 3;
  auto* cs = FEXCore::Core::CPUState::GetSegmentFromIndex(frame->State, frame->State.cs_idx);
  FEXCore::Core::CPUState::SetGDTBase(cs, 0);
  FEXCore::Core::CPUState::SetGDTLimit(cs, 0xF'FFFFU);
  frame->State.cs_cached = FEXCore::Core::CPUState::CalculateGDTBase(*cs);
  // L=1 D=0 is a 64-bit code segment, L=0 D=1 a 32-bit one.
  cs->L = g_mode == GuestMode::X86_64 ? 1 : 0;
  cs->D = g_mode == GuestMode::X86_64 ? 0 : 1;
  // ExecuteThread sets this too; a callback can run before the thread ever executes.
  frame->Pointers.ThunkCallbackRet = reinterpret_cast<uint64_t>(g_callback_return_stub);
  reset_callret_sp(emu);

  if (pthread_setspecific(g_host_thread_key, emu) != 0) {
    destroy_host_thread_emulator(emu);
    return nullptr;
  }
  {
    auto tlk = FEXCore::MaskSignalsAndLockMutex(g_threads_mutex, ~EMU_BACKEND_SIGNALS);
    emu->next = g_threads_head;
    if (g_threads_head) {
      g_threads_head->prev = emu;
    }
    g_threads_head = emu;
  }
  t_emulator = emu;
  return emu;
}

static void init_fex_context(GuestMode mode) {
  g_mode = mode;
  LogMan::Throw::InstallHandler([](const char* msg) {
    std::fprintf(stderr, "[FEXCore/assert] %s\n", msg);
  });
  LogMan::Msg::InstallHandler([](LogMan::DebugLevels, const char* msg) {
    std::fprintf(stderr, "[FEXCore] %s\n", msg);
  });

  // An x86_64 process only has the lower 47 bits of the address space, and Darwin's libraries rely on
  // it (they mask pointers to 47 bits). The host hands out addresses above that, so reserve them. An i386
  // guest has no host memory to keep out of the way: its allocator (emu_guest_alloc32.c) owns the space
  // below 4 GiB and the host's own allocations all lie above it.
  const long host_page = sysconf(_SC_PAGESIZE);
  if (mode == GuestMode::X86_64) {
    g_reserved_upper_va = FEXCore::Allocator::Setup48BitAllocatorIfExists(host_page > 0 ? host_page : 4096);
  }

  if (mode == GuestMode::I386 && (!g_low_mmap || !g_low_munmap)) {
    std::fprintf(stderr, "[mldr/emu] fatal: i386 mode requires low-memory hooks\n");
    std::abort();
  }
  void* ret_stub = mode == GuestMode::I386
      ? g_low_mmap(nullptr, static_cast<size_t>(host_page), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)
      : ::mmap(nullptr, static_cast<size_t>(host_page), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (ret_stub == MAP_FAILED) {
    std::fprintf(stderr, "[mldr/emu] fatal: cannot map the guest callback return stub\n");
    std::abort();
  }
  g_callback_return_stub = static_cast<uint8_t*>(ret_stub);
  g_callback_return_stub[0] = 0x0f;
  g_callback_return_stub[1] = 0x3e;
  if (mode == GuestMode::I386) {
    // CallbackPtr subtracts 12 from ESP; restore args_sp, call *%eax, then subtract 8 for CallbackReturn (+8).
    uint8_t* tramp = g_callback_return_stub + 16;
    static constexpr uint8_t kTrampPrefix[9] = {0x83, 0xc4, 0x0c, 0xff, 0xd0, 0x83, 0xec, 0x08, 0xe9};
    std::memcpy(tramp, kTrampPrefix, sizeof(kTrampPrefix));
    const int32_t rel = static_cast<int32_t>(g_callback_return_stub - (tramp + 13));
    std::memcpy(tramp + sizeof(kTrampPrefix), &rel, sizeof(rel));
    g_callback_tramp32 = tramp;
  }
  if (::mprotect(ret_stub, static_cast<size_t>(host_page), PROT_READ | PROT_EXEC) != 0) {
    std::fprintf(stderr, "[mldr/emu] fatal: cannot make the guest callback return stub executable\n");
    std::abort();
  }

  if (pthread_key_create(&g_host_thread_key, destroy_host_thread_emulator) != 0) {
    std::fprintf(stderr, "[mldr/emu] fatal: cannot create the per-thread emulator key\n");
    std::abort();
  }

  FEXCore::Config::Initialize();
  FEXCore::Config::Load();
  FEXCore::Config::Set(FEXCore::Config::CONFIG_IS64BIT_MODE, mode == GuestMode::X86_64 ? "1" : "0");

  // Detect the real host instead of hand-picking flags: the JIT emits instructions
  // for whatever is claimed here.
  FEXCore::HostFeatures features = FEX::FetchHostFeatures(mode == GuestMode::X86_64);

  g_ctx = FEXCore::Context::Context::CreateNewContext(features);
  g_syscall_handler = new DarlingSyscallHandler(g_ctx.get());
  g_ctx->SetSignalDelegator(darling_fex::signal_delegator(reinterpret_cast<uintptr_t>(g_callback_return_stub)));
  g_ctx->SetSyscallHandler(g_syscall_handler);

  // InitCore generates the dispatcher and hands the delegator its signal entry points.
  if (!g_ctx->InitCore()) {
    std::fprintf(stderr, "[mldr/emu] fatal: FEXCore::Context::InitCore() failed\n");
    std::abort();
  }
  darling_fex::host_signal_stacks_init();
  darling_fex::signals_init(g_ctx.get(), mode == GuestMode::X86_64, features.SupportsAVX(), features.SupportsSVE256());
}

// Creates the FEXCore context for `mode` on first use. False when the process already runs the other ABI.
static bool select_mode(GuestMode mode) {
  std::call_once(g_ctx_once, init_fex_context, mode);
  if (g_mode != mode) {
    std::fprintf(stderr, "[mldr/emu] this process already runs %s guest code, not %s\n",
        g_mode == GuestMode::I386 ? "i386" : "x86_64", mode == GuestMode::I386 ? "i386" : "x86_64");
    return false;
  }
  return true;
}
} // namespace

// Runs the guest thread on this host thread's FEX thread until the guest exits, with `cb` as the syscall callback
// in `slot` (the previous one is put back). `load` puts the guest's registers into the thread, `store` takes them
// back out. -1 when the thread cannot start; a refusal leaves `slot` as it was, because the guest code that
// already runs here still needs its callback.
template <typename Cb, typename Load, typename Store>
static int run_guest_thread(Cb& slot, Cb cb, Load load, Store store) {
  if (t_thread_state) {
    std::fprintf(stderr, "[mldr/emu] a host thread cannot start a guest thread while it runs guest code\n");
    return -1;
  }
  HostThreadEmulator* emu = host_thread_emulator();
  if (!emu) {
    return -1;
  }
  FEXCore::Core::InternalThreadState* thread = emu->thread;
  reset_callret_sp(emu);
  load(thread);

  const Cb prev_cb = slot;
  slot = cb;
  jmp_buf exit_env{};
  t_exit_jmp = &exit_env;
  t_thread_state = thread;
  // Only now can a guest handler run here: its syscalls need the callback and exit point above.
  FEXCore::Core::InternalThreadState* prev_signal_thread = nullptr;
  if (!darling_fex::signals_enter_thread(thread, &prev_signal_thread)) {
    std::fprintf(stderr, "[mldr/emu] fatal: cannot set up the host signal stack\n");
    std::abort();
  }

  if (setjmp(exit_env) == 0) {
    g_ctx->ExecuteThread(thread);
  }
  darling_fex::signals_leave_thread(prev_signal_thread);

  store(thread);

  slot = prev_cb;
  t_exit_jmp = nullptr;
  t_thread_state = nullptr;
  return 0;
}

extern "C" int darling_emu_run_thread(
    struct emu_x86_64_state* state,
    emu_syscall_cb_t syscall_cb) {
  if (!state || !syscall_cb) {
    return -1;
  }

  if (!select_mode(GuestMode::X86_64)) {
    return -1;
  }

  const int started = run_guest_thread(
      t_syscall_cb, syscall_cb,
      [&](FEXCore::Core::InternalThreadState* thread) {
        darling_to_fex_state(g_ctx.get(), thread, state, thread->CurrentFrame->State);
      },
      [&](FEXCore::Core::InternalThreadState* thread) {
        fex_state_to_darling(g_ctx.get(), thread, thread->CurrentFrame->State, state);
      });
  return started != 0 ? started : static_cast<int>(state->rax);
}

// The same for an i386 guest. The syscalls it makes are Linux i386 `int $0x80` ones.
extern "C" int darling_emu_run_thread32(
    struct emu_i386_state* state,
    emu_syscall32_cb_t syscall_cb) {
  if (!state || !syscall_cb) {
    return -1;
  }

  if (!select_mode(GuestMode::I386)) {
    return -1;
  }

  const int started = run_guest_thread(
      t_syscall32_cb, syscall_cb,
      [&](FEXCore::Core::InternalThreadState* thread) {
        darling_to_fex_state32(g_ctx.get(), thread, state, thread->CurrentFrame->State);
      },
      [&](FEXCore::Core::InternalThreadState* thread) {
        fex_state_to_darling32(g_ctx.get(), thread, thread->CurrentFrame->State, state);
      });
  return started != 0 ? started : static_cast<int>(state->eax);
}

// Runs the guest function at state->rip with the integer arguments in rdi, rsi, rdx, rcx, r8 and r9,
// and returns its rax and rdx. A host thread that is running guest code is inside a host call that guest
// code made, so the callback runs nested on the same FEX thread and guest stack, below the caller's
// frame, as it would natively. Otherwise it runs on the host thread's FEX thread with a stack of its own.
extern "C" int darling_emu_run_callback(
    struct emu_x86_64_state* state,
    emu_syscall_cb_t syscall_cb) {
  if (!state || !syscall_cb) {
    return -1;
  }

  if (!select_mode(GuestMode::X86_64)) {
    return -1;
  }

  FEXCore::Core::InternalThreadState* thread = t_thread_state;
  uint64_t stack_lo = 0, stack_hi = 0; // the guest stack, when it is the callback stack
  if (!thread) {
    HostThreadEmulator* emu = host_thread_emulator();
    if (!emu) {
      return -1;
    }
    if (!emu->callback_stack) {
      void* stack = ::mmap(nullptr, kCallbackStackSize, PROT_READ | PROT_WRITE,
          MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
      if (stack == MAP_FAILED) {
        return -1;
      }
      // The bottom page is a guard.
      if (::mprotect(stack, static_cast<size_t>(sysconf(_SC_PAGESIZE)), PROT_NONE) != 0) {
        ::munmap(stack, kCallbackStackSize);
        return -1;
      }
      emu->callback_stack = stack;
    }
    thread = emu->thread;
    // The top keeps zeroed slack because a callback that tail-calls a host stub makes the bridge read
    // the stack words above its return address. The callback entry pushes a 16-byte slot holding the
    // return address, so starting 8 below an aligned top gives the callee the alignment a call does.
    uintptr_t sp = reinterpret_cast<uintptr_t>(emu->callback_stack) + kCallbackStackSize - 256;
    sp = (sp & ~uintptr_t(15)) - sizeof(uint64_t);
    thread->CurrentFrame->State.gregs[FEXCore::X86State::REG_RSP] = sp;
    reset_callret_sp(emu);
    stack_lo = reinterpret_cast<uint64_t>(emu->callback_stack);
    stack_hi = stack_lo + kCallbackStackSize;
  } else if (thread->CurrentFrame->InSyscallInfo == 0) {
    // The guest's saved RSP is only current while it is stopped in a syscall, e.g. not from a signal handler.
    std::fprintf(stderr, "[mldr/emu] fatal: guest callback on a thread running guest code outside a host call\n");
    std::abort();
  }

  auto* frame = thread->CurrentFrame;
  auto& cpu = frame->State;

  // When nested, the caller is stopped in its syscall handler and resumes from this state afterwards.
  uint64_t saved_gregs[FEXCore::Core::CPUState::NUM_GPRS];
  std::memcpy(saved_gregs, cpu.gregs, sizeof(saved_gregs));
  const uint64_t saved_rip = cpu.rip;
  const uint64_t saved_callret_sp = cpu.callret_sp;
  const uint64_t saved_in_syscall = frame->InSyscallInfo;
  const auto saved_xmm = cpu.xmm;
  const uint32_t saved_eflags = g_ctx->ReconstructCompactedEFLAGS(thread, false, nullptr, 0);

  cpu.gregs[FEXCore::X86State::REG_RDI] = state->rdi;
  cpu.gregs[FEXCore::X86State::REG_RSI] = state->rsi;
  cpu.gregs[FEXCore::X86State::REG_RDX] = state->rdx;
  cpu.gregs[FEXCore::X86State::REG_RCX] = state->rcx;
  cpu.gregs[FEXCore::X86State::REG_R8] = state->r8;
  cpu.gregs[FEXCore::X86State::REG_R9] = state->r9;
  cpu.gs_cached = state->gs_base;
  frame->InSyscallInfo = 0;

  emu_syscall_cb_t prev_cb = t_syscall_cb;
  jmp_buf* prev_jmp = t_exit_jmp;
  FEXCore::Core::InternalThreadState* prev_thread = t_thread_state;

  jmp_buf exit_env{};
  NestedCallback record {
    {cpu.gregs[FEXCore::X86State::REG_RSP], stack_lo, stack_hi, t_callbacks ? &t_callbacks->frame : nullptr},
    prev_thread ? t_syscall_resume : nullptr, &exit_env, saved_callret_sp, saved_in_syscall,
    frame->SignalHandlerRefCounter, prev_cb, t_syscall32_cb, prev_jmp,
  };
  jmp_buf* const prev_resume = t_syscall_resume;
  t_callbacks = &record;
  t_syscall_cb = syscall_cb;
  t_exit_jmp = &exit_env;
  t_thread_state = thread;
  // A callback on a thread that runs no guest code otherwise takes its signals like a guest thread meanwhile.
  FEXCore::Core::InternalThreadState* prev_signal_thread = nullptr;
  if (!prev_thread && !darling_fex::signals_enter_thread(thread, &prev_signal_thread)) {
    std::fprintf(stderr, "[mldr/emu] fatal: cannot set up the host signal stack\n");
    std::abort();
  }

  const int how = setjmp(exit_env);
  if (how == 0) {
    g_ctx->HandleCallback(thread, state->rip);
    const uint64_t rsp = cpu.gregs[FEXCore::X86State::REG_RSP];
    if (rsp != record.frame.caller_rsp) {
      // The guest left this callback for an outer one's frames and returned from that one: the dispatcher
      // return just taken is that callback's.
      auto* returned = reinterpret_cast<NestedCallback*>(const_cast<emu_callback_frame*>(
          emu_returned_callback(record.frame.outer, rsp)));
      if (!returned) {
        std::fprintf(stderr, "[mldr/emu] fatal: a guest callback returned with a stack pointer no host call had\n");
        std::abort();
      }
      longjmp(*returned->exit_env, kReturnedFromNested);
    }
  } else if (how == kReturnedFromNested) {
    // One dispatcher return ran for this callback and the ones left inside it.
    frame->SignalHandlerRefCounter = record.saved_handler_refs;
  } else {
    // The guest thread is terminating and was unwound out of the callback, so the callback return that
    // balances the entry's count of nested JIT frames never ran.
    frame->SignalHandlerRefCounter--;
  }

  if (!prev_thread) {
    darling_fex::signals_leave_thread(prev_signal_thread);
  }

  state->rax = cpu.gregs[FEXCore::X86State::REG_RAX];
  state->rdx = cpu.gregs[FEXCore::X86State::REG_RDX];
  state->gs_base = cpu.gs_cached;

  std::memcpy(cpu.gregs, saved_gregs, sizeof(saved_gregs));
  cpu.rip = saved_rip;
  cpu.callret_sp = saved_callret_sp;
  frame->InSyscallInfo = saved_in_syscall;
  cpu.xmm = saved_xmm;
  g_ctx->SetFlagsFromCompactedEFLAGS(thread, saved_eflags);

  t_syscall_cb = prev_cb;
  t_exit_jmp = prev_jmp;
  t_thread_state = prev_thread;
  t_callbacks = reinterpret_cast<NestedCallback*>(const_cast<emu_callback_frame*>(record.frame.outer));
  t_syscall_resume = prev_resume;
  return 0;
}

extern "C" void darling_emu_set_low_mem_hooks(emu_low_mmap_fn_t mmap_fn, emu_low_munmap_fn_t munmap_fn) {
  g_low_mmap = mmap_fn;
  g_low_munmap = munmap_fn;
}

extern "C" int darling_emu_run_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs,
                                              uint32_t* ret_eax, emu_syscall32_cb_t syscall_cb) {
  if (!syscall_cb || (nargs > 0 && !args) || nargs > 64 || !select_mode(GuestMode::I386)) {
    return -1;
  }

  FEXCore::Core::InternalThreadState* thread = t_thread_state;
  uint64_t stack_lo = 0, stack_hi = 0;
  uint32_t base_sp = 0;
  if (!thread) {
    HostThreadEmulator* emu = host_thread_emulator();
    if (!emu) {
      return -1;
    }
    if (!emu->callback_stack) {
      void* stack = g_low_mmap(nullptr, kCallbackStackSize, PROT_READ | PROT_WRITE,
          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
      if (stack == MAP_FAILED) {
        return -1;
      }
      if (::mprotect(stack, static_cast<size_t>(sysconf(_SC_PAGESIZE)), PROT_NONE) != 0) {
        g_low_munmap(stack, kCallbackStackSize);
        return -1;
      }
      emu->callback_stack = stack;
    }
    thread = emu->thread;
    base_sp = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(emu->callback_stack) + kCallbackStackSize - 256);
    reset_callret_sp(emu);
    stack_lo = reinterpret_cast<uint64_t>(emu->callback_stack);
    stack_hi = stack_lo + kCallbackStackSize;
  } else if (thread->CurrentFrame->InSyscallInfo == 0) {
    std::fprintf(stderr, "[mldr/emu] fatal: guest callback on a thread running guest code outside a host call\n");
    std::abort();
  } else {
    base_sp = static_cast<uint32_t>(thread->CurrentFrame->State.gregs[FEXCore::X86State::REG_RSP]);
  }

  const size_t args_bytes = nargs * sizeof(uint32_t);
  if (base_sp < args_bytes + 64) {
    return -1;
  }
  const uint32_t args_sp = static_cast<uint32_t>((base_sp - args_bytes) & ~15u);
  if (nargs > 0) {
    std::memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(args_sp)), args, args_bytes);
  }

  auto* frame = thread->CurrentFrame;
  auto& cpu = frame->State;

  uint64_t saved_gregs[FEXCore::Core::CPUState::NUM_GPRS];
  std::memcpy(saved_gregs, cpu.gregs, sizeof(saved_gregs));
  const uint64_t saved_rip = cpu.rip;
  const uint64_t saved_callret_sp = cpu.callret_sp;
  const uint64_t saved_in_syscall = frame->InSyscallInfo;
  const auto saved_xmm = cpu.xmm;
  const uint32_t saved_eflags = g_ctx->ReconstructCompactedEFLAGS(thread, false, nullptr, 0);

  cpu.gregs[FEXCore::X86State::REG_RSP] = args_sp;
  cpu.gregs[FEXCore::X86State::REG_RAX] = guest_fn;
  frame->InSyscallInfo = 0;

  emu_syscall32_cb_t prev_cb32 = t_syscall32_cb;
  jmp_buf* prev_jmp = t_exit_jmp;
  FEXCore::Core::InternalThreadState* prev_thread = t_thread_state;

  jmp_buf exit_env{};
  NestedCallback record {
    {args_sp, stack_lo, stack_hi, t_callbacks ? &t_callbacks->frame : nullptr},
    prev_thread ? t_syscall_resume : nullptr, &exit_env, saved_callret_sp, saved_in_syscall,
    frame->SignalHandlerRefCounter, t_syscall_cb, prev_cb32, prev_jmp,
  };
  jmp_buf* const prev_resume = t_syscall_resume;
  t_callbacks = &record;
  t_syscall32_cb = syscall_cb;
  t_exit_jmp = &exit_env;
  t_thread_state = thread;

  FEXCore::Core::InternalThreadState* prev_signal_thread = nullptr;
  if (!prev_thread && !darling_fex::signals_enter_thread(thread, &prev_signal_thread)) {
    std::fprintf(stderr, "[mldr/emu] fatal: cannot set up the host signal stack\n");
    std::abort();
  }

  const int how = setjmp(exit_env);
  if (how == 0) {
    g_ctx->HandleCallback(thread, reinterpret_cast<uintptr_t>(g_callback_tramp32));
    const uint64_t rsp = static_cast<uint32_t>(cpu.gregs[FEXCore::X86State::REG_RSP]);
    if (rsp != record.frame.caller_rsp) {
      auto* returned = reinterpret_cast<NestedCallback*>(const_cast<emu_callback_frame*>(
          emu_returned_callback(record.frame.outer, rsp)));
      if (!returned) {
        std::fprintf(stderr, "[mldr/emu] fatal: a guest callback returned with a stack pointer no host call had\n");
        std::abort();
      }
      longjmp(*returned->exit_env, kReturnedFromNested);
    }
  } else if (how == kReturnedFromNested) {
    frame->SignalHandlerRefCounter = record.saved_handler_refs;
  } else {
    frame->SignalHandlerRefCounter--;
  }

  if (!prev_thread) {
    darling_fex::signals_leave_thread(prev_signal_thread);
  }

  if (ret_eax) {
    *ret_eax = static_cast<uint32_t>(cpu.gregs[FEXCore::X86State::REG_RAX]);
  }

  std::memcpy(cpu.gregs, saved_gregs, sizeof(saved_gregs));
  cpu.rip = saved_rip;
  cpu.callret_sp = saved_callret_sp;
  frame->InSyscallInfo = saved_in_syscall;
  cpu.xmm = saved_xmm;
  g_ctx->SetFlagsFromCompactedEFLAGS(thread, saved_eflags);

  t_syscall32_cb = prev_cb32;
  t_exit_jmp = prev_jmp;
  t_thread_state = prev_thread;
  t_callbacks = reinterpret_cast<NestedCallback*>(const_cast<emu_callback_frame*>(record.frame.outer));
  t_syscall_resume = prev_resume;
  return 0;
}

extern "C" uint32_t darling_emu_abi_version(void) {
  return EMU_BACKEND_ABI_VERSION;
}

extern "C" void darling_emu_lock_before_fork(void) {
  g_threads_mutex.lock();
  if (g_ctx) {
    g_ctx->LockBeforeFork(t_thread_state);
  }
  g_smc_mutex.lock();
}

extern "C" void darling_emu_unlock_after_fork(bool is_child) {
  if (is_child) {
    g_smc_mutex.StealAndDropActiveLocks();
    if (g_ctx) {
      g_ctx->UnlockAfterFork(t_thread_state, true);
    }
    if (t_emulator) {
      t_emulator->prev = nullptr;
      t_emulator->next = nullptr;
      g_threads_head = t_emulator;
    } else {
      g_threads_head = nullptr;
    }
    g_threads_mutex.StealAndDropActiveLocks();
    return;
  }
  g_smc_mutex.unlock();
  if (g_ctx) {
    g_ctx->UnlockAfterFork(t_thread_state, false);
  }
  g_threads_mutex.unlock();
}

namespace darling_fex {
bool handle_smc_segfault(FEXCore::Core::InternalThreadState* thread, uint64_t fault_addr, uint64_t host_pc,
                         bool* need_single_step) {
  if (!g_ctx) {
    return false;
  }
  const uint64_t page_size = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
  const uint64_t page = fault_addr & ~(page_size - 1);
  {
    std::unique_lock slk(g_smc_mutex);
    if (!emu_smc_table_lookup(&g_smc_table, page, nullptr)) {
      return false;
    }
  }
  // Signals are already masked on the host signal stack (~EMU_BACKEND_SIGNALS); plain locks follow the global order.
  {
    std::unique_lock tlk(g_threads_mutex);
    std::unique_lock clk(g_ctx->GetCodeInvalidationMutex());
    std::unique_lock slk(g_smc_mutex);
    int orig_prot = 0;
    if (emu_smc_table_lookup(&g_smc_table, page, &orig_prot)) {
      g_ctx->InvalidateCodeBuffersCodeRange(page, page_size);
      for (HostThreadEmulator* e = g_threads_head; e; e = e->next) {
        g_ctx->InvalidateThreadCachedCodeRange(e->thread, page, page_size);
      }
      (void)::mprotect(reinterpret_cast<void*>(page), page_size, orig_prot);
      emu_smc_table_erase(&g_smc_table, page, nullptr);
    }
  }
  *need_single_step = g_ctx->IsAddressInCodeBuffer(thread, host_pc) && !g_ctx->IsCurrentBlockSingleInst(thread) &&
                      g_ctx->IsAddressInCurrentBlock(thread, page, page_size);
  return true;
}
} // namespace darling_fex

static void restore_smc_page_prot(uint64_t page, int orig_prot, void* ctx) {
  const uint64_t page_size = *static_cast<const uint64_t*>(ctx);
  (void)::mprotect(reinterpret_cast<void*>(page), page_size, orig_prot);
}

extern "C" void darling_emu_invalidate_code_range(uint64_t start, uint64_t length, bool restore_prot) {
  if (!g_ctx || length == 0) {
    return;
  }
  const uint64_t page_size = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
  const uint64_t base = start & ~(page_size - 1);
  const uint64_t max_len = UINT64_MAX - start;
  const uint64_t clamped = length > max_len ? max_len : length;
  const uint64_t end = (start + clamped) > UINT64_MAX - (page_size - 1)
                         ? (UINT64_MAX & ~(page_size - 1))
                         : ((start + clamped + page_size - 1) & ~(page_size - 1));
  if (end <= base) {
    return;
  }
  const uint64_t aligned_len = end - base;
  auto tlk = FEXCore::MaskSignalsAndLockMutex(g_threads_mutex, ~EMU_BACKEND_SIGNALS);
  std::unique_lock clk(g_ctx->GetCodeInvalidationMutex());
  std::unique_lock slk(g_smc_mutex);
  g_ctx->InvalidateCodeBuffersCodeRange(base, aligned_len);
  for (HostThreadEmulator* e = g_threads_head; e; e = e->next) {
    g_ctx->InvalidateThreadCachedCodeRange(e->thread, base, aligned_len);
  }
  if (restore_prot) {
    uint64_t ps = page_size;
    emu_smc_table_erase_range_cb(&g_smc_table, base, end, page_size, restore_smc_page_prot, &ps);
  } else {
    emu_smc_table_erase_range(&g_smc_table, base, end, page_size);
  }
}
