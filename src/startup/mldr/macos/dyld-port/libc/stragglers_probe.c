// SPDX-License-Identifier: GPL-3.0-only
// Differential probe for B4 libc stragglers: built against both our headers/libSystem and the host's.
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int call_vscanf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vscanf(fmt, ap);
	va_end(ap);
	return r;
}

static int call_vfscanf(FILE *fp, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vfscanf(fp, fmt, ap);
	va_end(ap);
	return r;
}

static int call_vsscanf(const char *s, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vsscanf(s, fmt, ap);
	va_end(ap);
	return r;
}

static int cmp_str(const void *a, const void *b)
{
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int test_scanf(const char *dir)
{
	int a = 0, b = 0, n = -1;
	char w[32] = "";
	int r1 = scanf("%d %i %7s%n", &a, &b, w, &n);
	int x = 0;
	int r2 = call_vscanf("%d", &x);
	int r3 = call_vscanf("%d", &x); // EOF
	printf("scanf %d %d %d %s %d | %d %d %d\n", r1, a, b, w, n, r2, x, r3);

	char path[256];
	snprintf(path, sizeof path, "%s/scan.txt", dir);
	FILE *fp = fopen(path, "w+");
	if (!fp) return 1;
	fputs("123 0xff hello\n99\n", fp);
	rewind(fp);
	int c = 0, d = 0, e = 0;
	char s[32] = "";
	int f1 = fscanf(fp, "%d %i %7s", &c, &d, s);
	int f2 = call_vfscanf(fp, "%d", &e);
	int f3 = call_vfscanf(fp, "%d", &e);
	fclose(fp);
	unlink(path);

	int u = 0, v = 0, vn = -1;
	int s1 = call_vsscanf("  -7 020%z", "%d %i%n", &u, &v, &vn);
	printf("fscan %d %d %d %s | %d %d %d | %d %d %d %d\n", f1, c, d, s, f2, e, f3, s1, u, v, vn);
	return 0;
}

static int test_tmpfile_pos(void)
{
	FILE *tf = tmpfile();
	if (!tf) return 2;
	fputs("alpha\n", tf);
	fpos_t p1;
	if (fgetpos(tf, &p1) != 0) return 3;
	fputs("beta\n", tf);
	fpos_t p2;
	if (fgetpos(tf, &p2) != 0) return 4;
	fputs("gamma\n", tf);
	if (fsetpos(tf, &p1) != 0) return 5;
	char buf[32];
	if (!fgets(buf, sizeof buf, tf)) return 6;
	int ok1 = strcmp(buf, "beta\n") == 0;
	if (fsetpos(tf, &p2) != 0) return 7;
	if (!fgets(buf, sizeof buf, tf)) return 8;
	int ok2 = strcmp(buf, "gamma\n") == 0;
	int eof = fgets(buf, sizeof buf, tf) == NULL;
	printf("tmppos %d %d %d %d\n", ok1, ok2, eof, fclose(tf));
	return 0;
}

static int test_putenv(void)
{
	static char kv1[] = "STRAG_K=val1";
	static char kv2[] = "STRAG_K=over";
	static char eqv[] = "=x";
	static char eq0[] = "=";
	int r0 = putenv(kv1);
	const char *g1 = getenv("STRAG_K");
	char g1copy[16] = "";
	if (g1) snprintf(g1copy, sizeof g1copy, "%s", g1);
	kv1[11] = '2'; // in-place mutation must be visible via getenv
	const char *g2 = getenv("STRAG_K");
	int r1 = putenv(kv2);
	const char *g3 = getenv("STRAG_K");
	errno = 77;
	int r_noeq = putenv("NO_EQ_STRAG");
	int e_noeq = errno;
	errno = 77;
	int r_empty = putenv("");
	int e_empty = errno;
	errno = 77;
	int r_eqv = putenv(eqv);
	int e_eqv = errno;
	errno = 77;
	int r_eq0 = putenv(eq0);
	int e_eq0 = errno;
	printf("putenv %d %s %s %d %s | %d %d | %d %d | %d %d | %d %d\n",
	       r0, g1copy, g2 ? g2 : "-", r1, g3 ? g3 : "-",
	       r_noeq, e_noeq == EINVAL, r_empty, e_empty == EINVAL,
	       r_eqv, e_eqv == 77, r_eq0, e_eq0 == 77);
	return 0;
}

static int test_memalign(void)
{
	const size_t aligns[] = { 8, 16, 32, 64, 4096, 16384, 65536 };
	int ok = 1;
	for (size_t i = 0; i < sizeof aligns / sizeof aligns[0]; i++) {
		size_t a = aligns[i];
		size_t sz = (i % 2 == 0) ? 100 : 0;
		void *p = NULL;
		errno = 55;
		int rc = posix_memalign(&p, a, sz);
		if (rc != 0 || !p || ((uintptr_t)p & (a - 1)) != 0 || errno != 55) ok = 0;
		if (sz > 0) {
			memset(p, (int)(0x30 + i), sz);
			p = realloc(p, 131072); // exceeds mmap rounding so ST_ALIGNED takes copy+free path
			if (!p || ((unsigned char *)p)[sz - 1] != (unsigned char)(0x30 + i)) ok = 0;
		}
		free(p);
	}
	const size_t bad[] = { 0, 1, 4, 6, 24 };
	int bad_ok = 1;
	for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
		void *sentinel = (void *)(uintptr_t)0x123456;
		void *p = sentinel;
		errno = 99;
		int rc = posix_memalign(&p, bad[i], 32);
		if (rc != EINVAL || p != sentinel || errno != 99) bad_ok = 0;
	}
	printf("memalign %d %d\n", ok, bad_ok);
	return 0;
}

