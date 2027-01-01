# CMPH (C Minimal Perfect Hashing Library)

- Upstream: <https://github.com/bonitao/cmph>, the authors' own repository (Davi de Castro Reis,
  Djamel Belazzougui, Fabiano Cupertino Botelho, Nivio Ziviani).
- Version: tag v2.0.2, commit e5f83da75bfa5cf32c65615875c327de483fe64d, plus one patch, as the
  submodule `src/external/cmph` (fork <https://github.com/cristim/darling-cmph>, branch
  `fix/brz-pack-lp64`). The patch makes `src/brz.c` store 64-bit pointers in a packed BRZ function on
  every LP64 target, not only on x86_64 and ia64; without it `cmph_search_packed` crashes on arm64.
- Known upstream limit: `brz_pack` keeps only the whole part of BRZ's `c` value, so a packed BRZ
  function built with a fractional `c` (for example the FCH variant with its default `c` of 2.6)
  gives wrong results. The default BRZ (`c` = 1) is not affected.
- Licence: LGPL (`LGPL-2` in the submodule, which holds the text of version 2.1). `COPYING`:
  "The code of the cmph library is dual licensed under the LGPL version 2 and MPL 1.1 licenses."
  There is no permissive option, and MPL 1.1 is not compatible with the GPL. The LGPL fits: the code
  stays in a dylib of its own that programs link dynamically, and section 3 of LGPL 2.1 allows a
  copy to be taken under GPL version 2 or any later version, so also under Darling's GPL 3.0.
  The MPL text that `COPYING` also names is not installed, since that option is not taken.
  `cmph.spec` says "License: Proprietary"; that is an inconsistency of upstream's packaging file,
  and `COPYING` governs.
- Bundled code: `jenkins_hash.c` contains Bob Jenkins' hash, with his own terms at lines 79-80: "You may
  use this code any way you wish, private, educational, or commercial.  It's free." The command line
  tool's `wingetopt.c` (other terms) is not built.
- Unchecked: whether this reads a packed or dumped hash that was built by Apple's library, for
  example in macOS's language data. Only round trips within one build of this library are tested.
- Use: `src/libcmph` builds `/usr/lib/libcmph.dylib`. `libcmph.exp` exports the 32 functions and
  tables of CMPH's public API. Its sources are the public macOS SDK's `usr/lib/libcmph.tbd` and
  upstream's public header `src/cmph.h` (with `src/cmph_types.h`, which it includes), which declare
  the same 32 names. CMPH's internal functions are not exported.
