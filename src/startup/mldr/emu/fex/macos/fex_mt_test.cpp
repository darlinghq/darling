// SPDX-License-Identifier: GPL-3.0-only
// FEXCore with many threads in one context, before the guest thread layer relies on it. Run by tests/mldr/macos/mt_run.sh.
// Usage: fex_mt_test churn | inval | chg direct|indirect | split <byte offset of the counter>

#include <FEXCore/Config/Config.h>
#include <FEXCore/Core/Context.h>
#include <FEXCore/Core/CoreState.h>
#include <FEXCore/Core/HostFeatures.h>
#include <FEXCore/Core/SignalDelegator.h>
#include <FEXCore/Core/X86Enums.h>
#include <FEXCore/Debug/InternalThreadState.h>
#include <FEXCore/HLE/SyscallHandler.h>
#include <FEXCore/Utils/ArchHelpers/Arm64.h>
#include <FEXCore/Utils/GuestBase.h>
#include <FEXCore/Utils/LogManager.h>

#include <algorithm>
#include <atomic>
#include <csetjmp>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>
#include <mach/mach.h>
#include <pthread.h>
#include <sched.h>
#include <sys/mman.h>
#include <unistd.h>

#include "host/ha_fault.h"
#include "host/ha_page.h"

using namespace FEXCore;

