/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * codesign: ad-hoc code signing, checking and display, for Mach-O files and bundles.
 *
 *   codesign [-f|--force] -s - [--entitlements <plist>] [-i <identifier>] [--timestamp[=none]]
 *            [--generate-entitlement-der] <path>...
 *   codesign -v|--verify [-v...] [--strict] [--deep] <path>...
 *   codesign -d|--display [-v...] [--entitlements :-] <path>...
 *
 * Only the ad-hoc identity "-" signs. A file or bundle that has entitlements gets both the XML blob and its DER form, which
 * is what the signing tool of the platform does by default. Any other option is an error rather than ignored.
 *
 * The layout of the signature is written by buildtools/adhoc-sign.c, which is compiled into this program; signature.c
 * reads and checks it, bundle.c seals the resources of a bundle.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../buildtools/adhoc-sign.h"
#include "../entitlements/entitlements-der.h"
#include "../entitlements/entitlements-plist.h"
#include "bundle.h"
#include "signature.h"

enum mode {
	MODE_SIGN,
	MODE_VERIFY,
	MODE_DISPLAY,
};

struct options {
	enum mode mode;
	bool force;
	int verbosity;
	const char* identity;
	const char* identifier;
	const char* entitlements;
	const char* sign_only;        /* the first option given that only signing has */
	const char* verify_only;      /* the first option given that only verifying has */
};

static void usage(void) {
	fprintf(stderr,
	        "usage: codesign [-f] -s - [--entitlements <plist>] [-i <identifier>] [--timestamp[=none]] [--generate-entitlement-der] <path>...\n"
	        "       codesign -v [-v...] [--strict] [--deep] <path>...\n"
	        "       codesign -d [-v...] [--entitlements :-] <path>...\n");
	exit(2);
}

static void unsupported(const char* option) {
	fprintf(stderr, "codesign: the option %s is not supported (only ad-hoc signing is: -s -)\n", option);
	exit(2);
}

/* ---- the blobs given with --entitlements ---- */

struct entitlements {
	struct adhoc_buffer xml;
	uint8_t* der;
	size_t der_length;
};

static int load_entitlements(const char* path, struct entitlements* entitlements) {
	struct stat st;
	struct ent_value tree;
	const char* error = NULL;

	memset(entitlements, 0, sizeof(*entitlements));
	if (adhoc_read_file(path, &entitlements->xml, &st) != 0) {
		return -1;
	}
	if (!adhoc_looks_like_xml_plist(entitlements->xml.data, entitlements->xml.length)) {
		fprintf(stderr, "codesign: %s is not an XML property list\n", path);
		return -1;
	}
	CFDataRef data = CFDataCreate(kCFAllocatorDefault, entitlements->xml.data, (CFIndex)entitlements->xml.length);
	CFPropertyListRef plist = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL);
	CFRelease(data);
	if (!plist) {
		fprintf(stderr, "codesign: %s cannot be parsed as a property list\n", path);
		return -1;
	}
	if (ent_value_from_plist(plist, &tree, &error) != 0 || ent_der_encode(&tree, &entitlements->der, &entitlements->der_length, &error) != 0) {
		fprintf(stderr, "codesign: %s: %s\n", path, error);
		CFRelease(plist);
		return -1;
	}
	ent_value_free(&tree);
	CFRelease(plist);
	return 0;
}

static void free_entitlements(struct entitlements* entitlements) {
	free(entitlements->xml.data);
	free(entitlements->der);
}

/* ---- signing ---- */

/* whether any image of @p data has a signature */
static bool is_signed(const struct adhoc_buffer* data) {
	struct cs_slice slices[CS_MAX_SLICES];
	char error[CS_ERROR_SIZE];
	int count = cs_slices(data->data, data->length, slices, error);

	for (int i = 0; i < count; ++i) {
		struct cs_signature signature;
		if (cs_read_signature(slices[i].data, slices[i].length, &signature, error) != 1) {
			return true;
		}
	}
	return false;
}

