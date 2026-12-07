// libcups IPP reader, writer and validator behaviour (RFC 8010 and RFC 8011).
//
// - A group tag, or a member attribute name, that appears where RFC 8010
//   section 3.1.6 / 3.1.7 does not allow it (inside a collection, or a member
//   name outside of one) makes ippReadIO() fail.
// - A "1setOf" whose later value cannot be converted to the earlier value's
//   syntax makes ippReadIO() fail instead of keeping a mismatched attribute.
// - The extension value tag (0x7f, RFC 8010 section 3.5.2) is still read.
// - ippWriteIO() accepts the reserved string tag the reader accepts.
// - Keyword values are 1..255 characters (RFC 8011 section 5.1.4): an empty
//   keyword fails validation.
// - ippCreateRequestedArray() lists every job-accounting-sheets attribute as
//   its own name (the three names were once joined by a missing comma).
//
//   clang tests/cups-ipp-validation.c -lcups -o /tmp/cups-ipp-validation
// Exits non-zero on failure.
#include <cups/cups.h>
#include <cups/ipp.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct src { const unsigned char *p; size_t left; };

static ssize_t reader(void *ctx, ipp_uchar_t *buf, size_t n) {
	struct src *s = ctx;
	if (n > s->left) n = s->left;
	memcpy(buf, s->p, n);
	s->p += n;
	s->left -= n;
	return (ssize_t)n;
}

static ipp_state_t readMessage(const unsigned char *bytes, size_t length) {
	struct src s = { bytes, length };
	ipp_t *ipp = ippNew();
	ipp_state_t st = IPP_STATE_ERROR;
	do {
		st = ippReadIO(&s, reader, 1, NULL, ipp);
	} while (st == IPP_STATE_ATTRIBUTE || st == IPP_STATE_HEADER);
	ippDelete(ipp);
	return st;
}

static ipp_state_t readReturningIpp(const unsigned char *bytes, size_t length, ipp_t **out) {
	struct src s = { bytes, length };
	ipp_t *ipp = ippNew();
	ipp_state_t st;
	do {
		st = ippReadIO(&s, reader, 1, NULL, ipp);
	} while (st == IPP_STATE_ATTRIBUTE || st == IPP_STATE_HEADER);
	*out = ipp;
	return st;
}

#define HDR 0x01, 0x01, 0x00, 0x0b, 0x00, 0x00, 0x00, 0x01

static void testReader(void) {
	// group tag (operation attributes) inside a collection
	static const unsigned char groupInCollection[] = {
		HDR, 0x01,
		0x34, 0x00, 0x01, 'c', 0x00, 0x00,
		0x01,
		0x37, 0x00, 0x00, 0x00, 0x00,
		0x03 };
	CHECK(readMessage(groupInCollection, sizeof groupInCollection) == IPP_STATE_ERROR,
	      "a group tag inside a collection is rejected");

	// memberAttrName outside any collection
	static const unsigned char memberOutside[] = {
		HDR, 0x01,
		0x4a, 0x00, 0x00, 0x00, 0x01, 'x',
		0x03 };
	CHECK(readMessage(memberOutside, sizeof memberOutside) == IPP_STATE_ERROR,
	      "a member attribute name outside a collection is rejected");

	// a well formed collection is still read
	static const unsigned char goodCollection[] = {
		HDR, 0x01,
		0x34, 0x00, 0x01, 'c', 0x00, 0x00,
		0x4a, 0x00, 0x00, 0x00, 0x01, 'm',
		0x21, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x07,
		0x37, 0x00, 0x00, 0x00, 0x00,
		0x03 };
	CHECK(readMessage(goodCollection, sizeof goodCollection) == IPP_STATE_DATA,
	      "a well formed collection is read");

	// 1setOf: a string attribute followed by a text-with-language value (a keyword cannot become one)
	static const unsigned char mixedSet[] = {
		HDR, 0x01,
		0x44, 0x00, 0x01, 'k', 0x00, 0x01, 'a',
		0x35, 0x00, 0x00, 0x00, 0x07, 0x00, 0x02, 'e', 'n', 0x00, 0x01, 'x',
		0x03 };
	CHECK(readMessage(mixedSet, sizeof mixedSet) == IPP_STATE_ERROR,
	      "a 1setOf with an incompatible value tag is rejected");

	// extension value tag: 0x7f followed by the 32-bit tag (here keyword, 0x44)
	static const unsigned char extension[] = {
		HDR, 0x01,
		0x7f, 0x00, 0x00, 0x00, 0x44, 0x00, 0x01, 'k', 0x00, 0x03, 'a', 'b', 'c',
		0x03 };
	ipp_t *ipp = NULL;
	ipp_state_t st = readReturningIpp(extension, sizeof extension, &ipp);
	CHECK(st == IPP_STATE_DATA, "extension tag message is read (state %d)", (int)st);
	ipp_attribute_t *a = ipp ? ippFindAttribute(ipp, "k", IPP_TAG_KEYWORD) : NULL;
	CHECK(a != NULL && ippGetCount(a) == 1 && strcmp(ippGetString(a, 0, NULL), "abc") == 0,
	      "extension-tagged keyword has its value");
	ippDelete(ipp);
}

