/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * derq: converts an entitlements property list to its DER encoding (see
 * entitlements/entitlements-der.h). Only the form the build system uses is supported:
 *
 *   derq query -f xml -i <plist> [-o <file>] --raw
 *
 * It writes the raw DER to <file>, or to standard output. Any other command or option is an error.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "entitlements/entitlements-plist.h"

static const char* progname = "derq";

static void usage(void) {
	fprintf(stderr, "usage: %s query -f xml -i <plist> [-o <file>] --raw\n", progname);
	exit(2);
}

static CFDataRef read_file(const char* path) {
	FILE* file = fopen(path, "rb");
	CFMutableDataRef data = CFDataCreateMutable(kCFAllocatorDefault, 0);
	UInt8 chunk[4096];
	size_t count;

	if (!file) {
		fprintf(stderr, "%s: cannot open %s\n", progname, path);
		exit(1);
	}
	while ((count = fread(chunk, 1, sizeof(chunk), file)) > 0) {
		CFDataAppendBytes(data, chunk, (CFIndex)count);
	}
	if (ferror(file)) {
		fprintf(stderr, "%s: cannot read %s\n", progname, path);
		exit(1);
	}
	fclose(file);
	return data;
}

/*
 * The DER goes to standard output, or to @p output. A regular file (or a new one) is written through a temporary file in its
 * directory, so that a failure leaves nothing behind and an existing file stays whole; it needs to be able to create files
 * there. Anything else that exists (a device, a link, a directory) is written to as it is and never replaced.
 */
static int write_output(const char* output, const uint8_t* der, size_t length) {
	struct stat st;
	char* temp;
	FILE* out;
	int fd;

	if (!output) {
		if (fwrite(der, 1, length, stdout) != length || fflush(stdout) != 0) {
			fprintf(stderr, "%s: cannot write standard output\n", progname);
			return -1;
		}
		return 0;
	}
	bool exists = lstat(output, &st) == 0;
	if (exists && !S_ISREG(st.st_mode)) {
		out = fopen(output, "wb");
		if (!out || fwrite(der, 1, length, out) != length || fclose(out) != 0) {
			fprintf(stderr, "%s: cannot write %s\n", progname, output);
			return -1;
		}
		return 0;
	}

	mode_t mode;
	if (exists) {
		mode = st.st_mode & 0777;
	} else {
		mode = umask(0);
		umask(mode);
		mode = 0666 & ~mode;
	}
	if (asprintf(&temp, "%s.XXXXXX", output) < 0) {
		fprintf(stderr, "%s: out of memory\n", progname);
		return -1;
	}
	fd = mkstemp(temp);
	out = fd >= 0 ? fdopen(fd, "wb") : NULL;
	if (!out) {
		fprintf(stderr, "%s: cannot create a file next to %s\n", progname, output);
		if (fd >= 0) {
			close(fd);
			unlink(temp);
		}
		free(temp);
		return -1;
	}
	if (fwrite(der, 1, length, out) != length || fflush(out) != 0 || fchmod(fd, mode) != 0 || fclose(out) != 0 || rename(temp, output) != 0) {
		fprintf(stderr, "%s: cannot write %s\n", progname, output);
		unlink(temp);
		free(temp);
		return -1;
	}
	free(temp);
	return 0;
}

int main(int argc, char** argv) {
	const char *input = NULL, *output = NULL, *format = NULL;
	bool raw = false;

	if (argc < 2 || strcmp(argv[1], "query") != 0) {
		usage();
	}
	for (int i = 2; i < argc; ++i) {
		/* each option once: a repeated one is more likely a mistake than a choice */
		if (strcmp(argv[i], "-f") == 0 && i + 1 < argc && !format) {
			format = argv[++i];
		} else if (strcmp(argv[i], "-i") == 0 && i + 1 < argc && !input) {
			input = argv[++i];
		} else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc && !output) {
			output = argv[++i];
		} else if (strcmp(argv[i], "--raw") == 0 && !raw) {
			raw = true;
		} else {
			usage();
		}
	}
	if (!input || !raw || !format || strcmp(format, "xml") != 0) {
		usage();
	}

	CFDataRef data = read_file(input);
	CFPropertyListFormat plist_format;
	CFErrorRef cf_error = NULL;
	CFPropertyListRef plist = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, &plist_format, &cf_error);

	if (cf_error) {
		CFRelease(cf_error);
	}
	if (!plist || plist_format != kCFPropertyListXMLFormat_v1_0) {
		fprintf(stderr, "%s: %s is not an XML property list\n", progname, input);
		return 1;
	}

	struct ent_value tree;
	uint8_t* der;
	size_t der_length;
	const char* error = NULL;

	if (ent_value_from_plist(plist, ENT_NUMBERS_DERQ, &tree, &error) || ent_der_encode(&tree, &der, &der_length, &error)) {
		fprintf(stderr, "%s: %s: %s\n", progname, input, error);
		return 1;
	}

	if (write_output(output, der, der_length) != 0) {
		return 1;
	}

	ent_value_free(&tree);
	free(der);
	CFRelease(plist);
	CFRelease(data);
	return 0;
}
