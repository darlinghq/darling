# SPDX-License-Identifier: GPL-3.0-only
# Sourced by dhb.sh --mutants. mutant NAME FILE SED-EXPRESSION CHECK-THAT-MUST-FAIL
mutant "rate of the provider unchecked" AudioHardwareImplDH.cpp 's/d.rate_hz < 8000 || d.rate_hz > 384000/false/' "rate 0: none"
mutant "retry time ignored" AudioHardwareImplDH.cpp 's/if (Clock::now() < l.nextTry)/if (false)/' "asked once"
mutant "provider gone is not final" AudioHardwareImplDH.cpp 's/if (rc == DH_E_PROVIDER_GONE)/if (false)/' "gone: not asked again"
mutant "LIMIT is not retried" AudioHardwareImplDH.cpp 's/if (rc != DH_E_LIMIT || Clock::now() >= end)/if (true)/' "LIMIT then ok"
mutant "the probe channel stays open" AudioHardwareImplDH.cpp 's/	DHGetApi().close(conn, ch);//' "and its close"
mutant "dead is told twice" AudioHardwareImplDH.cpp 's/bool first = !l.dead \&\& !l.gone;/bool first = true;/' "dead: the second is not"
mutant "a new format is dropped" AudioHardwareImplDH.cpp '/^void DHSetFormat/,/^}/ s/l.fmt = fmt;//' "a new format is kept"
mutant "offscreen mode not read" AudioHardwareImplDH.cpp 's/l.offscreen = (mode \& DH_MODE_OFFSCREEN) != 0;/l.offscreen = false;/' "offscreen"
mutant "no retry after no device" AudioHardwareImplDH.cpp 's/l.nextTry = Clock::now() + std::chrono::milliseconds(DHGetTuning().retryMs);/l.nextTry = Clock::time_point::max();/' "after the retry time the device is there"
