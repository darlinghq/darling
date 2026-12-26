/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Guest test for the minimal libCTGreenTeaLogger.dylib stub.
 * Verifies dlopen, all 9 exported symbols, and stub return contracts.
 */

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

typedef void *(*logger_create_fn)(void);
typedef void (*logger_destroy_fn)(void *);
typedef int (*logging_enabled_fn)(void);
typedef void *(*os_log_handle_fn)(void);

static void *load_symbol(void *handle, const char *name)
{
	void *sym;

	(void)dlerror();
	sym = dlsym(handle, name);
	if (sym == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err != NULL ? err : "returned NULL");
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/usr/lib/libCTGreenTeaLogger.dylib";
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	void *sym;
	int failures = 0;

	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "returned NULL");
		return 1;
	}

	sym = load_symbol(handle, "ct_green_tea_logger_create");
	if (sym == NULL) {
		failures++;
	} else {
		logger_create_fn create_fn = NULL;
		memcpy(&create_fn, &sym, sizeof(create_fn));
		if (create_fn() != NULL) {
			fprintf(stderr, "FAIL: ct_green_tea_logger_create() returned non-NULL\n");
			failures++;
		}
	}

	sym = load_symbol(handle, "ct_green_tea_logger_create_static");
	if (sym == NULL) {
		failures++;
	} else {
		logger_create_fn create_static_fn = NULL;
		memcpy(&create_static_fn, &sym, sizeof(create_static_fn));
		if (create_static_fn() != NULL) {
			fprintf(stderr, "FAIL: ct_green_tea_logger_create_static() returned non-NULL\n");
			failures++;
		}
	}

	sym = load_symbol(handle, "ct_green_tea_logger_destroy");
	if (sym == NULL) {
		failures++;
	} else {
		logger_destroy_fn destroy_fn = NULL;
		memcpy(&destroy_fn, &sym, sizeof(destroy_fn));
		destroy_fn(NULL);
	}

	sym = load_symbol(handle, "ct_green_tea_logging_enabled");
	if (sym == NULL) {
		failures++;
	} else {
		logging_enabled_fn enabled_fn = NULL;
		int enabled;
		memcpy(&enabled_fn, &sym, sizeof(enabled_fn));
		enabled = enabled_fn();
		if (enabled != 0) {
			fprintf(stderr, "FAIL: ct_green_tea_logging_enabled() returned %d, expected 0\n", enabled);
			failures++;
		}
	}

	sym = load_symbol(handle, "getCTGreenTeaOsLogHandle");
	if (sym == NULL) {
		failures++;
	} else {
		os_log_handle_fn log_handle_fn = NULL;
		void *actual_log;
		void *expected_log = load_symbol(RTLD_DEFAULT, "_os_log_default");
		memcpy(&log_handle_fn, &sym, sizeof(log_handle_fn));
		actual_log = log_handle_fn();
		if (actual_log == NULL) {
			fprintf(stderr, "FAIL: getCTGreenTeaOsLogHandle() returned NULL\n");
			failures++;
		}
		if (expected_log == NULL) {
			failures++;
		} else if (actual_log != NULL && actual_log != expected_log) {
			fprintf(stderr, "FAIL: getCTGreenTeaOsLogHandle() returned %p, expected %p\n",
				actual_log, expected_log);
			failures++;
		}
	}

	{
		static const char *const format_syms[] = {
			"kCTGreenTeaMessageDeleteLoggingFormat",
			"kCTGreenTeaMessageReadLoggingFormat",
			"kCTGreenTeaMessageTransmitLoggingFormat",
			"kCTGreenTeaPhoneNumberTransmitLoggingFormat"
		};
		size_t i;

		for (i = 0; i < sizeof(format_syms) / sizeof(format_syms[0]); i++) {
			sym = load_symbol(handle, format_syms[i]);
			if (sym == NULL) {
				failures++;
			} else if (*(const void *const *)sym != NULL) {
				fprintf(stderr, "FAIL: *%s is non-NULL\n", format_syms[i]);
				failures++;
			}
		}
	}

	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, err != NULL ? err : "failed");
		failures++;
	}

	if (failures != 0) {
		return 1;
	}

	printf("PASS: libctgreentealogger_test\n");
	return 0;
}
