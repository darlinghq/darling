// Heimdal parsing and encoding: ASN.1 DER integers and times, keytab files and
// the NTLM version field.
//
// - DER INTEGER (X.690 section 8.3): the single octet 0xff is -1 and the
//   single octet 0x00 is zero; neither may lose its only octet. Neither may
//   corrupt the heap (the value is read back and freed).
// - ASN.1 time (X.680): a seconds field of 60 (leap second) is accepted.
// - Keytab file (version 5.2 layout): a negative counted-string length is an
//   error that is reported as ENOMEM ("bad size"), not a huge read.
// - NTLM (MS-NLMP section 2.2.2.10): the 8-byte VERSION field of a type 1
//   message is major, minor, 16-bit build, three reserved zero bytes and then
//   the NTLM revision (0x0f).
//
//   clang tests/heimdal-parsing.c -lheimdal-asn1 -o /tmp/heimdal-parsing
// Exits non-zero on failure.
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct heim_integer {
	size_t length;
	void *data;
	int negative;
} heim_integer;

extern int der_get_heim_integer(const unsigned char *p, size_t len, heim_integer *data, size_t *size);
extern void der_free_heim_integer(heim_integer *k);
extern time_t _der_timegm(struct tm *tm);

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void testIntegers(void) {
	heim_integer v;
	size_t used = 0;

	static const unsigned char minusOne[] = { 0xff };
	memset(&v, 0, sizeof v);
	int r = der_get_heim_integer(minusOne, sizeof minusOne, &v, &used);
	CHECK(r == 0, "DER -1 decodes (%d)", r);
	CHECK(v.negative == 1 && v.length == 1 && v.data && ((unsigned char *)v.data)[0] == 0x01,
	      "DER -1 has magnitude 1 (negative=%d length=%zu)", v.negative, v.length);
	der_free_heim_integer(&v);

	static const unsigned char zero[] = { 0x00 };
	memset(&v, 0, sizeof v);
	r = der_get_heim_integer(zero, sizeof zero, &v, &used);
	int isZero = v.negative == 0;
	for (size_t i = 0; i < v.length; i++)
		if (((unsigned char *)v.data)[i]) isZero = 0;
	CHECK(r == 0 && isZero, "DER 0 decodes to zero (%d)", r);
	der_free_heim_integer(&v);

	static const unsigned char pos[] = { 0x00, 0x80, 0x01 };	// 128 + 1... = 0x8001 (leading zero removed)
	memset(&v, 0, sizeof v);
	r = der_get_heim_integer(pos, sizeof pos, &v, &used);
	CHECK(r == 0 && v.negative == 0 && v.length == 2 && ((unsigned char *)v.data)[0] == 0x80 && ((unsigned char *)v.data)[1] == 0x01,
	      "DER 0x008001 strips the sign octet");
	der_free_heim_integer(&v);

	static const unsigned char neg[] = { 0xff, 0x7f };			// -129
	memset(&v, 0, sizeof v);
	r = der_get_heim_integer(neg, sizeof neg, &v, &used);
	CHECK(r == 0 && v.negative == 1 && v.length == 1 && ((unsigned char *)v.data)[0] == 0x81,
	      "DER 0xff7f is -129");
	der_free_heim_integer(&v);
}

static void testTime(void) {
	struct tm tm;
	memset(&tm, 0, sizeof tm);
	tm.tm_year = 116; tm.tm_mon = 11; tm.tm_mday = 31; tm.tm_hour = 23; tm.tm_min = 59; tm.tm_sec = 59;
	time_t t59 = _der_timegm(&tm);
	tm.tm_sec = 60;
	time_t t60 = _der_timegm(&tm);
	CHECK(t59 != (time_t)-1, "23:59:59 converts");
	CHECK(t60 == t59 + 1, "a leap second (60) converts to the next second (%ld vs %ld)", (long)t60, (long)t59);
	tm.tm_sec = 61;
	CHECK(_der_timegm(&tm) == (time_t)-1, "61 seconds is still invalid");
}

