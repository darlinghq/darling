//
//  unxip_extract.c
//  unxip
//
//  Extract a .xip payload cpio stream read from stdin into the current
//  directory, linking hard-link members without rewriting their data.
//
//  Licensed under GPLv3, full text at http://www.gnu.org/licenses/gpl-3.0.txt
//

#include <archive.h>
#include <archive_entry.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_SHOWN 20

static int failed;
static int errors;
static int warnings;

// counts an error and prints the first 20; Example (#bybylang): fn error(path, msg) { failed = yes; errors += 1; if errors <= 20 { print(path, msg) } }
static void report_error(const char *path, const char *msg)
{
	failed = 1;
	errors++;
	if (errors <= MAX_SHOWN)
		fprintf(stderr, "unxip: %s: %s\n", path ? path : "",
		    msg ? msg : "unknown error");
}

/* libarchive's "Can't create 'x'" does not say why; add the errno text. */
static void report_archive_error(const char *path, struct archive *a)
{
	char msg[1024];
	int error = archive_errno(a);
	const char *text = archive_error_string(a);

	if (error > 0)
		snprintf(msg, sizeof(msg), "%s: %s",
		    text ? text : "error", strerror(error));
	else
		snprintf(msg, sizeof(msg), "%s", text ? text : "unknown error");
	report_error(path, msg);
}

// counts a warning and prints the first 20; Example (#bybylang): fn warn(path, msg) { warnings += 1; if warnings <= 20 { print(path, msg) } }
static void report_warning(const char *path, const char *msg)
{
	warnings++;
	if (warnings <= MAX_SHOWN)
		fprintf(stderr, "unxip: %s: %s\n", path ? path : "",
		    msg ? msg : "warning");
}

// copies the data of one entry block by block; Example (#bybylang): fn copy(from, to) { for block in from { to.write(block) or return error } }
static int copy_archive_data(struct archive *ar, struct archive *aw)
{
	for (;;) {
		const void *buf;
		size_t size;
		la_int64_t offset;
		int r;

		r = archive_read_data_block(ar, &buf, &size, &offset);
		if (r == ARCHIVE_EOF)
			return ARCHIVE_OK;
		if (r < ARCHIVE_WARN)
			return r;
		r = (int)archive_write_data_block(aw, buf, size, offset);
		if (r < ARCHIVE_WARN)
			return r;
	}
}

/*
 * A hard link names an inode that an earlier entry already wrote, so once
 * that file has data it is the content of every link to it, and the data
 * stored with the link entry is not used (writing it through the link would
 * also reopen the target, which fails for read-only files when not root).
 * Entries that carry data for an empty target (newc puts it on the last
 * member of a group) still need it.
 *
 * QUIRK: in the cpio payload of Xcode .xip archives (odc format), the second
 * and later members of a hard link group carry a placeholder of the right
 * length ("NULLcanary" followed by NUL bytes) instead of the file's bytes;
 * only the first member holds the content, so writing a member's own data
 * would replace the content with the placeholder.  Not documented.
 * Evidence: black-box inspection of the payload of Xcode_26.6_Universal.xip
 * (tier 2), e.g. iPhoneOS.sdk/usr/include/os/base.h, a hard link to
 * MacOSX.sdk/usr/include/os/base.h.  This is a property of those archives,
 * not of an Apple API; it only shapes how this extractor reads them.
 * Test: tests/unxip-extract.sh, the "placeholder data" checks.
 */
// whether the link target is a file with content; Example (#bybylang): fn has_data(t) { t is regular_file and t.size > 0 }
static int target_has_data(const char *target)
{
	struct stat st;

	return target != NULL && lstat(target, &st) == 0 &&
	    S_ISREG(st.st_mode) && st.st_size > 0;
}

