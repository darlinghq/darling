// SPDX-License-Identifier: GPL-3.0-only
// Async-signal-safe ARM64 memory instruction emulator for mixed 4K/16K host pages under gmem strict mode.
#ifndef MACMLDR_FEX_MEM_EMU_H
#define MACMLDR_FEX_MEM_EMU_H

#include <cstdint>
#include <cstring>
#include <mach/arm/_structs.h>

extern "C" {
#include "gmem.h"
}

enum class EmuResult { kNotDecoded, kDenied, kEmulated };

namespace fex_mem_emu {

inline uint64_t gpr_read(const __darwin_arm_thread_state64* ss, unsigned r, bool r31_is_sp) {
  if (r == 31) return r31_is_sp ? ss->__sp : 0ULL;
  return reinterpret_cast<const uint64_t*>(&ss->__x[0])[r];
}

inline void gpr_write(__darwin_arm_thread_state64* ss, unsigned r, uint64_t v) {
  if (r < 31) reinterpret_cast<uint64_t*>(&ss->__x[0])[r] = v;
}

inline int64_t sext(uint64_t v, unsigned bits) {
  return static_cast<int64_t>(v << (64 - bits)) >> (64 - bits);
}

inline uint64_t size_mask(unsigned sz) { return sz == 8 ? ~0ULL : (1ULL << (sz * 8)) - 1ULL; }

inline uint64_t sign_extend_load(uint64_t v, unsigned sz, bool to64) {
  uint64_t s = static_cast<uint64_t>(sext(v, sz * 8));
  return to64 ? s : static_cast<uint64_t>(static_cast<uint32_t>(s));
}

inline void simd_read(const __darwin_arm_neon_state64* ns, unsigned rt, void* out, unsigned sz) {
  std::memcpy(out, &ns->__v[rt], sz);
}

inline void simd_write(__darwin_arm_neon_state64* ns, unsigned rt, const void* in, unsigned sz) {
  __uint128_t z = 0;
  std::memcpy(&z, in, sz);
  ns->__v[rt] = z;
}

// Checks the 4K permissions and holds the host pages raised, counted, for the life of the object.
struct Pin {
  uint64_t ea;
  unsigned sz;
  bool ok;
  Pin(uint64_t e, unsigned s, unsigned access) : ea(e), sz(s), ok(gmem_pin(e, s, access) == 0) {}
  ~Pin() {
    if (ok) gmem_unpin(ea, sz);
  }
};

// One single-copy atomic access per element, as the JIT's own loads and stores are on this host: a site backpatched after
// a misaligned fault is plain. Each case is a constant size, so it compiles to one instruction (two for 32 bytes).
inline void copy_once(void* d, const void* s, unsigned n) {
  switch (n) {
  case 1: __builtin_memcpy(d, s, 1); break;
  case 2: __builtin_memcpy(d, s, 2); break;
  case 4: __builtin_memcpy(d, s, 4); break;
  case 8: __builtin_memcpy(d, s, 8); break;
  case 16: __builtin_memcpy(d, s, 16); break;
  default:
    __builtin_memcpy(d, s, 16);
    __builtin_memcpy(static_cast<uint8_t*>(d) + 16, static_cast<const uint8_t*>(s) + 16, 16);
  }
}

// Checks 4K permissions before lifting host protection; leaves memory untouched on denial.
inline bool guarded_read(uint64_t ea, unsigned sz, void* out) {
  Pin pin(ea, sz, GMEM_PROT_READ);
  if (!pin.ok) return false;
  copy_once(out, reinterpret_cast<const void*>(ea), sz);
  return true;
}

inline bool guarded_write(uint64_t ea, unsigned sz, const void* in) {
  Pin pin(ea, sz, GMEM_PROT_WRITE);
  if (!pin.ok) return false;
  copy_once(reinterpret_cast<void*>(ea), in, sz);
  return true;
}

// The host's own LSE instructions, so an emulated atomic is atomic against native ones on other threads. LSE2 covers a
// misaligned access that stays inside 16 bytes; one that crosses faults with an alignment status and never gets here.
template <typename T>
inline uint64_t rmw(uint64_t ea, unsigned o3, unsigned opc, uint64_t src) {
  T* p = reinterpret_cast<T*>(ea);
  const T v = static_cast<T>(src);
  if (o3 == 1) return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST);
  if (opc == 0) return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST);
  if (opc == 1) return __atomic_fetch_and(p, static_cast<T>(~v), __ATOMIC_SEQ_CST);
  if (opc == 2) return __atomic_fetch_xor(p, v, __ATOMIC_SEQ_CST);
  return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST);
}

