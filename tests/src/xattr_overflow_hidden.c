// Copyright (C) 2027 Lubos Dolezel
//
// Where the host file system has user attributes, the file that holds the extended attributes which do not fit there
// is Darling's own storage. On APFS the same calls leave no file behind: a file with large attributes has no companion
// in its directory, its directory is removed once the files in it are, and any "._<name>" next to it is someone's own
// file. This checks that here: the storage is found by no name and listed by nothing, a "._" file of the guest next to
// it is an ordinary file, files that only look like the storage are ordinary files, and rename, exchange, hard links,
// unlink, rmdir and replacing keep the attributes with their files.
//
// It also checks the "._" files that earlier versions of Darling made, and a symbolic link, which takes no user
// attribute on the host.
//
// Usage: xattr_overflow_hidden [directory]   (the files go to a fresh directory in /tmp, removed at the end)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fts.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/clonefile.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <copyfile.h>
#include <sys/stat.h>
#include <sys/vnode.h>
#include <sys/xattr.h>
#include <unistd.h>

#define BIG 100000

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); g_failures++; } } while (0)

static char g_dir[PATH_MAX];
static unsigned char g_big[BIG], g_back[BIG];

static const char* P(const char* name)
{
	static char paths[8][PATH_MAX];
	static int next;
	char* p = paths[next++ % 8];
	snprintf(p, PATH_MAX, "%s/%s", g_dir, name);
	return p;
}

static void make_file(const char* name, const char* data)
{
	int fd = open(P(name), O_CREAT | O_TRUNC | O_WRONLY, 0644);
	CHECK(fd >= 0);
	write(fd, data, strlen(data));
	close(fd);
}

static int contents_are(const char* name, const char* data)
{
	char buf[64] = {0};
	int fd = open(P(name), O_RDONLY);
	if (fd < 0)
		return 0;
	read(fd, buf, sizeof(buf) - 1);
	close(fd);
	return !strcmp(buf, data);
}

static int set_big(const char* name, unsigned seed)
{
	for (int i = 0; i < BIG; i++)
		g_big[i] = (unsigned char) (i * 7 + i / 251 + seed);
	return setxattr(P(name), "com.example.big", g_big, BIG, 0, 0);
}

static int has_big(const char* name, unsigned seed)
{
	if (getxattr(P(name), "com.example.big", g_back, BIG, 0, 0) != BIG)
		return 0;
	for (int i = 0; i < BIG; i++)
		if (g_back[i] != (unsigned char) (i * 7 + i / 251 + seed))
			return 0;
	return 1;
}

static int no_big(const char* name)
{
	return getxattr(P(name), "com.example.big", NULL, 0, 0, 0) == -1 && errno == ENOATTR;
}

// the names in the directory as readdir lists them, without "." and "..", in one string: "|a|b|"
static int names(const char* dir, char* out, size_t size)
{
	DIR* d = opendir(dir);
	struct dirent* e;
	int count = 0;
	strcpy(out, "|");
	while (d && (e = readdir(d)))
	{
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		strlcat(out, e->d_name, size);
		strlcat(out, "|", size);
		count++;
	}
	if (d)
		closedir(d);
	return count;
}

static int listed(const char* name)
{
	static char list[65536];
	char want[300];
	names(g_dir, list, sizeof(list));
	snprintf(want, sizeof(want), "|%s|", name);
	return strstr(list, want) != NULL;
}

static int count(const char* dir)
{
	static char list[65536];
	return names(dir, list, sizeof(list));
}

static int bulk_count(const char* dir)
{
	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_NAME };
	char buf[512];
	int fd = open(dir, O_RDONLY), total = 0, n;
	while (fd >= 0 && (n = getattrlistbulk(fd, &al, buf, sizeof(buf), 0)) > 0)
		total += n;
	close(fd);
	return total;
}

static int entry_count(const char* dir)
{
	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT, .dirattr = ATTR_DIR_ENTRYCOUNT };
	struct { u_int32_t length, entries; } buf = {0};
	return getattrlist(dir, &al, &buf, sizeof(buf), 0) == 0 ? (int) buf.entries : -1;
}

