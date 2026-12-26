// SPDX-License-Identifier: GPL-3.0-only
// .app bundle resolution for dmac run. Layout and key from Apple's public Bundle Programming Guide and
// Information Property List Key Reference: Contents/Info.plist, CFBundleExecutable names a file in
// Contents/MacOS. XML syntax per the XML 1.0 spec; only the subset an XML property list uses is accepted.
#include "dmac_bundle.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { T_END, T_TEXT, T_OPEN, T_CLOSE, T_EMPTY, T_BAD };
struct tok { int kind; const char *s; size_t n; }; // s/n: element name, or raw text

struct scan { const char *p, *end; const char *why; };

static const char *find(const char *p, const char *end, const char *pat)
{
	size_t k = strlen(pat);
	for (; p + k <= end; p++)
		if (memcmp(p, pat, k) == 0) return p;
	return NULL;
}

static int bad(struct scan *sc, const char *why) { sc->why = why; return T_BAD; }

// Next token; comments, processing instructions and a DOCTYPE without an internal subset are skipped.
static int next(struct scan *sc, struct tok *t)
{
	for (;;) {
		const char *p = sc->p, *e = sc->end, *q;
		if (p >= e) return T_END;
		if (*p != '<') {
			q = memchr(p, '<', (size_t)(e - p));
			t->s = p; t->n = (size_t)((q ? q : e) - p); sc->p = q ? q : e;
			return T_TEXT;
		}
		if (e - p >= 4 && memcmp(p, "<!--", 4) == 0) {
			if (!(q = find(p + 4, e, "-->"))) return bad(sc, "unterminated comment");
			sc->p = q + 3; continue;
		}
		if (e - p >= 2 && memcmp(p, "<?", 2) == 0) {
			if (!(q = find(p + 2, e, "?>"))) return bad(sc, "unterminated processing instruction");
			sc->p = q + 2; continue;
		}
		if (e - p >= 9 && memcmp(p, "<![CDATA[", 9) == 0) return bad(sc, "CDATA sections are not supported");
		if (e - p >= 2 && p[1] == '!') {
			for (q = p + 2; q < e && *q != '>'; q++)
				if (*q == '[') return bad(sc, "a DOCTYPE internal subset is not supported");
			if (q >= e) return bad(sc, "unterminated declaration");
			sc->p = q + 1; continue;
		}
		if (e - p < 2) return bad(sc, "unterminated tag");
		int close = p[1] == '/';
		const char *name = p + 1 + close, *ne = name;
		while (ne < e && *ne != '>' && *ne != '/' && *ne != ' ' && *ne != '\t' && *ne != '\r' && *ne != '\n') ne++;
		if (ne == name) return bad(sc, "malformed tag");
		char quote = 0;
		for (q = ne; q < e; q++) {
			if (quote) { if (*q == quote) quote = 0; }
			else if (*q == '"' || *q == '\'') quote = *q;
			else if (*q == '>') break;
		}
		if (q >= e) return bad(sc, "unterminated tag");
		t->s = name; t->n = (size_t)(ne - name); sc->p = q + 1;
		if (close) return T_CLOSE;
		return q[-1] == '/' && q - 1 >= ne ? T_EMPTY : T_OPEN;
	}
}

static int blank(const struct tok *t)
{
	for (size_t i = 0; i < t->n; i++)
		if (!strchr(" \t\r\n", t->s[i])) return 0;
	return 1;
}

// Next token that is not whitespace-only text.
static int sig(struct scan *sc, struct tok *t)
{
	int k;
	while ((k = next(sc, t)) == T_TEXT && blank(t)) {}
	return k;
}

static int is(const struct tok *t, const char *name) { return strlen(name) == t->n && memcmp(t->s, name, t->n) == 0; }

static size_t utf8(unsigned long c, char *o)
{
	if (c < 0x80) { o[0] = (char)c; return 1; }
	if (c < 0x800) { o[0] = (char)(0xc0 | c >> 6); o[1] = (char)(0x80 | (c & 0x3f)); return 2; }
	if (c < 0x10000) { o[0] = (char)(0xe0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 0x3f)); o[2] = (char)(0x80 | (c & 0x3f)); return 3; }
	o[0] = (char)(0xf0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 0x3f)); o[2] = (char)(0x80 | (c >> 6 & 0x3f)); o[3] = (char)(0x80 | (c & 0x3f));
	return 4;
}