template <typename T>
inline T cas(uint64_t ea, T expect, T desired) {
  __atomic_compare_exchange_n(reinterpret_cast<T*>(ea), &expect, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return expect;
}

inline bool crosses16(uint64_t ea, unsigned sz) { return (ea & 15) + sz > 16; }

inline bool plain_after_backpatch(uint32_t insn) { // LDR/STR (register) and LDUR/STUR, what FEX patches a load or store to
  return (insn & 0x3FBFFC00u) == 0x383F6800u || (insn & 0x3BA00C00u) == 0x38000000u;
}

// Size and permission of the access an alignment fault came from; only atomic, exclusive and ordered ones fault that way.
inline bool misaligned_span(uint32_t insn, unsigned* sz, unsigned* access) {
  const unsigned size = 1u << ((insn >> 30) & 3u), opc = (insn >> 22) & 3u;
  *sz = size;
  if ((insn & 0x3FFFFC00u) == 0x08DFFC00u || (insn & 0x3FFFFC00u) == 0x38BFC000u) *access = GMEM_PROT_READ;
  else if ((insn & 0x3FFFFC00u) == 0x089FFC00u) *access = GMEM_PROT_WRITE;
  else if ((insn & 0x3FFF7C00u) == 0x085F7C00u) *access = GMEM_PROT_READ | GMEM_PROT_WRITE; // LDXR/LDAXR, the head of a RMW loop
  else if ((insn & 0x3F200C00u) == 0x19000000u) *access = opc ? GMEM_PROT_READ : GMEM_PROT_WRITE;
  else if ((insn & 0x3B200C00u) == 0x38200000u || (insn & 0x3FA07C00u) == 0x08A07C00u) *access = GMEM_PROT_READ | GMEM_PROT_WRITE;
  else if ((insn & 0xBFA07C00u) == 0x08207C00u) *sz = (insn & (1u << 30)) ? 16u : 8u, *access = GMEM_PROT_READ | GMEM_PROT_WRITE;
  else return false;
  return true;
}

inline EmuResult do_single_mem(uint64_t ea, unsigned size, bool V, unsigned opc, unsigned rt, unsigned rn,
                              bool do_wb, uint64_t wb_val, __darwin_arm_thread_state64* ss,
                              __darwin_arm_neon_state64* ns) {
  if (V) {
    if (size != 0 && (opc & 2)) return EmuResult::kNotDecoded;
    const unsigned sz = 1u << ((size == 0 && (opc & 2)) ? 4u : size);
    const bool is_load = (opc & 1) != 0;
    uint8_t buf[16] = {};
    if (is_load) {
      if (!guarded_read(ea, sz, buf)) return EmuResult::kDenied;
      simd_write(ns, rt, buf, sz);
    } else {
      simd_read(ns, rt, buf, sz);
      if (!guarded_write(ea, sz, buf)) return EmuResult::kDenied;
    }
    if (do_wb) {
      if (rn < 31) reinterpret_cast<uint64_t*>(&ss->__x[0])[rn] = wb_val;
      else ss->__sp = wb_val;
    }
    ss->__pc += 4;
    return EmuResult::kEmulated;
  }
  if (size == 3 && opc >= 2) return EmuResult::kNotDecoded;
  if (size == 2 && opc == 3) return EmuResult::kNotDecoded; // PRFM handled by caller (no writeback)
  const unsigned sz = 1u << size;
  if (opc == 0) {
    uint64_t v = gpr_read(ss, rt, false);
    if (!guarded_write(ea, sz, &v)) return EmuResult::kDenied;
  } else {
    uint64_t v = 0;
    if (!guarded_read(ea, sz, &v)) return EmuResult::kDenied;
    if (opc == 2 || opc == 3) v = sign_extend_load(v, sz, opc == 2);
    gpr_write(ss, rt, v);
  }
  if (do_wb) {
    if (rn < 31) reinterpret_cast<uint64_t*>(&ss->__x[0])[rn] = wb_val;
    else ss->__sp = wb_val;
  }
  ss->__pc += 4;
  return EmuResult::kEmulated;
}

inline EmuResult try_single(uint32_t insn, __darwin_arm_thread_state64* ss, __darwin_arm_neon_state64* ns) {
  const unsigned size = (insn >> 30) & 3u, V = (insn >> 26) & 1u, opc = (insn >> 22) & 3u;
  const unsigned rn = (insn >> 5) & 31u, rt = insn & 31u;
  const uint64_t base = gpr_read(ss, rn, true);
  const unsigned scale = (V && size == 0 && (opc & 2)) ? 4u : size;

  if ((insn & 0x3B000000u) == 0x39000000u) { // unsigned immediate
    if (!V && size == 2 && opc == 3) { ss->__pc += 4; return EmuResult::kEmulated; } // PRFM
    const uint64_t off = static_cast<uint64_t>((insn >> 10) & 0xFFFu) << scale;
    return do_single_mem(base + off, size, V, opc, rt, rn, false, 0, ss, ns);
  }
  if ((insn & 0x3B200C00u) == 0x38000000u) { // LDUR/STUR unscaled
    if (!V && size == 2 && opc == 3) { ss->__pc += 4; return EmuResult::kEmulated; } // PRFUM
    const int64_t off = sext((insn >> 12) & 0x1FFu, 9);
    return do_single_mem(base + static_cast<uint64_t>(off), size, V, opc, rt, rn, false, 0, ss, ns);
  }
  if ((insn & 0x3B200400u) == 0x38000400u) { // post-index (0x400) or pre-index (0xC00)
    const int64_t off = sext((insn >> 12) & 0x1FFu, 9);
    const bool pre = (insn & 0x800u) != 0;
    const uint64_t wb = base + static_cast<uint64_t>(off);
    return do_single_mem(pre ? wb : base, size, V, opc, rt, rn, true, wb, ss, ns);
  }
  if ((insn & 0x3B200C00u) == 0x38200800u) { // register offset
    if (!V && size == 2 && opc == 3) { ss->__pc += 4; return EmuResult::kEmulated; } // PRFM reg
    const unsigned rm = (insn >> 16) & 31u, opt = (insn >> 13) & 7u, s = (insn >> 12) & 1u;
    uint64_t off = gpr_read(ss, rm, false);
    if (opt == 2) off = static_cast<uint32_t>(off);
    else if (opt == 6) off = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(off)));
    else if (opt != 3 && opt != 7) return EmuResult::kNotDecoded;
    if (s) off <<= scale;
    return do_single_mem(base + off, size, V, opc, rt, rn, false, 0, ss, ns);
  }
  return EmuResult::kNotDecoded;
}

