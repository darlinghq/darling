// Copyright (C) 2026 Lubos Dolezel
//
// Extended attributes that the host file system cannot hold (a 3 MB resource fork, a 100 KB attribute) are kept in an
// AppleDouble "._<name>" file next to the file, the way macOS keeps them on a volume without native extended
// attributes. Checks setxattr/getxattr/listxattr/removexattr and the f-variants on such attributes, the position of
// the resource fork, XATTR_CREATE and XATTR_REPLACE, the fork sizes of getattrlist, the sidecar being left alone for
// attributes that fit, and the sidecar following its file through rename, unlink and rmdir. The file format is
// checked by reading the "._" file with a parser of the format as RFC 1740 and the Developer's Note describe it,
// and by reading a "._" file that macOS wrote. A "._" file that Darling did not
// make loses nothing to a call on the file it is named after.
//
// The expected results were read on macOS 26.7.3 and 10.14.4 (black-box observation of the same calls on a FAT
// volume, where the "._" files are made, and on APFS): getxattr of a resource fork with a position, into a
// buffer that is too small, size queries that ignore the position, a resource fork that is written at a position and
// never shrinks, EINVAL for a position on any other attribute, EPERM for the resource fork of a directory,
// the "._" files showing in directory listings, rename and unlink taking the "._" file along.
// The contents of the macOS-written file (fixture) are the result of this on the FAT volume:
//   setxattr(f, "com.apple.FinderInfo", "0123456789abcdef0123456789abcdef", 32), setxattr(f, "user.note", "hello", 5),
//   setxattr(f, "com.example.longer", 100 x 'q', 100), setxattr(f, "com.apple.ResourceFork", bytes 0..255, 0.. 299, 300).
//
// Where the file system of the test directory takes user attributes, what does not fit there is in Darling's own
// storage, which is not seen (xattr_overflow_hidden): the "._" files and their format are checked elsewhere only.
//
// Usage: xattr_appledouble [directory]   (the files go to a fresh directory in /tmp, removed at the end)
#include <CoreServices/CoreServices.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

#define RF "com.apple.ResourceFork"
#define FI "com.apple.FinderInfo"
#define MB3 (3u << 20)

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); g_failures++; } } while (0)

static char g_dir[200];
// whether the file system of the test directory takes attributes itself
static int g_native;

static const char* P(const char* name)
{
	static char paths[8][256];
	static int next;
	char* p = paths[next++ % 8];
	snprintf(p, 256, "%s/%s", g_dir, name);
	return p;
}

static void make_file(const char* name, const char* data)
{
	int fd = open(P(name), O_CREAT | O_TRUNC | O_WRONLY, 0644);
	if (fd < 0) { printf("FAIL cannot create %s\n", P(name)); g_failures++; return; }
	write(fd, data, strlen(data));
	close(fd);
}

static unsigned char* pattern(size_t n, unsigned seed)
{
	unsigned char* p = malloc(n ? n : 1);
	for (size_t i = 0; i < n; i++)
		p[i] = (unsigned char) (i * 7 + i / 251 + seed);
	return p;
}

static unsigned char* slurp(const char* path, size_t* size)
{
	struct stat st;
	int fd = open(path, O_RDONLY);
	if (fd < 0)
		return NULL;
	fstat(fd, &st);
	unsigned char* p = malloc(st.st_size ? st.st_size : 1);
	size_t done = 0;
	while (done < (size_t) st.st_size)
	{
		ssize_t r = read(fd, p + done, st.st_size - done);
		if (r <= 0) break;
		done += r;
	}
	close(fd);
	*size = done;
	return p;
}

static int exists(const char* path)
{
	struct stat st;
	return lstat(path, &st) == 0;
}

static int dir_has(const char* name)
{
	DIR* d = opendir(g_dir);
	struct dirent* e;
	int found = 0;
	while (d && (e = readdir(d)))
		if (!strcmp(e->d_name, name)) found = 1;
	if (d) closedir(d);
	return found;
}

// whether `names` (listxattr) has `name`, and how often
static int list_count(const char* path, const char* name)
{
	char buf[4096];
	ssize_t n = listxattr(path, buf, sizeof(buf), 0);
	int count = 0;
	for (ssize_t i = 0; i < n; i += strlen(buf + i) + 1)
		if (!strcmp(buf + i, name)) count++;
	return count;
}

static int list_has_dot_underscore(const char* path)
{
	char buf[4096];
	ssize_t n = listxattr(path, buf, sizeof(buf), 0);
	for (ssize_t i = 0; i < n; i += strlen(buf + i) + 1)
		if (buf[i] == '.' && buf[i + 1] == '_') return 1;
	return 0;
}

// whether a "._" file is where Darling keeps what the file system does not
#define SEEN_SIDECAR(name) (dir_has(name) == !g_native)

// whether the file system of the test directory takes attributes itself (then a small one makes no "._" file)
static int has_native_attributes(void)
{
	int native;

	make_file("probe", "");
	CHECK(setxattr(P("probe"), "com.example.probe", "v", 1, 0, 0) == 0);
	native = !dir_has("._probe");
	unlink(P("probe"));
	return native;
}

/*
 * A reader of AppleDouble files, written from the Developer's Note and RFC 1740 (the header and the entries), and
 * the layout of the extended attributes in the Finder Info entry as macOS writes it (the files of a FAT volume).
 */