// Appends the text of t, entities decoded, at out[*len]. -1: bad entity (why set); -2: does not fit.
static int decode(struct scan *sc, const struct tok *t, char *out, size_t outsz, size_t *len)
{
	static const struct { const char *e; char c; } named[] = { { "lt", '<' }, { "gt", '>' }, { "amp", '&' }, { "quot", '"' }, { "apos", '\'' } };
	for (size_t i = 0; i < t->n;) {
		char buf[4]; size_t k = 1;
		if (t->s[i] != '&') { buf[0] = t->s[i++]; }
		else {
			const char *semi = memchr(t->s + i, ';', t->n - i);
			if (!semi) { sc->why = "unterminated entity"; return -1; }
			const char *ent = t->s + i + 1; size_t el = (size_t)(semi - ent);
			k = 0;
			for (size_t j = 0; j < sizeof named / sizeof *named; j++)
				if (strlen(named[j].e) == el && memcmp(ent, named[j].e, el) == 0) { buf[0] = named[j].c; k = 1; }
			if (!k && el >= 2 && ent[0] == '#') {
				int hex = ent[1] == 'x';
				unsigned long c = 0; size_t j = hex ? 2 : 1;
				if (j == el) { sc->why = "empty character reference"; return -1; }
				for (; j < el; j++) {
					char d = ent[j]; int v = d >= '0' && d <= '9' ? d - '0' : hex && d >= 'a' && d <= 'f' ? d - 'a' + 10 : hex && d >= 'A' && d <= 'F' ? d - 'A' + 10 : -1;
					if (v < 0 || c > 0x10ffff) { sc->why = "bad character reference"; return -1; }
					c = c * (hex ? 16 : 10) + (unsigned long)v;
				}
				if (c == 0 || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) { sc->why = "character reference out of range"; return -1; }
				k = utf8(c, buf);
			}
			if (!k) { sc->why = "unknown entity"; return -1; }
			i = (size_t)(semi - t->s) + 1;
		}
		if (*len + k >= outsz) return -2;
		memcpy(out + *len, buf, k); *len += k;
	}
	out[*len] = 0;
	return 0;
}

// The text content of the element just opened (name), up to its close tag. -1 bad (why set), -2 too long.
static int content(struct scan *sc, const char *name, char *out, size_t outsz)
{
	struct tok t; size_t len = 0; int over = 0;
	out[0] = 0;
	for (;;) {
		int k = next(sc, &t);
		if (k == T_CLOSE && is(&t, name)) return over ? -2 : 0;
		if (k != T_TEXT) { if (k != T_BAD) sc->why = "unexpected markup inside a key or string"; return -1; }
		int r = over ? 0 : decode(sc, &t, out, outsz, &len);
		if (r == -1) return -1;
		if (r == -2) over = 1;
	}
}

// Skips the rest of the element just opened (t), nested elements included; each close tag must match its open tag.
static int skip(struct scan *sc, struct tok t)
{
	struct tok open[64];
	int depth = 0;
	open[depth++] = t;
	while (depth) {
		int k = next(sc, &t);
		if (k == T_END || k == T_BAD) { if (k == T_END) sc->why = "unterminated element"; return -1; }
		if (k == T_OPEN) {
			if (depth == (int)(sizeof open / sizeof *open)) { sc->why = "values nested too deeply"; return -1; }
			open[depth++] = t;
		} else if (k == T_CLOSE) {
			const struct tok *o = &open[depth - 1];
			if (o->n != t.n || memcmp(o->s, t.s, t.n) != 0) { sc->why = "mismatched close tag"; return -1; }
			depth--;
		}
	}
	return 0;
}

int dmac_plist_exec(const char *xml, size_t n, char *out, size_t outsz, const char **why)
{
	struct scan sc = { xml, xml + n, NULL };
	struct tok t;
	char key[256];
	int found = 0;
#define FAIL(w) do { *why = sc.why ? sc.why : (w); return -1; } while (0)
	if (!outsz) FAIL("no room for the name");
	if (memchr(xml, 0, n)) FAIL("NUL byte in the plist (not XML text)");
	if (n >= 3 && memcmp(xml, "\xef\xbb\xbf", 3) == 0) sc.p += 3; // UTF-8 byte order mark
	if (sig(&sc, &t) != T_OPEN || !is(&t, "plist")) FAIL("no <plist> root element");
	int k = sig(&sc, &t);
	if (k == T_EMPTY && is(&t, "dict")) FAIL("CFBundleExecutable is missing");
	if (k != T_OPEN || !is(&t, "dict")) FAIL("the plist's top-level value is not a <dict>");
	for (;;) {
		k = sig(&sc, &t);
		if (k == T_CLOSE && is(&t, "dict")) break;
		int kr;
		if (k == T_EMPTY && is(&t, "key")) { key[0] = 0; kr = 0; }
		else if (k == T_OPEN && is(&t, "key")) kr = content(&sc, "key", key, sizeof key);
		else FAIL("expected <key> in the top-level dict");
		if (kr == -1) FAIL("bad <key>");
		int match = kr == 0 && strcmp(key, "CFBundleExecutable") == 0;
		k = sig(&sc, &t);
		if (match && found) FAIL("CFBundleExecutable appears twice");
		if (match && k == T_EMPTY && is(&t, "string")) { out[0] = 0; found = 1; continue; }
		if (match && !(k == T_OPEN && is(&t, "string"))) FAIL("CFBundleExecutable is not a <string>");
		if (match) {
			int r = content(&sc, "string", out, outsz);
			if (r == -2) FAIL("CFBundleExecutable is too long");
			if (r) FAIL("bad CFBundleExecutable <string>");
			found = 1;
		} else if (k == T_OPEN) {
			if (skip(&sc, t)) FAIL("bad value in the top-level dict");
		} else if (k != T_EMPTY) FAIL("expected a value after <key>");
	}
	if (sig(&sc, &t) != T_CLOSE || !is(&t, "plist")) FAIL("expected </plist> after the top-level dict");
	if (sig(&sc, &t) != T_END) FAIL("content after </plist>");
	if (!found) FAIL("CFBundleExecutable is missing");
	return 0;
#undef FAIL
}

