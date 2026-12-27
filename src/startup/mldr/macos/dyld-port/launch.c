/* SPDX-License-Identifier: GPL-3.0-only */
/* Starts a guest dyld like the Darwin kernel. Usage: launch [--root DIR] [--vchroot] DYLD PROGRAM [ARG...]; guest env is ours minus DYLD_*, plus GUEST_X=v as X=v.
 * --root sets DYLD_ROOT_PATH to DIR as the kernel names it: the only place dyld may load from. --vchroot enables guest libSystem path remapping into DIR. */
#include <stddef.h>
#include "../libsystem/mach_host_ops.h"
#include "../macho_map.h"
#include "../sys_host.h"
#include "../host/ha_abi.h"
#include "../host/ha_page.h"

extern int mach_msg(void *msg, int option, uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint32_t timeout, uint32_t notify);
extern int mach_msg_overwrite(void *msg, int option, uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint32_t timeout, uint32_t notify, void *rcv_msg, uint32_t rcv_scatter_size);
extern int task_get_special_port(uint32_t task, int which, uint32_t *port);
extern int task_set_special_port(uint32_t task, int which, uint32_t port);
extern int semaphore_create(uint32_t task, uint32_t *semaphore, int policy, int value);
extern int semaphore_destroy(uint32_t task, uint32_t semaphore);
extern int host_get_special_port(uint32_t host, int node, int which, uint32_t *port);
extern int host_request_notification(uint32_t host, int notify_type, uint32_t notify_port);
extern int mach_port_request_notification(uint32_t task, uint32_t name, int msgid, uint32_t sync, uint32_t notify, uint32_t notify_poly, uint32_t *previous);
extern int mach_make_memory_entry_64(uint32_t target_task, uint64_t *size, uint64_t offset, int permission, uint32_t *object_handle, uint32_t parent_entry);
extern int thread_policy(uint32_t thread, int policy, const int *base, uint32_t count, int set_limit);
extern int mach_vm_map(uint32_t target, uint64_t *address, uint64_t size, uint64_t mask, int flags, uint32_t object, uint64_t offset, int copy, int cur, int max, int inheritance);
extern int mach_vm_remap(uint32_t target, uint64_t *target_address, uint64_t size, uint64_t mask, int flags, uint32_t src_task, uint64_t src_address, int copy, int *cur, int *max, int inheritance);

#define STACK_SIZE (1ul << 20)

/* The thread service: the guest libSystem has no way to start a thread of its own (the kernel entry for a new thread is the host
 * libpthread's), so the launcher offers the public POSIX calls through this table, found in the apple vector as thread_service=HEX. */
extern int pthread_create(void **, const void *, void *(*)(void *), void *);
extern int pthread_attr_init(void *);
extern int pthread_attr_destroy(void *);
extern int pthread_attr_setstacksize(void *, size_t);
extern int pthread_join(void *, void **);
extern int pthread_detach(void *);
extern void pthread_exit(void *);
extern void *pthread_self(void);
extern void *malloc(size_t);
extern void free(void *);

struct thread_service {
	int (*create)(void **t, void *(*entry)(void *, void *), void *fn, void *arg, size_t stack);
	int (*join)(void *t, void **ret);
	int (*detach)(void *t);
	void (*exit)(void *ret);
	void *(*self)(void);
};
struct start_ctx { void *(*entry)(void *, void *); void *fn, *arg; };

static void *host_start(void *p)
{
	struct start_ctx c = *(struct start_ctx *)p;
	free(p);
	return c.entry(c.fn, c.arg);
}

static int svc_create(void **t, void *(*entry)(void *, void *), void *fn, void *arg, size_t stack)
{
	long attr[8]; /* pthread_attr_t is 64 bytes on this host */
	struct start_ctx *c = malloc(sizeof *c);
	if (!c) return 12;
	*c = (struct start_ctx){ entry, fn, arg };
	pthread_attr_init(attr);
	if (stack) pthread_attr_setstacksize(attr, stack);
	int r = pthread_create(t, attr, host_start, c);
	pthread_attr_destroy(attr);
	if (r) free(c);
	return r;
}
static struct thread_service service = { svc_create, pthread_join, pthread_detach, pthread_exit, pthread_self };
static char service_var[32] = "thread_service=";