static void put32(unsigned char *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static void testKeytab(void) {
	void *h = dlopen("/System/Library/PrivateFrameworks/Heimdal.framework/Heimdal", RTLD_NOW);
	if (!h) { printf("FAIL: cannot load Heimdal: %s\n", dlerror()); failures++; return; }
	int (*init)(void **) = dlsym(h, "krb5_init_context");
	int (*resolve)(void *, const char *, void **) = dlsym(h, "krb5_kt_resolve");
	int (*start)(void *, void *, void *) = dlsym(h, "krb5_kt_start_seq_get");
	int (*next)(void *, void *, void *, void *) = dlsym(h, "krb5_kt_next_entry");
	int (*endseq)(void *, void *, void *) = dlsym(h, "krb5_kt_end_seq_get");
	void (*closekt)(void *, void *) = (void (*)(void *, void *))dlsym(h, "krb5_kt_close");
	if (!init || !resolve || !start || !next || !endseq) { printf("FAIL: keytab symbols missing\n"); failures++; return; }

	// keytab v5.2: 05 02, then entries: int32 size, int16 components,
	// counted realm string (int16 length). Realm length 0xffff is -1.
	unsigned char file[64];
	size_t n = 0;
	file[n++] = 0x05; file[n++] = 0x02;
	put32(file + n, 8); n += 4;				// entry size
	file[n++] = 0; file[n++] = 1;				// one component
	file[n++] = 0xff; file[n++] = 0xff;			// realm length -1
	file[n++] = 'x'; file[n++] = 'y'; file[n++] = 'z'; file[n++] = 'w';
	char path[] = "/tmp/heimdal-parsing-keytab.XXXXXX";
	int fd = mkstemp(path);
	if (fd < 0 || write(fd, file, n) != (ssize_t)n) { printf("FAIL: cannot write keytab file\n"); failures++; return; }
	close(fd);

	void *ctx = NULL, *kt = NULL;
	char name[128];
	snprintf(name, sizeof name, "FILE:%s", path);
	CHECK(init(&ctx) == 0, "krb5_init_context");
	CHECK(resolve(ctx, name, &kt) == 0, "resolve keytab");
	unsigned char cursor[256], entry[512];
	memset(cursor, 0, sizeof cursor);
	memset(entry, 0, sizeof entry);
	int r = start(ctx, kt, cursor);
	CHECK(r == 0, "start sequence (%d)", r);
	r = next(ctx, kt, entry, cursor);
	CHECK(r == ENOMEM, "a negative counted string length is rejected as ENOMEM (got %d)", r);
	endseq(ctx, kt, cursor);
	if (closekt) closekt(ctx, kt);
	unlink(path);
}

struct ntlm_type1 { uint32_t flags; char *domain; char *hostname; uint32_t os[2]; };
struct ntlm_buf { size_t length; void *data; };

static void testNtlm(void) {
	void *h = dlopen("/System/Library/PrivateFrameworks/CommonAuth.framework/CommonAuth", RTLD_NOW);
	if (!h) { printf("FAIL: cannot load CommonAuth: %s\n", dlerror()); failures++; return; }
	int (*enc)(const struct ntlm_type1 *, struct ntlm_buf *) = dlsym(h, "heim_ntlm_encode_type1");
	if (!enc) { printf("FAIL: heim_ntlm_encode_type1 missing\n"); failures++; return; }
	struct ntlm_type1 t1;
	memset(&t1, 0, sizeof t1);
	t1.flags = 0x02000000 /* NTLM_NEG_VERSION */ | 0x1 /* unicode */;
	struct ntlm_buf out = { 0, NULL };
	int r = enc(&t1, &out);
	CHECK(r == 0 && out.length >= 40, "type 1 message encodes (%d, %zu bytes)", r, out.length);
	if (r == 0 && out.length >= 40) {
		// signature(8) type(4) flags(4) domain(8) workstation(8), then VERSION
		static const unsigned char want[8] = { 0x06, 0x01, 0xb0, 0x1d, 0x00, 0x00, 0x00, 0x0f };
		CHECK(memcmp((unsigned char *)out.data + 32, want, 8) == 0, "VERSION field has the revision after the reserved bytes");
	}
}

int main(void) {
	setvbuf(stdout, NULL, _IONBF, 0);
	testIntegers();
	testTime();
	testKeytab();
	testNtlm();
	if (failures) { printf("%d failure(s)\n", failures); return 1; }
	printf("PASS\n");
	return 0;
}
