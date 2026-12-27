/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone -O2 guest for batch 3 of libdispatch-needed private libSystem symbols. */
#include "mach_guest.h"

typedef unsigned long size_t;
typedef long ssize_t;
typedef void *pthread_t;
typedef u64 guardid_t;
typedef unsigned short u16;
typedef int i32;

typedef struct { size_t __stack; int __detach; int __sched_policy; int __sched_prio; } pthread_attr_t;
struct sched_param { int sched_priority; char __opaque[4]; };

struct st {
	int dev; unsigned short mode, nlink; unsigned long long ino; unsigned uid, gid; int rdev;
	int pad;
	long at[2], mt[2], ct[2], bt[2]; long long size, blocks; int blksize; unsigned flags, gen; int lspare; long long qspare[2];
};
_Static_assert(sizeof(struct st) == 144, "struct stat size");

struct kevent_qos_s {
	u64 ident;
	short filter;
	u16 flags;
	i32 qos;
	u64 udata;
	u32 fflags;
	u32 xflags;
	long long data;
	u64 ext[4];
};
_Static_assert(sizeof(struct kevent_qos_s) == 72, "struct kevent_qos_s size");

extern int pthread_attr_init(pthread_attr_t *a);
extern int pthread_attr_destroy(pthread_attr_t *a);
extern int pthread_attr_getschedpolicy(const pthread_attr_t *a, int *policy);
extern int pthread_attr_getschedparam(const pthread_attr_t *a, struct sched_param *param);
extern int pthread_attr_setschedparam(pthread_attr_t *a, const struct sched_param *param);
extern int pthread_setschedparam(pthread_t t, int policy, const struct sched_param *param);
extern int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void *), void *arg);
extern int pthread_join(pthread_t t, void **ret);
extern pthread_t pthread_self(void);
extern void *pthread_get_stackaddr_np(pthread_t t);
extern int pthread_qos_max_parallelism(unsigned int qos, unsigned long flags);
extern int _pthread_workloop_destroy(u64 handle);

extern int guarded_open_np(const char *path, const guardid_t *guard, unsigned int guardflags, int flags, ...);
extern int guarded_kqueue_np(const guardid_t *guard, unsigned int guardflags);
extern int guarded_close_np(int fd, const guardid_t *guard);
extern int kevent_qos(int kq, const struct kevent_qos_s *changelist, int nchanges,
	struct kevent_qos_s *eventlist, int nevents, void *data_out, size_t *data_available, unsigned int flags);

extern int *__error(void);
extern int stat(const char *path, struct st *sb);
extern int unlink(const char *path);
extern ssize_t write(int fd, const void *buf, size_t n);
extern void bzero(void *p, size_t n);

enum {
	EPERM = 1,
	EBADF = 9,
	ESRCH = 3,
	EINVAL = 22,
	SCHED_OTHER = 1,
	SCHED_RR = 2,
	SCHED_FIFO = 4,
	O_RDWR = 2,
	O_CREAT = 0x200,
	O_EXCL = 0x800,
	O_CLOEXEC = 0x1000000,
	GUARD_CLOSE = 1,
	GUARD_DUP = 2,
	EVFILT_USER = -10,
	EV_ADD = 0x0001,
	EV_CLEAR = 0x0020,
	EV_UDATA_SPECIFIC = 0x0100,
	NOTE_TRIGGER = 0x01000000,
	STACK_SPAN_MAX = 16 * 1024 * 1024,
};

struct thread_stack_res {
	int ok;
	void *top;
	void *local;
};

static void *check_thread_stack(void *arg)
{
	struct thread_stack_res *res = (struct thread_stack_res *)arg;
	volatile unsigned char scratch[32];
	void *self_top = pthread_get_stackaddr_np(pthread_self());
	u64 top = (u64)self_top;
	u64 loc = (u64)&scratch[0];
	bzero((void *)scratch, sizeof scratch);
	res->top = self_top;
	res->local = (void *)loc;
	res->ok = self_top != 0 && top > loc && (top - loc) < STACK_SPAN_MAX && ((top & 15ul) == 0);
	return (void *)1;
}

static int test_pthread_sched(void)
{
	pthread_attr_t a;
	int policy = 0;
	struct sched_param sp = { -1, { 0 } };
	if (pthread_attr_init(&a) != 0) return 0;
	if (pthread_attr_getschedpolicy(0, &policy) != EINVAL) return 0;
	if (pthread_attr_getschedpolicy(&a, 0) != EINVAL) return 0;
	if (pthread_attr_getschedpolicy(&a, &policy) != 0 || policy != SCHED_OTHER) return 0;

	if (pthread_attr_getschedparam(0, &sp) != EINVAL) return 0;
	if (pthread_attr_getschedparam(&a, 0) != EINVAL) return 0;
	if (pthread_attr_getschedparam(&a, &sp) != 0 || sp.sched_priority != 0) return 0;

	if (pthread_attr_setschedparam(0, &sp) != EINVAL) return 0;
	if (pthread_attr_setschedparam(&a, 0) != EINVAL) return 0;
	sp.sched_priority = 37;
	if (pthread_attr_setschedparam(&a, &sp) != 0) return 0;
	sp.sched_priority = 0;
	if (pthread_attr_getschedparam(&a, &sp) != 0 || sp.sched_priority != 37) return 0;
	pthread_attr_destroy(&a);

	pthread_t self = pthread_self();
	if (pthread_setschedparam(self, SCHED_OTHER, 0) != EINVAL) return 0;
	if (pthread_setschedparam(self, 99, &sp) != EINVAL) return 0;
	if (pthread_setschedparam(0, SCHED_OTHER, &sp) != ESRCH) return 0;
	if (pthread_setschedparam(self, SCHED_OTHER, &sp) != 0) return 0;
	if (pthread_setschedparam(self, SCHED_RR, &sp) != 0) return 0;
	if (pthread_setschedparam(self, SCHED_FIFO, &sp) != 0) return 0;
	if (pthread_setschedparam((pthread_t)0xdeadbeefULL, SCHED_OTHER, &sp) != ESRCH) return 0;
	sp.sched_priority = 31;
	if (pthread_setschedparam(self, SCHED_OTHER, &sp) != 0) return 0; /* back to the default */
	return 1;
}

