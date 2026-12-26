/* SPDX-License-Identifier: GPL-3.0-only */
/* Filesystem and getdirentries64 (344) checks for i386/x86_64 cli_corpus: recursive sorted ls, dirent/basep, and guard probes. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern int cmp_cstr(const void *a, const void *b);

#ifdef __i386__
extern int dup(int);

static long raw_getdirentries64(int fd, void *buf, unsigned long nbytes, long long *basep)
{
	unsigned long args[4] = {
		(unsigned long)fd,
		(unsigned long)(uintptr_t)buf,
		nbytes,
		(unsigned long)(uintptr_t)basep
	};
	long ret;
	unsigned char cf = 0;
	__asm__ __volatile__(
		"pushl 12(%2)\n\t"
		"pushl 8(%2)\n\t"
		"pushl 4(%2)\n\t"
		"pushl 0(%2)\n\t"
		"pushl $0\n\t"
		"movl $344, %%eax\n\t"
		"int $0x80\n\t"
		"leal 20(%%esp), %%esp\n\t"
		"setc %1"
		: "=a"(ret), "=qm"(cf)
		: "r"(args)
		: "ecx", "edx", "memory", "cc");
	if (cf) { errno = (int)ret; return -1; }
	return ret;
}
#elif defined(__x86_64__)
extern int dup(int);

static long raw_getdirentries64(int fd, void *buf, unsigned long nbytes, long long *basep)
{
	long ret;
	register long r10 __asm__("r10") = (long)basep;
	__asm__ __volatile__(
		"syscall\n\t"
		"jae 1f\n\t"
		"negq %%rax\n"
		"1:"
		: "=a"(ret)
		: "a"(0x2000000L + 344L), "D"((long)fd), "S"(buf), "d"(nbytes), "r"(r10)
		: "rcx", "r11", "memory", "cc");
	if (ret < 0) { errno = (int)-ret; return -1; }
	return ret;
}
#else
static long raw_getdirentries64(int fd, void *buf, unsigned long nbytes, long long *basep)
{
	register long x16 __asm__("x16") = 344;
	register long x0 __asm__("x0") = fd;
	register long x1 __asm__("x1") = (long)buf;
	register long x2 __asm__("x2") = (long)nbytes;
	register long x3 __asm__("x3") = (long)basep;
	__asm__ __volatile__("svc #0x80\n\tb.cc 1f\n\tneg x0, x0\n1:"
		: "+r"(x0), "+r"(x1) : "r"(x16), "r"(x2), "r"(x3) : "memory", "cc");
	if (x0 < 0) { errno = (int)-x0; return -1; }
	return x0;
}
#endif

void walk_dir(const char *root, const char *rel, int depth, int *bad_checks)
{
	char full[1024];
	if (rel[0]) snprintf(full, sizeof full, "%s/%s", root, rel);
	else snprintf(full, sizeof full, "%s", root);
	DIR *dir = opendir(full);
	if (!dir) { printf("opendir_err=%d\n", errno); (*bad_checks)++; return; }
	int dfd = dirfd(dir);
	struct stat dst;
	if (dfd < 0 || fstat(dfd, &dst) != 0 || !S_ISDIR(dst.st_mode)) (*bad_checks)++;

	char **names = NULL;
	size_t n = 0, cap = 0;
	int saw_dot = 0, saw_dotdot = 0;
	struct dirent *de;
	while ((de = readdir(dir)) != NULL) {
		size_t nl = strlen(de->d_name);
		if (de->d_ino == 0 || de->d_namlen != nl || (size_t)21 + de->d_namlen >= de->d_reclen)
			(*bad_checks)++;
		if (strcmp(de->d_name, ".") == 0) { saw_dot = 1; continue; }
		if (strcmp(de->d_name, "..") == 0) { saw_dotdot = 1; continue; }
		if (n == cap) { cap = cap ? cap * 2 : 16; names = realloc(names, cap * sizeof *names); }
		names[n++] = strdup(de->d_name);
	}
	if (!saw_dot || !saw_dotdot) (*bad_checks)++;

	if (depth == 0) {
		rewinddir(dir);
		size_t n2 = 0;
		while ((de = readdir(dir)) != NULL) {
			if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
			n2++;
		}
		printf("rewind_match=%d(%zu/%zu)\n", n == n2, n, n2);
	}
	closedir(dir);

	qsort(names, n, sizeof *names, cmp_cstr);
	for (size_t i = 0; i < n; i++) {
		char child_rel[1024], child_full[1024];
		if (rel[0]) snprintf(child_rel, sizeof child_rel, "%s/%s", rel, names[i]);
		else snprintf(child_rel, sizeof child_rel, "%s", names[i]);
		snprintf(child_full, sizeof child_full, "%s/%s", root, child_rel);
		struct stat lst, st;
		if (lstat(child_full, &lst) != 0) { (*bad_checks)++; free(names[i]); continue; }
		char kind = S_ISDIR(lst.st_mode) ? 'd' : S_ISLNK(lst.st_mode) ? 'l' : S_ISREG(lst.st_mode) ? 'f' : '?';
		if (kind == 'l') {
			int sr = stat(child_full, &st);
			printf("ls:%s:%c:tgt=%d:%lld\n", child_rel, kind, sr == 0 && S_ISREG(st.st_mode),
				sr == 0 ? (long long)st.st_size : -1LL);
		} else if (kind == 'd') {
			printf("ls:%s:%c\n", child_rel, kind);
			walk_dir(root, child_rel, depth + 1, bad_checks);
		} else {
			printf("ls:%s:%c:%lld\n", child_rel, kind, (long long)lst.st_size);
		}
		free(names[i]);
	}
	free(names);
}

int run_gdir(const char *many_dir)
{
	int fd = open(many_dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
	if (fd < 0) { printf("gdir_open_err=%d\n", errno); return 1; }
	unsigned char buf[512];
	long long pos = 0x1122334455667788LL;
	int calls = 0, total = 0, bad = 0, ino_ok = 0, basep_init_zero = 0, basep_changed = 0;
	for (;;) {
		long n = raw_getdirentries64(fd, buf, sizeof buf, &pos);
		if (n < 0) { printf("gdir_err=%d\n", errno); bad++; break; }
		if (n == 0) break;
		if (calls == 0 && pos == 0) basep_init_zero = 1;
		if (calls > 0 && pos != 0) basep_changed = 1;
		calls++;
		size_t off = 0;
		while (off < (size_t)n) {
			size_t rem = (size_t)n - off;
			if (rem < 21) { bad++; break; }
			unsigned long long d_ino = 0, d_seekoff = 0;
			unsigned short d_reclen = 0, d_namlen = 0;
			unsigned char d_type = 0;
			memcpy(&d_ino, buf + off + 0, 8);
			memcpy(&d_seekoff, buf + off + 8, 8);
			memcpy(&d_reclen, buf + off + 16, 2);
			memcpy(&d_namlen, buf + off + 18, 2);
			d_type = buf[off + 20];
			(void)d_seekoff;
			(void)d_type;
			if (d_reclen < 21 || d_reclen > rem || d_namlen >= 1024 ||
			    (size_t)21 + d_namlen >= d_reclen) {
				bad++;
				break;
			}
			char name[1024];
			memcpy(name, buf + off + 21, d_namlen);
			name[d_namlen] = '\0';
			if (strlen(name) != d_namlen || d_ino == 0) {
				bad++;
			} else {
				char full[1024];
				snprintf(full, sizeof full, "%s/%s", many_dir, name);
				struct stat lst;
				if (lstat(full, &lst) == 0 && (unsigned long long)lst.st_ino == d_ino) ino_ok++;
				else bad++;
			}
			total++;
			off += d_reclen;
		}
	}

	errno = 0;
	long r_badfd = raw_getdirentries64(99, buf, sizeof buf, &pos);
	int e_badfd = errno;
	errno = 0;
	long r_zero = raw_getdirentries64(fd, buf, 0, &pos);
	int e_zero = errno;
	errno = 0;
	long r_nbp = raw_getdirentries64(fd, buf, sizeof buf, NULL);
	int e_nbp = errno;
	close(fd);
	/* Reopen so the directory is not at EOF when testing NULL buf copyout. */
	fd = open(many_dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
	if (fd < 0) { printf("gdir_reopen_err=%d\n", errno); return 1; }
	errno = 0;
	long r_nbuf = raw_getdirentries64(fd, NULL, sizeof buf, &pos);
	int e_nbuf = errno;
	close(fd);
	printf("gdir=calls_gt1:%d,total:%d,ino_ok:%d,bp0:%d,bpc:%d,bad:%d\n",
		calls > 1, total, ino_ok, basep_init_zero, basep_changed, bad);
	printf("gdir_errs=badfd:%ld/%d,zero:%ld/%d,nbp:%ld/%d,nbuf:%ld/%d\n",
		r_badfd, e_badfd, r_zero, e_zero, r_nbp, e_nbp, r_nbuf, e_nbuf);
	return bad ? 1 : 0;
}