inline EmuResult try_pair(uint32_t insn, __darwin_arm_thread_state64* ss, __darwin_arm_neon_state64* ns) {
  if ((insn & 0x3A000000u) != 0x28000000u) return EmuResult::kNotDecoded;
  const unsigned opc = (insn >> 30) & 3u, V = (insn >> 26) & 1u;
  const unsigned mode = (insn >> 23) & 3u, L = (insn >> 22) & 1u;
  if (opc == 3 || (!V && opc == 1 && (L == 0 || mode == 0))) return EmuResult::kNotDecoded;
  const unsigned esz = V ? (4u << opc) : (opc == 2 ? 8u : 4u);
  const int64_t off = sext((insn >> 15) & 0x7Fu, 7) * static_cast<int64_t>(esz);
  const unsigned rt2 = (insn >> 10) & 31u, rn = (insn >> 5) & 31u, rt = insn & 31u;
  const uint64_t base = gpr_read(ss, rn, true);
  const bool pre_or_off = (mode != 1);
  const bool do_wb = (mode == 1 || mode == 3);
  const uint64_t wb = base + static_cast<uint64_t>(off);
  const uint64_t ea = pre_or_off ? wb : base;

  uint8_t buf[32] = {};
  if (L) {
    if (!guarded_read(ea, 2 * esz, buf)) return EmuResult::kDenied;
    if (V) {
      simd_write(ns, rt, buf, esz);
      simd_write(ns, rt2, buf + esz, esz);
    } else {
      uint64_t v0 = 0, v1 = 0;
      std::memcpy(&v0, buf, esz);
      std::memcpy(&v1, buf + esz, esz);
      if (opc == 1) { v0 = sign_extend_load(v0, 4, true); v1 = sign_extend_load(v1, 4, true); }
      gpr_write(ss, rt, v0);
      gpr_write(ss, rt2, v1);
    }
  } else {
    if (V) {
      simd_read(ns, rt, buf, esz);
      simd_read(ns, rt2, buf + esz, esz);
    } else {
      uint64_t v0 = gpr_read(ss, rt, false), v1 = gpr_read(ss, rt2, false);
      std::memcpy(buf, &v0, esz);
      std::memcpy(buf + esz, &v1, esz);
    }
    if (!guarded_write(ea, 2 * esz, buf)) return EmuResult::kDenied;
  }
  if (do_wb) {
    if (rn < 31) reinterpret_cast<uint64_t*>(&ss->__x[0])[rn] = wb;
    else ss->__sp = wb;
  }
  ss->__pc += 4;
  return EmuResult::kEmulated;
}

