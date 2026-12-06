/* SPDX-License-Identifier: GPL-3.0-only */
/* Import resolution for LaunchCFMApp: the CFM library names a fragment imports from, mapped to the Mach-O
   libraries that provide them, and the address each imported symbol gets (Mac OS Runtime Architectures,
   chapter 8, Table 8-3, and chapter 2, "Transition Vectors"). */
#ifndef CFM_RESOLVE_H
#define CFM_RESOLVE_H

/* The Mach-O library behind the CFM library called name, or NULL if there is none. Exact, case-sensitive
   match (GUESS L6): StdCLib and MathLib are libSystem. */
const char *cfm_library_path(const char *name);

#endif
