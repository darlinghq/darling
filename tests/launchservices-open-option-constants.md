# LaunchServices open-option keys read by other frameworks

Build `launchservices-open-option-constants.c` and run it under Darling. It looks up `_kLSAuditTokenKey` and the eleven `_kLSOpenOption*Key` constants that other frameworks bind as data, by name with `dlsym` on the LaunchServices handle, and checks that each is a CFString equal to its own name and that all are distinct. Existence only: the strings are the constants' own names.

Before the change none of the names resolves; after it all twelve pass.