inline EmuResult try_atomic_and_tso(uint32_t insn, __darwin_arm_thread_state64* ss) {
  const unsigned size = (insn >> 30) & 3u, rn = (insn >> 5) & 31u, rt = insn & 31u;
  const uint64_t base = gpr_read(ss, rn, true);

  // LDAR*, STLR*, LDAPR*
  if ((insn & 0x3FFFFC00u) == 0x08DFFC00u || (insn & 0x3FFFFC00u) == 0x38BFC000u) {
    const unsigned sz = 1u << size;
    uint64_t v = 0;
    if (!guarded_read(base, sz, &v)) return EmuResult::kDenied;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    gpr_write(ss, rt, v);
    ss->__pc += 4;
    return EmuResult::kEmulated;
  }
  if ((insn & 0x3FFFFC00u) == 0x089FFC00u) {
    const unsigned sz = 1u << size;
    uint64_t v = gpr_read(ss, rt, false);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if (!guarded_write(base, sz, &v)) return EmuResult::kDenied;
    ss->__pc += 4;
    return EmuResult::kEmulated;
  }
  // RCPC2 LDAPUR* / STLUR*
  if ((insn & 0x3F200C00u) == 0x19000000u) {
    const unsigned opc = (insn >> 22) & 3u;
    if ((size == 3 && opc >= 2) || (size == 2 && opc == 3)) return EmuResult::kNotDecoded;
    const uint64_t ea = base + static_cast<uint64_t>(sext((insn >> 12) & 0x1FFu, 9));
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    const EmuResult r = do_single_mem(ea, size, false, opc, rt, rn, false, 0, ss, nullptr);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return r;
  }
  // LSE LDADD/LDCLR/LDEOR/LDSET/SWP
  if ((insn & 0x3B200C00u) == 0x38200000u) {
    const unsigned o3 = (insn >> 15) & 1u, opc = (insn >> 12) & 7u, rs = (insn >> 16) & 31u;
    if (!((o3 == 0 && opc <= 3) || (o3 == 1 && opc == 0))) return EmuResult::kNotDecoded;
    const unsigned sz = 1u << size;
    if (crosses16(base, sz)) return EmuResult::kNotDecoded;
    Pin pin(base, sz, GMEM_PROT_READ | GMEM_PROT_WRITE);
    if (!pin.ok) return EmuResult::kDenied;
    const uint64_t src = gpr_read(ss, rs, false);
    uint64_t oldv = 0;
    if (sz == 1) oldv = rmw<uint8_t>(base, o3, opc, src);
    else if (sz == 2) oldv = rmw<uint16_t>(base, o3, opc, src);
    else if (sz == 4) oldv = rmw<uint32_t>(base, o3, opc, src);
    else oldv = rmw<uint64_t>(base, o3, opc, src);
    gpr_write(ss, rt, oldv);
    ss->__pc += 4;
    return EmuResult::kEmulated;
  }
  // CAS*
  if ((insn & 0x3FA07C00u) == 0x08A07C00u) {
    const unsigned sz = 1u << size, rs = (insn >> 16) & 31u;
    if (crosses16(base, sz)) return EmuResult::kNotDecoded;
    Pin pin(base, sz, GMEM_PROT_READ | GMEM_PROT_WRITE);
    if (!pin.ok) return EmuResult::kDenied;
    const uint64_t e = gpr_read(ss, rs, false), n = gpr_read(ss, rt, false);
    uint64_t oldv = 0;
    if (sz == 1) oldv = cas<uint8_t>(base, e, n);
    else if (sz == 2) oldv = cas<uint16_t>(base, e, n);
    else if (sz == 4) oldv = cas<uint32_t>(base, e, n);
    else oldv = cas<uint64_t>(base, e, n);
    gpr_write(ss, rs, oldv);
    ss->__pc += 4;
    return EmuResult::kEmulated;
  }
  // CASP*
  if ((insn & 0xBFA07C00u) == 0x08207C00u) {
    const unsigned esz = (insn & (1u << 30)) ? 8u : 4u, rs = (insn >> 16) & 31u;
    if ((rs & 1u) || (rt & 1u) || crosses16(base, 2 * esz)) return EmuResult::kNotDecoded;
    Pin pin(base, 2 * esz, GMEM_PROT_READ | GMEM_PROT_WRITE);
    if (!pin.ok) return EmuResult::kDenied;
    const uint64_t e0 = gpr_read(ss, rs, false), e1 = gpr_read(ss, rs + 1, false);
    const uint64_t n0 = gpr_read(ss, rt, false), n1 = gpr_read(ss, rt + 1, false);
    if (esz == 8) {
      const unsigned __int128 e = e0 | static_cast<unsigned __int128>(e1) << 64, n = n0 | static_cast<unsigned __int128>(n1) << 64;
      const unsigned __int128 o = __sync_val_compare_and_swap(reinterpret_cast<unsigned __int128*>(base), e, n);
      gpr_write(ss, rs, static_cast<uint64_t>(o));
      gpr_write(ss, rs + 1, static_cast<uint64_t>(o >> 64));
    } else {
      const uint64_t o = cas<uint64_t>(base, (e0 & 0xffffffffu) | e1 << 32, (n0 & 0xffffffffu) | n1 << 32);
      gpr_write(ss, rs, o & 0xffffffffu);
      gpr_write(ss, rs + 1, o >> 32);
    }
    ss->__pc += 4;
    return EmuResult::kEmulated;
  }
  return EmuResult::kNotDecoded;
}

} // namespace fex_mem_emu

// Dispatches a faulting JIT memory instruction on a mixed 4K host page.
inline EmuResult emu_mixed_access(uint32_t insn, __darwin_arm_thread_state64* ss, __darwin_arm_neon_state64* ns) {
  if (auto r = fex_mem_emu::try_single(insn, ss, ns); r != EmuResult::kNotDecoded) return r;
  if (auto r = fex_mem_emu::try_pair(insn, ss, ns); r != EmuResult::kNotDecoded) return r;
  return fex_mem_emu::try_atomic_and_tso(insn, ss);
}

#endif
