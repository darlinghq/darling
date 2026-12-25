// SPDX-License-Identifier: GPL-3.0-only
// Clean-room POSIX/Darwin signal set, progname, dprintf, and syslog helpers for the private libSystem.
// Zero mutable static pointers so the dylib stays free of rebase opcodes.
#include <stdarg.h>

typedef unsigned long size_t;
typedef unsigned int uint32_t;
typedef long ssize_t;

extern int *__error(void);
extern char **_NSGetProgname(void);
extern ssize_t write(int, const void *, size_t);
extern int vsnprintf(char *, size_t, const char *, va_list);
extern int vasprintf(char **, const char *, va_list);
extern void free(void *);
extern char *strerror(int);

enum { LS_NSIG = 32, LS_EINTR = 4, LS_EINVAL = 22 };

int sigfillset(uint32_t *set)
{
	if (!set) {
		*__error() = LS_EINVAL;
		return -1;
	}
	*set = ~0u;
	return 0;
}

int sigdelset(uint32_t *set, int signum)
{
	if (!set || signum < 1 || signum > LS_NSIG) {
		*__error() = LS_EINVAL;
		return -1;
	}
	*set &= ~(1u << (signum - 1));
	return 0;
}

const char *getprogname(void)
{
	return *_NSGetProgname();
}

static int write_all(int fd, const char *buf, size_t len)
{
	size_t off = 0;
	while (off < len) {
		ssize_t r = write(fd, buf + off, len - off);
		if (r < 0) {
			if (*__error() == LS_EINTR) continue;
			return -1;
		}
		if (r == 0) return -1;
		off += (size_t)r;
	}
	return 0;
}

int dprintf(int fd, const char *fmt, ...)
{
	if (!fmt) {
		*__error() = LS_EINVAL;
		return -1;
	}
	char stack[512];
	va_list ap, ap2;
	va_start(ap, fmt);
	va_copy(ap2, ap);
	int n = vsnprintf(stack, sizeof stack, fmt, ap);
	va_end(ap);
	if (n < 0) {
		va_end(ap2);
		return -1;
	}
	if ((size_t)n < sizeof stack) {
		va_end(ap2);
		return write_all(fd, stack, (size_t)n) == 0 ? n : -1;
	}
	char *heap = 0;
	int hn = vasprintf(&heap, fmt, ap2);
	va_end(ap2);
	if (hn < 0 || !heap) return -1;
	int wr = write_all(fd, heap, (size_t)hn);
	free(heap);
	return wr == 0 ? hn : -1;
}

static const char *syslog_tag(int priority)
{
	// Fixed-width rows avoid a pointer table (which emits rebase opcodes under -O2).
	static const char tags[8][10] = {
		"<EMERG> ",
		"<ALERT> ",
		"<CRIT> ",
		"<ERR> ",
		"<WARN> ",
		"<NOTICE> ",
		"<INFO> ",
		"<DEBUG> ",
	};
	return tags[priority & 7];
}

// Expand unescaped %m into strerror(saved_errno) with '%' doubled to keep format strings safe.
static const char *expand_pct_m(const char *fmt, int saved_errno, char *out, size_t cap)
{
	size_t i = 0, j = 0;
	int saw = 0;
	while (fmt[i]) {
		if (fmt[i] == '%' && fmt[i + 1] == '%') {
			if (j + 2 >= cap) return fmt;
			out[j++] = '%';
			out[j++] = '%';
			i += 2;
			continue;
		}
		if (fmt[i] == '%' && fmt[i + 1] == 'm') {
			const char *es = strerror(saved_errno);
			if (!es) es = "unknown error";
			saw = 1;
			for (size_t k = 0; es[k]; k++) {
				if (es[k] == '%') {
					if (j + 2 >= cap) return fmt;
					out[j++] = '%';
					out[j++] = '%';
				} else {
					if (j + 1 >= cap) return fmt;
					out[j++] = es[k];
				}
			}
			i += 2;
			continue;
		}
		if (j + 1 >= cap) return fmt;
		out[j++] = fmt[i++];
	}
	if (!saw) return fmt;
	out[j] = 0;
	return out;
}

void vsyslog(int priority, const char *fmt, va_list ap)
{
	if (!fmt) return;
	int saved_errno = *__error();
	char exp_buf[512];
	const char *use_fmt = expand_pct_m(fmt, saved_errno, exp_buf, sizeof exp_buf);
	const char *tag = syslog_tag(priority);
	const char *prog = getprogname();
	char stack[512];
	size_t pos = 0;
	for (size_t k = 0; tag[k] && pos + 1 < sizeof stack; k++) stack[pos++] = tag[k];
	if (prog && prog[0]) {
		for (size_t k = 0; prog[k] && pos + 3 < sizeof stack; k++) stack[pos++] = prog[k];
		stack[pos++] = ':';
		stack[pos++] = ' ';
	}
	va_list ap2;
	va_copy(ap2, ap);
	size_t avail = sizeof stack - pos - 1; // leave room for trailing '\n'
	int n = vsnprintf(stack + pos, avail, use_fmt, ap2);
	va_end(ap2);
	if (n < 0) {
		*__error() = saved_errno;
		return;
	}
	if ((size_t)n < avail) {
		size_t total = pos + (size_t)n;
		if (total == 0 || stack[total - 1] != '\n') stack[total++] = '\n';
		write_all(2, stack, total);
		*__error() = saved_errno;
		return;
	}
	char *heap = 0;
	va_copy(ap2, ap);
	int hn = vasprintf(&heap, use_fmt, ap2);
	va_end(ap2);
	if (hn >= 0 && heap) {
		write_all(2, stack, pos);
		write_all(2, heap, (size_t)hn);
		if (hn == 0 || heap[hn - 1] != '\n') write_all(2, "\n", 1);
		free(heap);
	}
	*__error() = saved_errno;
}

void syslog(int priority, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsyslog(priority, fmt, ap);
	va_end(ap);
}
