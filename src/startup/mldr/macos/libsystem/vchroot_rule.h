/* SPDX-License-Identifier: GPL-3.0-only */
/* The vchroot path rule, one copy for the arm64 libSystem and the engines (guest_sys.c). Included, not compiled: all static,
 * all state in .bss. Before including it, define v_err, v_open_raw, v_close_raw, v_fcntl_raw, v_readlink_raw, v_lstat_raw. */
#ifndef MACMLDR_VCHROOT_RULE_H
#define MACMLDR_VCHROOT_RULE_H
#include "libsystem_vchroot.h"

#define V_ENOENT 2
#define V_EBADF 9
#define V_EACCES 13
#define V_EBUSY 16
#define V_ENOTDIR 20
#define V_EINVAL 22
#define V_ELOOP 62
#define V_ENAMETOOLONG 63
#define V_AT_FDCWD (-2)
#define V_O_RDONLY 0
#define V_O_NOFOLLOW 0x0100
#define V_O_CREAT 0x0200
#define V_O_EXCL 0x0800
#define V_F_GETPATH 50
#define V_S_IFMT 0170000
#define V_S_IFDIR 0040000

static unsigned long v_slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }

static char g_root[VCHROOT_MAX]; static unsigned long g_root_len; static int g_active;
static int v_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int v_starts(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void v_copy(char *d, const char *s, unsigned long n) { for (unsigned long i = 0; i < n; i++) d[i] = s[i]; }

static int set_root(const char *val)
{
	if (!val || val[0] != '/') return -1;
	unsigned long n = v_slen(val);
	while (n > 1 && val[n - 1] == '/') n--;
	if (n <= 1 || n >= VCHROOT_MAX) return -1;
	for (unsigned long i = 0; i < n; i++) {
		if (val[i] != '/') continue;
		if (i + 1 < n && val[i + 1] == '/') return -1;
		if (i + 1 < n && val[i + 1] == '.' && (i + 2 == n || val[i + 2] == '/')) return -1;
		if (i + 2 < n && val[i + 1] == '.' && val[i + 2] == '.' && (i + 3 == n || val[i + 3] == '/')) return -1;
	}
	v_copy(g_root, val, n); g_root[n] = '\0'; g_root_len = n; g_active = 1;
	return 0;
}

static int v_unexpand(const char *host, char *out, unsigned long cap)
{
	if (!g_active || !host || !out || cap < 2 || !v_starts(host, g_root)) return -1;
	const char *rest = host + g_root_len;
	if (*rest == '\0') { out[0] = '/'; out[1] = '\0'; return 0; }
	if (*rest != '/') return -1;
	unsigned long n = v_slen(rest);
	if (n + 1 > cap) return -1;
	v_copy(out, rest, n + 1);
	return 0;
}

static int is_safe_dev(const char *g)
{
	return v_eq(g, "/dev/null") || v_eq(g, "/dev/zero") || v_eq(g, "/dev/urandom") ||
		v_eq(g, "/dev/random") || v_eq(g, "/dev/tty");
}

static int join_host(const char *g, char *out, unsigned long cap)
{
	unsigned long glen = v_slen(g);
	if (glen == 1 && g[0] == '/') {
		if (g_root_len + 1 > cap) return V_ENAMETOOLONG;
		v_copy(out, g_root, g_root_len + 1);
		return 0;
	}
	if (g_root_len + glen + 1 > cap) return V_ENAMETOOLONG;
	v_copy(out, g_root, g_root_len);
	v_copy(out + g_root_len, g, glen + 1);
	return 0;
}

static long probe_readlink(const char *host, char *buf, unsigned long cap)
{
	int saved = *v_err();
	long r = v_readlink_raw(host, buf, cap);
	int err = r < 0 ? *v_err() : 0;
	*v_err() = saved;
	return r < 0 ? -err : r;
}

static int probe_isdir(const char *host)
{
	struct { int dev; unsigned short mode; unsigned char pad[138]; } st;
	int saved = *v_err(), rc = v_lstat_raw(host, &st);
	int err = rc < 0 ? *v_err() : ((st.mode & V_S_IFMT) == V_S_IFDIR ? 0 : V_ENOTDIR);
	*v_err() = saved;
	return err;
}

static int base_dir_for(int dirfd, char *cur, unsigned long *cur_len)
{
	char host[VCHROOT_MAX];
	int saved = *v_err(), err = 0;
	if (dirfd == V_AT_FDCWD) {
		int fd = v_open_raw(".", V_O_RDONLY, 0);
		if (fd < 0) { err = *v_err(); *v_err() = saved; return err; }
		if (v_fcntl_raw(fd, V_F_GETPATH, (unsigned long)host) < 0) err = *v_err();
		(void)v_close_raw(fd);
	} else if (dirfd >= 0) {
		if (v_fcntl_raw(dirfd, V_F_GETPATH, (unsigned long)host) < 0) err = *v_err();
	} else {
		*v_err() = saved;
		return V_EBADF;
	}
	*v_err() = saved;
	if (err) return err;
	if (v_unexpand(host, cur, VCHROOT_MAX) != 0) return V_EACCES;
	if (dirfd >= 0 && (err = probe_isdir(host)) != 0) return err;
	*cur_len = v_slen(cur);
	return 0;
}

static void pop_component(char *cur, unsigned long *cur_len)
{
	if (*cur_len <= 1) { cur[0] = '/'; cur[1] = '\0'; *cur_len = 1; return; }
	while (*cur_len > 1 && cur[*cur_len - 1] != '/') (*cur_len)--;
	if (*cur_len > 1) (*cur_len)--;
	cur[*cur_len] = '\0';
}

static int emit_path(const char *src, int want_dir, char *out, unsigned long cap)
{
	unsigned long len = v_slen(src);
	int add_slash = (want_dir && !(len == 1 && src[0] == '/'));
	if (len + (unsigned long)add_slash + 1 > cap) return V_ENAMETOOLONG;
	v_copy(out, src, len);
	if (add_slash) out[len++] = '/';
	out[len] = '\0';
	return 0;
}

static int resolve_path(const char *path, int follow_last, int allow_dev, int dirfd, char *out, unsigned long cap)
{
	char cur[VCHROOT_MAX], rem[VCHROOT_MAX], next_rem[VCHROOT_MAX], host[VCHROOT_MAX], linkbuf[VCHROOT_MAX];
	unsigned long cur_len = 1;

	if (!path) return V_EINVAL;
	if (path[0] == '\0') return V_ENOENT;
	unsigned long plen = v_slen(path);
	if (plen >= sizeof(rem)) return V_ENAMETOOLONG;
	v_copy(rem, path, plen + 1);

	if (rem[0] == '/') {
		cur[0] = '/'; cur[1] = '\0';
	} else {
		int berr = base_dir_for(dirfd, cur, &cur_len);
		if (berr) return berr;
	}

	unsigned long pos = 0;
	int symlinks = 0, want_dir = 0;
	while (rem[pos]) {
		while (rem[pos] == '/') pos++;
		if (!rem[pos]) break;
		unsigned long cs = pos;
		while (rem[pos] && rem[pos] != '/') pos++;
		unsigned long ce = pos, clen = ce - cs;
		int has_slash = (rem[ce] == '/');
		unsigned long after = ce;
		while (rem[after] == '/') after++;
		int more = (rem[after] != '\0');

		if (clen == 1 && rem[cs] == '.') { if (!more) want_dir = 1; continue; }
		if (clen == 2 && rem[cs] == '.' && rem[cs + 1] == '.') {
			if (cur_len > 1) {
				int jerr = join_host(cur, host, sizeof(host)); if (jerr) return jerr;
				int derr = probe_isdir(host); if (derr) return derr;
			}
			pop_component(cur, &cur_len); if (!more) want_dir = 1;
			continue;
		}
		unsigned long add = (cur_len > 1 ? 1 : 0) + clen;
		if (cur_len + add >= sizeof(cur)) return V_ENAMETOOLONG;
		if (cur_len > 1) cur[cur_len++] = '/';
		v_copy(cur + cur_len, rem + cs, clen);
		cur_len += clen;
		cur[cur_len] = '\0';
		want_dir = (has_slash && !more);

		if (more || has_slash || follow_last) {
			int jerr = join_host(cur, host, sizeof(host));
			if (jerr) return jerr;
			long n = probe_readlink(host, linkbuf, sizeof(linkbuf));
			if (n >= 0) {
				if (++symlinks > VCHROOT_MAX_SYMLINKS) return V_ELOOP;
				if (n == 0) return V_ENOENT;
				if ((unsigned long)n >= sizeof(linkbuf)) return V_ENAMETOOLONG;
				linkbuf[n] = '\0';
				if (linkbuf[0] == '/') { cur[0] = '/'; cur[1] = '\0'; cur_len = 1; }
				else pop_component(cur, &cur_len);
				unsigned long tail = v_slen(rem + after);
				unsigned long sep = (has_slash && linkbuf[n - 1] != '/') ? 1 : 0;
				if ((unsigned long)n + sep + tail >= sizeof(next_rem)) return V_ENAMETOOLONG;
				v_copy(next_rem, linkbuf, (unsigned long)n);
				if (sep) next_rem[n] = '/';
				v_copy(next_rem + n + sep, rem + after, tail + 1);
				v_copy(rem, next_rem, (unsigned long)n + sep + tail + 1);
				pos = 0;
			}
		}
	}

	int jerr = join_host(cur, host, sizeof(host));
	if (jerr) return jerr;
	if (allow_dev && is_safe_dev(cur)) {
		char probe[2];
		if (probe_readlink(host, probe, sizeof(probe)) == -V_ENOENT)
			return emit_path(cur, want_dir, out, cap);
	}
	return emit_path(host, want_dir && !(cur_len == 1 && cur[0] == '/'), out, cap);
}

#endif