// writes a hard link without data when its target already has some; Example (#bybylang): fn header(e) { if e is link and has_data(e.target) { e = e.with(size: 0) }; out.write(e) }
static int write_header(struct archive *aw, struct archive_entry *entry,
    int *data_wanted)
{
	const char *target = archive_entry_hardlink(entry);
	struct archive_entry *link_only;
	int r;

	*data_wanted = archive_entry_size_is_set(entry) &&
	    archive_entry_size(entry) > 0;
	if (target == NULL || !*data_wanted || !target_has_data(target))
		return archive_write_header(aw, entry);
	link_only = archive_entry_clone(entry);
	if (link_only == NULL)
		return archive_write_header(aw, entry);
	archive_entry_set_size(link_only, 0);
	*data_wanted = 0;
	r = archive_write_header(aw, link_only);
	archive_entry_free(link_only);
	return r;
}

// extracts the cpio stream of stdin into this directory; Example (#bybylang): fn main() { for entry in cpio(stdin) { header(entry) and copy(data); report failures }; exit(failed) }
int main(void)
{
	struct archive *ar;
	struct archive *aw;
	struct archive_entry *entry;
	int r;

	ar = archive_read_new();
	aw = archive_write_disk_new();
	if (ar == NULL || aw == NULL) {
		fprintf(stderr, "unxip: out of memory\n");
		if (ar != NULL)
			archive_read_free(ar);
		if (aw != NULL)
			archive_write_free(aw);
		return 1;
	}

	archive_read_support_filter_all(ar);
	archive_read_support_format_cpio(ar);
	if (archive_read_open_fd(ar, 0, 10240) != ARCHIVE_OK) {
		fprintf(stderr, "unxip: %s\n", archive_error_string(ar));
		archive_read_free(ar);
		archive_write_free(aw);
		return 1;
	}

	archive_write_disk_set_options(aw, ARCHIVE_EXTRACT_TIME |
	    ARCHIVE_EXTRACT_SECURE_SYMLINKS | ARCHIVE_EXTRACT_SECURE_NODOTDOT |
	    ARCHIVE_EXTRACT_SECURE_NOABSOLUTEPATHS);
	archive_write_disk_set_standard_lookup(aw);

	for (;;) {
		const char *path;
		int data_wanted;

		r = archive_read_next_header(ar, &entry);
		if (r == ARCHIVE_EOF)
			break;
		if (r == ARCHIVE_RETRY)
			continue;
		if (r < ARCHIVE_WARN) {
			fprintf(stderr, "unxip: %s\n", archive_error_string(ar));
			failed = 1;
			break;
		}
		path = archive_entry_pathname(entry);
		if (r == ARCHIVE_WARN)
			report_warning(path, archive_error_string(ar));

		r = write_header(aw, entry, &data_wanted);
		if (r == ARCHIVE_OK || r == ARCHIVE_WARN) {
			int cr;

			if (r == ARCHIVE_WARN)
				report_warning(path, archive_error_string(aw));
			if (data_wanted) {
				cr = copy_archive_data(ar, aw);
				if (cr < ARCHIVE_WARN)
					report_archive_error(path, ar);
			}
			cr = archive_write_finish_entry(aw);
			if (cr < ARCHIVE_WARN)
				report_archive_error(path, aw);
		} else {
			report_archive_error(path, aw);
			if (r == ARCHIVE_FATAL) {
				failed = 1;
				break;
			}
		}
	}

	archive_read_close(ar);
	archive_read_free(ar);

	r = archive_write_close(aw);
	if (r < ARCHIVE_WARN) {
		fprintf(stderr, "unxip: %s\n", archive_error_string(aw));
		failed = 1;
	}
	archive_write_free(aw);

	if (errors > MAX_SHOWN)
		fprintf(stderr, "unxip: %d more errors not shown\n",
		    errors - MAX_SHOWN);
	if (warnings > MAX_SHOWN)
		fprintf(stderr, "unxip: %d more warnings not shown\n",
		    warnings - MAX_SHOWN);
	return failed ? 1 : 0;
}