static unsigned be16(const unsigned char* p) { return (p[0] << 8) | p[1]; }
static unsigned be32(const unsigned char* p) { return ((unsigned) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }

struct ad
{
	const unsigned char* img;
	size_t size;
	int valid;
	const unsigned char* finfo;
	const unsigned char* rsrc;
	size_t rsrc_len;
	unsigned nattrs;
};

static void ad_parse(struct ad* ad, const unsigned char* img, size_t size)
{
	memset(ad, 0, sizeof(*ad));
	ad->img = img;
	ad->size = size;
	if (!img || size < 120 || be32(img) != 0x00051607 || be32(img + 4) != 0x00020000)
		return;
	// Darling's sidecar beside native attributes names itself in the filler
	if ((memcmp(img + 8, "Mac OS X        ", 16) && memcmp(img + 8, "Darling overflow", 16)) || be16(img + 24) != 2)
		return;
	// entry 0: Finder Info, at 50, then entry 1: the resource fork, last, right after it
	if (be32(img + 26) != 9 || be32(img + 30) != 50 || be32(img + 38) != 2)
		return;
	unsigned flen = be32(img + 34), roff = be32(img + 42), rlen = be32(img + 46);
	if (50 + flen != roff || roff + (size_t) rlen != size || flen < 70)
		return;
	if (be32(img + 84) != 0x41545452) // 'ATTR'
		return;
	if (be32(img + 92) != roff) // the attribute area ends where the resource fork starts
		return;
	unsigned data_start = be32(img + 96), data_len = be32(img + 100);
	ad->nattrs = be16(img + 118);
	if (data_start < 120 || data_start + data_len > roff)
		return;
	ad->finfo = img + 50;
	ad->rsrc = img + roff;
	ad->rsrc_len = rlen;
	ad->valid = 1;
}

// the value of an attribute in the table of the sidecar, NULL if there is none
static const unsigned char* ad_attr(const struct ad* ad, const char* name, size_t* len)
{
	unsigned cursor = 120;
	for (unsigned i = 0; i < ad->nattrs; i++)
	{
		unsigned off = be32(ad->img + cursor), l = be32(ad->img + cursor + 4), namelen = ad->img[cursor + 10];
		const char* n = (const char*) ad->img + cursor + 11;
		cursor += (11 + namelen + 3) & ~3u;
		if (namelen == strlen(name) + 1 && !memcmp(n, name, namelen))
		{
			*len = l;
			return ad->img + off;
		}
	}
	return NULL;
}

// the sidecar of "name" in the directory, parsed; the memory is the caller's to free through *mem
static int sidecar(const char* name, struct ad* ad, unsigned char** mem)
{
	char path[256];
	size_t size = 0;
	snprintf(path, sizeof(path), "%s/._%s", g_dir, name);
	*mem = slurp(path, &size);
	ad_parse(ad, *mem, size);
	return ad->valid;
}

static int sidecar_has_attr(const char* name, const char* attr)
{
	struct ad ad;
	unsigned char* mem;
	size_t len;
	int has = sidecar(name, &ad, &mem) && ad_attr(&ad, attr, &len) != NULL;
	free(mem);
	return has;
}

/*
 * getattrlist
 */
struct forks
{
	u_int32_t length;
	off_t total, rsrc, rsrc_alloc;
} __attribute__((packed));

static int fork_sizes(const char* path, int fd, struct forks* f)
{
	struct attrlist al;
	memset(&al, 0, sizeof(al));
	al.bitmapcount = ATTR_BIT_MAP_COUNT;
	al.fileattr = ATTR_FILE_TOTALSIZE | ATTR_FILE_RSRCLENGTH | ATTR_FILE_RSRCALLOCSIZE;
	return fd >= 0 ? fgetattrlist(fd, &al, f, sizeof(*f), 0) : getattrlist(path, &al, f, sizeof(*f), 0);
}

/*
 * The tests
 */
static void test_large_resource_fork(void)
{
	const char* f = P("a");
	unsigned char* fork = pattern(MB3, 1);
	unsigned char* back = malloc(MB3);
	unsigned char small[16];
	struct ad ad;
	unsigned char* mem;
	struct forks sizes;

	make_file("a", "data");

	// before the change this failed with E2BIG: the host takes no 3 MB attribute
	CHECK(setxattr(f, RF, fork, MB3, 0, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == (ssize_t) MB3);
	CHECK(getxattr(f, RF, back, MB3, 0, 0) == (ssize_t) MB3);
	CHECK(!memcmp(back, fork, MB3));

	// the position reads from there on; at or past the end it reads nothing; the buffer limits the read
	CHECK(getxattr(f, RF, small, 16, 1000, 0) == 16 && !memcmp(small, fork + 1000, 16));
	CHECK(getxattr(f, RF, small, 16, MB3, 0) == 0);
	CHECK(getxattr(f, RF, small, 16, MB3 + 5, 0) == 0);
	CHECK(getxattr(f, RF, small, 16, MB3 - 4, 0) == 4 && !memcmp(small, fork + MB3 - 4, 4));
	CHECK(getxattr(f, RF, small, 16, 0, 0) == 16 && !memcmp(small, fork, 16));
	// a size query is the whole fork, whatever the position
	CHECK(getxattr(f, RF, NULL, 0, 100, 0) == (ssize_t) MB3);

	// the same through a descriptor
	int fd = open(f, O_RDONLY);
	CHECK(fgetxattr(fd, RF, NULL, 0, 0, 0) == (ssize_t) MB3);
	CHECK(fgetxattr(fd, RF, small, 16, 2000, 0) == 16 && !memcmp(small, fork + 2000, 16));
	CHECK(fgetxattr(fd, RF, back, MB3, 0, 0) == (ssize_t) MB3 && !memcmp(back, fork, MB3));
	CHECK(flistxattr(fd, NULL, 0, 0) > 0);
	close(fd);

	// listed once, and the "._" file is not an attribute, but a file in the directory
	CHECK(list_count(f, RF) == 1);
	CHECK(!list_has_dot_underscore(f));
	CHECK(SEEN_SIDECAR("._a"));

	// the file is AppleDouble, with the fork in it
	if (!g_native)
	{
		CHECK(sidecar("a", &ad, &mem));
		CHECK(ad.valid && ad.rsrc_len == MB3 && !memcmp(ad.rsrc, fork, MB3));
		free(mem);
	}

	// the sizes of the forks
	CHECK(fork_sizes(f, -1, &sizes) == 0);
	CHECK(sizes.rsrc == (off_t) MB3);
	CHECK(sizes.rsrc_alloc >= (off_t) MB3 && sizes.rsrc_alloc < (off_t) MB3 + 65536);
	CHECK(sizes.total == 4 + (off_t) MB3);
	fd = open(f, O_RDONLY);
	CHECK(fork_sizes(NULL, fd, &sizes) == 0 && sizes.rsrc == (off_t) MB3);
	close(fd);

	// XATTR_CREATE and XATTR_REPLACE
	CHECK(setxattr(f, RF, "x", 1, 0, XATTR_CREATE) == -1 && errno == EEXIST);

	// a shorter value overwrites the start of the fork and leaves the fork as long as it was
	CHECK(setxattr(f, RF, "ABCDEFGH", 8, 0, XATTR_REPLACE) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == (ssize_t) MB3);
	CHECK(getxattr(f, RF, back, MB3, 0, 0) == (ssize_t) MB3);
	CHECK(!memcmp(back, "ABCDEFGH", 8) && !memcmp(back + 8, fork + 8, MB3 - 8));

	// a write at a position changes those bytes only; past the end it grows the fork, with zeroes in between
	CHECK(setxattr(f, RF, "wxyz", 4, 20, 0) == 0);
	CHECK(getxattr(f, RF, small, 8, 18, 0) == 8 && !memcmp(small, fork + 18, 2) && !memcmp(small + 2, "wxyz", 4) &&
			!memcmp(small + 6, fork + 24, 2));
	CHECK(setxattr(f, RF, "ZZ", 2, MB3 + 10, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == (ssize_t) MB3 + 12);
	CHECK(getxattr(f, RF, small, 16, MB3 - 2, 0) == 14);
	CHECK(!memcmp(small, fork + MB3 - 2, 2) && small[2] == 0 && small[9] == 0 && !memcmp(small + 12, "ZZ", 2));

	// removing it removes the file, nothing else is in it; a second removal has nothing to remove
	CHECK(removexattr(f, RF, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	CHECK(removexattr(f, RF, 0) == -1 && errno == ENOATTR);
	CHECK(!dir_has("._a"));
	CHECK(fork_sizes(f, -1, &sizes) == 0 && sizes.rsrc == 0 && sizes.rsrc_alloc == 0);

	// REPLACE needs the fork to be there, CREATE makes it, a write at a position makes it with zeroes before
	CHECK(setxattr(f, RF, fork, MB3, 0, XATTR_REPLACE) == -1 && errno == ENOATTR);
	CHECK(setxattr(f, RF, fork, MB3, 0, XATTR_CREATE) == 0);
	CHECK(removexattr(f, RF, 0) == 0);
	CHECK(setxattr(f, RF, "ABCD", 4, 70000, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == 70004);
	CHECK(getxattr(f, RF, small, 8, 69998, 0) == 6 && small[0] == 0 && small[1] == 0 && !memcmp(small + 2, "ABCD", 4));
	CHECK(removexattr(f, RF, 0) == 0);

	// an empty fork is not there
	CHECK(unlink(f) == 0);
	free(fork);
	free(back);
}

// A fork that is already in the "._" file is written where it is: appending to it
// leaves the file the same file (same inode) instead of writing a new one.
static void test_resource_fork_written_in_pieces(void)
{
	const char* f = P("d");
	unsigned char* fork = pattern(200000, 3);
	unsigned char* back = malloc(200000);
	struct stat before, after;

	make_file("d", "data");
	CHECK(setxattr(f, RF, fork, 100000, 0, 0) == 0);
	// held open, so that a file written in its place cannot get the same inode number
	int side = open(P("._d"), O_RDONLY);
	CHECK(g_native || (side >= 0 && fstat(side, &before) == 0));
	for (size_t pos = 100000; pos < 200000; pos += 10000)
		CHECK(setxattr(f, RF, fork + pos, 10000, pos, 0) == 0);
	CHECK(g_native || (stat(P("._d"), &after) == 0 && before.st_ino == after.st_ino));
	close(side);
	CHECK(getxattr(f, RF, back, 200000, 0, 0) == 200000 && !memcmp(back, fork, 200000));
	CHECK(removexattr(f, RF, 0) == 0);
	CHECK(unlink(f) == 0);
	free(fork);
	free(back);
}

// A live filename can end in the same suffix that Linux prints for an
// unlinked descriptor. A partial write must still preserve the rest of the
// fork, and removing it must not expose an older copy (macOS 27.3.1, APFS).
static void test_resource_fork_deleted_suffix(void)
{
	const char* original = P("ordinary");
	const char* path = P("live (deleted)");
	enum { size = 128 * 1024 };
	unsigned char* data = pattern(size, 7);
	unsigned char* back = malloc(size);

	CHECK(back != NULL);
	if (back != NULL)
	{
		make_file("ordinary", "");
		CHECK(setxattr(original, RF, data, size, 0, 0) == 0);
		CHECK(rename(original, path) == 0);
		CHECK(setxattr(path, RF, "Z", 1, 1, 0) == 0);
		data[1] = 'Z';
		CHECK(getxattr(path, RF, back, size, 0, 0) == size && !memcmp(data, back, size));
		CHECK(removexattr(path, RF, 0) == 0);
		CHECK(getxattr(path, RF, NULL, 0, 0, 0) == -1 && errno == ENOATTR);
		CHECK(setxattr(path, RF, data, size, 0, XATTR_CREATE) == 0);
		CHECK(unlink(path) == 0);
	}
	free(back);
	free(data);
}

// At most one byte is outstanding in each direction. Do not wait forever
// if a writer gets stuck, or deliver SIGPIPE if the peer has already exited.
static int writer_receive(int fd, char* op)
{
	struct pollfd p = { fd, POLLIN, 0 };
	if (poll(&p, 1, 10000) <= 0)
		return -1;
	return (int) recv(fd, op, 1, MSG_DONTWAIT);
}

static int writer_finished(pid_t child)
{
	int status;

	for (int i = 0; i < 500; i++)
	{
		pid_t p = waitpid(child, &status, WNOHANG);
		if (p == child)
			return WIFEXITED(status) && WEXITSTATUS(status) == 0;
		if (p < 0 && errno != EINTR)
			return 0;
		usleep(10000);
	}
	kill(child, SIGKILL);
	for (int i = 0; i < 100 && waitpid(child, &status, WNOHANG) == 0; i++)
		usleep(10000);
	return 0;
}

// Two processes write different bytes of a small resource fork. Whatever
// their order, both edits must survive (macOS 27.3.1, APFS and HFS+).
static void test_resource_fork_concurrent_writes(void)
{
	const char* path = P("writers");
	int fd = open(path, O_CREAT | O_RDWR, 0600);
	int channel[2];
	CHECK(fd >= 0);
	if (fd < 0) return;
	int rc = socketpair(AF_UNIX, SOCK_STREAM, 0, channel);
	CHECK(rc == 0);
	if (rc) { close(fd); unlink(path); return; }

	pid_t child = fork();
	if (child == 0)
	{
		close(channel[0]);
		int other = open(path, O_RDWR);
		char op;
		int n;
		if (other < 0) _exit(1);
		while ((n = writer_receive(channel[1], &op)) == 1)
		{
			// Use a separate open, the inherited descriptor and the path.
			if (op == 2)
				rc = setxattr(path, RF, "B", 1, 1, 0);
			else
				rc = fsetxattr(op == 0 ? other : fd, RF, "B", 1, 1, 0);
			if (rc || send(channel[1], &op, 1, MSG_DONTWAIT | MSG_NOSIGNAL) != 1)
				_exit(1);
		}
		_exit(n != 0);
	}
	close(channel[1]);
	CHECK(child > 0);
	enum { rounds = 300 };
	int i;
	for (i = 0; child > 0 && i < rounds; i++)
	{
		char op = i % 3, reply, buf[2];
		CHECK(fsetxattr(fd, RF, "00", 2, 0, 0) == 0);
		if (send(channel[0], &op, 1, MSG_DONTWAIT | MSG_NOSIGNAL) != 1) break;
		CHECK(fsetxattr(fd, RF, "A", 1, 0, 0) == 0);
		if (writer_receive(channel[0], &reply) != 1 || reply != op) break;
		CHECK(fgetxattr(fd, RF, buf, sizeof(buf), 0, 0) == 2 && !memcmp(buf, "AB", 2));
	}
	CHECK(i == rounds);
	close(channel[0]);
	if (child > 0)
		CHECK(writer_finished(child));
	close(fd);
	CHECK(unlink(path) == 0);
}

// A descriptor stays usable when the name it was opened by is removed and
// the file keeps another one.
static void test_resource_fork_other_link(void)
{
	const char* first = P("first-link");
	const char* second = P("second-link");
	char buf[4];

	make_file("first-link", "");
	int fd = open(first, O_RDWR);
	CHECK(fd >= 0);
	CHECK(link(first, second) == 0);
	CHECK(unlink(first) == 0);
	CHECK(fgetxattr(fd, RF, NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	CHECK(fsetxattr(fd, RF, "abc", 3, 0, 0) == 0);
	CHECK(fsetxattr(fd, RF, "Z", 1, 1, 0) == 0);
	CHECK(fgetxattr(fd, RF, buf, sizeof(buf), 0, 0) == 3 && !memcmp(buf, "aZc", 3));
	CHECK(fremovexattr(fd, RF, 0) == 0);
	close(fd);
	CHECK(unlink(second) == 0);
}

static void count_signal(int sig)
{
}

// Writing the fork does not fail with EINTR, also while another process writes it
// and a timer interrupts this one.
static void test_resource_fork_writes_with_signals(void)
{
	const char* path = P("signalled");

	make_file("signalled", "");
	CHECK(setxattr(path, RF, "0000", 4, 0, 0) == 0);
	pid_t child = fork();
	if (child == 0)
	{
		// ends by itself if the parent is gone
		for (pid_t parent = getppid(); getppid() == parent; )
			setxattr(path, RF, "c", 1, 1, 0);
		_exit(0);
	}
	CHECK(child > 0);

	struct sigaction action = { 0 }, old;
	action.sa_handler = count_signal;
	action.sa_flags = SA_RESTART;
	CHECK(sigaction(SIGALRM, &action, &old) == 0);
	struct itimerval timer = { { 0, 500 }, { 0, 500 } };
	CHECK(setitimer(ITIMER_REAL, &timer, NULL) == 0);
	int failed = 0;
	for (int i = 0; i < 2000; i++)
		failed += setxattr(path, RF, "p", 1, 2, 0) != 0;
	memset(&timer, 0, sizeof(timer));
	CHECK(setitimer(ITIMER_REAL, &timer, NULL) == 0);
	CHECK(sigaction(SIGALRM, &old, NULL) == 0);
	CHECK(failed == 0);

	if (child > 0)
	{
		kill(child, SIGKILL);
		while (waitpid(child, NULL, 0) < 0 && errno == EINTR)
			;
	}
	CHECK(unlink(path) == 0);
}

// QUIRK: an empty write at a position past the end of the fork succeeds and leaves the fork as it is (macOS
// 26.7.3 and 10.14.4, APFS). The fork and the other attribute are large, so that both are in the "._" file.
static void test_resource_fork_empty_write(void)
{
	const char* f = P("e");
	unsigned char* fork = pattern(100000, 5);
	unsigned char* other = pattern(90000, 7);
	unsigned char* back = malloc(100000);

	make_file("e", "data");
	CHECK(setxattr(f, RF, fork, 100000, 0, 0) == 0);
	CHECK(setxattr(f, "com.example.other", other, 90000, 0, 0) == 0);
	CHECK(setxattr(f, RF, "", 0, 200000, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == 100000);
	CHECK(getxattr(f, RF, back, 100000, 0, 0) == 100000 && !memcmp(back, fork, 100000));
	CHECK(getxattr(f, "com.example.other", back, 100000, 0, 0) == 90000 && !memcmp(back, other, 90000));
	CHECK(removexattr(f, RF, 0) == 0);
	CHECK(removexattr(f, "com.example.other", 0) == 0);

	// the same for a fork small enough for the host, and for a file without one
	CHECK(setxattr(f, RF, "0123456789", 10, 0, 0) == 0);
	CHECK(setxattr(f, RF, "", 0, 100, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == 10);
	CHECK(removexattr(f, RF, 0) == 0);
	CHECK(setxattr(f, RF, "", 0, 100, 0) == 0);
	CHECK(getxattr(f, RF, NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	CHECK(unlink(f) == 0);
	free(fork);
	free(other);
	free(back);
}

static void test_large_named_attribute(void)
{
	const char* f = P("b");
	unsigned char* v1 = pattern(100000, 3);
	unsigned char* v2 = pattern(150000, 9);
	unsigned char* back = malloc(150000);
	struct ad ad;
	unsigned char* mem;
	size_t len;

	make_file("b", "data");

	// above the limit of 64 KB of the host
	CHECK(setxattr(f, "com.example.big", v1, 100000, 0, 0) == 0);
	CHECK(getxattr(f, "com.example.big", NULL, 0, 0, 0) == 100000);
	CHECK(getxattr(f, "com.example.big", back, 100000, 0, 0) == 100000 && !memcmp(back, v1, 100000));
	CHECK(getxattr(f, "com.example.big", back, 99999, 0, 0) == -1 && errno == ERANGE);
	CHECK(list_count(f, "com.example.big") == 1);
	if (!g_native)
	{
		CHECK(sidecar("b", &ad, &mem) && ad_attr(&ad, "com.example.big", &len) && len == 100000 &&
				!memcmp(ad_attr(&ad, "com.example.big", &len), v1, 100000));
		free(mem);
	}

	// a position is for the resource fork only
	CHECK(getxattr(f, "com.example.big", back, 16, 5, 0) == -1 && errno == EINVAL);
	CHECK(setxattr(f, "com.example.big", v1, 100, 5, 0) == -1 && errno == EINVAL);
	CHECK(setxattr(f, "com.example.small", "v", 1, 5, 0) == -1 && errno == EINVAL);

	// CREATE and REPLACE
	CHECK(setxattr(f, "com.example.big", v2, 150000, 0, XATTR_CREATE) == -1 && errno == EEXIST);
	CHECK(setxattr(f, "com.example.other", v2, 150000, 0, XATTR_REPLACE) == -1 && errno == ENOATTR);
	CHECK(setxattr(f, "com.example.big", v2, 150000, 0, XATTR_REPLACE) == 0);
	CHECK(getxattr(f, "com.example.big", back, 150000, 0, 0) == 150000 && !memcmp(back, v2, 150000));
	CHECK(setxattr(f, "com.example.other", v1, 100000, 0, XATTR_CREATE) == 0);
	CHECK(list_count(f, "com.example.big") == 1 && list_count(f, "com.example.other") == 1);

	// through a descriptor
	int fd = open(f, O_RDONLY);
	CHECK(fgetxattr(fd, "com.example.other", back, 100000, 0, 0) == 100000 && !memcmp(back, v1, 100000));
	CHECK(list_count(f, "com.example.other") == 1);
	CHECK(fsetxattr(fd, "com.example.fd", v1, 90000, 0, 0) == 0);
	CHECK(fgetxattr(fd, "com.example.fd", NULL, 0, 0, 0) == 90000);
	CHECK(fremovexattr(fd, "com.example.fd", 0) == 0);
	CHECK(fgetxattr(fd, "com.example.fd", NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	close(fd);

	// removing them all removes the file
	CHECK(removexattr(f, "com.example.big", 0) == 0);
	CHECK(SEEN_SIDECAR("._b"));
	CHECK(removexattr(f, "com.example.big", 0) == -1 && errno == ENOATTR);
	CHECK(removexattr(f, "com.example.other", 0) == 0);
	CHECK(!dir_has("._b"));
	CHECK(listxattr(f, NULL, 0, 0) == 0);

	unlink(f);
	free(v1);
	free(v2);
	free(back);
}

static void test_native_attributes_stay_native(void)
{
	const char* f = P("c");
	unsigned char* big = pattern(100000, 5);
	unsigned char back[100000];

	make_file("c", "data");

	// a small attribute is set on the host: no sidecar for it. If the file system takes none, there is no
	// native store to test (everything is in the sidecar then)
	CHECK(setxattr(f, "com.example.small", "v", 1, 0, 0) == 0);
	if (!g_native)
	{
		printf("SKIP native attribute checks: the file system keeps no user attributes\n");
		unlink(f);
		free(big);
		return;
	}

	// a big one next to it goes to the sidecar, the small one stays where it is
	CHECK(setxattr(f, "com.example.big", big, 100000, 0, 0) == 0);
	CHECK(!dir_has("._c"));
	CHECK(list_count(f, "com.example.small") == 1 && list_count(f, "com.example.big") == 1);
	CHECK(getxattr(f, "com.example.small", back, 100, 0, 0) == 1 && back[0] == 'v');

	// setting a name small that the sidecar has moves it out of the sidecar (it is not in both)
	CHECK(setxattr(f, "com.example.big", "tiny", 4, 0, 0) == 0);
	CHECK(!dir_has("._c"));
	CHECK(getxattr(f, "com.example.big", back, 100, 0, 0) == 4 && !memcmp(back, "tiny", 4));
	CHECK(list_count(f, "com.example.big") == 1);

	// and a big value for a name that is native moves it into the sidecar, and the native copy is gone
	CHECK(setxattr(f, "com.example.big", big, 100000, 0, 0) == 0);
	CHECK(list_count(f, "com.example.big") == 1);
	CHECK(getxattr(f, "com.example.big", back, 100000, 0, 0) == 100000 && !memcmp(back, big, 100000));
	// XATTR_CREATE sees the sidecar's attribute, XATTR_REPLACE by a small value replaces it
	CHECK(setxattr(f, "com.example.big", "x", 1, 0, XATTR_CREATE) == -1 && errno == EEXIST);
	CHECK(setxattr(f, "com.example.big", "yy", 2, 0, XATTR_REPLACE) == 0);
	CHECK(!dir_has("._c"));
	CHECK(getxattr(f, "com.example.big", back, 100, 0, 0) == 2 && !memcmp(back, "yy", 2));

	// removing a native attribute leaves the sidecar's alone, and the other way round
	CHECK(setxattr(f, "com.example.big2", big, 100000, 0, 0) == 0);
	CHECK(removexattr(f, "com.example.small", 0) == 0);
	CHECK(getxattr(f, "com.example.big2", NULL, 0, 0, 0) == 100000);
	CHECK(removexattr(f, "com.example.big2", 0) == 0);
	CHECK(getxattr(f, "com.example.big", NULL, 0, 0, 0) == 2);
	CHECK(!dir_has("._c"));

	unlink(f);
	free(big);
}

static void test_sidecar_follows_its_file(void)
{
	unsigned char* big = pattern(100000, 7);
	unsigned char back[100000];

	make_file("r1", "1");
	make_file("r2", "2");
	make_file("r3", "3");
	CHECK(setxattr(P("r1"), "com.example.big", big, 100000, 0, 0) == 0);
	CHECK(setxattr(P("r3"), "com.example.third", big, 90000, 0, 0) == 0);

	// rename takes the sidecar along
	CHECK(rename(P("r1"), P("moved")) == 0);
	CHECK(!dir_has("._r1") && SEEN_SIDECAR("._moved"));
	CHECK(getxattr(P("moved"), "com.example.big", back, 100000, 0, 0) == 100000 && !memcmp(back, big, 100000));
	CHECK(getxattr(P("r1"), "com.example.big", back, 100000, 0, 0) == -1 && errno == ENOENT);

	// over a file that has a sidecar: it is replaced
	CHECK(rename(P("moved"), P("r3")) == 0);
	CHECK(!dir_has("._moved") && SEEN_SIDECAR("._r3"));
	CHECK(getxattr(P("r3"), "com.example.big", NULL, 0, 0, 0) == 100000);
	CHECK(getxattr(P("r3"), "com.example.third", NULL, 0, 0, 0) == -1 && errno == ENOATTR);

	// a file that has none, over a file that has one: the sidecar of the replaced file is gone
	CHECK(rename(P("r2"), P("r3")) == 0);
	CHECK(!dir_has("._r3"));
	CHECK(listxattr(P("r3"), NULL, 0, 0) == 0);

	// unlink takes it too
	CHECK(setxattr(P("r3"), "com.example.big", big, 100000, 0, 0) == 0);
	CHECK(SEEN_SIDECAR("._r3"));
	CHECK(unlink(P("r3")) == 0);
	CHECK(!dir_has("._r3"));

	// a file that is not AppleDouble is not a sidecar: it is not touched by the file's unlink and rename, and
	// where it is the only place for an attribute that does not fit, the file cannot use it
	make_file("n1", "n");
	make_file("._n1", "this is not an AppleDouble file");
	CHECK(getxattr(P("n1"), "com.example.big", NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	if (g_native)
		CHECK(setxattr(P("n1"), "com.example.big", big, 100000, 0, 0) == 0);
	else
		CHECK(setxattr(P("n1"), "com.example.big", big, 100000, 0, 0) == -1 && errno == E2BIG);
	CHECK(rename(P("n1"), P("n2")) == 0);
	CHECK(dir_has("._n1") && !dir_has("._n2"));
	CHECK(unlink(P("n2")) == 0);
	CHECK(dir_has("._n1"));
	unlink(P("._n1"));

	// a "._" file has no sidecar of its own
	make_file("._plain", "x");
	CHECK(setxattr(P("._plain"), "com.example.big", big, 100000, 0, 0) == -1 && errno == E2BIG);
	unlink(P("._plain"));

	// directories
	CHECK(mkdir(P("d"), 0755) == 0);
	CHECK(setxattr(P("d"), RF, "x", 1, 0, 0) == -1 && errno == EPERM);
	CHECK(setxattr(P("d"), "com.example.big", big, 100000, 0, 0) == 0);
	CHECK(SEEN_SIDECAR("._d") && getxattr(P("d"), "com.example.big", NULL, 0, 0, 0) == 100000);
	CHECK(rename(P("d"), P("d2")) == 0 && SEEN_SIDECAR("._d2") && !dir_has("._d"));
	CHECK(rmdir(P("d2")) == 0);
	CHECK(!dir_has("._d2"));

	free(big);
}

static const unsigned char kFixtureHead[] = {
	0x00, 0x05, 0x16, 0x07, 0x00, 0x02, 0x00, 0x00, 0x4d, 0x61, 0x63, 0x20,
	0x4f, 0x53, 0x20, 0x58, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
	0x00, 0x02, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x32, 0x00, 0x00,
	0x0e, 0xb0, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0e, 0xe2, 0x00, 0x00,
	0x01, 0x2c, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
	0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35,
	0x36, 0x37, 0x38, 0x39, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x00, 0x00,
	0x41, 0x54, 0x54, 0x52, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0e, 0xe2,
	0x00, 0x00, 0x00, 0xb0, 0x00, 0x00, 0x00, 0x69, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02,
	0x00, 0x00, 0x00, 0xb0, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x0a, 0x75,
	0x73, 0x65, 0x72, 0x2e, 0x6e, 0x6f, 0x74, 0x65, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0xb5, 0x00, 0x00, 0x00, 0x64, 0x00, 0x00, 0x13, 0x63,
	0x6f, 0x6d, 0x2e, 0x65, 0x78, 0x61, 0x6d, 0x70, 0x6c, 0x65, 0x2e, 0x6c,
	0x6f, 0x6e, 0x67, 0x65, 0x72, 0x00, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c,
	0x6f, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
	0x71, 0x71, 0x71, 0x71, 0x71, 0x00,
};

// A "._" file that macOS 26.7.3 wrote on a FAT volume (4110 bytes: this head, then zeroes up to 3810, then the
// resource fork 0, 1, 2, ... 255, 0, ... 43)
static void test_file_written_by_macos(void)
{
	size_t size = 4110;
	unsigned char* ad = calloc(1, size);
	unsigned char fork[300], back[400];
	char names[400];

	memcpy(ad, kFixtureHead, sizeof(kFixtureHead));
	for (int i = 0; i < 300; i++)
		fork[i] = (unsigned char) i;
	memcpy(ad + 3810, fork, 300);

	make_file("fx", "x");
	int fd = open(P("._fx"), O_CREAT | O_TRUNC | O_WRONLY, 0644);
	write(fd, ad, size);
	close(fd);

	CHECK(getxattr(P("fx"), FI, back, 400, 0, 0) == 32 && !memcmp(back, "0123456789abcdef0123456789abcdef", 32));
	CHECK(getxattr(P("fx"), "user.note", back, 400, 0, 0) == 5 && !memcmp(back, "hello", 5));
	CHECK(getxattr(P("fx"), "com.example.longer", back, 400, 0, 0) == 100);
	CHECK(back[0] == 'q' && back[99] == 'q');
	CHECK(getxattr(P("fx"), RF, back, 400, 0, 0) == 300 && !memcmp(back, fork, 300));
	CHECK(getxattr(P("fx"), RF, NULL, 0, 0, 0) == 300);
	CHECK(getxattr(P("fx"), RF, back, 10, 295, 0) == 5 && !memcmp(back, fork + 295, 5));
	ssize_t n = listxattr(P("fx"), names, sizeof(names), 0);
	CHECK(n == (ssize_t) (strlen(FI) + strlen(RF) + strlen("user.note") + strlen("com.example.longer") + 4));
	CHECK(list_count(P("fx"), FI) == 1 && list_count(P("fx"), RF) == 1 && list_count(P("fx"), "user.note") == 1 &&
			list_count(P("fx"), "com.example.longer") == 1);

	// and Darling can write to such a file: what is in it stays in it
	unsigned char* big = pattern(100000, 11);
	CHECK(setxattr(P("fx"), "com.example.added", big, 100000, 0, 0) == 0);
	CHECK(getxattr(P("fx"), FI, back, 400, 0, 0) == 32 && !memcmp(back, "0123456789abcdef0123456789abcdef", 32));
	CHECK(getxattr(P("fx"), "user.note", back, 400, 0, 0) == 5);
	CHECK(getxattr(P("fx"), RF, back, 400, 0, 0) == 300 && !memcmp(back, fork, 300));
	CHECK(getxattr(P("fx"), "com.example.added", NULL, 0, 0, 0) == 100000);
	CHECK(g_native || (sidecar_has_attr("fx", "com.example.added") && sidecar_has_attr("fx", "user.note")));
	CHECK(removexattr(P("fx"), FI, 0) == 0);
	CHECK(getxattr(P("fx"), FI, NULL, 0, 0, 0) == -1 && errno == ENOATTR);
	CHECK(removexattr(P("fx"), RF, 0) == 0 && removexattr(P("fx"), "user.note", 0) == 0 &&
			removexattr(P("fx"), "com.example.longer", 0) == 0 && removexattr(P("fx"), "com.example.added", 0) == 0);
	// beside native attributes the file of someone else stays as it was, and what was removed does not come back
	CHECK(dir_has("._fx") == g_native);
	CHECK(listxattr(P("fx"), NULL, 0, 0) == 0);
	if (g_native)
	{
		size_t now_size = 0;
		unsigned char* now = slurp(P("._fx"), &now_size);
		CHECK(now != NULL && now_size == size && !memcmp(now, ad, size));
		free(now);
		CHECK(unlink(P("._fx")) == 0);
	}
	unlink(P("fx"));
	free(big);
	free(ad);
}

// Where the file system has native attributes, a "._" file written by someone else (here the one of macOS, as an
// archive made with COPYFILE_PACK is) is read, but loses nothing: removing its attributes is EPERM, and unlink and
// a rename onto the name of its file leave it as it is.
static void test_foreign_file_keeps_its_contents(void)
{
	size_t size = 4110;
	unsigned char* ad = calloc(1, size);
	unsigned char* big = pattern(100000, 13);
	unsigned char back[400];
	unsigned char* now;
	size_t now_size = 0;

	if (!g_native)
	{
		printf("SKIP foreign \"._\" file checks: the file system keeps no user attributes\n");
		free(big);
		free(ad);
		return;
	}

	memcpy(ad, kFixtureHead, sizeof(kFixtureHead));
	for (int i = 0; i < 300; i++)
		ad[3810 + i] = (unsigned char) i;
	make_file("u", "x");
	int fd = open(P("._u"), O_CREAT | O_TRUNC | O_WRONLY, 0644);
	write(fd, ad, size);
	close(fd);

	CHECK(getxattr(P("u"), "user.note", back, 400, 0, 0) == 5);
	CHECK(removexattr(P("u"), "user.note", 0) == -1 && errno == EPERM);
	CHECK(removexattr(P("u"), RF, 0) == -1 && errno == EPERM);
	CHECK(setxattr(P("u"), "user.note", "native", 6, 0, 0) == 0);
	CHECK(getxattr(P("u"), "user.note", back, 400, 0, 0) == 6);
	CHECK(removexattr(P("u"), "user.note", 0) == 0);
	CHECK(getxattr(P("u"), "user.note", back, 400, 0, 0) == 5);

	// its file takes it along when it is renamed
	CHECK(rename(P("u"), P("u2")) == 0);
	CHECK(!dir_has("._u") && dir_has("._u2"));
	CHECK(getxattr(P("u2"), RF, NULL, 0, 0, 0) == 300);

	// a file renamed onto the name, with a sidecar or without, does not replace it, and unlink leaves it
	make_file("v", "v");
	CHECK(setxattr(P("v"), "com.example.big", big, 100000, 0, 0) == 0);
	CHECK(rename(P("v"), P("u2")) == 0);
	make_file("w", "w");
	CHECK(rename(P("w"), P("u2")) == 0);
	CHECK(unlink(P("u2")) == 0);
	now = slurp(P("._u2"), &now_size);
	CHECK(now != NULL && now_size == size && !memcmp(now, ad, size));
	free(now);

	unlink(P("._u2"));
	unlink(P("._v"));
	free(big);
	free(ad);
}

// The classic Resource Manager reads a resource out of a resource fork that is larger than the host takes in an attribute.
static void put32(unsigned char* p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void put16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }

// A resource fork with three resources: 'TEST' 128 (100 bytes), 'BIGR' 129 (300000 bytes), 'TEST' 130 (7 bytes)
static unsigned char* make_fork(size_t* size)
{
	size_t sizes[3] = { 100, 300000, 7 };
	const char* types[3] = { "TEST", "BIGR", "TEST" };
	int ids[3] = { 128, 129, 130 };
	size_t data = 256, p = data, offsets[3];
	unsigned char* fork = calloc(1, 256 + 4 * 3 + 100 + 300000 + 7 + 512);

	for (int i = 0; i < 3; i++)
	{
		offsets[i] = p - data;
		put32(fork + p, (unsigned) sizes[i]);
		for (size_t j = 0; j < sizes[i]; j++)
			fork[p + 4 + j] = (unsigned char) (j * 3 + ids[i]);
		p += 4 + sizes[i];
	}

	// the map: 'BIGR' first, then 'TEST' with its two resources
	size_t map = p, typeList = 28, refList = typeList + 2 + 8 * 2, nameList = refList + 12 * 3;
	put32(fork, data);
	put32(fork + 4, map);
	put32(fork + 8, p - data);
	put32(fork + 12, nameList);
	put32(fork + map, data);
	put32(fork + map + 4, map);
	put32(fork + map + 8, p - data);
	put32(fork + map + 12, nameList);
	put16(fork + map + 24, typeList);
	put16(fork + map + 26, nameList);
	put16(fork + map + typeList, 1);
	memcpy(fork + map + typeList + 2, "BIGR", 4);
	put16(fork + map + typeList + 6, 0);
	put16(fork + map + typeList + 8, refList - typeList);
	memcpy(fork + map + typeList + 10, "TEST", 4);
	put16(fork + map + typeList + 14, 1);
	put16(fork + map + typeList + 16, refList - typeList + 12);
	// reference list: BIGR 129, TEST 128, TEST 130
	int order[3] = { 1, 0, 2 };
	for (int i = 0; i < 3; i++)
	{
		unsigned char* r = fork + map + refList + 12 * i;
		int k = order[i];
		put16(r, ids[k]);
		put16(r + 2, 0xffff);
		r[4] = 0;
		r[5] = (unsigned char) (offsets[k] >> 16);
		r[6] = (unsigned char) (offsets[k] >> 8);
		r[7] = (unsigned char) offsets[k];
	}
	*size = map + nameList;
	return fork;
}

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static void test_resource_manager(void)
{
	size_t size;
	unsigned char* fork = make_fork(&size);
	FSRef ref;
	char path[256];

	snprintf(path, sizeof(path), "%s", P("res"));
	make_file("res", "");
	// before the change the file had no resource fork the Resource Manager could read: the host takes no
	// attribute of this size
	CHECK(setxattr(path, RF, fork, size, 0, 0) == 0);
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);

	ResFileRefNum refNum = FSOpenResFile(&ref, fsRdPerm);
	CHECK(refNum != kResFileNotOpened);
	if (refNum != kResFileNotOpened)
	{
		Handle big = Get1Resource('BIGR', 129);
		CHECK(big != NULL && ResError() == noErr);
		if (big)
		{
			CHECK(GetHandleSize(big) == 300000);
			unsigned char* d = (unsigned char*) *big;
			CHECK(d[0] == (unsigned char) 129 && d[1000] == (unsigned char) (1000 * 3 + 129) && d[299999] == (unsigned char) (299999 * 3 + 129));
		}
		Handle t = Get1Resource('TEST', 130);
		CHECK(t != NULL && GetHandleSize(t) == 7);
		CHECK(Count1Resources('TEST') == 2);
		CloseResFile(refNum);
	}

	// by the name of the file, as a classic application does
	FSRef parent;
	CHECK(FSPathMakeRef((const UInt8*) g_dir, &parent, NULL) == noErr);
	UniChar name[3] = { 'r', 'e', 's' };
	FSRef again;
	CHECK(FSMakeFSRefUnicode(&parent, 3, name, kTextEncodingUnknown, &again) == noErr);
	refNum = FSOpenResFile(&again, fsRdPerm);
	CHECK(refNum != kResFileNotOpened);
	if (refNum != kResFileNotOpened)
	{
		Handle t = Get1Resource('TEST', 128);
		CHECK(t != NULL && GetHandleSize(t) == 100);
		CloseResFile(refNum);
	}

	// a resource file is also a file whose fork is read by getxattr
	CHECK(getxattr(path, RF, NULL, 0, 0, 0) == (ssize_t) size);
	unlink(path);
	free(fork);
}

int main(int argc, char** argv)
{
	snprintf(g_dir, sizeof(g_dir), "%s/xattr-appledouble.XXXXXX", argc > 1 ? argv[1] : "/tmp");
	if (!mkdtemp(g_dir))
	{
		printf("FAIL mkdtemp\n");
		return 1;
	}

	g_native = has_native_attributes();

	test_large_resource_fork();
	test_resource_fork_written_in_pieces();
	test_resource_fork_deleted_suffix();
	test_resource_fork_concurrent_writes();
	test_resource_fork_other_link();
	test_resource_fork_writes_with_signals();
	test_resource_fork_empty_write();
	test_large_named_attribute();
	test_native_attributes_stay_native();
	test_sidecar_follows_its_file();
	test_file_written_by_macos();
	test_foreign_file_keeps_its_contents();
	test_resource_manager();

	// whatever is left
	DIR* d = opendir(g_dir);
	struct dirent* e;
	while (d && (e = readdir(d)))
		if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
			unlink(P(e->d_name));
	if (d) closedir(d);
	rmdir(g_dir);

	if (g_failures)
	{
		printf("%d checks failed\n", g_failures);
		return 1;
	}
	printf("xattr_appledouble: all checks passed\n");
	return 0;
}