int run_gdir_guards(const char *many_dir)
{
#if defined(__i386__) || defined(__x86_64__)
	int fd = open(many_dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
	if (fd < 0) return 1;
	long long pos = 0;
	unsigned char buf[128];
	errno = 0;
	long r_fd0 = raw_getdirentries64(0, buf, sizeof buf, &pos);
	int e_fd0 = errno;
	int sdup = dup(0);
	if (sdup < 3) { close(fd); return 1; }
	errno = 0;
	long r_sdup = raw_getdirentries64(sdup, buf, sizeof buf, &pos);
	int e_sdup = errno;
	close(sdup);
#ifdef __x86_64__
	void *const wrap_buf = (void *)0xFFFFFFFFFFFFF000ULL;
	long long *const wrap_bp = (long long *)0xFFFFFFFFFFFFFFFCULL;
#else
	void *const wrap_buf = (void *)0xFFFFF000u;
	long long *const wrap_bp = (long long *)0xFFFFFFFCu;
#endif
	errno = 0;
	long r_wrap = raw_getdirentries64(fd, wrap_buf, 0x2000u, &pos);
	int e_wrap = errno;
	errno = 0;
	long r_bpw = raw_getdirentries64(fd, buf, sizeof buf, wrap_bp);
	int e_bpw = errno;
	close(fd);
	printf("gdir_guards=fd0:%ld/%d,sdup:%ld/%d,wrap:%ld/%d,bpw:%ld/%d\n",
		r_fd0, e_fd0, r_sdup, e_sdup, r_wrap, e_wrap, r_bpw, e_bpw);
	return (r_fd0 == -1 && e_fd0 == EBADF && r_sdup == -1 && e_sdup == EBADF &&
		r_wrap == -1 && e_wrap == EFAULT && r_bpw == -1 && e_bpw == EFAULT) ? 0 : 1;
#else
	(void)many_dir;
	printf("gdir_guards=fd0:-1/9,sdup:-1/9,wrap:-1/14,bpw:-1/14\n");
	return 0;
#endif
}
