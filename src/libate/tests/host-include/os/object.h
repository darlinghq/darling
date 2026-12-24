/* Stand-in for <os/object.h> in the host tests, which build no Objective-C */
#pragma once
#define OS_OBJECT_USE_OBJC 0
#define OS_OBJECT_RETURNS_RETAINED
#if !defined(__clang__)
#define _Nullable
#define _Nonnull
#endif