namespace {

constexpr uint64_t kWindow = 1ull << 36, kAlign = 1ull << 32;
constexpr uint32_t kCode = 0x10000, kData = 0x800000, kFuncs = 0x1000000;
constexpr uint32_t kReady = kData + 128; // apart from the counter and its split offsets
constexpr uint64_t kStacks = 0x800000000ull, kStackSize = 0x10000, kStackSlots = 512;
constexpr uint32_t kSysDone = 0x2000169; // any syscall ends the guest thread
constexpr size_t kAltStack = 65536, kGdt = 65536;

Context::Context* g_ctx;
uint8_t* g_win;
std::mutex g_table_lock; // taken before FEX's invalidation mutex
std::vector<Core::InternalThreadState*> g_live;
std::atomic<int> g_done, g_bad, g_started;
int g_nthreads, g_funcs, g_iters;
uint64_t g_want_r14;
bool g_gate; // hold every thread until all are created, so they contend
__thread Core::InternalThreadState* t_self;
__thread sigjmp_buf t_exit;

struct Delegator final : SignalDelegator {};
struct Syscalls final : HLE::SyscallHandler {
  void HandleSyscall(Core::CpuStateFrame*) override { siglongjmp(t_exit, 1); }
  HLE::ExecutableRangeInfo QueryGuestExecutableRange(Core::InternalThreadState*, uint64_t) override { return {0, kWindow, true}; }
  bool CanReadGuestCode(uint64_t, uint64_t) override { return true; }
  bool GuardedCodeViews(uint64_t, const uint8_t*[4]) override { return false; }
  std::optional<ExecutableFileSectionInfo> LookupExecutableFileSection(Core::InternalThreadState*, uint64_t) override { return std::nullopt; }
};

[[noreturn]] void die(const char* m) {
  (void)!write(2, m, strlen(m));
  _exit(70);
}

void on_signal(int sig, siginfo_t*, void* uc) {
  if (sig == SIGALRM) die("fex_mt_test: alarm: a guest thread never finished\n");
  if (sig == SIGBUS && t_self && ha_fault_status(uc) == HA_FAULT_ALIGN) {
    const uint64_t pc = ha_fault_pc(uc);
    if (auto skip = ArchHelpers::Arm64::HandleUnalignedAccess(t_self, ArchHelpers::Arm64::UnalignedHandlerType::HalfBarrier, pc,
                                                              ha_fault_gprs(uc))) {
      ha_fault_set_pc(uc, pc + *skip);
      return;
    }
  }
  die("fex_mt_test: unexpected fault\n");
}

void* guest_thread(void* arg) {
  const long id = reinterpret_cast<long>(arg);
  std::vector<uint8_t> alt(kAltStack);
  stack_t ss{}, off{};
  ss.ss_sp = alt.data();
  ss.ss_size = alt.size();
  off.ss_flags = SS_DISABLE;
  sigaltstack(&ss, nullptr);
  Core::InternalThreadState* t;
  {
    std::unique_lock l(g_ctx->GetCodeInvalidationMutex());
    t = g_ctx->CreateThread(nullptr);
  }
  const size_t cr = Core::InternalThreadState::CALLRET_STACK_SIZE;
  auto* m = static_cast<uint8_t*>(mmap(nullptr, cr + 2 * HA_PAGE_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0));
  auto* gdt = static_cast<Core::CPUState::gdt_segment*>(mmap(nullptr, kGdt, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0));
  if (!t || m == MAP_FAILED || gdt == MAP_FAILED || mprotect(m + HA_PAGE_SIZE, cr, PROT_READ | PROT_WRITE)) die("thread setup failed\n");
  t->CallRetStackBase = m + HA_PAGE_SIZE;
  auto* f = t->CurrentFrame;
  f->State.callret_sp = reinterpret_cast<uint64_t>(t->CallRetStackBase) + cr / 4;
  f->State.segment_arrays[0] = gdt;
  f->State.segment_arrays[1] = gdt;
  f->State.cs_idx = Core::CPUState::DEFAULT_USER_CS << 3;
  auto* cs = Core::CPUState::GetSegmentFromIndex(f->State, f->State.cs_idx);
  Core::CPUState::SetGDTBase(cs, 0);
  Core::CPUState::SetGDTLimit(cs, 0xFFFFF);
  f->State.cs_cached = Core::CPUState::CalculateGDTBase(*cs);
  cs->L = 1;
  cs->D = 0;
  f->State.rip = kCode;
  f->State.gregs[X86State::REG_RSP] = kStacks + static_cast<uint64_t>(id % kStackSlots) * kStackSize + kStackSize - 0x1000;
  f->State.gregs[X86State::REG_RSI] = static_cast<uint64_t>(g_iters);
  g_ctx->SetFlagsFromCompactedEFLAGS(t, 0x202);
  {
    std::lock_guard l(g_table_lock); // in the table before the first compile
    g_live.push_back(t);
  }
  g_started++;
  while (g_gate && g_started.load() < g_nthreads) sched_yield();
  t_self = t;
  if (sigsetjmp(t_exit, 1) == 0) g_ctx->ExecuteThread(t);
  if (f->State.gregs[X86State::REG_R14] != g_want_r14) g_bad++;
  {
    std::lock_guard l(g_table_lock);
    g_live.erase(std::find(g_live.begin(), g_live.end(), t));
  }
  t_self = nullptr;
  {
    std::unique_lock l(g_ctx->GetCodeInvalidationMutex());
    g_ctx->DestroyThread(t);
  }
  munmap(m, cr + 2 * HA_PAGE_SIZE);
  munmap(gdt, kGdt);
  sigaltstack(&off, nullptr);
  g_done++;
  return nullptr;
}

void invalidate(uint64_t start, uint64_t len) {
  std::lock_guard l(g_table_lock);
  std::unique_lock u(g_ctx->GetCodeInvalidationMutex());
  g_ctx->InvalidateCodeBuffersCodeRange(start, len);
  for (auto* t : g_live) g_ctx->InvalidateThreadCachedCodeRange(t, start, len);
}

struct Code {
  uint8_t* p;
  void op(std::initializer_list<int> b) {
    for (int x : b) *p++ = static_cast<uint8_t>(x);
  }
  void imm(uint32_t x) {
    memcpy(p, &x, 4);
    p += 4;
  }
  void jne(const uint8_t* to) {
    op({0x75});
    op({static_cast<int>(to - (p + 1)) & 255});
  }
};

// g_iters times over g_funcs functions: call it, then `lock inc` the counter. Each function adds 2 to r14.
void build_loop(uint32_t counter) {
  const uint32_t stride = 32;
  Code c{g_win + kCode};
  c.op({0x49, 0x89, 0xF4, 0x45, 0x31, 0xF6}); // mov r12,rsi; xor r14d,r14d
  const uint8_t* outer = c.p;
  c.op({0x45, 0x31, 0xED}); // xor r13d,r13d
  const uint8_t* inner = c.p;
  c.op({0x4C, 0x89, 0xE8, 0x48, 0x69, 0xC0}); // mov rax,r13; imul rax,rax,stride
  c.imm(stride);
  c.op({0x48, 0x05}); // add rax,kFuncs
  c.imm(kFuncs);
  c.op({0xFF, 0xD0, 0xF0, 0xFF, 0x04, 0x25}); // call rax; lock inc dword [counter]
  c.imm(counter);
  c.op({0x49, 0xFF, 0xC5, 0x49, 0x81, 0xFD}); // inc r13; cmp r13,funcs
  c.imm(static_cast<uint32_t>(g_funcs));
  c.jne(inner);
  c.op({0x49, 0xFF, 0xCC}); // dec r12
  c.jne(outer);
  c.op({0xB8});
  c.imm(kSysDone);
  c.op({0x0F, 0x05});
  for (int i = 0; i < g_funcs; i++) {
    Code f{g_win + kFuncs + i * stride};
    for (int j = 0; j < 2; j++) f.op({0x49, 0x83, 0xC6, 0x01, 0x4D, 0x0F, 0xAF, 0xFE}); // add r14,1; imul r15,r14
    f.op({0xC3});
  }
}

// Call the function until it returns 2; each thread reports ready after its first call, so it holds the old translation.
void build_changing(bool indirect) {
  Code c{g_win + kCode};
  // An indirect call reads the thread's lookup cache; a direct one is linked block to block in the shared code buffer. Each
  // goes stale without its own half of the invalidation.
  auto call = [&] {
    if (indirect) {
      c.op({0xB8}); // mov eax,kFuncs
      c.imm(kFuncs);
      c.op({0xFF, 0xD0}); // call rax
    } else {
      const uint32_t rel = kFuncs - static_cast<uint32_t>(c.p + 5 - g_win);
      c.op({0xE8});
      c.imm(rel);
    }
  };
  c.op({0x45, 0x31, 0xF6});
  call();
  c.op({0xF0, 0xFF, 0x04, 0x25});
  c.imm(kReady);
  const uint8_t* loop = c.p;
  call();
  c.op({0x83, 0xF8, 0x02}); // cmp eax,2
  c.jne(loop);
  c.op({0x41, 0xBE});
  c.imm(1); // mov r14d,1
  c.op({0xB8});
  c.imm(kSysDone);
  c.op({0x0F, 0x05});
  Code f{g_win + kFuncs};
  f.op({0xB8});
  f.imm(1);
  f.op({0xC3});
}

void spawn(std::vector<pthread_t>& th, long& next) {
  g_started = 0;
  for (auto& t : th)
    if (pthread_create(&t, nullptr, guest_thread, reinterpret_cast<void*>(next++))) die("pthread_create failed\n");
}

uint64_t virtual_size() {
  task_vm_info_data_t i{};
  mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
  if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&i), &n)) die("task_info failed\n");
  return i.virtual_size;
}

} // namespace