static int test_stackaddr(void)
{
	volatile unsigned char main_buf[32];
	void *mtop_p = pthread_get_stackaddr_np(pthread_self());
	u64 mtop = (u64)mtop_p;
	u64 mloc = (u64)&main_buf[0];
	bzero((void *)main_buf, sizeof main_buf);
	if (!mtop_p || mtop <= mloc || (mtop - mloc) >= STACK_SPAN_MAX || (mtop & 15ul) != 0) return 0;
	if (pthread_get_stackaddr_np(0) != 0) return 0;
	if (pthread_get_stackaddr_np((pthread_t)0xdeadbeefULL) != 0) return 0;

	struct thread_stack_res res = { 0, 0, 0 };
	pthread_t t = 0;
	void *ret = 0;
	if (pthread_create(&t, 0, check_thread_stack, &res) != 0) return 0;
	if (pthread_join(t, &ret) != 0 || ret != (void *)1) return 0;
	if (!res.ok) return 0;
	if (res.top == mtop_p) return 0;
	return 1;
}

static int test_guarded_open_close(const char *path)
{
	unlink(path);
	guardid_t guard = 0x1122334455667788ULL;
	guardid_t wrong = 0x8877665544332211ULL;
	int fd = guarded_open_np(path, &guard, GUARD_CLOSE | GUARD_DUP, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	if (fd < 0) return 0;
	if (write(fd, "ok", 2) != 2) {
		guarded_close_np(fd, &guard);
		unlink(path);
		return 0;
	}
	struct st sb;
	if (stat(path, &sb) != 0 || (sb.mode & 0777) != 0600) {
		guarded_close_np(fd, &guard);
		unlink(path);
		return 0;
	}
	*__error() = 0;
	int bad_close = guarded_close_np(fd, &wrong);
	int bad_err = *__error();
	int ok_close = guarded_close_np(fd, &guard);
	*__error() = 0;
	int dup_close = guarded_close_np(fd, &guard);
	int dup_err = *__error();
	unlink(path);
	return bad_close == -1 && bad_err == EPERM && ok_close == 0 && dup_close == -1 && dup_err == EBADF;
}

static int test_guarded_kqueue_kevent_qos(void)
{
	guardid_t guard = 0xaabbccddeeff0011ULL;
	guardid_t wrong = 0x1100ffeeddccbbaaULL;
	int kq = guarded_kqueue_np(&guard, GUARD_CLOSE | GUARD_DUP);
	if (kq < 0) return 0;

	struct kevent_qos_s reg = {
		.ident = 7,
		.filter = EVFILT_USER,
		.flags = EV_ADD | EV_CLEAR | EV_UDATA_SPECIFIC,
		.udata = 0xdeadbeefcafeULL,
	};
	int rc = kevent_qos(kq, &reg, 1, 0, 0, 0, 0, 0);
	if (rc != 0) {
		guarded_close_np(kq, &guard);
		return 0;
	}

	struct kevent_qos_s trig = {
		.ident = 7,
		.filter = EVFILT_USER,
		.flags = EV_UDATA_SPECIFIC,
		.fflags = NOTE_TRIGGER,
		.udata = 0xdeadbeefcafeULL,
	};
	struct kevent_qos_s out = { 0 };
	rc = kevent_qos(kq, &trig, 1, &out, 1, 0, 0, 0);
	if (rc != 1 || out.ident != 7 || out.filter != EVFILT_USER || out.udata != 0xdeadbeefcafeULL) {
		guarded_close_np(kq, &guard);
		return 0;
	}

	*__error() = 0;
	int bad_close = guarded_close_np(kq, &wrong);
	int bad_err = *__error();
	int ok_close = guarded_close_np(kq, &guard);
	return bad_close == -1 && bad_err == EPERM && ok_close == 0;
}

int main(int argc, char **argv)
{
	const char *tmp = argc > 1 ? argv[1] : "/tmp/libsystem_dsyms3_missing";
	outn("pthread_sched_ok", test_pthread_sched());
	outn("pthread_stackaddr_ok", test_stackaddr());
	*__error() = 0;
	int bad_qos = pthread_qos_max_parallelism(0x16, 0), bad_err = *__error();
	outn("qos_max_par_ok", pthread_qos_max_parallelism(0x21, 0) > 0 && pthread_qos_max_parallelism(0x09, 1) > 0 && bad_qos == -1 && bad_err == EINVAL);
	outn("workloop_destroy_ok", _pthread_workloop_destroy(0x1234ULL) == 2 && _pthread_workloop_destroy(0) == EINVAL);
	outn("guarded_open_close_ok", test_guarded_open_close(tmp));
	outn("guarded_kq_kevent_ok", test_guarded_kqueue_kevent_qos());
	_exit(0);
	return 0;
}