/* signs the file at @p path into @p out, which is released by the caller; 0, or -1 after a message */
static int sign_to_buffer(const char* path, const char* identifier, const struct adhoc_slots* slots, bool force, struct adhoc_buffer* out, struct stat* st) {
	struct adhoc_buffer in = { 0 };
	int result = -1;

	if (adhoc_read_file(path, &in, st) != 0) {
		return -1;
	}
	if (is_signed(&in)) {
		if (!force) {
			fprintf(stderr, "%s: is already signed\n", path);
			goto done;
		}
		fprintf(stderr, "%s: replacing existing signature\n", path);
	}
	switch (adhoc_sign_buffer(path, in.data, in.length, identifier, slots, out)) {
		case 0:
			result = 0;
			break;
		case 1:
			fprintf(stderr, "%s: cannot sign: not a Mach-O image or a bundle\n", path);
			break;
		default:
			break;
	}

done:
	free(in.data);
	return result;
}

static int sign_path(const char* path, const struct options* options, const struct entitlements* entitlements) {
	struct bundle bundle;
	char error[BUNDLE_ERROR_SIZE];
	struct adhoc_slots slots = { 0 };
	struct adhoc_buffer signed_file = { 0 }, resources = { 0 };
	struct stat st;
	uint8_t info_hash[32], resources_hash[32];
	int opened = bundle_open(path, &bundle, error);
	int result = -1;

	if (opened < 0) {
		fprintf(stderr, "codesign: %s\n", error);
		return -1;
	}
	if (entitlements) {
		slots.entitlements = entitlements->xml.data;
		slots.entitlements_length = entitlements->xml.length;
		slots.der_entitlements = entitlements->der;
		slots.der_entitlements_length = entitlements->der_length;
	}

	if (opened == 1) {
		const char* slash = strrchr(path, '/');

		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
			fprintf(stderr, "%s: bundle format unrecognized, invalid, or unsuitable\n", path);
			return -1;
		}
		if (sign_to_buffer(path, options->identifier ? options->identifier : slash ? slash + 1 : path, &slots, options->force, &signed_file, &st) == 0) {
			result = adhoc_write_file(path, &signed_file, &st);
		}
		free(signed_file.data);
		return result;
	}

	/*
	 * The executable's signature holds the hashes of Info.plist and of the sealed resources, so it is made last; but nothing is written
	 * until it has been made, so that a failure leaves the bundle as it was.
	 */
	if (bundle_info_plist_hash(&bundle, info_hash, error) != 0 || bundle_seal(&bundle, &resources, resources_hash, error) != 0) {
		fprintf(stderr, "%s: %s\n", path, error);
		return -1;
	}
	slots.info_plist_hash = info_hash;
	slots.resources_hash = resources_hash;
	if (sign_to_buffer(bundle.executable, options->identifier ? options->identifier : bundle.identifier, &slots, options->force, &signed_file, &st) == 0) {
		if (bundle_write_resources(&bundle, &resources, error) != 0) {
			fprintf(stderr, "%s: %s\n", path, error);
		} else {
			result = adhoc_write_file(bundle.executable, &signed_file, &st);
			if (result != 0) {
				fprintf(stderr, "%s: the new CodeResources is written but the executable is not: sign again with --force\n", path);
			}
		}
	}
	free(signed_file.data);
	free(resources.data);
	return result;
}

/* ---- the command line ---- */

static const char* option_value(int argc, char** argv, int* i, const char* option) {
	if (*i + 1 >= argc) {
		fprintf(stderr, "codesign: %s needs a value\n", option);
		usage();
	}
	return argv[++*i];
}

