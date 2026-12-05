#ifndef _MLDR_FEX_DARLING_FEXCORE_SIGFRAME_LAYOUT_H_
#define _MLDR_FEX_DARLING_FEXCORE_SIGFRAME_LAYOUT_H_

// Where the x86_64 and i386 signal frames go on the guest stack. Only FEX's ucontext definitions and X86Enums
// are needed, so tests/mldr/fex_sigframe_layout.cpp checks this without FEXCore.

#include "Tools/LinuxEmulation/ArchHelpers/UContext.h"
#include <FEXCore/Core/X86Enums.h>

#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace darling_fex {

// From the stack pointer at handler entry: return address, ucontext, siginfo, then the address of the saved
// host context, which follows the pointer (16-byte aligned) when the handler interrupted emulated code. The
// fp state sits above it, 64-byte aligned. A handler returns with `ret`, so rt_sigreturn finds the ucontext at
// its stack pointer. The saved host context is part of the frame so that a handler the guest leaves with
// longjmp, which never reaches rt_sigreturn, gives it up with the rest of the frame.
constexpr size_t kFrameUContext = sizeof(uint64_t);
constexpr size_t kFrameSigInfo = kFrameUContext + sizeof(FEXCore::x86_64::ucontext_t);
constexpr size_t kFrameBackup = kFrameSigInfo + sizeof(siginfo_t);
constexpr size_t kFrameSize = kFrameBackup + sizeof(uint64_t);
constexpr size_t kRedZone = 128;

// Where the saved host context of the frame whose handler entered with stack pointer `entry_sp` lies.
constexpr uint64_t backup_data_at(uint64_t entry_sp) {
  return (entry_sp + kFrameSize + 15) & ~uint64_t(15);
}

struct X64FrameLayout {
  uint64_t entry_sp; // the return address; Linux's alignment for a function entry, 8 modulo 16
  uint64_t ucontext;
  uint64_t siginfo;
  uint64_t backup;      // the slot that holds the address of the saved host context
  uint64_t backup_data; // the saved host context (16-byte aligned), backup_size bytes
  uint64_t fpstate;
};

// `sp` is the stack pointer the frame goes below (red zone skipped, alternate stack chosen); the frame has
// room for `backup_size` bytes of saved host context.
constexpr X64FrameLayout x64_frame_layout(uint64_t sp, bool supports_avx, uint64_t backup_size = 0) {
  const uint64_t fp_size = supports_avx ? sizeof(FEXCore::x86_64::xstate) : sizeof(FEXCore::x86_64::_libc_fpstate);
  const uint64_t fpstate = (sp - fp_size) & ~uint64_t(63);
  // 8 more bytes cover the alignment of the saved context.
  const uint64_t room = backup_size ? backup_size + 8 : 0;
  const uint64_t entry_sp = ((fpstate - kFrameSize - room) & ~uint64_t(15)) - 8;
  return {entry_sp, entry_sp + kFrameUContext, entry_sp + kFrameSigInfo, entry_sp + kFrameBackup,
          backup_data_at(entry_sp), fpstate};
}

// Linux i386 rt_sigframe (arch/x86/include/asm/sigframe.h): pretcode, sig, pinfo, puc, 32-bit siginfo_t,
// 32-bit ucontext_t, 8-byte retcode, followed by our backup slot, 16-byte aligned saved host context, and
// 64-byte aligned fpstate. At handler entry esp % 16 == 12 (matching cdecl after `call`); after `ret` pops
// pretcode, rt_sigreturn sees esp == entry_sp + 4.
struct IA32RtSigFrame {
  uint32_t pretcode;
  int32_t sig;
  uint32_t pinfo;
  uint32_t puc;
  FEXCore::x86::siginfo_t info;
  FEXCore::x86::ucontext_t uc;
  uint8_t retcode[8];
};
static_assert(sizeof(IA32RtSigFrame) == 388, "i386 rt_sigframe size");
static_assert(offsetof(IA32RtSigFrame, sig) == 4 && offsetof(IA32RtSigFrame, pinfo) == 8 &&
              offsetof(IA32RtSigFrame, puc) == 12 && offsetof(IA32RtSigFrame, info) == 16 &&
              offsetof(IA32RtSigFrame, uc) == 144 && offsetof(IA32RtSigFrame, retcode) == 380,
              "i386 rt_sigframe offsets");

constexpr size_t kFrame32SigInfo = offsetof(IA32RtSigFrame, info);
constexpr size_t kFrame32UContext = offsetof(IA32RtSigFrame, uc);
constexpr size_t kFrame32Backup = sizeof(IA32RtSigFrame);
constexpr size_t kFrame32Size = kFrame32Backup + sizeof(uint64_t);

