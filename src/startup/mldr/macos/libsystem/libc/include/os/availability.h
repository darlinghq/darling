/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin os/availability.h for the private libSystem, written clean-room. */
#ifndef LS_OS_AVAILABILITY_H
#define LS_OS_AVAILABILITY_H

#include <Availability.h>

#ifndef __OS_AVAILABILITY_MSG
#define __OS_AVAILABILITY_MSG(plat, ver, msg)
#endif
#ifndef OS_API_AVAILABLE
#define OS_API_AVAILABLE(...)
#endif
#ifndef OS_API_DEPRECATED
#define OS_API_DEPRECATED(...)
#endif
#ifndef OS_API_UNAVAILABLE
#define OS_API_UNAVAILABLE(...)
#endif
#ifndef API_AVAILABLE_MSG
#define API_AVAILABLE_MSG(...)
#endif
#ifndef API_DEPRECATED_WITH_REPLACEMENT_BEGIN
#define API_DEPRECATED_WITH_REPLACEMENT_BEGIN(...)
#endif
#ifndef API_DEPRECATED_WITH_REPLACEMENT_END
#define API_DEPRECATED_WITH_REPLACEMENT_END
#endif

#endif
