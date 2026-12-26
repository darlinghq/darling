/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 guest: file read/write, errno, lseek (64-bit off_t), anonymous and file mmap, rebased data pointers.
 * Usage: io IN_FILE OUT_FILE. IN_FILE starts with "file content". */
extern int write(int fd, const void *buf, unsigned long n);
extern int read(int fd, void *buf, unsigned long n);
extern int open(const char *path, int flags, ...);
extern int close(int fd);
extern long long lseek(int fd, long long off, int whence);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
extern int *__error(void);
extern void exit(int code);

static const char *tbl[2] = { "table-0 ", "table-1\n" }; /* two pointers in __DATA: a PIE build needs them rebased */

static unsigned long len(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }

int main(int argc, char **argv, char **envp, char **apple)
{
	if (argc != 3) exit(2);
	const char key[] = "executable_path=/";
	for (unsigned i = 0; i < sizeof key - 1; i++)
		if (!apple || !apple[0] || apple[0][i] != key[i]) exit(20); /* the Darwin start contract */
	if (!envp) exit(21);
	for (int i = 0; i < 2; i++)
		if (write(1, tbl[i], len(tbl[i])) != (int)len(tbl[i])) exit(3);
	int in = open(argv[1], 0);
	if (in < 3) exit(4);
	char buf[64];
	int n = read(in, buf, sizeof buf);
	if (n < 13 || write(1, buf, n) != n) exit(5);
	if (read(in, buf, sizeof buf) != 0) exit(6); /* end of file */
	if (lseek(in, 5, 0) != 5 || read(in, buf, 7) != 7 || buf[0] != 'c') exit(7);
	if (lseek(in, 0x100000000LL, 0) != 0x100000000LL || lseek(in, -0x100000000LL + 3, 1) != 3) exit(25); /* offset and result above 2^32 */
	if (lseek(99, 0, 0) != -1 || *__error() != 9) exit(26); /* the result is -1 in both halves */
	if (open("/nonexistent-dir/x", 0) != -1 || *__error() != 2) exit(8); /* ENOENT */
	if (read(99, buf, 1) != -1 || *__error() != 9) exit(9); /* EBADF */
	if (close(99) != -1 || *__error() != 9) exit(10);
	if (read(in, (void *)8, 4) != -1 || *__error() != 14) exit(11); /* EFAULT: unmapped guest page */
	if (close(in) != 0 || read(in, buf, 1) != -1 || *__error() != 9) exit(12);
	int out = open(argv[2], 0x601, 0600); /* O_WRONLY|O_CREAT|O_TRUNC */
	if (out < 3 || write(out, "written by guest\n", 17) != 17 || lseek(out, 0, 1) != 17 || close(out) != 0) exit(13);
	char *p = mmap(0, 8192, 3, 0x1002, -1, 0); /* PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANON */
	if ((long)p == -1 || ((unsigned long)p & 4095)) exit(14);
	for (int i = 0; i < 8192; i++) p[i] = (char)(i * 7);
	for (int i = 0; i < 8192; i++) if (p[i] != (char)(i * 7)) exit(15);
	char *q = mmap(0, 4096, 3, 0x1002, -1, 0); /* a second mapping must not overlap the first */
	if ((long)q == -1 || (q >= p && q < p + 8192)) exit(22);
	q[0] = 1;
	if (munmap(q, 4096) != 0 || munmap(p, 8192) != 0) exit(16);
	in = open(argv[1], 0);
	const char *f = mmap(0, 4096, 1, 2, in, 0); /* file, PROT_READ, MAP_PRIVATE */
	if ((long)f == -1 || f[0] != 'f' || f[5] != 'c') exit(17);
	char *a4k = mmap(0, 4096, 3, 0x1002, -1, 0); /* then a shared file map must still succeed (16K host granularity) */
	const char *sh = mmap(0, 4096, 1, 1, in, 0);
	if ((long)a4k == -1 || (long)sh == -1 || sh[0] != 'f') exit(24);
	if (mmap(0, 4096, 1, 2, 99, 0) != (void *)-1 || *__error() != 9) exit(18);
	if (write(1, "io ok\n", 6) != 6) exit(19);
	exit(0);
	return 0;
}
