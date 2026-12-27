// SPDX-License-Identifier: GPL-3.0-only
// The atomics fex_mem_emu.h emulates on mixed pages, run from several host threads: none may lose an update. Run by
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
constexpr unsigned kThreads = 4, kRounds = 200000;
// Offsets in the one writable 4K page. kWithin16 is misaligned but inside 16 bytes.
constexpr uint64_t kAdd = 0, kCasl = 64, kPair = 128, kBits = 192, kSwap = 256, kWithin16 = 320 + 6, kPair32 = 384;
constexpr uint64_t kAdd8 = 448, kAdd16 = 450, kCas8 = 452, kCas16 = 454, kCopy = 512, kX = 576, kY = 640;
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

constexpr uint32_t kLdadd64 = 0xf8e10002, kLdadd32 = 0xb8e10002, kLdclr64 = 0xf8e11002, kLdeor64 = 0xf8e12002, // x1, x2, [x0]
                   kLdset64 = 0xf8e13002, kSwp64 = 0xf8e18002, kCas32 = 0x88e1fc02,
                   kCasp64 = 0x4864fc06, kCasp32 = 0x0864fc06; // x4, x5, x6, x7, [x0]
constexpr uint32_t kLdadd8 = 0x38e10002, kLdadd16 = 0x78e10002, kCas8b = 0x08e1fc02, kCas16b = 0x48e1fc02,
                   kStr64 = 0xf9000001, kLdr64 = 0xf9400002, kStlr64 = 0xc89ffc01, kLdar64 = 0xc8dffc02; // x1 or x2, [x0]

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

// A pair that differs in its high half only must not swap; a 32-bit pair comes back zero-extended.
void casp_halves() {
  for (int wide = 0; wide < 2; wide++) {
    Cpu c;
    c.x[4] = 0;
    c.x[5] = wide ? 0 : 0xffffffff00000000ull;
    c.x[6] = 1;
    c.x[7] = 2;
    c.run(wide ? kCasp64 : kCasp32, wide ? kPair : kPair32);
    if (c.x[4] || c.x[5]) fail("casp: a matching pair did not return the old value, zero-extended");
    c.x[4] = 1;
    c.x[5] = 3; // the low half matches
    c.x[6] = c.x[7] = 9;
    c.run(wide ? kCasp64 : kCasp32, wide ? kPair : kPair32);
    if (c.x[4] != 1 || c.x[5] != 2) fail("casp: a pair with another high half was taken as equal");
    c.x[6] = c.x[7] = 0;
    c.run(wide ? kCasp64 : kCasp32, wide ? kPair : kPair32); // x4, x5 hold the value: back to zero
    if (c.x[4] != 1 || c.x[5] != 2) fail("casp: a pair with another high half was swapped");
  }
}

uint64_t g_swapped_sum[kThreads];