int main(int argc, char** argv) {
	struct options options = { .mode = MODE_SIGN };
	bool have_paths = false;
	int first_path = argc;

	adhoc_progname = "codesign";
	for (int i = 1; i < argc; ++i) {
		const char* arg = argv[i];

		if (strcmp(arg, "--") == 0) {
			first_path = i + 1;
			break;
		}
		if (arg[0] != '-' || arg[1] == '\0') {
			first_path = i;
			break;
		}
		if (arg[1] == '-') {
			if (strcmp(arg, "--force") == 0) {
				options.force = true;
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--sign") == 0) {
				options.identity = option_value(argc, argv, &i, arg);
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--entitlements") == 0) {
				options.entitlements = option_value(argc, argv, &i, arg);
			} else if (strcmp(arg, "--identifier") == 0) {
				options.identifier = option_value(argc, argv, &i, arg);
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--timestamp=none") == 0 || strcmp(arg, "--timestamp") == 0 || strcmp(arg, "--generate-entitlement-der") == 0) {
				/* an ad-hoc signature has no timestamp, and the DER form is written whenever there are entitlements */
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--verify") == 0) {
				options.mode = MODE_VERIFY;
			} else if (strcmp(arg, "--display") == 0) {
				options.mode = MODE_DISPLAY;
			} else if (strcmp(arg, "--verbose") == 0) {
				++options.verbosity;
			} else if (strcmp(arg, "--strict") == 0 || strcmp(arg, "--deep") == 0) {
				/* what is checked is always the whole bundle, nested code included; signing does not go into nested code */
				options.verify_only = options.verify_only ? options.verify_only : arg;
			} else {
				unsupported(arg);
			}
			continue;
		}
		for (const char* c = arg + 1; *c; ++c) {
			switch (*c) {
				case 'f':
					options.force = true;
					options.sign_only = options.sign_only ? options.sign_only : "-f";
					break;
				case 'v':
					if (options.mode == MODE_SIGN && !options.identity) {
						options.mode = MODE_VERIFY;
					} else {
						++options.verbosity;
					}
					break;
				case 'd':
					options.mode = MODE_DISPLAY;
					break;
				case 's':
				case 'i':
					if (c[1]) {
						usage();
					}
					*(*c == 's' ? &options.identity : &options.identifier) = option_value(argc, argv, &i, arg);
					options.sign_only = options.sign_only ? options.sign_only : *c == 's' ? "-s" : "-i";
					break;
				default:
					unsupported(arg);
			}
		}
	}

	if (first_path < argc) {
		have_paths = true;
	}
	if (!have_paths || (options.mode == MODE_SIGN && !options.identity)) {
		usage();
	}
	if (options.mode == MODE_SIGN && options.verify_only) {
		unsupported(options.verify_only);
	}
	if (options.mode != MODE_SIGN && (options.sign_only || (options.entitlements && options.mode == MODE_VERIFY))) {
		fprintf(stderr, "codesign: %s only goes with signing\n", options.sign_only ? options.sign_only : "--entitlements");
		return 2;
	}
	if (options.mode == MODE_SIGN && strcmp(options.identity, "-") != 0) {
		fprintf(stderr, "codesign: only the ad-hoc identity \"-\" can sign\n");
		return 1;
	}

	struct entitlements entitlements;
	bool have_entitlements = false;
	if (options.mode == MODE_SIGN && options.entitlements) {
		if (load_entitlements(options.entitlements, &entitlements) != 0) {
			return 1;
		}
		have_entitlements = true;
	}

	int status = 0;
	for (int i = first_path; i < argc; ++i) {
		int result;

		switch (options.mode) {
			case MODE_SIGN:
				result = sign_path(argv[i], &options, have_entitlements ? &entitlements : NULL);
				break;
			default:
				unsupported(options.mode == MODE_VERIFY ? "--verify" : "--display");
				result = 1;
				break;
		}
		if (result != 0) {
			status = 1;
		}
	}
	if (have_entitlements) {
		free_entitlements(&entitlements);
	}
	return status;
}
