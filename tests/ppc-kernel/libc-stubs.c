// Copyright (C) 2026 Lubos Dolezel
// What the freestanding test needs from libc, libmalloc and libpthread: just enough for one thread
#include <stddef.h>
#include <stdint.h>

void* memmove(void* d, const void* s, size_t n)
{
	unsigned char* dd = d; const unsigned char* ss = s;
	if (dd < ss) for (size_t i = 0; i < n; i++) dd[i] = ss[i];
	else for (size_t i = n; i > 0; i--) dd[i - 1] = ss[i - 1];
	return d;
}
void* memcpy(void* d, const void* s, size_t n) { return memmove(d, s, n); }
void* __memcpy_chk(void* d, const void* s, size_t n, size_t dn) { return memmove(d, s, n); }
void* memset(void* d, int c, size_t n) { unsigned char* p = d; while (n--) *p++ = c; return d; }
int memcmp(const void* a, const void* b, size_t n)
{
	const unsigned char *x = a, *y = b;
	for (size_t i = 0; i < n; i++) if (x[i] != y[i]) return x[i] - y[i];
	return 0;
}
void* memchr(const void* s, int c, size_t n)
{
	const unsigned char* p = s;
	for (size_t i = 0; i < n; i++) if (p[i] == (unsigned char) c) return (void*) (p + i);
	return NULL;
}
size_t strlen(const char* s) { size_t n = 0; while (s[n]) n++; return n; }
size_t strnlen(const char* s, size_t m) { size_t n = 0; while (n < m && s[n]) n++; return n; }
int strncmp(const char* a, const char* b, size_t n)
{
	for (size_t i = 0; i < n; i++) { if (a[i] != b[i] || !a[i]) return (unsigned char) a[i] - (unsigned char) b[i]; }
	return 0;
}
int strcmp(const char* a, const char* b) { return strncmp(a, b, 0x7fffffff); }
char* strcpy(char* d, const char* s) { memmove(d, s, strlen(s) + 1); return d; }
char* __strcpy_chk(char* d, const char* s, size_t n) { return strcpy(d, s); }
char* strncpy(char* d, const char* s, size_t n)
{
	size_t i = 0;
	for (; i < n && s[i]; i++) d[i] = s[i];
	for (; i < n; i++) d[i] = 0;
	return d;
}
char* strcat(char* d, const char* s) { strcpy(d + strlen(d), s); return d; }
char* strchr(const char* s, int c) { for (;; s++) { if (*s == (char) c) return (char*) s; if (!*s) return NULL; } }
char* strrchr(const char* s, int c) { const char* r = NULL; for (;; s++) { if (*s == (char) c) r = s; if (!*s) return (char*) r; } }
size_t strcspn(const char* s, const char* r) { size_t n = 0; while (s[n] && !strchr(r, s[n])) n++; return n; }
size_t strlcpy(char* d, const char* s, size_t n)
{
	size_t l = strlen(s);
	if (n) { size_t c = l < n - 1 ? l : n - 1; memmove(d, s, c); d[c] = 0; }
	return l;
}
size_t strlcat(char* d, const char* s, size_t n) { size_t l = strnlen(d, n); return l + strlcpy(d + l, s, n - l); }
int isspace(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
char* getenv(const char* n) { return NULL; }

static unsigned char pool[1 << 20] __attribute__((aligned(16)));
static size_t used;
void* malloc(size_t n) { n = (n + 15) & ~(size_t) 15; if (used + n > sizeof(pool)) return NULL; void* p = pool + used; used += n; return p; }
void* calloc(size_t a, size_t b) { void* p = malloc(a * b); if (p) memset(p, 0, a * b); return p; }
void free(void* p) { }
void* realloc(void* p, size_t n) { void* q = malloc(n); if (q && p) memmove(q, p, n); return q; }
void* reallocf(void* p, size_t n) { return realloc(p, n); }
int puts(const char* s) { return 0; }

static void* specific[64];
static unsigned long next_key;
int pthread_key_create(unsigned long* k, void (*d)(void*)) { *k = next_key++; return 0; }
void* pthread_getspecific(unsigned long k) { return specific[k]; }
int pthread_setspecific(unsigned long k, const void* v) { specific[k] = (void*) v; return 0; }
int pthread_once(int* o, void (*f)(void)) { if (!*o) { *o = 1; f(); } return 0; }
void _pthread_set_self(void* p) { }
void _pthread_clear_qos_tsd(unsigned int t) { }
void _pthread_exit_if_canceled(int e) { }
int pthread_current_stack_contains_np(const void* a, size_t s) { return 1; }

long linux_syscall(long, long, long, long, long, long, int);
int clock_gettime(int clock, void* ts) { return linux_syscall(clock, (long) ts, 0, 0, 0, 0, 265) == 0 ? 0 : -1; }
int gettimeofday(void* tv, void* tz) { return -1; }
int sigsetmask(int m) { return 0; }
int getcontext(void* c) { return -1; }
int _setcontext(const void* c) { return -1; }
int strncasecmp_l(const char* a, const char* b, size_t n, void* l) { return strncmp(a, b, n); }
char* strtok_r(char* s, const char* d, char** save) { return NULL; }
