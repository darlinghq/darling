/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of libsystem_dl.c: every forwarder stops with status 72 and a message when dyld lacks its entry, and caches a found one. */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
typedef struct { const char *a, *b; void *c, *d; } Dl_info;
struct mach_header;
extern void *dlopen(const char *, int); extern void *dlsym(void *, const char *); extern int dlclose(void *); extern char *dlerror(void);
extern int dladdr(const void *, Dl_info *);
extern unsigned _dyld_image_count(void); extern const struct mach_header *_dyld_get_image_header(unsigned);
extern long _dyld_get_image_vmaddr_slide(unsigned); extern const char *_dyld_get_image_name(unsigned);
extern void _dyld_register_func_for_add_image(void (*)(const struct mach_header *, long));
extern void _dyld_register_func_for_remove_image(void (*)(const struct mach_header *, long));
static int mode, lookups, exited;
static char msg[256]; static unsigned msglen;
static jmp_buf env;
static void *fake_open(const char *p, int m, void *caller) { return (void *)(long)(m + 1000 + (caller != 0)); }
void libsystem_dlerror_set(const char *m) { (void)m; }
int libsystem_dl_depth_add(int d) { static int depth; return depth += d; }
void libsystem_dyld_lock(void) {}
void libsystem_dyld_unlock(void) {}
int _dyld_func_lookup(const char *name, void **addr)
{
	lookups++;
	*addr = 0;
	if (mode == 0) return 0;
	if (mode == 1) return 1; /* found but null */
	*addr = !strcmp(name, "__dyld_dlopen_internal") ? (void *)fake_open : (void *)fake_open;
	return 1;
}
long write(int fd, const void *b, unsigned long n) { if (fd == 2 && msglen + n < sizeof msg) { memcpy(msg + msglen, b, n); msglen += n; } return (long)n; }
void _exit(int c) { exited = c; longjmp(env, 1); }
static int fails;
static void expect_stop(const char *what, const char *entry, int m, void (*call)(void))
{
	mode = m; exited = 0; msglen = 0; memset(msg, 0, sizeof msg);
	if (!setjmp(env)) call();
	char want[128];
	snprintf(want, sizeof want, "libSystem: dyld has no %s\n", entry);
	if (exited != 72 || strcmp(msg, want)) { printf("FAIL %s (mode %d): exit %d, message [%s]\n", what, m, exited, msg); fails++; }
}
#define CALL(n, expr) static void c_##n(void) { expr; }
CALL(open, dlopen("x", 1)) CALL(sym, dlsym(0, "x")) CALL(close, dlclose(0)) CALL(error, dlerror()) CALL(addr, dladdr(0, 0))
CALL(count, _dyld_image_count()) CALL(header, _dyld_get_image_header(0)) CALL(slide, _dyld_get_image_vmaddr_slide(0)) CALL(name, _dyld_get_image_name(0))
CALL(add, _dyld_register_func_for_add_image(0)) CALL(remove, _dyld_register_func_for_remove_image(0))
int main(void)
{
	static const struct { const char *what, *entry; void (*fn)(void); } t[] = {
		{ "dlopen", "__dyld_dlopen_internal", c_open }, { "dlsym", "__dyld_dlsym_internal", c_sym }, { "dlclose", "__dyld_dlclose", c_close },
		{ "dlerror", "__dyld_dlerror", c_error }, { "dladdr", "__dyld_dladdr", c_addr }, { "count", "__dyld_image_count", c_count },
		{ "header", "__dyld_get_image_header", c_header }, { "slide", "__dyld_get_image_vmaddr_slide", c_slide },
		{ "name", "__dyld_get_image_name", c_name }, { "add", "__dyld_register_func_for_add_image", c_add },
		{ "remove", "__dyld_register_func_for_remove_image", c_remove } };
	for (unsigned i = 0; i < sizeof t / sizeof *t; i++) { expect_stop(t[i].what, t[i].entry, 0, t[i].fn); expect_stop(t[i].what, t[i].entry, 1, t[i].fn); }
	mode = 2; lookups = 0;
	void *r = dlopen("p", 5), *r2 = dlopen("p", 6);
	if ((long)r != 1006 || (long)r2 != 1007 || lookups != 1) { printf("FAIL forward or cache: %ld %ld, %d lookups\n", (long)r, (long)r2, lookups); fails++; }
	if (fails) return 1;
	printf("dl unit ok\n");
	return 0;
}
