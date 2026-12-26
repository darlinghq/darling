/* SPDX-License-Identifier: GPL-3.0-only */
/* dlopen, dlsym, dlclose, dlerror, dladdr from a guest. Usage: dl_main LIBDIR [text|confine]; ours and the host run the same file. */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define P(...) (printf(__VA_ARGS__), fflush(stdout))
static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static int text;
static void err(const char *what)
{
	const char *e = dlerror();
	if (!e) P("%s: no error\n", what);
	else if (text) P("%s: [%s]\n", what, e);
	else P("%s: error set\n", what);
	if (e && dlerror()) P("%s: a second dlerror is not empty\n", what);
}
int main(int argc, char **argv)
{
	char px[512], py[512], pw[512];
	if (argc < 2) return 2;
	text = argc > 2 && !strcmp(argv[2], "text");
	snprintf(px, sizeof px, "%s/libX.dylib", argv[1]);
	snprintf(py, sizeof py, "%s/libY.dylib", argv[1]);
	if (argc > 2 && !strcmp(argv[2], "confine")) { /* a path outside the root must not load */
		void *h = dlopen("/usr/lib/libgmalloc.dylib", RTLD_NOW);
		P("confined: %s\n", h ? "LOADED" : "refused");
		err("confined");
		h = dlopen("/app/lib/escape/libgmalloc.dylib", RTLD_NOW); /* a symlink inside the root that points outside it */
		P("confined through a symlink: %s\n", h ? "LOADED" : "refused");
		return 0;
	}
	err("start");
	P("RTLD_SELF main: %s\n", dlsym(RTLD_SELF, "main") == (void *)main ? "found" : "null");
	P("noload before: %s\n", dlopen(px, RTLD_NOW | RTLD_NOLOAD) ? "found" : "null");
	P("default before: %s\n", dlsym(RTLD_DEFAULT, "x_add") ? "found" : "null");
	err("probes");
	P("opening\n");
	void *x = dlopen(px, RTLD_NOW | RTLD_GLOBAL);
	P("opened X: %s\n", x ? "ok" : "NULL");
	if (!x) { err("open X"); return 1; }
	int (*add)(int, int) = (int (*)(int, int))dlsym(x, "x_add");
	int *data = (int *)dlsym(x, "x_data");
	P("x_add(2,3) = %d, x_data = %d\n", add ? add(2, 3) : -1, data ? *data : -1);
	P("missing symbol: %s\n", dlsym(x, "x_nothere") ? "found" : "null");
	err("missing symbol");
	P("default after: %s\n", dlsym(RTLD_DEFAULT, "x_add") == (void *)add ? "same" : "different");
	P("default libSystem: %s\n", dlsym(RTLD_DEFAULT, "strlen") ? "found" : "null");
	Dl_info di;
	memset(&di, 0, sizeof di);
	P("dladdr: %d %s %s\n", dladdr((void *)add, &di), di.dli_sname ? di.dli_sname : "-", di.dli_fname ? base(di.dli_fname) : "-");
	P("dladdr outside: %d\n", dladdr((void *)&di, &di));
	void *y = dlopen(py, RTLD_LAZY | RTLD_LOCAL);
	P("opened Y: %s\n", y ? "ok" : "NULL");
	if (!y) { err("open Y"); return 1; }
	int (*yx)(int) = (int (*)(int))dlsym(y, "y_via_x");
	P("y_via_x(10) = %d\n", yx ? yx(10) : -1);
	P("dlopen X again: %s\n", dlopen(px, RTLD_NOW) == x ? "same handle" : "other handle");
	snprintf(pw, sizeof pw, "%s/libW.dylib", argv[1]);
	void *w = dlopen(pw, RTLD_NOW | RTLD_GLOBAL);
	void *(*wo)(void) = w ? (void *(*)(void))dlsym(w, "w_open") : 0;
	void *z = wo ? wo() : 0;
	int (*zv)(void) = z ? (int (*)(void))dlsym(z, "z_val") : 0;
	P("dlopen from inside a dylib by @loader_path: %d\n", zv ? zv() : -1);
	P("close X (2nd ref): %d\n", dlclose(x));
	P("close Y: %d\n", dlclose(y));
	P("noload after Y: %s\n", dlopen(py, RTLD_NOW | RTLD_NOLOAD) ? "found" : "null");
	P("noload X after one close: %s\n", dlopen(px, RTLD_NOW | RTLD_NOLOAD) ? "found" : "null");
	P("close X (last ref): %d\n", dlclose(x));
	P("noload X after last: %s\n", dlopen(px, RTLD_NOW | RTLD_NOLOAD) ? "found" : "null");
	err("closes");
	P("close bad handle: %d\n", dlclose((void *)0x1234));
	err("bad handle");
	char nf[512];
	snprintf(nf, sizeof nf, "%s/libNone.dylib", argv[1]);
	P("open missing: %s\n", dlopen(nf, RTLD_NOW) ? "LOADED" : "null");
	err("open missing");
	return 0;
}