static int fts_count(char* dir)
{
	char* argv[] = { dir, NULL };
	FTS* fts = fts_open(argv, FTS_PHYSICAL, NULL);
	FTSENT* e;
	int n = 0;
	while (fts && (e = fts_read(fts)))
		if (e->fts_level > 0 && e->fts_info != FTS_DP)
			n++;
	if (fts)
		fts_close(fts);
	return n;
}

// whether the file system of the test directory takes user attributes; elsewhere the "._" files are seen, as on FAT
static int has_native(void)
{
	make_file("probe", "");
	CHECK(set_big("probe", 0) == 0);
	int native = !listed("._probe");
	unlink(P("probe"));
	return native;
}

// every call that takes a name does not find it
static void check_not_found(const char* name)
{
	char path[PATH_MAX], other[PATH_MAX], real[PATH_MAX];
	struct stat st;
	int dfd = open(g_dir, O_RDONLY);
	strcpy(path, P(name));
	strcpy(other, P("elsewhere"));

	errno = 0; CHECK(open(path, O_RDONLY) == -1 && errno == ENOENT);
	CHECK(openat(dfd, name, O_RDONLY) == -1 && errno == ENOENT);
	CHECK(open(path, O_WRONLY | O_CREAT, 0644) == -1);
	CHECK(stat(path, &st) == -1 && errno == ENOENT);
	CHECK(lstat(path, &st) == -1 && errno == ENOENT);
	CHECK(fstatat(dfd, name, &st, 0) == -1 && errno == ENOENT);
	CHECK(access(path, F_OK) == -1 && errno == ENOENT);
	CHECK(faccessat(dfd, name, R_OK, 0) == -1 && errno == ENOENT);
	CHECK(unlink(path) == -1 && errno == ENOENT);
	CHECK(unlinkat(dfd, name, 0) == -1 && errno == ENOENT);
	CHECK(rename(path, other) == -1 && errno == ENOENT);
	CHECK(renameat(dfd, name, dfd, "elsewhere") == -1 && errno == ENOENT);
	CHECK(link(path, other) == -1 && errno == ENOENT);
	CHECK(linkat(dfd, name, dfd, "elsewhere", 0) == -1 && errno == ENOENT);
	CHECK(truncate(path, 0) == -1 && errno == ENOENT);
	CHECK(chmod(path, 0600) == -1 && errno == ENOENT);
	CHECK(getxattr(path, "com.example.x", NULL, 0, 0, 0) == -1 && errno == ENOENT);
	CHECK(realpath(path, real) == NULL && errno == ENOENT);
	char* argv[] = { path, NULL };
	CHECK(execv(path, argv) == -1 && errno == ENOENT);
	CHECK(clonefile(path, other, 0) == -1);

	// nor through a symbolic link of the guest
	CHECK(symlink(name, P("to-it")) == 0);
	CHECK(open(P("to-it"), O_RDONLY) == -1 && errno == ENOENT);
	CHECK(stat(P("to-it"), &st) == -1 && errno == ENOENT);
	unlink(P("to-it"));
	close(dfd);
}