struct dst { unsigned char *p; size_t cap, len; };

static ssize_t writer(void *ctx, ipp_uchar_t *buf, size_t n) {
	struct dst *d = ctx;
	if (d->len + n > d->cap) return -1;
	memcpy(d->p + d->len, buf, n);
	d->len += n;
	return (ssize_t)n;
}

static void testWriter(void) {
	ipp_t *ipp = ippNew();
	ippAddString(ipp, IPP_TAG_OPERATION, IPP_TAG_RESERVED_STRING, "r", NULL, "v");
	unsigned char out[256];
	struct dst d = { out, sizeof out, 0 };
	ipp_state_t st;
	do {
		st = ippWriteIO(&d, writer, 1, NULL, ipp);
	} while (st == IPP_STATE_ATTRIBUTE || st == IPP_STATE_HEADER);
	CHECK(st == IPP_STATE_DATA, "ippWriteIO accepts a reserved string attribute (state %d)", (int)st);
	ippDelete(ipp);
}

static void testValidate(void) {
	ipp_t *ipp = ippNew();
	ipp_attribute_t *a = ippAddString(ipp, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "k", NULL, "");
	CHECK(a != NULL && ippValidateAttribute(a) == 0, "an empty keyword fails validation");
	a = ippAddString(ipp, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "k2", NULL, "all");
	CHECK(a != NULL && ippValidateAttribute(a) == 1, "a plain keyword passes validation");
	ippDelete(ipp);
}

static void testRequestedArray(void) {
	ipp_t *ipp = ippNewRequest(IPP_OP_GET_PRINTER_ATTRIBUTES);
	ippAddString(ipp, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "requested-attributes", NULL, "job-template");
	cups_array_t *arr = ippCreateRequestedArray(ipp);
	int sheets = 0, joined = 0;
	if (arr) {
		for (const char *s = cupsArrayFirst(arr); s; s = cupsArrayNext(arr)) {
			if (!strcmp(s, "job-accounting-sheets") || !strcmp(s, "job-accounting-sheets-default") ||
			    !strcmp(s, "job-accounting-sheets-supported"))
				sheets++;
			if (strstr(s, "job-accounting-sheetsjob-accounting-sheets"))
				joined++;
		}
	}
	CHECK(arr != NULL, "requested array created");
	CHECK(joined == 0, "no concatenated job-accounting-sheets name");
	CHECK(sheets == 3, "three job-accounting-sheets names listed (%d)", sheets);
	cupsArrayDelete(arr);
	ippDelete(ipp);
}

int main(void) {
	testReader();
	testWriter();
	testValidate();
	testRequestedArray();
	if (failures) { printf("%d failure(s)\n", failures); return 1; }
	printf("PASS\n");
	return 0;
}