int main(int argc, char** argv) {
  const char* mode = argc > 1 ? argv[1] : "";
  const bool churn = !strcmp(mode, "churn"), inval = !strcmp(mode, "inval"), chg = !strcmp(mode, "chg"), split = !strcmp(mode, "split");
  if (!churn && !inval && !((chg || split) && argc > 2)) {
    fprintf(stderr, "usage: fex_mt_test churn | inval | chg direct|indirect | split <offset>\n");
    return 2;
  }
  int rounds = 1;
  if (churn || inval) g_nthreads = 64, rounds = 4, g_funcs = 500, g_iters = 5;
  if (chg) g_nthreads = 4, g_funcs = 1, g_iters = 1;
  if (split) g_nthreads = 8, g_funcs = 1, g_iters = 20000, g_gate = true;
  g_want_r14 = chg ? 1 : static_cast<uint64_t>(g_funcs) * g_iters * 2;
  const uint32_t counter = kData + (split ? static_cast<uint32_t>(atoi(argv[2])) : 0);

  auto* raw = static_cast<uint8_t*>(mmap(nullptr, kWindow + 2 * kAlign, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0));
  if (raw == MAP_FAILED) die("reserve failed\n");
  g_win = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(raw) + (1 << 20) + kAlign - 1) & ~(kAlign - 1));
  GuestBase = reinterpret_cast<uint64_t>(g_win);
  const size_t funcs_len = (static_cast<size_t>(g_funcs) * 32 + HA_PAGE_SIZE - 1) & ~(HA_PAGE_SIZE - 1);
  const int rw = PROT_READ | PROT_WRITE;
  if (mprotect(g_win + kCode, HA_PAGE_SIZE, rw) || mprotect(g_win + kData, HA_PAGE_SIZE, rw) || mprotect(g_win + kFuncs, funcs_len, rw) ||
      mprotect(g_win + kStacks, kStackSlots * kStackSize, rw))
    die("guest mprotect failed\n");
  if (chg) build_changing(!strcmp(argv[2], "indirect"));
  else build_loop(counter);

  LogMan::Throw::InstallHandler([](const char* m) {
    fprintf(stderr, "fex assert: %s\n", m);
    _exit(72);
  });
  LogMan::Msg::InstallHandler([](LogMan::DebugLevels, const char* m) { fprintf(stderr, "fex: %s\n", m); });
  Config::Initialize();
  Config::Load();
  Config::Set(Config::CONFIG_IS64BIT_MODE, "1");
  Config::Set(Config::CONFIG_STRICTINPROCESSSPLITLOCKS, "1");
  HostFeatures hf{};
  hf.DCacheLineLog2 = 4;
  hf.SupportsAtomics = hf.SupportsRCPC = hf.SupportsTSOImm9 = hf.SupportsFlagM = hf.SupportsFlagM2 = hf.SupportsCRC = 1;
  hf.ProcessFeatures.HostType = HostFeatures::HostTypeEnum::Linux;
  hf.ProcessFeatures.Is64BitMode = 1;
  hf.ProcessPID = getpid();
  auto ctx = Context::Context::CreateNewContext(hf);
  g_ctx = ctx.get();
  static Delegator del;
  static Syscalls sys;
  g_ctx->SetSignalDelegator(&del);
  g_ctx->SetSyscallHandler(&sys);
  if (!g_ctx->InitCore()) die("InitCore failed\n");
  struct sigaction sa{};
  sa.sa_sigaction = on_signal;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
  for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGALRM, SIGTRAP}) sigaction(s, &sa, nullptr);
  alarm(40);

  std::atomic<bool> stop{false};
  std::atomic<long> ninval{0};
  struct Arg {
    std::atomic<bool>* stop;
    std::atomic<long>* n;
    size_t len;
  } arg{&stop, &ninval, funcs_len};
  pthread_t iv;
  if (inval && pthread_create(&iv, nullptr, [](void* x) -> void* {
        auto* a = static_cast<Arg*>(x);
        while (!*a->stop) {
          invalidate(kFuncs, a->len);
          ++*a->n;
          usleep(100); // pacing only, so compiles get the mutex between rounds
        }
        return nullptr;
      }, &arg))
    die("pthread_create failed\n");

  long next = 0;
  uint64_t vm_first = 0;
  std::vector<pthread_t> th(g_nthreads);
  for (int r = 0; r < rounds; r++) {
    spawn(th, next);
    if (chg) {
      auto* ready = reinterpret_cast<std::atomic<uint32_t>*>(g_win + kReady);
      while (ready->load() < static_cast<uint32_t>(g_nthreads)) sched_yield();
      g_win[kFuncs + 1] = 2;
      invalidate(kFuncs, HA_PAGE_SIZE);
    }
    for (auto t : th) pthread_join(t, nullptr);
    if (r == 0) vm_first = virtual_size();
  }
  stop = true;
  if (inval) pthread_join(iv, nullptr);

  // A thread that is not destroyed keeps its lookup cache and code state reserved.
  const uint64_t grown = virtual_size() > vm_first ? (virtual_size() - vm_first) >> 20 : 0;
  const uint32_t got = *reinterpret_cast<uint32_t*>(g_win + counter);
  const uint32_t want = chg ? 0 : static_cast<uint32_t>(next * g_funcs * g_iters);
  printf("%s: threads=%ld done=%d bad=%d count=%u want=%u invalidations=%ld vm_growth_mib=%llu\n", mode, next, g_done.load(),
         g_bad.load(), got, want, ninval.load(), static_cast<unsigned long long>(grown));
  if (rounds > 1 && grown > 4096) {
    printf("address space grew by %llu MiB after the first round: threads are not being destroyed\n",
           static_cast<unsigned long long>(grown));
    return 1;
  }
  if (inval && !ninval.load()) return 1;
  return g_done.load() == next && !g_bad.load() && (chg || got == want) ? 0 : 1;
}
