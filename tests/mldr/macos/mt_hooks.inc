// SPDX-License-Identifier: GPL-3.0-only
// Test hooks mt_run.sh compiles into copies of fex_host.cpp: a host thread stands in for the other guest threads.
// MT_CHURN=prot|map changes the second 4K page of the host page the first mixed fault hit; far changes a page the guest
// never touches, inside every fault, so no two faults are without a change. MT_CLOSE_RCV=1 unmaps the guest's buffer
// between a receive and its copy to the guest.
bool is_mixed_page(uint64_t addr);

static uint64_t g_mt_target, g_mt_far;
static bool g_mt_undo; // a marked result word was closed: an undo is expected

static void mt_note(uint64_t addr) {
  if (g_mt_far) { // from the handler itself: a thread would miss some gaps on a loaded machine
    static unsigned n;
    (void)gmem_protect(g_mt_far, GMEM_PAGE, n++ & 1 ? GMEM_PROT_READ | GMEM_PROT_WRITE : 0);
    return;
  }
  uint64_t none = 0;
  // only the guest mode's own page, whose second 4K page it closed: the image has mixed pages of its own
  if (getenv("MT_CHURN") && is_mixed_page(addr) && gmem_query((addr & ~(kHostPage - 1)) + GMEM_PAGE) == 0)
    __atomic_compare_exchange_n(&g_mt_target, &none, addr & ~(kHostPage - 1), false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static void* mt_churn(void* arg) {
  const char* mode = static_cast<const char*>(arg);
  const bool map = !strcmp(mode, "map");
  uint64_t a = 0;
  while (!(a = __atomic_load_n(&g_mt_target, __ATOMIC_SEQ_CST))) sched_yield();
  a += GMEM_PAGE;
  for (unsigned i = 0;; i++) {
    if (!map) {
      (void)gmem_protect(a, GMEM_PAGE, i & 1 ? GMEM_PROT_READ | GMEM_PROT_WRITE : 0);
    } else {
      (void)gmem_unmap(a, GMEM_PAGE);
      (void)gmem_map(a, GMEM_PAGE, i & 1 ? GMEM_PROT_READ | GMEM_PROT_WRITE : 0, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
    }
  }
  return nullptr;
}

static void mt_start() {
  pthread_t t;
  char* mode = getenv("MT_CHURN");
  if (mode && !strcmp(mode, "far")) { // the last host page but 64, which the guest never maps
    g_mt_far = reinterpret_cast<uint64_t>(g_win) + g_win_size - 64 * kHostPage;
    mode = nullptr; // no thread
    if (gmem_map(g_mt_far, GMEM_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0) < 0) die("mt hooks: no far page");
  }
  if (mode && pthread_create(&t, nullptr, mt_churn, mode)) die("mt hooks: no thread");
}

// the guest marks a result word to have its page turn read-only between the call and the copy of the result
static void mt_before_copyout(uint32_t addr) {
  const uint64_t p = reinterpret_cast<uint64_t>(g_win) + addr;
  if (gmem_pin(p, 4, GMEM_PROT_READ) != 0) return;
  const bool marked = *reinterpret_cast<const uint32_t*>(p) == 0x5a17c10eu;
  gmem_unpin(p, 4);
  g_mt_undo |= marked;
  if (marked) (void)gmem_protect(p & ~(GMEM_PAGE - 1), GMEM_PAGE, GMEM_PROT_READ);
}

// failures and races the guest cannot make itself
static void mt_invalidate(uint64_t addr, uint64_t len) {
  // a map calls the hook too: only the undo leaves its page unmapped
  if (g_mt_undo && len == GMEM_PAGE && gmem_query(reinterpret_cast<uint64_t>(g_win) + addr) == GMEM_ENOMEM) {
    (void)!write(2, "mt hooks: dropped after the failed copy\n", 40);
    g_mt_undo = false;
  }
  fex_invalidate(addr, len);
}

static long mt_protect(uint64_t a, uint64_t len, unsigned prot) { // a change to no access is reported as half done
  const long r = gmem_protect(a, len, prot);
  return r == 0 && !prot && getenv("MT_PROTECT_EIO") ? GMEM_EIO : r;
}

static int mt_unmap(uint64_t addr, uint64_t len) { // so is a vm_deallocate of three pages
  const int e = guest_sys_vm_free(&g_sys, addr, len);
  return e == 0 && len == 3 * GMEM_PAGE ? EIO : e;
}

static void mt_other_thread(void* uc, uint64_t pc) { // as a second thread with the same alignment fault would
  if (getenv("MT_BACKPATCH"))
    (void)FEXCore::ArchHelpers::Arm64::HandleUnalignedAccess(g_thread, FEXCore::ArchHelpers::Arm64::UnalignedHandlerType::HalfBarrier, pc, ha_fault_gprs(uc));
}

static void mt_after_rcv(uint32_t option, uint32_t msg_addr, kern_return_t kr) {
  if (getenv("MT_CLOSE_RCV") && (option & MACH_RCV_MSG) && kr == KERN_SUCCESS)
    (void)gmem_unmap(reinterpret_cast<uint64_t>(g_win) + (msg_addr & ~(GMEM_PAGE - 1)), GMEM_PAGE);
}
