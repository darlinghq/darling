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
extern int mkdir(const char *, unsigned int);
extern int rmdir(const char *);
extern int rename(const char *, const char *);
extern ssize_t readlink(const char *, char *, size_t);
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
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_IFLNK 0120000
#define ENOENT 2
#define EFAULT 14
#define EBUSY 16
#define EEXIST 17
#define ENOTDIR 20
#define EINVAL 22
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

	/* mkdir: inside root, clamped .., symlink parent, trailing slash, no-follow dangling, /dev/null rejected. */
	CHK("mkdir_inside", mkdir("/sub/mk_a", 0755) == 0 && stat("/sub/mk_a", &st1) == 0 && (st1.mode & S_IFMT) == S_IFDIR);
	CHK("mkdir_clamp", mkdir("/../../../mk_clamp", 0755) == 0 && stat("/mk_clamp", &st1) == 0 && (st1.mode & S_IFMT) == S_IFDIR);
	CHK("mkdir_sym_parent", mkdir("/link_dir/mk_sym", 0755) == 0 && stat("/sub/mk_sym", &st1) == 0 && (st1.mode & S_IFMT) == S_IFDIR);
	CHK("mkdir_trailing_slash", mkdir("/sub/mk_sl/", 0755) == 0 && stat("/sub/mk_sl", &st1) == 0 && (st1.mode & S_IFMT) == S_IFDIR);
	errno = 0;
	CHK("mkdir_nofollow_dangling", mkdir("/link_dangling", 0755) == -1 && errno == EEXIST);
	errno = 0;
	CHK("mkdir_dev_null_enoent", mkdir("/dev/null", 0755) == -1 && errno == ENOENT);

	/* rename: cross-dir, final-component no-follow, symlink parent + clamp, /dev/null rejected on both args. */
	int mfd = open("/sub/mk_a/f.txt", O_CREAT | O_WRONLY, 0644);
	ssize_t mwn = mfd >= 0 ? write(mfd, "mv_ok\n", 6) : -1;
	if (mfd >= 0) close(mfd);
	CHK("rename_cross_dir", mwn == 6 && rename("/sub/mk_a/f.txt", "/mk_clamp/moved.txt") == 0 &&
		access("/sub/mk_a/f.txt", 0) == -1 && read_all("/mk_clamp/moved.txt", b, sizeof b) > 0 && strcmp(b, "mv_ok\n") == 0);
	CHK("rename_nofollow", rename("/link_rel", "/link_rel_mv") == 0 &&
		lstat("/link_rel_mv", &st2) == 0 && (st2.mode & S_IFMT) == S_IFLNK &&
		access("/link_rel", 0) == -1 && read_all("/sub/in.txt", b, sizeof b) > 0 && strcmp(b, "sub_ok\n") == 0 &&
		rename("/link_rel_mv", "/link_rel") == 0);
	CHK("rename_sym_parent_clamp", rename("/link_dir/mk_sym", "/../../../mk_renamed") == 0 &&
		access("/sub/mk_sym", 0) == -1 && stat("/mk_renamed", &st1) == 0 && (st1.mode & S_IFMT) == S_IFDIR);
	errno = 0;
	CHK("rename_dev_src_enoent", rename("/dev/null", "/dev_mv_bad") == -1 && errno == ENOENT);
	errno = 0;
	CHK("rename_dev_dst_enoent", rename("/mk_clamp/moved.txt", "/dev/null") == -1 && errno == ENOENT);

	/* readlink: remaps path, no-follow, raw target untouched, no NUL term, truncation, non-symlink EINVAL, /dev/null rejected. */
	ssize_t rl;
	rl = readlink("/link_rel", b, sizeof b - 1);
	CHK("readlink_rel_raw", rl == 10 && strncmp(b, "sub/in.txt", 10) == 0);
	for (size_t i = 0; i < sizeof b; i++) b[i] = 'X';
	rl = readlink("/link_abs", b, sizeof b - 1);
	CHK("readlink_abs_raw", rl == 11 && strncmp(b, "/sub/in.txt", 11) == 0 && b[11] == 'X');
	for (size_t i = 0; i < sizeof b; i++) b[i] = 'X';
	rl = readlink("/link_abs", b, 5);
	CHK("readlink_trunc", rl == 5 && strncmp(b, "/sub/", 5) == 0 && b[5] == 'X');
	rl = readlink("/link_esc", b, sizeof b - 1);
	CHK("readlink_esc_raw", rl == 17 && strncmp(b, "../esc_target.txt", 17) == 0);
	rl = readlink("/../../../link_abs", b, sizeof b - 1);
	CHK("readlink_clamp", rl == 11 && strncmp(b, "/sub/in.txt", 11) == 0);
	rl = readlink("/link_dir/in_link", b, sizeof b - 1);
	CHK("readlink_sym_parent", rl == 13 && strncmp(b, "/sentinel.txt", 13) == 0);
	errno = 0;
	CHK("readlink_nonlink_einval", readlink("/sentinel.txt", b, sizeof b) == -1 && errno == EINVAL);
	errno = 0;
	CHK("readlink_dev_null_enoent", readlink("/dev/null", b, sizeof b) == -1 && errno == ENOENT);

	/* rmdir/rename root guards: never pass g_root to host rmdir or rename. */
	errno = 0;
	CHK("rmdir_root_ebusy", rmdir("/") == -1 && errno == EBUSY);
	errno = 0;
	CHK("rmdir_dotdot_root_ebusy", rmdir("/sub/..") == -1 && errno == EBUSY);
	errno = 0;
	CHK("rmdir_clamp_root_ebusy", rmdir("/../../../") == -1 && errno == EBUSY);
	errno = 0;
	CHK("rename_root_src_ebusy", rename("/", "/root_mv_bad") == -1 && errno == EBUSY);
	errno = 0;
	CHK("rename_root_dst_ebusy", rename("/sentinel.txt", "/") == -1 && errno == EBUSY);
	errno = 0;
	CHK("rmdir_null_efault", rmdir(0) == -1 && errno == EFAULT);
	errno = 0;
	CHK("rename_null_src_efault", rename(0, "/x") == -1 && errno == EFAULT);
	errno = 0;
	CHK("rename_null_dst_efault", rename("/sentinel.txt", 0) == -1 && errno == EFAULT);

	/* rmdir: no-follow symlink, /dev/null rejected, trailing slash, inside, clamped .., symlink parent. */
	unlink("/mk_clamp/moved.txt");
	errno = 0;
	CHK("rmdir_nofollow_sym", rmdir("/link_dir") == -1 && errno == ENOTDIR);
	errno = 0;
	CHK("rmdir_dev_null_enoent", rmdir("/dev/null") == -1 && errno == ENOENT);
	CHK("rmdir_trailing_slash", rmdir("/sub/mk_sl/") == 0 && access("/sub/mk_sl", 0) == -1);
	CHK("rmdir_inside", rmdir("/sub/mk_a") == 0 && access("/sub/mk_a", 0) == -1);
	CHK("rmdir_clamp", rmdir("/../../../mk_clamp") == 0 && access("/mk_clamp", 0) == -1);
	CHK("rmdir_sym_parent", rmdir("/mk_renamed") == 0 && mkdir("/link_dir/mk_rs", 0755) == 0 &&
		rmdir("/link_dir/mk_rs") == 0 && access("/sub/mk_rs", 0) == -1);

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
	char d1[1024], d2[1024], lk[1024];
	size_t i;
	for (i = 0; i < rlen && i < sizeof d1 - 16; i++) d1[i] = d2[i] = lk[i] = host_root[i];
	const char *s1 = "/off_d1", *s2 = "/off_d2", *sl = "/off_link";
	for (size_t j = 0; s1[j]; j++) d1[i + j] = s1[j]; d1[i + 7] = '\0';
	for (size_t j = 0; s2[j]; j++) d2[i + j] = s2[j]; d2[i + 7] = '\0';
	for (size_t j = 0; sl[j]; j++) lk[i + j] = sl[j]; lk[i + 9] = '\0';
	CHK("off_mkdir", mkdir(d1, 0755) == 0);
	CHK("off_rename", rename(d1, d2) == 0 && access(d1, 0) == -1 && access(d2, 0) == 0);
	ssize_t rl = readlink(lk, b, sizeof b - 1);
	CHK("off_readlink", rl == 11 && strncmp(b, "outside.txt", 11) == 0);
	CHK("off_rmdir", rmdir(d2) == 0 && access(d2, 0) == -1);
	errno = 0;
	CHK("off_rmdir_enoent", rmdir("/no_such_off_m6") == -1 && errno == ENOENT);
	fflush(__stdoutp);
	return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
	if (argc >= 2 && strcmp(argv[1], "vchroot") == 0) return run_vchroot();
	if (argc >= 4 && strcmp(argv[1], "off") == 0) return run_off(argv[2], argv[3]);
	return 2;
}
