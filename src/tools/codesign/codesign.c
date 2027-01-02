/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * codesign: code signing, checking and display, for Mach-O files and bundles.
 *
 *   codesign [-f|--force] -s <identity> [--keychain <file>] [--entitlements <plist>] [-i <identifier>] [--timestamp[=none]]
 *            [--generate-entitlement-der] [--strip-disallowed-xattrs] [--preserve-metadata[=list]] [-o flags] <path>...
 *   codesign -v|--verify [-v...] [--strict] [--deep] [-R=<requirement>|-R <file>] <path>|[+]<pid>...
 *   codesign -d|--display [-v...] [--entitlements :-] <path>|[+]<pid>...
 *
 * Ad-hoc signing uses identity "-". Certificate signing uses an identity in a keychain. Entitlements include the XML and DER forms, which
 * is what the signing tool of the platform does by default. Any other option is an error rather than ignored.
 *
 * The layout of the signature is written by buildtools/adhoc-sign.c, which is compiled into this program; signature.c
 * reads and checks it, bundle.c seals the resources of a bundle.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <Security/CSCommonPriv.h>
#include <ctype.h>
#include <errno.h>
#include <fts.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>

#include "../../buildtools/adhoc-sign.h"
#include "../entitlements/entitlements-der.h"
#include "../entitlements/entitlements-plist.h"
#include "bundle.h"
#include "certificate.h"
#include "signature.h"

enum mode {
	MODE_SIGN,
	MODE_VERIFY,
	MODE_DISPLAY,
};

struct options {
	enum mode mode;
	bool force;
	long verbosity;
	uint32_t code_flags;
	uint32_t preserve_metadata;
	bool preserve_all_metadata;
	bool preserve_constraints;    /* launch-constraints or library-constraints was listed */
	bool strip_disallowed_xattrs;
	const char* identity;
	const char* identifier;
	const char* keychain;
	int timestamp;                /* -1 uses the platform default */
	const char* entitlements;
	const char* sign_only;        /* the first option given that only signing has */
	const char* verify_only;      /* the first option given that only verifying has */
	const char* requirement_source;
	SecRequirementRef requirement;
};

static void usage(void) {
	fprintf(stderr,
	        "usage: codesign [-f] -s <identity> [--keychain <file>] [--entitlements <plist>] [-i <identifier>] [--timestamp[=none]] [--generate-entitlement-der] [--strip-disallowed-xattrs] [--preserve-metadata[=list]] [-o flags] <path>...\n"
	        "       codesign -v [-v...] [--strict] [--deep] [-R=<requirement>|-R <file>] <path>|[+]<pid>...\n"
	        "       codesign -d [-v...] [--entitlements :-] <path>|[+]<pid>...\n");
	exit(2);
}

static void unsupported(const char* option) {
	fprintf(stderr, "codesign: the option %s is not supported\n", option);
	exit(2);
}

/* stands for the launch and library constraints in the field table; the signer has no bit for them */
#define PRESERVE_CONSTRAINTS 0x80000000u

static uint32_t parse_preserved_metadata(const char* list, bool* constraints) {
	static const struct {
		const char* name;
		uint32_t value;
	} fields[] = {
		{ "identifier", kSecCodeSignerPreserveIdentifier },
		{ "entitlements", kSecCodeSignerPreserveEntitlements },
		{ "flags", kSecCodeSignerPreserveFlags },
		{ "requirements", kSecCodeSignerPreserveRequirements },
		{ "resource-rules", kSecCodeSignerPreserveResourceRules },
		{ "runtime", kSecCodeSignerPreserveRuntime },
		{ "launch-constraints", PRESERVE_CONSTRAINTS },
		{ "library-constraints", PRESERVE_CONSTRAINTS },
	};
	*constraints = false;
	if (!list) {
		uint32_t bits = 0;
		for (size_t i = 0; i < sizeof(fields) / sizeof(*fields); ++i)
			bits |= fields[i].value;
		return bits & ~PRESERVE_CONSTRAINTS;
	}
	/* QUIRK: An explicit empty list preserves only the identifier. Observed
	 * on macOS 26.7.3 by guest-preserve-metadata-test.sh. */
	if (!*list)
		return kSecCodeSignerPreserveIdentifier;

	uint32_t bits = 0;
	while (list) {
		const char* comma = strchr(list, ',');
		size_t length = comma ? (size_t)(comma - list) : strlen(list);
		size_t index = 0;
		while (index < sizeof(fields) / sizeof(*fields) && strncmp(list, fields[index].name, length) != 0)
			++index;
		if (!length || index == sizeof(fields) / sizeof(*fields))
			unsupported("--preserve-metadata field");
		bits |= fields[index].value;
		list = comma ? comma + 1 : NULL;
	}
	*constraints = (bits & PRESERVE_CONSTRAINTS) != 0;
	return bits & ~PRESERVE_CONSTRAINTS;
}

