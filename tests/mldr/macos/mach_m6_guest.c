/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest program for Mach M6 vchroot verification. Linked only against private libSystem.B.dylib.
 * Usage: m6_guest vchroot | m6_guest off HOST_ROOT OUTSIDE_PATH */
typedef unsigned long size_t;
typedef long ssize_t;
struct st {
	int dev; unsigned short mode, nlink; unsigned long long ino; unsigned uid, gid; int rdev; int pad;
	long at[2], mt[2], ct[2], bt[2]; long long size, blocks; int blksize; unsigned flags, gen; int lspare; long long qspare[2];
};
typedef struct __FILE FILE;
extern int open(const char *, int, ...);
extern int openat(int, const char *, int, ...);
extern int close(int);
extern ssize_t read(int, void *, size_t);
extern ssize_t write(int, const void *, size_t);
extern int unlink(const char *);
extern int chdir(const char *);
extern int access(const char *, int);
extern int stat(const char *, struct st *);
extern int lstat(const char *, struct st *);
extern int fcntl(int, int, ...);
extern char *getcwd(char *, size_t);
extern int _NSGetExecutablePath(char *, unsigned *);
extern FILE *fopen(const char *, const char *);
extern char *fgets(char *, int, FILE *);
extern int fputs(const char *, FILE *);
extern int fclose(FILE *);
extern int *__error(void);
extern int strcmp(const char *, const char *);
extern int strncmp(const char *, const char *, size_t);
extern size_t strlen(const char *);
extern int printf(const char *, ...);
extern int fflush(FILE *);
extern FILE *__stdoutp;

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_NOFOLLOW 0x100
#define O_CREAT 0x200
#define O_EXCL 0x800
#define F_GETPATH 50
#define S_IFMT 0170000
#define S_IFREG 0100000
#define S_IFLNK 0120000
#define ENOENT 2
#define EEXIST 17
#define ENOTDIR 20
#define ELOOP 62
#define errno (*__error())

static int read_all(const char *path, char *buf, size_t cap)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0) return -1;
	ssize_t n = read(fd, buf, cap - 1);
	int se = errno;
	close(fd);
	errno = se;
	if (n < 0) return -1;
	buf[n] = '\0';
	return (int)n;
}

#define CHK(name, cond) do { int _c = (cond); printf("%s=%d\n", name, _c); if (!_c) ok = 0; } while (0)