int dmac_is_bundle(const char *path)
{
	struct stat st;
	size_t n = strlen(path);
	while (n > 1 && path[n - 1] == '/') n--;
	return n > 4 && memcmp(path + n - 4, ".app", 4) == 0 && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int inside(const char *dir, const char *p)
{
	size_t n = strlen(dir);
	return strncmp(p, dir, n) == 0 && p[n] == '/';
}

#define MSG(...) do { snprintf(msg, msgsz, __VA_ARGS__); return -1; } while (0)

int dmac_bundle_resolve(const char *bundle, char *out, size_t outsz, char *msg, size_t msgsz)
{
	char rb[PATH_MAX], rp[PATH_MAX], rt[PATH_MAX], path[PATH_MAX], name[NAME_MAX + 1];
	if (!realpath(bundle, rb)) MSG("%s: %s", bundle, strerror(errno));
	if ((size_t)snprintf(path, sizeof path, "%s/Contents/Info.plist", rb) >= sizeof path) MSG("%s: path too long", bundle);
	if (!realpath(path, rp)) MSG("%s: no Contents/Info.plist (%s)", bundle, strerror(errno));
	if (!inside(rb, rp)) MSG("%s: Contents/Info.plist resolves outside the bundle (%s)", bundle, rp);

	struct stat st;
	if (stat(rp, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size > (1 << 20)) MSG("%s: Contents/Info.plist is not a regular file of at most 1 MiB", bundle);
	int fd = open(rp, O_RDONLY | O_NONBLOCK);
	if (fd < 0) MSG("%s: Contents/Info.plist: %s", bundle, strerror(errno));
	char *xml = malloc((size_t)st.st_size + 1);
	ssize_t got = xml ? read(fd, xml, (size_t)st.st_size) : -1;
	close(fd);
	if (got != st.st_size) { free(xml); MSG("%s: cannot read Contents/Info.plist", bundle); }
	if (got >= 6 && memcmp(xml, "bplist", 6) == 0) { free(xml); MSG("%s: Contents/Info.plist is a binary plist; convert it with plutil -convert xml1", bundle); }
	const char *why = NULL;
	int r = dmac_plist_exec(xml, (size_t)got, name, sizeof name, &why);
	free(xml);
	if (r) MSG("%s: Contents/Info.plist: %s", bundle, why);
	if (!name[0] || strchr(name, '/') || strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
		MSG("%s: CFBundleExecutable '%s' is not a file name", bundle, name);

	if ((size_t)snprintf(path, sizeof path, "%s/Contents/MacOS/%s", rb, name) >= sizeof path) MSG("%s: path too long", bundle);
	if (!realpath(path, rt)) MSG("%s: Contents/MacOS/%s: %s", bundle, name, strerror(errno));
	if (!inside(rb, rt)) MSG("%s: Contents/MacOS/%s resolves outside the bundle (%s)", bundle, name, rt);
	if (stat(rt, &st) != 0 || !S_ISREG(st.st_mode)) MSG("%s: Contents/MacOS/%s is not a regular file", bundle, name);
	// the path through the bundle as given, so the guest's argv[0] names its own bundle (containment used real paths)
	size_t bl = strlen(bundle);
	while (bl > 1 && bundle[bl - 1] == '/') bl--;
	if ((size_t)snprintf(out, outsz, "%.*s/Contents/MacOS/%s", (int)bl, bundle, name) >= outsz) MSG("%s: path too long", bundle);
	return 0;
}
