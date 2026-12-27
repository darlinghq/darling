// SPDX-License-Identifier: GPL-3.0-only
// The loads and stores fex_mem_emu.h emulates on mixed pages, run from two host threads: none may tear. Run by
// tests/mldr/macos/mt_run.sh. Usage: fex_atomics_test union | strict

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <sys/ucontext.h>
#include <unistd.h>

#include "fex_mem_emu.h"
#include "host/ha_fault.h"

namespace {

constexpr uint64_t kBase = 0x10000000000ull;
// Offsets in the one writable 4K page.
constexpr uint64_t kCopy = 512, kX = 576, kY = 640;
constexpr unsigned kCopies = 2000000, kLitmus = 200000;

[[noreturn]] void fail(const char* what) {
  fprintf(stderr, "FAIL: %s\n", what);
  _exit(1);
}

// One emulated instruction, address in x0 and the other registers as the caller set them.
struct Cpu {
  _STRUCT_MCONTEXT64 mc {};
  ucontext_t uc {};
  uint64_t* x;
  Cpu() {
    uc.uc_mcontext = &mc;
    x = ha_fault_gprs(&uc);
  }
  void run(uint32_t insn, uint64_t off) {
    x[0] = kBase + off;
    if (emu_mixed_access(insn, &mc.__ss, &mc.__ns) != EmuResult::kEmulated) fail("not emulated");
  }
};

constexpr uint32_t kStr64 = 0xf9000001, kLdr64 = 0xf9400002, kStlr64 = 0xc89ffc01, kLdar64 = 0xc8dffc02; // x1 or x2, [x0]

// An 8 byte load or store is one access, as the JIT's is: a reader sees all of one value or all of the other.
void* copier(void*) {
  Cpu c;
  for (unsigned i = 0; i < kCopies; i++) {
    c.x[1] = i & 1 ? ~0ull : 0;
    c.run(kStr64, kCopy);
  }
  return nullptr;
}

void single_copy() {
  pthread_t w;
  if (pthread_create(&w, nullptr, copier, nullptr)) fail("pthread_create");
  Cpu c;
  for (unsigned i = 0; i < kCopies; i++) {
    c.run(kLdr64, kCopy);
    if (c.x[2] != 0 && c.x[2] != ~0ull) fail("a load saw half of a store");
  }
  pthread_join(w, nullptr);
}

// Store buffering: of two threads that each store release then load acquire the other's word, one must see the store.
// It does not test the fences, or the memory order of the RMW and CAS: gmem's lock, taken per access, orders them.
unsigned g_go, g_done;
uint64_t g_saw[2];

void litmus_side(uint64_t mine, uint64_t theirs, unsigned round) {
  Cpu c;
  c.x[1] = round;
  c.run(kStlr64, mine);
  c.run(kLdar64, theirs);
  g_saw[mine == kY] = c.x[2]; // host memory: the guest page may be closed to plain accesses
}

void* litmus_other(void*) {
  for (unsigned i = 1; i <= kLitmus; i++) {
    while (__atomic_load_n(&g_go, __ATOMIC_ACQUIRE) < i) {}
    litmus_side(kY, kX, i);
    __atomic_store_n(&g_done, i, __ATOMIC_RELEASE);
  }
  return nullptr;
}

void store_buffering() {
  pthread_t o;
  if (pthread_create(&o, nullptr, litmus_other, nullptr)) fail("pthread_create");
  unsigned long both_old = 0;
  for (unsigned i = 1; i <= kLitmus; i++) {
    __atomic_store_n(&g_go, i, __ATOMIC_RELEASE);
    litmus_side(kX, kY, i);
    while (__atomic_load_n(&g_done, __ATOMIC_ACQUIRE) < i) {}
    both_old += g_saw[0] != i && g_saw[1] != i;
  }
  pthread_join(o, nullptr);
  if (both_old) {
    fprintf(stderr, "FAIL: store buffering: both threads missed the other's store %lu times\n", both_old);
    _exit(1);
  }
}

} // namespace

int main(int argc, char** argv) {
  const bool strict = argc > 1 && !strcmp(argv[1], "strict");
  alarm(100);
  if (gmem_init(kBase, 1 << 20) || gmem_map(kBase, 2 * GMEM_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0) < 0)
    fail("gmem setup");
  if (strict && (gmem_protect(kBase + GMEM_PAGE, GMEM_PAGE, 0) || gmem_set_strict(1))) fail("strict setup");
  single_copy();
  store_buffering();
  if (strict && gmem_set_strict(0)) fail("strict off");
  printf("fex_atomics_test %s: ok\n", strict ? "strict" : "union");
  return 0;
}