static int test_dir(const char *base)
{
	char dpath[256], sub[280], f1[280], f2[280];
	snprintf(dpath, sizeof dpath, "%s/dtest", base);
	snprintf(sub, sizeof sub, "%s/sub", dpath);
	snprintf(f1, sizeof f1, "%s/a.txt", dpath);
	snprintf(f2, sizeof f2, "%s/b.txt", dpath);

	int m1 = mkdir(dpath, 0755);
	errno = 0;
	int m2 = mkdir(dpath, 0755);
	int m2e = errno == EEXIST;
	int m3 = mkdir(sub, 0755);
	FILE *fa = fopen(f1, "w");
	FILE *fb = fopen(f2, "w");
	if (!fa || !fb) return 9;
	fclose(fa);
	fclose(fb);

	errno = 0;
	int rm_ne = rmdir(dpath);
	int rm_nee = errno == ENOTEMPTY;

	DIR *d = opendir(dpath);
	if (!d) return 10;
	int dfd_ok = dirfd(d) >= 0;
	char names[16][32];
	const char *ptrs[16];
	int types[16];
	int count = 0;
	struct dirent *ent;
	while ((ent = readdir(d)) != NULL && count < 16) {
		snprintf(names[count], sizeof names[count], "%s", ent->d_name);
		ptrs[count] = names[count];
		types[count] = ent->d_type;
		count++;
	}
	rewinddir(d);
	int count2 = 0;
	while ((ent = readdir(d)) != NULL && count2 < 16) count2++;
	int cd = closedir(d);
	qsort(ptrs, (size_t)count, sizeof ptrs[0], cmp_str);
	printf("dir %d %d %d %d %d %d %d %d %d:", m1, m2, m2e, m3, rm_ne, rm_nee, dfd_ok, count == count2, cd);
	for (int i = 0; i < count; i++) printf(" %s", ptrs[i]);
	int dir_cnt = 0, reg_cnt = 0;
	for (int i = 0; i < count; i++) {
		if (types[i] == DT_DIR) dir_cnt++;
		if (types[i] == DT_REG) reg_cnt++;
	}
	unlink(f1);
	unlink(f2);
	int rsub = rmdir(sub);
	int rd = rmdir(dpath);
	errno = 0;
	DIR *miss = opendir(dpath);
	int misse = (!miss && errno == ENOENT);
	printf(" | %d %d %d %d %d\n", dir_cnt, reg_cnt, rsub, rd, misse);
	return 0;
}

static int test_proc(const char *base)
{
	int s_null = system(NULL);
	int s_empty = system("");
	int s_zero = system("exit 0");
	int s_seven = system("exit 7");

	FILE *pr = popen("printf 'hello popen\\n'", "r");
	if (!pr) return 11;
	char buf[64];
	if (!fgets(buf, sizeof buf, pr)) return 12;
	int cr = pclose(pr);

	char outp[256], cmd[300];
	snprintf(outp, sizeof outp, "%s/popen_out.txt", base);
	snprintf(cmd, sizeof cmd, "tr a-z A-Z > '%s'", outp);
	FILE *pw = popen(cmd, "w");
	if (!pw) return 13;
	fputs("abc\n", pw);
	int cw = pclose(pw);
	FILE *chk = fopen(outp, "r");
	char obuf[32];
	if (!chk || !fgets(obuf, sizeof obuf, chk)) return 14;
	fclose(chk);
	unlink(outp);

	// verify p2's child closes p1's inherited popen fd
	FILE *p1 = popen("cat > /dev/null", "w");
	if (!p1) return 15;
	char fcmd[64];
	snprintf(fcmd, sizeof fcmd, "echo x >&%d 2>/dev/null && echo open || echo closed", fileno(p1));
	FILE *p2 = popen(fcmd, "r");
	if (!p2) { pclose(p1); return 15; }
	char b2[16] = "";
	if (!fgets(b2, sizeof b2, p2)) { pclose(p2); pclose(p1); return 16; }
	int c2 = pclose(p2);
	int c1 = pclose(p1);

	errno = 0;
	FILE *badm = popen("true", "z");
	int badme = (!badm && errno == EINVAL);

	FILE *nf = fopen("/dev/null", "r");
	if (!nf) return 17;
	int badpc = pclose(nf);
	fclose(nf);

	printf("proc %d %d %d %d | %s %d | %s %d | %s %d %d | %d %d\n",
	       s_null, s_empty, s_zero, s_seven,
	       strcmp(buf, "hello popen\n") == 0 ? "ok" : "-", cr,
	       strcmp(obuf, "ABC\n") == 0 ? "ABC" : "-", cw,
	       strcmp(b2, "closed\n") == 0 ? "closed" : b2, c1, c2,
	       badme, badpc);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc < 2) return 20;
	int r;
	if ((r = test_scanf(argv[1])) != 0) return r;
	if ((r = test_tmpfile_pos()) != 0) return r;
	if ((r = test_putenv()) != 0) return r;
	if ((r = test_memalign()) != 0) return r;
	if ((r = test_dir(argv[1])) != 0) return r;
	if ((r = test_proc(argv[1])) != 0) return r;
	return 0;
}
