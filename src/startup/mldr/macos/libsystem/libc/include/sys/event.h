/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal BSD/Darwin sys/event.h for the private libSystem, written clean-room from public kqueue ABI constants. */
#ifndef LS_SYS_EVENT_H
#define LS_SYS_EVENT_H

#include <sys/types.h>
#include <time.h>

#define EVFILT_READ     (-1)
#define EVFILT_WRITE    (-2)
#define EVFILT_AIO      (-3)
#define EVFILT_VNODE    (-4)
#define EVFILT_PROC     (-5)
#define EVFILT_SIGNAL   (-6)
#define EVFILT_TIMER    (-7)
#define EVFILT_MACHPORT (-8)
#define EVFILT_FS       (-9)
#define EVFILT_USER     (-10)
#define EVFILT_VM       (-12)
#define EVFILT_SYSCOUNT 17 /* macOS 14 baseline; macOS 26 uses 18 with EVFILT_EXCEPT */

#define EV_ADD      0x0001
#define EV_DELETE   0x0002
#define EV_ENABLE   0x0004
#define EV_DISABLE  0x0008
#define EV_ONESHOT  0x0010
#define EV_CLEAR    0x0020
#define EV_RECEIPT  0x0040
#define EV_DISPATCH 0x0080
#define EV_UDATA_SPECIFIC 0x0100
#define EV_EOF      0x8000
#define EV_ERROR    0x4000

#define NOTE_LOWAT   0x00000001
#define NOTE_DELETE  0x00000001
#define NOTE_WRITE   0x00000002
#define NOTE_EXTEND  0x00000004
#define NOTE_ATTRIB  0x00000008
#define NOTE_LINK    0x00000010
#define NOTE_RENAME  0x00000020
#define NOTE_REVOKE  0x00000040
#define NOTE_NONE    0x00000080
#define NOTE_NSECONDS             0x00000004
#define NOTE_ABSOLUTE             0x00000008
#define NOTE_LEEWAY               0x00000010
#define NOTE_CRITICAL             0x00000020
#define NOTE_BACKGROUND           0x00000040
#define NOTE_MACH_CONTINUOUS_TIME 0x00000080
#define NOTE_MACHTIME             0x00000100
#define NOTE_TRIGGER    0x01000000
#define NOTE_EXITSTATUS 0x04000000
#define NOTE_EXIT    0x80000000
#define NOTE_FORK    0x40000000
#define NOTE_EXEC    0x20000000
#define NOTE_SIGNAL  0x08000000
#define NOTE_REAP    0x10000000
#define EV_SET_QOS   0
#define KEVENT_FLAG_WORKQ 0x000020

#pragma pack(push, 4)
struct kevent {
	uintptr_t ident;
	int16_t filter;
	uint16_t flags;
	uint32_t fflags;
	intptr_t data;
	void *udata;
};
#pragma pack(pop)

struct kevent64_s {
	uint64_t ident;
	int16_t filter;
	uint16_t flags;
	uint32_t fflags;
	int64_t data;
	uint64_t udata;
	uint64_t ext[2];
};

struct kevent_qos_s {
	uint64_t ident;
	int16_t filter;
	uint16_t flags;
	int32_t qos;
	uint64_t udata;
	uint32_t fflags;
	uint32_t xflags;
	int64_t data;
	uint64_t ext[4];
};

typedef uint64_t kqueue_id_t;

__BEGIN_DECLS
int kqueue(void);
int kevent(int kq, const struct kevent *changelist, int nchanges,
	struct kevent *eventlist, int nevents, const struct timespec *timeout);
int kevent64(int kq, const struct kevent64_s *changelist, int nchanges,
	struct kevent64_s *eventlist, int nevents, unsigned int flags,
	const struct timespec *timeout);
int kevent_qos(int kq, const struct kevent_qos_s *changelist, int nchanges,
	struct kevent_qos_s *eventlist, int nevents, void *data_out,
	size_t *data_available, unsigned int flags);
int kevent_id(kqueue_id_t id, const struct kevent_qos_s *changelist, int nchanges,
	struct kevent_qos_s *eventlist, int nevents, void *data_out,
	size_t *data_available, unsigned int flags);
__END_DECLS

#endif