static int run_vchroot(void)
{
	char b[1024];
	int ok = 1;

	/* Preserve errno across a successful open. */
	errno = 42;
	int rn = read_all("/sentinel.txt", b, sizeof b);
	CHK("errno_kept", errno == 42);
	CHK("open_sentinel", rn > 0 && strcmp(b, "vchroot_ok\n") == 0);
	CHK("dotdot_clamp", read_all("/../../../sentinel.txt", b, sizeof b) > 0 && strcmp(b, "vchroot_ok\n") == 0);
	CHK("link_rel", read_all("/link_rel", b, sizeof b) > 0 && strcmp(b, "sub_ok\n") == 0);
	CHK("link_abs", read_all("/link_abs", b, sizeof b) > 0 && strcmp(b, "sub_ok\n") == 0);
	CHK("link_esc_clamped", read_all("/link_esc", b, sizeof b) > 0 && strcmp(b, "root_esc_ok\n") == 0);

	errno = 0;
	CHK("loop_eloop", open("/loop_a", O_RDONLY) == -1 && errno == ELOOP);
	errno = 0;
	CHK("nofollow_eloop", open("/link_abs", O_RDONLY | O_NOFOLLOW) == -1 && errno == ELOOP);
	errno = 0;
	CHK("dangling_excl_eexist", open("/link_dangling", O_CREAT | O_EXCL | O_RDWR, 0644) == -1 && errno == EEXIST);
	errno = 0;
	CHK("missing_enoent", open("/no_such_m6", O_RDONLY) == -1 && errno == ENOENT);

	int dn = open("/dev/null", O_WRONLY);
	ssize_t wn = dn >= 0 ? write(dn, "discard", 7) : -1;
	if (dn >= 0) close(dn);
	CHK("dev_null", wn == 7);
	errno = 0;
	CHK("unlink_dev_null_enoent", unlink("/dev/null") == -1 && errno == ENOENT);
	errno = 0;
	CHK("open_file_slash_enotdir", open("/sentinel.txt/", O_RDONLY) == -1 && errno == ENOTDIR);

	FILE *f = fopen("/fopen_ok.txt", "r");
	char *fg = f ? fgets(b, (int)sizeof b, f) : 0;
	if (f) fclose(f);
	CHK("fopen_read", fg != 0 && strcmp(b, "fopen_sentinel\n") == 0);

	CHK("chdir_sub", chdir("/sub") == 0);
	CHK("getcwd_sub", getcwd(b, sizeof b) != 0 && strcmp(b, "/sub") == 0);
	int dfd = open(".", O_RDONLY);
	b[0] = '\0';
	CHK("f_getpath_sub", dfd >= 0 && fcntl(dfd, F_GETPATH, b) >= 0 && strcmp(b, "/sub") == 0);
	int afd = dfd >= 0 ? openat(dfd, "../../sentinel.txt", O_RDONLY) : -1;
	ssize_t an = afd >= 0 ? read(afd, b, sizeof b - 1) : -1;
	if (an >= 0) b[an] = '\0';
	if (afd >= 0) close(afd);
	if (dfd >= 0) close(dfd);
	CHK("openat_rel", an > 0 && strcmp(b, "vchroot_ok\n") == 0);

	FILE *fw = fopen("tmp_m6.txt", "w");
	int wr = fw ? fputs("rw_ok\n", fw) : -1;
	if (fw) fclose(fw);
	CHK("fopen_rel_write", wr >= 0 && read_all("/sub/tmp_m6.txt", b, sizeof b) > 0 && strcmp(b, "rw_ok\n") == 0);
	CHK("access_tmp", access("/sub/tmp_m6.txt", 0) == 0);
	CHK("unlink_tmp", unlink("/sub/tmp_m6.txt") == 0 && access("/sub/tmp_m6.txt", 0) == -1);

	struct st st1, st2;
	CHK("stat_follows", stat("/link_abs", &st1) == 0 && (st1.mode & S_IFMT) == S_IFREG);
	CHK("lstat_symlink", lstat("/link_abs", &st2) == 0 && (st2.mode & S_IFMT) == S_IFLNK);

	unsigned sz = (unsigned)sizeof b;
	CHK("execpath_unexpanded", _NSGetExecutablePath(b, &sz) == 0 && strcmp(b, "/app/m6_guest") == 0);
	fflush(__stdoutp);
	return ok ? 0 : 1;
}

static int run_off(const char *host_root, const char *outside_path)
{
	char b[1024];
	int ok = 1;
	size_t rlen = strlen(host_root);
	CHK("off_getcwd_host", getcwd(b, sizeof b) != 0 && strcmp(b, host_root) == 0);
	unsigned sz = (unsigned)sizeof b;
	CHK("off_execpath_host", _NSGetExecutablePath(b, &sz) == 0 && strncmp(b, host_root, rlen) == 0);
	CHK("off_outside_open", read_all(outside_path, b, sizeof b) > 0 && strcmp(b, "host_outside\n") == 0);
	errno = 0;
	CHK("off_root_sentinel_absent", open("/sentinel.txt", O_RDONLY) == -1 && errno == ENOENT);
	fflush(__stdoutp);
	return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
	if (argc >= 2 && strcmp(argv[1], "vchroot") == 0) return run_vchroot();
	if (argc >= 4 && strcmp(argv[1], "off") == 0) return run_off(argv[2], argv[3]);
	return 2;
}
