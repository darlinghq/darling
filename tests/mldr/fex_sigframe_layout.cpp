// The x86_64 signal frame the FEXCore shim builds, against the Linux x86_64 ABI a guest handler relies on.
// Needs FEX's source tree for its x86_64 ucontext definitions (header only), not FEXCore itself.
#include "emu/fex/darling_fexcore_sigframe_layout.h"

#include <cstddef>
#include <cstdio>

namespace X64 = FEXCore::x86_64;
using namespace darling_fex;

static int failures = 0;

static void check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) {
    failures++;
  }
}

int main() {
  // struct ucontext as the x86_64 kernel writes it up to uc_sigmask (uapi asm/ucontext.h, asm/sigcontext.h):
  // uc_flags, uc_link, a 24-byte stack_t, then a 256-byte sigcontext with r8..r15, rdi, rsi, rbp, rbx, rdx,
  // rax, rcx, rsp, rip, eflags, cs/gs/fs/ss, err, trapno, oldmask, cr2 (glibc's REG_* order), fpstate.
  check(offsetof(X64::ucontext_t, uc_link) == 8 && offsetof(X64::ucontext_t, uc_stack) == 16, "ucontext header");
  check(sizeof(X64::stack_t) == 24 && offsetof(X64::stack_t, ss_flags) == 8 && offsetof(X64::stack_t, ss_size) == 16,
        "stack_t: ss_sp, ss_flags, ss_size");
  check(offsetof(X64::ucontext_t, uc_mcontext) == 40, "uc_mcontext at 40");
  check(X64::FEX_REG_R8 == 0 && X64::FEX_REG_RDI == 8 && X64::FEX_REG_RAX == 13 && X64::FEX_REG_RSP == 15 &&
          X64::FEX_REG_RIP == 16 && X64::FEX_REG_EFL == 17 && X64::FEX_REG_CSGSFS == 18 && X64::FEX_REG_TRAPNO == 20 &&
          X64::FEX_REG_CR2 == 22,
        "gregs in the kernel's sigcontext order");
  check(offsetof(X64::mcontext_t, fpregs) == 23 * 8, "fpstate pointer after the 23 gregs");
  check(offsetof(X64::ucontext_t, uc_sigmask) == 40 + 256, "uc_sigmask right after the 256-byte sigcontext");

  // The fxsave layout of the fp state, and the xstate extension marker.
  check(sizeof(X64::_libc_fpstate) == 512, "fxsave area is 512 bytes");
  check(offsetof(X64::_libc_fpstate, mxcsr) == 24 && offsetof(X64::_libc_fpstate, _st) == 32 &&
          offsetof(X64::_libc_fpstate, _xmm) == 160 && offsetof(X64::_libc_fpstate, sw_reserved) == 464,
        "mxcsr, st, xmm and the software bytes at their fxsave offsets");
  check(sizeof(X64::xstate) == 840 && offsetof(X64::xstate, xstate_hdr) == 512 && offsetof(X64::xstate, ymmh) == 576,
        "xstate: header at 512, ymm high halves at 576");

  check(sizeof(siginfo_t) == 128, "siginfo_t is 128 bytes on the host, as on x86_64");

  // rt_sigframe order: return address at the stack pointer, then ucontext, then siginfo. (Linux's ucontext is
  // 304 bytes there; this one keeps glibc's 128-byte uc_sigmask, so siginfo sits later. A handler finds both
  // through its rsi and rdx arguments, and rt_sigreturn through its stack pointer.)
  check(kFrameUContext == 8 && kFrameSigInfo == 8 + sizeof(X64::ucontext_t) && kFrameBackup == kFrameSigInfo + 128,
        "return address, ucontext, siginfo, backup address");

  bool aligned = true, ordered = true, below = true;
  for (uint64_t top = 0x7fff0000; top < 0x7fff0000 + 256; top += 8) {
    for (bool avx : {false, true}) {
      const X64FrameLayout l = x64_frame_layout(top, avx);
      const uint64_t fp_size = avx ? sizeof(X64::xstate) : sizeof(X64::_libc_fpstate);
      aligned &= l.entry_sp % 16 == 8 && l.fpstate % 64 == 0;
      ordered &= l.ucontext == l.entry_sp + 8 && l.siginfo == l.ucontext + sizeof(X64::ucontext_t) &&
                 l.backup + 8 <= l.fpstate;
      below &= l.fpstate + fp_size <= top;
    }
  }
  // The saved host context rides in the frame (a handler left by longjmp never runs rt_sigreturn, so a copy on
  // the host stack would be lost): inside the frame, 16-byte aligned, clear of the siginfo and the fp state.
  constexpr uint64_t kSaved = 2192; // size of the shim's SignalBackup; any size must fit
  bool in_frame = true, same_without = true, found = true;
  for (uint64_t top = 0x7fff0000; top < 0x7fff0000 + 256; top += 8) {
    for (bool avx : {false, true}) {
      for (uint64_t size : {uint64_t(16), kSaved, uint64_t(4104)}) {
        const X64FrameLayout l = x64_frame_layout(top, avx, size);
        in_frame &= l.backup_data % 16 == 0 && l.backup_data >= l.backup + 8 && l.backup_data + size <= l.fpstate &&
                    l.entry_sp % 16 == 8 && l.fpstate + (avx ? sizeof(X64::xstate) : sizeof(X64::_libc_fpstate)) <= top;
        found &= backup_data_at(l.entry_sp) == l.backup_data;
      }
      const X64FrameLayout none = x64_frame_layout(top, avx);
      same_without &= none.entry_sp == x64_frame_layout(top, avx, 0).entry_sp && none.backup_data + 8 <= none.fpstate;
    }
  }
  check(in_frame, "the saved host context lies inside the frame, aligned, below the fp state");
  check(found, "rt_sigreturn finds the saved host context from the handler's stack pointer");
  check(same_without, "a frame without a saved host context keeps the plain layout");

  check(aligned, "rsp is 8 modulo 16 at handler entry and the fp state is 64-byte aligned");
  check(ordered, "the frame is laid out in order below the fp state");
  check(below, "nothing is written above the given stack pointer");

  // i386 rt_sigframe layout (arch/x86/include/asm/sigframe.h) and siginfo32 conversion.
  namespace X86 = FEXCore::x86;
  check(sizeof(X86::siginfo_t) == 128 && sizeof(X86::ucontext_t) == 236 && sizeof(X86::stack_t) == 12 &&
          sizeof(X86::mcontext_t) == 88 && sizeof(X86::_libc_fpstate) == 624 && sizeof(X86::xstate) == 952,
        "i386 ucontext, siginfo, stack_t and fpstate sizes match the Linux i386 ABI");
  check(kFrame32SigInfo == 16 && kFrame32UContext == 144 && kFrame32Backup == 388 && kFrame32Size == 396,
        "i386 rt_sigframe fields: pretcode, sig, pinfo, puc, siginfo, ucontext, retcode, backup");

  bool a32 = true, o32 = true, b32 = true, in32 = true, f32 = true;
  for (uint64_t top = 0xbfff0000; top < 0xbfff0000 + 256; top += 4) {
    for (bool avx : {false, true}) {
      const uint64_t fp_size = avx ? sizeof(X86::xstate) : sizeof(X86::_libc_fpstate);
      const IA32FrameLayout plain = ia32_frame_layout(top, avx);
      a32 &= plain.entry_sp % 16 == 12 && plain.fpstate % 64 == 0;
      o32 &= plain.siginfo == plain.entry_sp + 16 && plain.ucontext == plain.entry_sp + 144 &&
             plain.backup == plain.entry_sp + 388 && plain.backup + 8 <= plain.fpstate;
      b32 &= plain.fpstate + fp_size <= top;
      for (uint64_t size : {uint64_t(16), kSaved, uint64_t(4104)}) {
        const IA32FrameLayout l = ia32_frame_layout(top, avx, size);
        in32 &= l.entry_sp % 16 == 12 && l.backup_data % 16 == 0 && l.backup_data >= l.backup + 8 &&
                l.backup_data + size <= l.fpstate && l.fpstate + fp_size <= top;
        f32 &= backup32_data_at(l.entry_sp) == l.backup_data;
      }
    }
  }
  check(a32 && o32 && b32, "i386 frame alignment (esp 12 mod 16, fpstate 64-byte) and ordering below sp");
  check(in32 && f32, "i386 saved host context lies aligned inside the frame and is located from entry_sp");

  // siginfo_t 64->32 conversion across KILL, FAULT, FAULT_RIP, CHLD, RT, TIMER, POLL, SYS.
  siginfo_t h {};
  X86::siginfo_t g = [] { siginfo_t z {}; return X86::siginfo_t(z); }();
  h.si_errno = 7;
  h.si_pid = 1234;
  h.si_uid = 1000;
  fill_ia32_siginfo(&h, &g, SIGUSR1, SI_USER, 0, false, 0, 0x401000);
  check(g.si_signo == SIGUSR1 && g.si_errno == 7 && g.si_code == SI_USER &&
          g._sifields._kill.pid == 1234 && g._sifields._kill.uid == 1000,
        "siginfo32 KILL layout");

  h = {};
  h.si_addr = reinterpret_cast<void*>(0x12345678ULL);
  fill_ia32_siginfo(&h, &g, SIGSEGV, SEGV_MAPERR, 0, false, 0, 0x401000);
  check(g.si_signo == SIGSEGV && g.si_code == SEGV_MAPERR && g._sifields._sigfault.addr == 0x12345678u,
        "siginfo32 FAULT data address");

  fill_ia32_siginfo(&h, &g, SIGILL, ILL_ILLOPC, 0, true, 0, 0x402222);
  check(g.si_signo == SIGILL && g.si_code == ILL_ILLOPC && g._sifields._sigfault.addr == 0x402222u,
        "siginfo32 FAULT_RIP uses original eip");

  fill_ia32_siginfo(&h, &g, SIGSEGV, SEGV_ACCERR, FEXCore::X86State::X86_PF_INSTR, true, 0x403333, 0x402222);
  check(g._sifields._sigfault.addr == 0x403333u, "siginfo32 instruction-fetch SIGSEGV prefers fault_addr");

  h = {};
  h.si_pid = 99;
  h.si_uid = 501;
  h.si_status = 42;
  h.si_utime = 11;
  h.si_stime = 22;
  fill_ia32_siginfo(&h, &g, SIGCHLD, CLD_EXITED, 0, false, 0, 0);
  check(g._sifields._sigchld.pid == 99 && g._sifields._sigchld.uid == 501 && g._sifields._sigchld.status == 42 &&
          g._sifields._sigchld.utime == 11 && g._sifields._sigchld.stime == 22,
        "siginfo32 CHLD layout");

  h = {};
  h.si_pid = 77;
  h.si_uid = 88;
  h.si_int = 0x55aa;
  fill_ia32_siginfo(&h, &g, SIGUSR2, SI_QUEUE, 0, false, 0, 0);
  check(g._sifields._rt.pid == 77 && g._sifields._rt.uid == 88 && g._sifields._rt.sigval.sival_int == 0x55aa,
        "siginfo32 RT layout");

  h = {};
  h.si_timerid = 5;
  h.si_overrun = 3;
  h.si_int = 999;
  fill_ia32_siginfo(&h, &g, SIGALRM, SI_TIMER, 0, false, 0, 0);
  check(g._sifields._timer.tid == 5 && g._sifields._timer.overrun == 3 && g._sifields._timer.sigval.sival_int == 999,
        "siginfo32 TIMER layout");

  h = {};
  h.si_band = 16;
  h.si_fd = 9;
  fill_ia32_siginfo(&h, &g, SIGPOLL, POLL_IN, 0, false, 0, 0);
  check(g._sifields._poll.band == 16 && g._sifields._poll.fd == 9, "siginfo32 POLL layout");

  h = {};
  h.si_call_addr = reinterpret_cast<void*>(0x08048000ULL);
  h.si_syscall = 173;
  fill_ia32_siginfo(&h, &g, SIGSYS, 1 /* SYS_SECCOMP */, 0, false, 0, 0);
  check(g._sifields._sigsys.call_addr == 0x08048000u && g._sifields._sigsys.syscall == 173 &&
          g._sifields._sigsys.arch == (0x40000000u | 3u),
        "siginfo32 SYS layout reports AUDIT_ARCH_I386");

  return failures ? 1 : 0;
}