void* worker(void* arg) {
  const unsigned id = static_cast<unsigned>(reinterpret_cast<uintptr_t>(arg));
  const uint64_t bit = 1ull << id;
  Cpu c;
  uint64_t seen32 = 0, seen[2] = {}, seen32p[2] = {}, seen_small[2] = {};
  for (unsigned i = 0; i < kRounds; i++) {
    c.x[1] = 1;
    c.run(kLdadd64, kAdd);
    c.run(kLdadd32, kWithin16);
    for (;;) { // increment by CAS
      c.x[1] = seen32;
      c.x[2] = seen32 + 1;
      c.run(kCas32, kCasl);
      if (c.x[1] == seen32) break;
      seen32 = c.x[1];
    }
    for (int wide = 0; wide < 2; wide++) { // both halves of a pair, 16 and 8 bytes
      uint64_t* s = wide ? seen : seen32p;
      for (;;) {
        c.x[4] = s[0];
        c.x[5] = s[1];
        c.x[6] = s[0] + 1;
        c.x[7] = s[1] + 1;
        c.run(wide ? kCasp64 : kCasp32, wide ? kPair : kPair32);
        if (c.x[4] == s[0] && c.x[5] == s[1]) break;
        s[0] = c.x[4];
        s[1] = c.x[5];
      }
    }
    c.x[1] = 1;
    c.run(kLdadd8, kAdd8);
    c.run(kLdadd16, kAdd16);
    for (unsigned n = 0; n < 2; n++) { // increment by CAS, 8 and 16 bits
      const uint64_t mask = n ? 0xffff : 0xff;
      uint64_t& s = seen_small[n];
      for (;;) {
        c.x[1] = s;
        c.x[2] = (s + 1) & mask;
        c.run(n ? kCas16b : kCas8b, n ? kCas16 : kCas8);
        if (c.x[1] == s) break;
        s = c.x[1];
      }
    }
    // this thread owns one bit; a lost update by another thread shows as its old value
    c.x[1] = bit;
    c.run(kLdset64, kBits);
    if (c.x[2] & bit) fail("ldset: own bit already set");
    c.run(kLdclr64, kBits);
    if (!(c.x[2] & bit)) fail("ldclr: own bit lost");
    c.run(kLdeor64, kBits);
    if (c.x[2] & bit) fail("ldeor: own bit still set");
    c.run(kLdeor64, kBits);
    if (!(c.x[2] & bit)) fail("ldeor: own bit lost");
    c.x[1] = static_cast<uint64_t>(id) * kRounds + i + 1; // every token is swapped in once
    c.run(kSwp64, kSwap);
    g_swapped_sum[id] += c.x[2];
  }
  return nullptr;
}

uint64_t load(uint64_t off, unsigned n) {
  uint64_t v = 0;
  memcpy(&v, reinterpret_cast<void*>(kBase + off), n);
  return v;
}

} // namespace

int main(int argc, char** argv) {
  const bool strict = argc > 1 && !strcmp(argv[1], "strict");
  alarm(100);
  if (gmem_init(kBase, 1 << 20) || gmem_map(kBase, 2 * GMEM_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0) < 0)
    fail("gmem setup");
  if (strict && (gmem_protect(kBase + GMEM_PAGE, GMEM_PAGE, 0) || gmem_set_strict(1))) fail("strict setup");
  casp_halves();
  pthread_t t[kThreads];
  for (uintptr_t i = 0; i < kThreads; i++)
    if (pthread_create(&t[i], nullptr, worker, reinterpret_cast<void*>(i))) fail("pthread_create");
  for (auto th : t) pthread_join(th, nullptr);
  single_copy();
  store_buffering();
  if (strict && gmem_set_strict(0)) fail("strict off");
  const uint64_t n = static_cast<uint64_t>(kThreads) * kRounds;
  uint64_t sum = load(kSwap, 8);
  for (uint64_t s : g_swapped_sum) sum += s;
  const struct {
    const char* what;
    uint64_t got, want;
  } checks[] = {
      {"ldadd", load(kAdd, 8), n},
      {"ldadd misaligned within 16", load(kWithin16, 4), n},
      {"cas", load(kCasl, 4), n},
      {"casp 16 low", load(kPair, 8), n},
      {"casp 16 high", load(kPair + 8, 8), n},
      {"casp 8 low", load(kPair32, 4), n},
      {"casp 8 high", load(kPair32 + 4, 4), n},
      {"bits", load(kBits, 8), 0},
      {"ldadd 8", load(kAdd8, 1), n & 0xff},
      {"ldadd 16", load(kAdd16, 2), n & 0xffff},
      {"cas 8", load(kCas8, 1), n & 0xff},
      {"cas 16", load(kCas16, 2), n & 0xffff},
      {"swp", sum, n * (n + 1) / 2},
  };
  for (const auto& c : checks)
    if (c.got != c.want) {
      fprintf(stderr, "FAIL: %s: %llu, want %llu\n", c.what, (unsigned long long)c.got, (unsigned long long)c.want);
      return 1;
    }
  printf("fex_atomics_test %s: ok\n", strict ? "strict" : "union");
  return 0;
}