constexpr uint64_t backup32_data_at(uint64_t entry_sp) {
  return (entry_sp + kFrame32Size + 15) & ~uint64_t(15);
}

struct IA32FrameLayout {
  uint64_t entry_sp;    // pretcode; 12 modulo 16 so cdecl stack args start 16-byte aligned
  uint64_t siginfo;
  uint64_t ucontext;
  uint64_t backup;      // slot holding the address of the saved host context (0 if none)
  uint64_t backup_data; // saved host context (16-byte aligned), backup_size bytes
  uint64_t fpstate;
};

constexpr IA32FrameLayout ia32_frame_layout(uint64_t sp, bool supports_avx, uint64_t backup_size = 0) {
  const uint64_t fp_size = supports_avx ? sizeof(FEXCore::x86::xstate) : sizeof(FEXCore::x86::_libc_fpstate);
  const uint64_t fpstate = (sp - fp_size) & ~uint64_t(63);
  const uint64_t room = backup_size ? backup_size + 16 : 0;
  const uint64_t entry_sp = ((fpstate - kFrame32Size - room) & ~uint64_t(15)) - 4;
  return {entry_sp, entry_sp + kFrame32SigInfo, entry_sp + kFrame32UContext, entry_sp + kFrame32Backup,
          backup32_data_at(entry_sp), fpstate};
}

// Host 64-bit siginfo_t to Linux i386 32-bit siginfo_t (adapted from FEX GuestFramesManagement.cpp, MIT).
inline void fill_ia32_siginfo(const siginfo_t* host, FEXCore::x86::siginfo_t* guest, int sig, int si_code,
                              uint32_t err_code, bool fault_to_top, uint32_t fault_addr, uint32_t original_eip) {
  std::memset(guest, 0, sizeof(*guest));
  guest->si_signo = sig;
  guest->si_errno = host->si_errno;
  guest->si_code = si_code;

  if (si_code > SI_USER && si_code < SI_KERNEL) {
    if (sig == SIGSEGV || sig == SIGBUS || sig == SIGTRAP || sig == SIGILL || sig == SIGFPE) {
      const bool use_eip = sig == SIGILL || sig == SIGFPE || (err_code & FEXCore::X86State::X86_PF_INSTR);
      if (use_eip) {
        guest->_sifields._sigfault.addr =
          (fault_to_top && fault_addr && sig == SIGSEGV) ? fault_addr : original_eip;
      } else {
        guest->_sifields._sigfault.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(host->si_addr));
      }
    } else if (sig == SIGCHLD) {
      guest->_sifields._sigchld.pid = host->si_pid;
      guest->_sifields._sigchld.uid = static_cast<int32_t>(host->si_uid);
      guest->_sifields._sigchld.status = host->si_status;
      guest->_sifields._sigchld.utime = static_cast<int32_t>(host->si_utime);
      guest->_sifields._sigchld.stime = static_cast<int32_t>(host->si_stime);
    } else if (sig == SIGPOLL) {
      guest->_sifields._poll.band = static_cast<int32_t>(host->si_band);
      guest->_sifields._poll.fd = host->si_fd;
    } else if (sig == SIGSYS) {
      guest->_sifields._sigsys.call_addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(host->si_call_addr));
      guest->_sifields._sigsys.syscall = host->si_syscall;
      guest->_sifields._sigsys.arch = 0x40000000u | 3u; // AUDIT_ARCH_I386
    } else {
      guest->_sifields._kill.pid = host->si_pid;
      guest->_sifields._kill.uid = static_cast<int32_t>(host->si_uid);
    }
  } else if (si_code == SI_TIMER) {
    guest->_sifields._timer.tid = host->si_timerid;
    guest->_sifields._timer.overrun = host->si_overrun;
    guest->_sifields._timer.sigval.sival_int = host->si_int;
  } else if (si_code == SI_SIGIO) {
    guest->_sifields._poll.band = static_cast<int32_t>(host->si_band);
    guest->_sifields._poll.fd = host->si_fd;
  } else if (si_code < 0) {
    guest->_sifields._rt.pid = host->si_pid;
    guest->_sifields._rt.uid = static_cast<int32_t>(host->si_uid);
    guest->_sifields._rt.sigval.sival_int = host->si_int;
  } else {
    guest->_sifields._kill.pid = host->si_pid;
    guest->_sifields._kill.uid = static_cast<int32_t>(host->si_uid);
  }
}

} // namespace darling_fex

#endif // _MLDR_FEX_DARLING_FEXCORE_SIGFRAME_LAYOUT_H_