static void set_code_flags(struct options* options, const char* list) {
	uint32_t bits = 0;
	if (*list >= '0' && *list <= '9') {
		char* end;
		errno = 0;
		unsigned long long number = strtoull(list, &end, 0);
		if (*end || errno == ERANGE || number > UINT32_MAX)
			unsupported("--options flag word");
		bits = (uint32_t)number;
	} else {
		while (list) {
			const char* comma = strchr(list, ',');
			size_t length = comma ? (size_t)(comma - list) : strlen(list);
			const SecCodeDirectoryFlagTable* flag = kSecCodeDirectoryFlagTable;
			while (flag->name && (!flag->signable || strlen(flag->name) != length || strncmp(list, flag->name, length) != 0))
				++flag;
			if (!flag->name)
				unsupported("--options flag");
			bits |= flag->value;
			list = comma ? comma + 1 : NULL;
		}
	}
	options->code_flags = bits;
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
	if (ent_value_from_plist(plist, ENT_NUMBERS_INTEGERS_ONLY, &tree, &error) != 0 || ent_der_encode(&tree, &entitlements->der, &entitlements->der_length, &error) != 0) {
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

static int strip_disallowed_attributes(const char* path) {
	static const char* const names[] = { XATTR_FINDERINFO_NAME, XATTR_RESOURCEFORK_NAME };

	for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
		if (getxattr(path, names[i], NULL, 0, 0, XATTR_NOFOLLOW) < 0) {
			if (errno == ENOATTR || errno == ENOTSUP) {
				continue;
			}
		} else if (removexattr(path, names[i], XATTR_NOFOLLOW) == 0 || errno == ENOATTR) {
			continue;
		}
		fprintf(stderr, "%s: cannot strip %s: %s\n", path, names[i], strerror(errno));
		return -1;
	}
	return 0;
}

static int strip_signing_attributes(const char* path) {
	struct stat st;
	if (lstat(path, &st) != 0) {
		fprintf(stderr, "%s: %s\n", path, strerror(errno));
		return -1;
	}
	if (!S_ISDIR(st.st_mode)) {
		return strip_disallowed_attributes(path);
	}

	char* const paths[] = { (char*)path, NULL };
	FTS* walk = fts_open(paths, FTS_PHYSICAL | FTS_NOCHDIR, NULL);
	if (!walk) {
		fprintf(stderr, "%s: cannot walk bundle for signing: %s\n", path, strerror(errno));
		return -1;
	}

	int result = 0;
	for (;;) {
		errno = 0;
		FTSENT* entry = fts_read(walk);
		if (!entry) {
			if (errno) {
				fprintf(stderr, "%s: cannot walk bundle for signing: %s\n", path, strerror(errno));
				result = -1;
			}
			break;
		}
		if (entry->fts_info == FTS_ERR || entry->fts_info == FTS_DNR || entry->fts_info == FTS_NS) {
			fprintf(stderr, "%s: cannot walk bundle for signing: %s\n", entry->fts_path, strerror(entry->fts_errno));
			result = -1;
			break;
		}
		/* Restrict sideband data on the bundle root and regular files. */
		if ((entry->fts_info == FTS_F || (entry->fts_info == FTS_D && entry->fts_level == 0)) &&
		    strip_disallowed_attributes(entry->fts_accpath) != 0) {
			result = -1;
			break;
		}
	}
	fts_close(walk);
	return result;
}

static int check_preserved_signature(const char* path, const struct adhoc_buffer* contents) {
	struct cs_slice slices[CS_MAX_SLICES];
	char error[CS_ERROR_SIZE];
	int count = cs_slices(contents->data, contents->length, slices, error);
	if (count < 0) {
		fprintf(stderr, "%s: %s\n", path, error);
		return -1;
	}
	for (int i = 0; i < count; ++i) {
		struct cs_signature signature;
		if (cs_read_signature(slices[i].data, slices[i].length, &signature, error) < 0) {
			fprintf(stderr, "%s: cannot check existing metadata: %s\n", path, error);
			return -1;
		}
		if (signature.has_constraints) {
			fprintf(stderr, "%s: this signer cannot preserve launch or library constraints\n", path);
			return -1;
		}
	}
	return 0;
}

static int certificate_sign_path(const char* path, SecCodeSignerRef signer, const struct options* options) {
	if (!options->force || options->preserve_all_metadata || options->preserve_constraints) {
		struct bundle bundle;
		char error[BUNDLE_ERROR_SIZE];
		int opened = bundle_open(path, &bundle, error);
		if (opened < 0) {
			fprintf(stderr, "codesign: %s\n", error);
			return -1;
		}
		struct adhoc_buffer contents = { 0 };
		struct stat st;
		if (adhoc_read_file(opened == 0 ? bundle.executable : path, &contents, &st) != 0)
			return -1;
		int result = 0;
		if (!options->force && is_signed(&contents)) {
			fprintf(stderr, "%s: is already signed\n", path);
			result = -1;
		} else if (options->preserve_all_metadata || options->preserve_constraints) {
			result = check_preserved_signature(path, &contents);
		}
		free(contents.data);
		if (result)
			return result;
	}
	return certificate_sign(signer, path, options->strip_disallowed_xattrs ? strip_signing_attributes : NULL);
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
		if (sign_to_buffer(path, options->identifier ? options->identifier : slash ? slash + 1 : path, &slots, options->force, &signed_file, &st) == 0 &&
		    (!options->strip_disallowed_xattrs || strip_signing_attributes(path) == 0)) {
			result = adhoc_write_file(path, &signed_file, &st, options->strip_disallowed_xattrs);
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
	if (sign_to_buffer(bundle.executable, options->identifier ? options->identifier : bundle.identifier, &slots, options->force, &signed_file, &st) == 0 &&
	    (!options->strip_disallowed_xattrs || strip_signing_attributes(bundle.root) == 0)) {
		if (bundle_write_resources(&bundle, &resources, error) != 0) {
			fprintf(stderr, "%s: %s\n", path, error);
		} else {
			result = adhoc_write_file(bundle.executable, &signed_file, &st, options->strip_disallowed_xattrs);
			if (result != 0) {
				fprintf(stderr, "%s: the new CodeResources is written but the executable is not: sign again with --force\n", path);
			}
		}
	}
	free(signed_file.data);
	free(resources.data);
	return result;
}

/* ---- running processes ---- */

/*
 * The process that @p argument stands for, or 0 if it is a path. What begins with a decimal digit, or with a '+' and a digit, is always a process,
 * also if there is a file with that name; only 0 is not. Text after the number and numbers that are too large give a process that does not exist.
 */
static pid_t process_argument(const char* argument) {
	const char* digits = argument + (*argument == '+');
	char* end;
	if (!isdigit((unsigned char)*digits))
		return 0;
	long number = strtol(digits, &end, 10);
	return number && (*end || number > INT_MAX) ? INT_MAX : (pid_t)number;
}

/* ---- verifying ---- */

#define REQUIREMENT_FAILED 3   /* the documented exit status when only the requirement of -R is not satisfied */

/* 0, REQUIREMENT_FAILED, or -1; the last two after a message */
static int verify_path(const char* path, const struct options* options) {
	struct code_hashes hashes;
	char error[BUNDLE_ERROR_SIZE];
	struct stat st;
	pid_t pid = process_argument(path);

	if (pid) {
		/*
		 * On macOS a '+' leaves out the file and checks the signature in the memory of the process. The kernel layer does not
		 * hand that out here, so the file is checked in both cases.
		 */
		int valid = certificate_verify_process(path, pid, options->verbosity > 0, options->requirement);
		return valid == 0 ? REQUIREMENT_FAILED : valid < 0 ? -1 : 0;
	}
	if (stat(path, &st) != 0) {
		fprintf(stderr, "%s: %s\n", path, strerror(errno));
		return -1;
	}
	if (code_verify(path, &hashes, error) != 0) {
		fprintf(stderr, "%s\n", error);
		return -1;
	}
	int satisfied = options->requirement ? certificate_test_requirement(path, options->requirement) : 1;
	if (satisfied < 0) {
		return -1;
	}
	if (options->verbosity) {
		fprintf(stderr, "%s: valid on disk\n%s: satisfies its Designated Requirement\n", path, path);
	}
	if (!satisfied) {
		fprintf(stderr, "test-requirement: code failed to satisfy specified code requirement(s)\n");
		return REQUIREMENT_FAILED;
	}
	if (options->verbosity && options->requirement) {
		fprintf(stderr, "%s: explicit requirement satisfied\n", path);
	}
	return 0;
}

/* ---- display ---- */

static const char* architecture(uint32_t cputype) {
	switch (cputype) {
		case 0x0100000c:
			return "arm64";
		case 0x01000007:
			return "x86_64";
		case 7:
			return "i386";
		case 12:
			return "arm";
		default:
			return "unknown";
	}
}

static void print_flags(uint32_t flags) {
	static const struct { uint32_t bit; const char* name; } names[] = { { 0x2, "adhoc" }, { 0x10000, "runtime" }, { 0x20000, "linker-signed" } };
	bool first = true;

	fprintf(stderr, "0x%x(", flags);
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
		if (flags & names[i].bit) {
			fprintf(stderr, "%s%s", first ? "" : ",", names[i].name);
			first = false;
		}
	}
	fprintf(stderr, ")");
}

static int display_path(const char* path, const struct options* options) {
	char process_path[PATH_MAX];
	pid_t pid = process_argument(path);

	if (pid) {
		/* a '+' asks for what is running, which the file only shows if it is still the same code */
		if (*path == '+' && certificate_verify_process(path, pid, false, NULL) < 0)
			return -1;
		if (certificate_process_path(path, pid, process_path) != 0)
			return -1;
		path = process_path;
	}

	struct bundle bundle;
	char error[BUNDLE_ERROR_SIZE];
	int opened = bundle_open(path, &bundle, error);
	const char* executable = opened == 0 ? bundle.executable : path;
	struct adhoc_buffer data = { 0 };
	struct stat st;
	struct cs_slice slices[CS_MAX_SLICES];
	char cs_error[CS_ERROR_SIZE];
	int result = -1;

	if (opened < 0) {
		fprintf(stderr, "codesign: %s\n", error);
		return -1;
	}
	if (adhoc_read_file(executable, &data, &st) != 0) {
		return -1;
	}
	int count = cs_slices(data.data, data.length, slices, cs_error);
	if (count <= 0) {
		fprintf(stderr, "%s: %s\n", path, count < 0 ? cs_error : "not a Mach-O image or a bundle");
		goto done;
	}
	for (int i = 0; i < count; ++i) {
		struct cs_signature signature;
		uint8_t cdhash[20];
		int read = cs_read_signature(slices[i].data, slices[i].length, &signature, cs_error);

		if (read == 1) {
			fprintf(stderr, "%s: code object is not signed at all\n", path);
			goto done;
		}
		if (read != 0) {
			fprintf(stderr, "%s: %s\n", path, cs_error);
			goto done;
		}
		if (options->entitlements) {
			/* `--entitlements :-` writes the XML entitlements to standard output, as they are in the file */
			if (signature.entitlements) {
				fwrite(signature.entitlements + 8, 1, signature.entitlements_length - 8, stdout);
			}
			continue;
		}
		cs_cdhash(&signature, cdhash);
		fprintf(stderr, "Executable=%s\nIdentifier=%s\nFormat=%sMach-O %s (%s)\n", executable, signature.identifier, opened == 0 ? "app bundle with " : "", count > 1 ? "slice of a universal file" : "thin", architecture(slices[i].cputype));
		fprintf(stderr, "CodeDirectory v=%x size=%zu flags=", signature.cd_version, signature.cd_length);
		print_flags(signature.cd_flags);
		fprintf(stderr, " hashes=%u+%u location=embedded\nHash type=sha256 size=32\nCDHash=", signature.code_slots, signature.special_slots);
		for (int b = 0; b < 20; ++b) {
			fprintf(stderr, "%02x", cdhash[b]);
		}
		fprintf(stderr, "\nSignature=%s\n", signature.has_cms ? "certificate" : "adhoc");
		if (options->verbosity > 0) {
			if (signature.has_cms)
				certificate_display(path, (size_t)(slices[i].data - data.data), options->verbosity >= 2);
			else
				fprintf(stderr, "TeamIdentifier=not set\n");
		}
		fprintf(stderr, "Info.plist=%s\n", cs_info_hash(&signature) ? "bound" : "not bound");
		fprintf(stderr, "Sealed Resources=%s\n", cs_resources_hash(&signature) ? "version=2" : "none");
		if (signature.requirements) {
			const uint8_t* blob = signature.requirements;
			uint32_t requirement_count = ((uint32_t)blob[8] << 24) | ((uint32_t)blob[9] << 16) | ((uint32_t)blob[10] << 8) | blob[11];
			fprintf(stderr, "Internal requirements count=%u size=%zu\n", requirement_count, signature.requirements_length);
		}
	}
	result = 0;

done:
	free(data.data);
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
	struct options options = { .mode = MODE_SIGN, .timestamp = -1 };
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
			} else if (strcmp(arg, "--keychain") == 0) {
				options.keychain = option_value(argc, argv, &i, arg);
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--timestamp=none") == 0 || strcmp(arg, "--timestamp") == 0) {
				options.timestamp = strcmp(arg, "--timestamp") == 0;
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--generate-entitlement-der") == 0) {
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--preserve-metadata") == 0 ||
			           strncmp(arg, "--preserve-metadata=", sizeof("--preserve-metadata=") - 1) == 0) {
				options.preserve_all_metadata = strcmp(arg, "--preserve-metadata") == 0;
				options.preserve_metadata = parse_preserved_metadata(options.preserve_all_metadata ?
					NULL : arg + sizeof("--preserve-metadata=") - 1, &options.preserve_constraints);
				options.sign_only = options.sign_only ? options.sign_only : "--preserve-metadata";
			} else if (strcmp(arg, "--options") == 0) {
				set_code_flags(&options, option_value(argc, argv, &i, arg));
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strncmp(arg, "--options=", sizeof("--options=") - 1) == 0) {
				set_code_flags(&options, arg + sizeof("--options=") - 1);
				options.sign_only = options.sign_only ? options.sign_only : "--options";
			} else if (strcmp(arg, "--strip-disallowed-xattrs") == 0) {
				options.strip_disallowed_xattrs = true;
				options.sign_only = options.sign_only ? options.sign_only : arg;
			} else if (strcmp(arg, "--verify") == 0) {
				options.mode = MODE_VERIFY;
			} else if (strcmp(arg, "--display") == 0) {
				options.mode = MODE_DISPLAY;
			} else if (strcmp(arg, "--verbose") == 0) {
				if (options.verbosity < LONG_MAX)
					++options.verbosity;
			} else if (strncmp(arg, "--verbose=", sizeof("--verbose=") - 1) == 0) {
				options.verbosity = strtol(arg + sizeof("--verbose=") - 1, NULL, 10);
			} else if (strcmp(arg, "--test-requirement") == 0) {
				options.requirement_source = option_value(argc, argv, &i, arg);
				options.verify_only = options.verify_only ? options.verify_only : arg;
			} else if (strncmp(arg, "--test-requirement=", sizeof("--test-requirement=") - 1) == 0) {
				options.requirement_source = arg + sizeof("--test-requirement=") - 1;
				options.verify_only = options.verify_only ? options.verify_only : "--test-requirement";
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
						if (options.verbosity < LONG_MAX)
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
				case 'o':
					if (c[1])
						usage();
					set_code_flags(&options, option_value(argc, argv, &i, "-o"));
					options.sign_only = options.sign_only ? options.sign_only : "-o";
					break;
				case 'R':
					options.requirement_source = c[1] ? c + 1 : option_value(argc, argv, &i, "-R");
					options.verify_only = options.verify_only ? options.verify_only : "-R";
					c += strlen(c) - 1;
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
	if (options.mode == MODE_SIGN && options.keychain && strcmp(options.identity, "-") == 0) {
		fprintf(stderr, "codesign: --keychain requires a certificate identity\n");
		return 2;
	}
	if (options.mode == MODE_DISPLAY && options.entitlements && strcmp(options.entitlements, ":-") != 0) {
		unsupported("--entitlements with a value other than :-");
	}

	struct entitlements entitlements;
	bool have_entitlements = false;
	if (options.mode == MODE_SIGN && options.entitlements) {
		if (load_entitlements(options.entitlements, &entitlements) != 0) {
			free_entitlements(&entitlements);
			return 1;
		}
		have_entitlements = true;
	}

	if (options.mode == MODE_VERIFY && options.requirement_source) {
		options.requirement = certificate_create_requirement(options.requirement_source);
		if (!options.requirement)
			return 1;
	}

	SecCodeSignerRef signer = NULL;
	if (options.mode == MODE_SIGN &&
	    (strcmp(options.identity, "-") != 0 || options.preserve_metadata || options.code_flags)) {
		signer = certificate_create_signer(options.identity, options.keychain, options.identifier, options.timestamp,
			have_entitlements ? entitlements.xml.data : NULL, have_entitlements ? entitlements.xml.length : 0,
			/* QUIRK: A zero option word allows inherited flags. Observed on
			 * macOS 26.7.3 by guest-preserve-metadata-test.sh. */
			options.preserve_metadata, options.code_flags ? &options.code_flags : NULL);
		if (!signer) {
			if (have_entitlements)
				free_entitlements(&entitlements);
			return 1;
		}
	}

	int status = 0;
	for (int i = first_path; i < argc; ++i) {
		int result;

		switch (options.mode) {
			case MODE_SIGN: {
				const char* path = argv[i];
				char resolved[PATH_MAX];
				struct stat st;
				if (options.strip_disallowed_xattrs && lstat(path, &st) == 0 && S_ISLNK(st.st_mode)) {
					if (!realpath(path, resolved)) {
						fprintf(stderr, "%s: %s\n", path, strerror(errno));
						result = -1;
						break;
					}
					path = resolved;
				}
				result = signer ? certificate_sign_path(path, signer, &options) :
					sign_path(path, &options, have_entitlements ? &entitlements : NULL);
				break;
			}
			case MODE_VERIFY:
				result = verify_path(argv[i], &options);
				break;
			default:
				result = display_path(argv[i], &options);
				break;
		}
		if (result == REQUIREMENT_FAILED && status == 0) {
			status = REQUIREMENT_FAILED;
		} else if (result != 0 && result != REQUIREMENT_FAILED) {
			status = 1;
		}
	}
	if (options.requirement)
		CFRelease(options.requirement);
	if (signer)
		CFRelease(signer);
	if (have_entitlements) {
		free_entitlements(&entitlements);
	}
	return status;
}