static void hex(unsigned long v, char *out)
{
	int n = 0;
	for (unsigned long t = v; t; t >>= 4) n++;
	if (!n) n = 1;
	out[n] = 0;
	while (n--) { out[n] = "0123456789abcdef"[v & 15]; v >>= 4; }
}
#define F_GETPATH 50
#define PATH_MAX 1024

static int has_prefix(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static size_t slen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static void fmt_hex64(uint64_t v, char *out)
{
	static const char hex[] = "0123456789abcdef";
	for (int i = 15; i >= 0; i--) { out[i] = hex[v & 0xfu]; v >>= 4; }
	out[16] = 0;
}

/* the absolute path of PATH: the kernel's answer to F_GETPATH on an open descriptor */
static const char *abs_path(const char *path, char *out)
{
	long fd = sys_open(path, 0);
	if (fd < 0) macho_die("open program failed");
	if (sys_call6(92 /* fcntl */, fd, F_GETPATH, (long)out, 0, 0, 0) < 0) macho_die("F_GETPATH failed");
	sys_close(fd);
	return out;
}

/* copies S into the string area */
static char *put(char **at, char *end, const char *s)
{
	size_t n = slen(s) + 1;
	if ((size_t)(end - *at) < n) macho_die("argument strings too large");
	char *d = *at;
	for (size_t j = 0; j < n; j++) d[j] = s[j];
	*at += n;
	return d;
}

static uint64_t text_base(const struct macho_image *img)
{
	for (int i = 0; i < img->nsegs; i++)
		if (img->segs[i].mapped && img->segs[i].fileoff == 0 && img->segs[i].filesize) return img->segs[i].vmaddr;
	macho_die("no segment at file offset 0");
}

long start(long argc, char **argv)
{
	char **envp = argv + argc + 1;
	long nenv = 0;
	while (envp[nenv]) nenv++;
	const char *root = 0;
	int vchroot = 0;
	while (argc > 1 && has_prefix(argv[1], "--")) {
		if (argc > 2 && same(argv[1], "--root")) { if (root) macho_die("duplicate --root"); root = argv[2]; argv += 2; argc -= 2; }
		else if (same(argv[1], "--vchroot")) { vchroot = 1; argv += 1; argc -= 1; }
		else break;
	}
	if (vchroot && !root) macho_die("--vchroot requires --root");
	if (argc < 3) macho_die("usage: launch [--root DIR] [--vchroot] DYLD PROGRAM [ARG...]");

	static struct macho_image dyld, prog;
	macho_map_image(argv[1], &dyld);
	macho_map_image(argv[2], &prog);

	long gargc = argc - 2;
	static char apple[PATH_MAX + 16] = "executable_path=";
	abs_path(argv[2], apple + 16);
	static char rootvar[PATH_MAX + 16] = "DYLD_ROOT_PATH=";
	static char vchrootvar[PATH_MAX + 16] = "darling_vchroot=";
	if (root) {
		abs_path(root, rootvar + 15); /* the kernel's name: dyld compares paths as strings */
		for (const char *c = rootvar + 15; *c; c++) if (*c == ':') macho_die("root contains a colon"); /* a symlink can bring one in */
		if (same(rootvar + 15, "/")) macho_die("root is /");
		if (vchroot) {
			size_t rlen = slen(rootvar + 15);
			for (size_t j = 0; j <= rlen; j++) vchrootvar[16 + j] = rootvar[15 + j];
			static char host_cwd[PATH_MAX];
			long cfd = sys_open(".", 0);
			int in_root = 0;
			if (cfd >= 0) {
				if (sys_call6(92 /* fcntl */, cfd, F_GETPATH, (long)host_cwd, 0, 0, 0) < 0) macho_die("F_GETPATH cwd failed");
				sys_close(cfd);
				in_root = has_prefix(host_cwd, rootvar + 15) && (host_cwd[rlen] == '\0' || host_cwd[rlen] == '/');
			}
			if (!in_root && sys_call6(12 /* chdir */, (long)(rootvar + 15), 0, 0, 0, 0, 0) < 0) macho_die("chdir root failed");
		}
	}

	/* one region: the vector at its middle (sp+8 is 16-aligned at program entry), the strings in its top 32 KiB (a larger environment is refused) */
	long r = sys_mmap(0, STACK_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (r < 0 && r > -4096) macho_die("stack mmap failed");
	if (sys_mprotect((void *)r, HA_PAGE_SIZE, 0) < 0) macho_die("guard page failed"); /* the stack grows down from the middle */
	char **vec = (char **)(r + STACK_SIZE / 2 + 8);
	char *str = (char *)r + STACK_SIZE - 0x8000, *str_end = (char *)r + STACK_SIZE;
	if (2 + (gargc + 1) + (nenv + 2) + 5 > 0x2000) macho_die("too many arguments");
	static struct darling_mach_host_ops g_mach_ops;
	g_mach_ops.magic = DARLING_MACH_HOST_OPS_MAGIC;
	g_mach_ops.version = DARLING_MACH_HOST_OPS_VER;
	g_mach_ops.mach_msg_fn = mach_msg;
	g_mach_ops.mach_msg_overwrite_fn = mach_msg_overwrite;
	g_mach_ops.task_get_special_port_fn = task_get_special_port;
	g_mach_ops.task_set_special_port_fn = task_set_special_port;
	g_mach_ops.semaphore_create_fn = semaphore_create;
	g_mach_ops.semaphore_destroy_fn = semaphore_destroy;
	g_mach_ops.host_get_special_port_fn = host_get_special_port;
	g_mach_ops.host_request_notification_fn = host_request_notification;
	g_mach_ops.mach_port_request_notification_fn = mach_port_request_notification;
	g_mach_ops.mach_make_memory_entry_64_fn = mach_make_memory_entry_64;
	g_mach_ops.thread_policy_fn = thread_policy;
	g_mach_ops.mach_vm_map_fn = mach_vm_map;
	g_mach_ops.mach_vm_remap_fn = mach_vm_remap;
	static char opsvar[40] = "darling_mach_ops=0x";
	fmt_hex64((uint64_t)(uintptr_t)&g_mach_ops, opsvar + 19);
	static char modevar[64];
	long k = 0;
	vec[k++] = (char *)text_base(&prog);
	vec[k++] = (char *)gargc;
	for (long i = 0; i < gargc; i++) vec[k++] = put(&str, str_end, argv[2 + i]);
	vec[k++] = 0;
	if (root) vec[k++] = put(&str, str_end, rootvar);
	for (long i = 0; i < nenv; i++) {
		if (has_prefix(envp[i], "DYLD_")) continue;
		if (has_prefix(envp[i], "DARLING_MACH_MSG_MODE=")) continue;
		if (has_prefix(envp[i], "DARLING_VCHROOT=")) continue;
		if (has_prefix(envp[i], "GUEST_DYLD_ROOT_PATH=") || has_prefix(envp[i], "GUEST_DYLD_PATHS_ROOT=")) macho_die("the root is set only by --root");
		if (has_prefix(envp[i], "GUEST_DARLING_VCHROOT=")) macho_die("vchroot is set only by --vchroot");
		if (has_prefix(envp[i], "GUEST_DARLING_MACH_MSG_MODE=")) {
			const char *mv = envp[i] + 28;
			size_t mlen = slen(mv);
			if (mlen > 31) macho_die("mach mode too long");
			const char *pfx = "darling_mach_mode=";
			size_t plen = slen(pfx);
			for (size_t j = 0; j < plen; j++) modevar[j] = pfx[j];
			for (size_t j = 0; j <= mlen; j++) modevar[plen + j] = mv[j];
		}
		vec[k++] = put(&str, str_end, has_prefix(envp[i], "GUEST_") ? envp[i] + 6 : envp[i]);
	}
	vec[k++] = 0;
	vec[k++] = put(&str, str_end, apple);
	vec[k++] = put(&str, str_end, opsvar);
	if (modevar[0]) vec[k++] = put(&str, str_end, modevar);
	hex((unsigned long)&service, service_var + 15);
	vec[k++] = put(&str, str_end, service_var);
	if (vchroot) vec[k++] = put(&str, str_end, vchrootvar);
	vec[k++] = 0;

	HA_ABI_JUMP(vec, dyld.entry);
	__builtin_unreachable();
}