static void test_hidden(void)
{
	make_file("x", "x");
	CHECK(set_big("x", 1) == 0);
	CHECK(has_big("x", 1));
	CHECK(count(g_dir) == 1 && listed("x"));
	CHECK(bulk_count(g_dir) == 1);
	CHECK(entry_count(g_dir) == 1);
	CHECK(fts_count(g_dir) == 1);
	check_not_found(".~da.x");
	CHECK(has_big("x", 1));
	CHECK(count(g_dir) == 1);

	// the mark is not an attribute of the guest
	char list[1024];
	ssize_t n = listxattr(P("x"), list, sizeof(list), 0);
	CHECK(n == (ssize_t) sizeof("com.example.big") && !strcmp(list, "com.example.big"));
	CHECK(getxattr(P("x"), "darling.overflow", NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	CHECK(removexattr(P("x"), "darling.overflow", 0) == -1 && errno == ENOATTR);
	CHECK(setxattr(P("x"), "darling.overflow", "1", 1, 0, 0) == -1 && errno == EPERM);
	CHECK(has_big("x", 1));
	CHECK(count(g_dir) == 1);

	// the guest's own "._x" next to it, as on APFS
	make_file("._x", "mine");
	CHECK(listed("._x") && count(g_dir) == 2 && bulk_count(g_dir) == 2 && entry_count(g_dir) == 2);
	CHECK(contents_are("._x", "mine") && has_big("x", 1));
	CHECK(set_big("x", 2) == 0);
	CHECK(contents_are("._x", "mine") && has_big("x", 2));
	CHECK(rename(P("._x"), P("._kept")) == 0);
	CHECK(unlink(P("._kept")) == 0 && has_big("x", 2));

	// the last large attribute goes, and with it the storage
	CHECK(removexattr(P("x"), "com.example.big", 0) == 0);
	CHECK(no_big("x") && count(g_dir) == 1);
	make_file(".~da.x", "now an ordinary file");
	CHECK(listed(".~da.x") && contents_are(".~da.x", "now an ordinary file"));
	// which is not overwritten by attributes that would need the name
	CHECK(set_big("x", 3) == -1);
	CHECK(contents_are(".~da.x", "now an ordinary file"));
	unlink(P(".~da.x"));
	CHECK(unlink(P("x")) == 0);
}

// A file with the filler of Darling's storage whose file has no mark, and one whose file is gone, are ordinary files
static void test_look_alikes(void)
{
	unsigned char head[82] = { 0x00, 0x05, 0x16, 0x07, 0x00, 0x02, 0x00, 0x00 };
	memcpy(head + 8, "Darling overflow", 16);
	struct stat st;

	make_file("y", "y");
	const char* fakes[] = { ".~da.y", ".~da.gone", "._y" };
	for (int i = 0; i < 3; i++)
	{
		int fd = open(P(fakes[i]), O_CREAT | O_TRUNC | O_WRONLY, 0644);
		CHECK(fd >= 0 && write(fd, head, sizeof(head)) == sizeof(head));
		close(fd);
		CHECK(listed(fakes[i]) && stat(P(fakes[i]), &st) == 0);
	}
	CHECK(count(g_dir) == 4 && bulk_count(g_dir) == 4 && entry_count(g_dir) == 4);
	for (int i = 0; i < 3; i++)
		CHECK(unlink(P(fakes[i])) == 0);
	CHECK(unlink(P("y")) == 0);
}

static void test_operations(void)
{
	struct stat st;

	make_file("a", "a");
	make_file("b", "b");
	CHECK(set_big("a", 10) == 0);

	// rename
	CHECK(rename(P("a"), P("a2")) == 0);
	CHECK(has_big("a2", 10) && count(g_dir) == 2);
	make_file("a", "new");
	CHECK(no_big("a"));
	unlink(P("a"));

	// over a file with its own: replaced
	CHECK(set_big("b", 11) == 0);
	CHECK(rename(P("a2"), P("b")) == 0);
	CHECK(has_big("b", 10) && count(g_dir) == 1);

	// a file without, over a file with: nothing is left
	make_file("c", "c");
	CHECK(rename(P("c"), P("b")) == 0);
	CHECK(no_big("b") && count(g_dir) == 1 && listxattr(P("b"), NULL, 0, 0) == 0);

	// exchange
	make_file("c", "c");
	CHECK(set_big("b", 12) == 0);
	CHECK(renamex_np(P("b"), P("c"), RENAME_SWAP) == 0);
	CHECK(has_big("c", 12) && no_big("b"));
	CHECK(set_big("b", 13) == 0);
	CHECK(renamex_np(P("b"), P("c"), RENAME_SWAP) == 0);
	CHECK(has_big("b", 12) && has_big("c", 13) && count(g_dir) == 2);
	unlink(P("c"));

	// hard links: one file, one set of attributes, whichever name changes it
	CHECK(link(P("b"), P("l")) == 0);
	CHECK(count(g_dir) == 2 && has_big("l", 12));
	CHECK(set_big("l", 14) == 0);
	CHECK(has_big("b", 14) && has_big("l", 14));
	CHECK(set_big("b", 15) == 0);
	CHECK(has_big("l", 15));
	CHECK(rename(P("b"), P("l")) == 0);
	CHECK(count(g_dir) == 2 && has_big("b", 15));
	CHECK(unlink(P("b")) == 0);
	CHECK(has_big("l", 15) && count(g_dir) == 1);
	CHECK(unlink(P("l")) == 0);
	CHECK(count(g_dir) == 0);

	// copyfile
	make_file("s", "s");
	CHECK(set_big("s", 16) == 0);
	CHECK(copyfile(P("s"), P("t"), NULL, COPYFILE_ALL) == 0);
	CHECK(has_big("t", 16) && has_big("s", 16) && count(g_dir) == 2);
	unlink(P("t"));
	// clonefile; a clone takes the attributes along on macOS
	if (clonefile(P("s"), P("t"), 0) == 0)
	{
		CHECK(has_big("t", 16) && count(g_dir) == 2);
		unlink(P("t"));
	}
	else
		// Darling clones only where the host file system does (ENOSYS: not under the PowerPC emulation)
		CHECK((errno == ENOTSUP || errno == ENOSYS) && count(g_dir) == 1);
	unlink(P("s"));
	CHECK(count(g_dir) == 0);

	// a directory: its own attributes, and one that is empty for the guest
	CHECK(mkdir(P("d"), 0755) == 0 && mkdir(P("d2"), 0755) == 0);
	CHECK(set_big("d", 17) == 0);
	CHECK(count(g_dir) == 2);
	CHECK(rename(P("d"), P("d3")) == 0 && has_big("d3", 17) && count(g_dir) == 2);
	make_file("d3/inner", "i");
	CHECK(set_big("d3/inner", 18) == 0);
	CHECK(count(P("d3")) == 1);
	CHECK(rmdir(P("d3")) == -1 && errno == ENOTEMPTY);
	CHECK(has_big("d3/inner", 18));
	CHECK(rename(P("d3"), P("d4")) == 0 && has_big("d4/inner", 18) && has_big("d4", 17));
	CHECK(unlink(P("d4/inner")) == 0);
	CHECK(count(P("d4")) == 0);
	CHECK(rmdir(P("d4")) == 0 && count(g_dir) == 1);
	CHECK(lstat(P("d4"), &st) == -1);
	CHECK(rmdir(P("d2")) == 0 && count(g_dir) == 0);

	// names too long for the storage's name are refused, shorter ones work
	char name[256];
	memset(name, 'n', 250);
	name[250] = '\0';
	make_file(name, "n");
	CHECK(set_big(name, 19) == 0 && has_big(name, 19));
	CHECK(unlink(P(name)) == 0 && count(g_dir) == 0);
}

// A "._" file as earlier versions of Darling wrote it: com.example.old = "old"
static void write_old_sidecar(const char* name)
{
	unsigned char f[4096] = { 0x00, 0x05, 0x16, 0x07, 0x00, 0x02 };
	static const unsigned char entries[] = { 0, 2,
			0, 0, 0, 9, 0, 0, 0, 50, 0, 0, 0x0f, 0xce,
			0, 0, 0, 2, 0, 0, 0x10, 0, 0, 0, 0, 0 };
	// after the Finder Info and two bytes of padding: the "ATTR" header and one entry
	static const unsigned char attr[] = { 'A', 'T', 'T', 'R', 0, 0, 0, 0, 0, 0, 0x10, 0,
			0, 0, 0, 148, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
			0, 0, 0, 148, 0, 0, 0, 3, 0, 0, 16,
			'c', 'o', 'm', '.', 'e', 'x', 'a', 'm', 'p', 'l', 'e', '.', 'o', 'l', 'd', 0 };
	memcpy(f + 8, "Darling overflow", 16);
	memcpy(f + 24, entries, sizeof(entries));
	memcpy(f + 84, attr, sizeof(attr));
	memcpy(f + 148, "old", 3);
	int fd = open(P(name), O_CREAT | O_TRUNC | O_WRONLY, 0644);
	CHECK(fd >= 0 && write(fd, f, sizeof(f)) == sizeof(f));
	close(fd);
}

static void test_old_sidecars(void)
{
	char value[16];

	// read, and moved with the next change
	make_file("m", "m");
	write_old_sidecar("._m");
	CHECK(getxattr(P("m"), "com.example.old", value, sizeof(value), 0, 0) == 3 && !memcmp(value, "old", 3));
	CHECK(listed("._m"));
	CHECK(set_big("m", 30) == 0);
	CHECK(!listed("._m") && count(g_dir) == 1);
	CHECK(getxattr(P("m"), "com.example.old", value, sizeof(value), 0, 0) == 3 && has_big("m", 30));
	CHECK(unlink(P("m")) == 0 && count(g_dir) == 0);

	// one that does not move follows its file and goes with it
	make_file("m", "m");
	write_old_sidecar("._m");
	CHECK(rename(P("m"), P("m2")) == 0);
	CHECK(!listed("._m") && listed("._m2"));
	CHECK(unlink(P("m2")) == 0 && count(g_dir) == 0);
}

static void test_symbolic_link(void)
{
	make_file("t", "t");
	CHECK(symlink("t", P("sl")) == 0);
	for (int i = 0; i < BIG; i++)
		g_big[i] = (unsigned char) i;
	// as before this kind of storage: in the "._" file
	CHECK(setxattr(P("sl"), "com.example.big", g_big, BIG, 0, XATTR_NOFOLLOW) == 0);
	CHECK(getxattr(P("sl"), "com.example.big", g_back, BIG, 0, XATTR_NOFOLLOW) == BIG && !memcmp(g_back, g_big, BIG));
	CHECK(no_big("t"));
	CHECK(unlink(P("sl")) == 0 && unlink(P("t")) == 0 && count(g_dir) == 0);
}

/*
 * A small stack: the calls on the attributes of such a file work on a thread with 16 KB of it, and with the rest of
 * the calls on the smallest signal stack
 */
static char g_small[PATH_MAX], g_small2[PATH_MAX];
static volatile int g_small_failed;

// `all`: also rename, link and the resource fork, which need more than 16 KB whatever attributes a file has
static void on_small_stack(int all)
{
	struct stat st;

	if (setxattr(g_small, "com.example.big", g_big, BIG, 0, 0) != 0)
		g_small_failed = __LINE__;
	else if (getxattr(g_small, "com.example.big", g_back, BIG, 0, 0) != BIG)
		g_small_failed = __LINE__;
	else if (listxattr(g_small, NULL, 0, 0) <= 0)
		g_small_failed = __LINE__;
	else if (stat(g_small, &st) != 0)
		g_small_failed = __LINE__;
	else if (all && (link(g_small, g_small2) != 0 || unlink(g_small) != 0 || rename(g_small2, g_small) != 0))
		g_small_failed = __LINE__;
	else if (removexattr(g_small, "com.example.big", 0) != 0)
		g_small_failed = __LINE__;
	else if (all && (setxattr(g_small, "com.apple.ResourceFork", g_big, BIG, 0, 0) != 0 ||
			setxattr(g_small, "com.apple.ResourceFork", "x", 1, 5, 0) != 0))
		g_small_failed = __LINE__;
	else if (setxattr(g_small, "com.example.big", g_big, BIG, 0, 0) != 0 || unlink(g_small) != 0)
		g_small_failed = __LINE__;
}

static void* small_thread(void* arg)
{
	on_small_stack(0);
	return arg;
}

static void small_signal(int sig)
{
	(void) sig;
	on_small_stack(1);
}

static void test_small_stacks(void)
{
	pthread_attr_t attr;
	pthread_t thread;

	strlcpy(g_small, P("small"), sizeof(g_small));
	strlcpy(g_small2, P("small2"), sizeof(g_small2));

	make_file("small", "s");
	g_small_failed = 0;
	CHECK(pthread_attr_init(&attr) == 0 && pthread_attr_setstacksize(&attr, 16384) == 0);
	CHECK(pthread_create(&thread, &attr, small_thread, NULL) == 0);
	CHECK(pthread_join(thread, NULL) == 0);
	CHECK(g_small_failed == 0);
	CHECK(count(g_dir) == 0);
	printf("thread done %d\n", g_small_failed);

	// the smallest signal stack there is, with a page that faults below it
	size_t page = getpagesize(), size = (MINSIGSTKSZ + page - 1) & ~(page - 1);
	char* mem = mmap(NULL, size + page, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	CHECK(mem != MAP_FAILED && mprotect(mem, page, PROT_NONE) == 0);
	stack_t ss = { .ss_sp = mem + page, .ss_size = size };
	CHECK(sigaltstack(&ss, NULL) == 0);
	struct sigaction sa = { .sa_handler = small_signal, .sa_flags = SA_ONSTACK };
	CHECK(sigaction(SIGUSR1, &sa, NULL) == 0);
	make_file("small", "s");
	g_small_failed = 0;
	CHECK(raise(SIGUSR1) == 0);
	printf("signal done %d\n", g_small_failed);
	CHECK(g_small_failed == 0);
	CHECK(count(g_dir) == 0);
	if (g_small_failed)
		printf("small stack failed at line %d\n", g_small_failed);
}

/*
 * Two processes write large attributes of one file while a third lists the directory and renames the file
 */
#define ROUNDS 150
#define VALUE 20000

static void writer(int fd, const char* name, unsigned seed)
{
	static unsigned char value[VALUE], back[VALUE];
	int lost = 0, failed = 0;

	for (int i = 0; i < ROUNDS; i++)
	{
		memset(value, (unsigned char) (seed + i), VALUE);
		if (fsetxattr(fd, name, value, VALUE, 0, 0) != 0)
			failed++;
		else if (fgetxattr(fd, name, back, VALUE, 0, 0) != VALUE || memcmp(value, back, VALUE))
			lost++;
	}
	if (lost || failed)
		printf("writer %s: %d writes failed, %d values lost (errno %d)\n", name, failed, lost, errno);
	fflush(stdout);
	_exit(lost || failed);
}

static int sidecar_seen(const char* dir)
{
	static char list[4096];
	names(dir, list, sizeof(list));
	return strstr(list, "|.~") != NULL;
}

static void test_concurrency(int renaming)
{
	static unsigned char value[VALUE];
	pid_t child[2];
	int status, done = 0, seen = 0, renames = 0;
	char at[PATH_MAX];

	printf("concurrency %d\n", renaming);
	CHECK(mkdir(P("cc"), 0755) == 0 && mkdir(P("cc2"), 0755) == 0);
	make_file("cc/f", "f");
	strlcpy(at, P("cc/f"), sizeof(at));
	int fd = open(at, O_RDWR);
	CHECK(fd >= 0);
	fflush(stdout);
	for (int i = 0; i < 2; i++)
	{
		child[i] = fork();
		CHECK(child[i] >= 0);
		if (child[i] == 0)
			writer(fd, i ? "com.example.two" : "com.example.one", i * 100);
	}
	const char* places[] = { "cc/g", "cc2/f", "cc/f" };
	while (done < 2)
	{
		seen += sidecar_seen(P("cc")) + sidecar_seen(P("cc2"));
		if (renaming)
		{
			if (rename(at, P(places[renames % 3])) != 0)
			{
				CHECK(0);
				break;
			}
			strlcpy(at, P(places[renames++ % 3]), sizeof(at));
			usleep(200);
		}
		pid_t p = waitpid(-1, &status, WNOHANG);
		if (p > 0)
		{
			done++;
			CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
		}
	}
	CHECK(seen == 0);
	if (seen)
		printf("sidecars listed %d times (renaming %d)\n", seen, renaming);
	// both attributes are there with their last values, and nothing else is left
	for (int i = 0; i < 2; i++)
	{
		CHECK(getxattr(at, i ? "com.example.two" : "com.example.one", value, VALUE, 0, 0) == VALUE);
		CHECK(value[0] == (unsigned char) (i * 100 + ROUNDS - 1) && value[VALUE - 1] == value[0]);
	}
	CHECK(count(P("cc")) + count(P("cc2")) == 1);
	close(fd);
	CHECK(unlink(at) == 0);
	CHECK(rmdir(P("cc")) == 0 && rmdir(P("cc2")) == 0);
	CHECK(count(g_dir) == 0);
}

int main(int argc, char** argv)
{
	char tmpl[PATH_MAX];
	snprintf(tmpl, sizeof(tmpl), "%s/xattr-hidden.XXXXXX", argc > 1 ? argv[1] : "/tmp");
	if (!mkdtemp(tmpl) || !realpath(tmpl, g_dir))
		return 1;
	if (!has_native())
	{
		printf("SKIP: the file system keeps no user attributes\n");
		rmdir(g_dir);
		return 0;
	}
	test_hidden();
	test_look_alikes();
	test_operations();
	test_old_sidecars();
	test_symbolic_link();
	setvbuf(stdout, NULL, _IONBF, 0);
	test_small_stacks();
	test_concurrency(0);
	test_concurrency(1);
	CHECK(rmdir(g_dir) == 0);
	if (g_failures)
	{
		printf("%d checks failed\n", g_failures);
		return 1;
	}
	printf("xattr_overflow_hidden: all checks passed\n");
	return 0;
}
