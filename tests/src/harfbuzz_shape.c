/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Runs the shaping tests that come with HarfBuzz through the copy built into Darling. Usage:
//     harfbuzz_shape <directory with fonts/ and tests/> <test file name>...
// A line of a test file is "font;options;code points;expected glyphs"; lines with options are left out, as they are
// options of HarfBuzz's command line tool. Their number is printed with the result.
#include <hb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed, failed, skipped;

static void runLine(const char *directory, char *line)
{
    char *fields[4];
    for (int i = 0; i < 4; i++) {
        fields[i] = line;
        if (i < 3) {
            line = strchr(line, ';');
            if (line == NULL)
                return;
            *line++ = 0;
        }
    }
    if (fields[0][0] == '#')
        return;
    if (fields[1][0] != 0) {
        skipped++;
        return;
    }
    char *hash = strchr(fields[0], '@'); // a checksum of the font
    if (hash != NULL)
        *hash = 0;

    char path[2048];
    snprintf(path, sizeof(path), "%s/tests/%s", directory, fields[0]);
    hb_blob_t *blob = hb_blob_create_from_file_or_fail(path);
    if (blob == NULL) {
        printf("FAIL no font %s\n", path);
        failed++;
        return;
    }
    hb_face_t *face = hb_face_create(blob, 0);
    hb_font_t *font = hb_font_create(face);
    hb_buffer_t *buffer = hb_buffer_create();
    int length = 0;
    for (char *code = strstr(fields[2], "U+"); code != NULL; code = strstr(code + 2, "U+"), length++) {
        hb_codepoint_t c = (hb_codepoint_t) strtoul(code + 2, NULL, 16);
        hb_buffer_add(buffer, c, length);
    }
    hb_buffer_set_content_type(buffer, HB_BUFFER_CONTENT_TYPE_UNICODE);
    hb_buffer_guess_segment_properties(buffer);
    hb_shape(font, buffer, NULL, 0);

    char got[8192] = "";
    unsigned int count = hb_buffer_get_length(buffer), from = 0;
    size_t used = 0;
    while (from < count) {
        unsigned int bytes = 0;
        from += hb_buffer_serialize_glyphs(buffer, from, count, got + used, sizeof(got) - used - 1, &bytes, font,
                HB_BUFFER_SERIALIZE_FORMAT_TEXT, HB_BUFFER_SERIALIZE_FLAG_DEFAULT);
        if (bytes == 0)
            break;
        used += bytes;
    }
    got[used] = 0;
    fields[3][strcspn(fields[3], "\r\n")] = 0;
    if (strcmp(got, fields[3]) == 0) {
        passed++;
    } else {
        printf("FAIL %s %s: got %s, expected %s\n", fields[0], fields[2], got, fields[3]);
        failed++;
    }
    hb_buffer_destroy(buffer);
    hb_font_destroy(font);
    hb_face_destroy(face);
    hb_blob_destroy(blob);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <directory> <test file>...\n", argv[0]);
        return 2;
    }
    for (int i = 2; i < argc; i++) {
        char path[2048], line[8192];
        snprintf(path, sizeof(path), "%s/tests/%s", argv[1], argv[i]);
        FILE *file = fopen(path, "r");
        if (file == NULL) {
            printf("FAIL cannot open %s\n", path);
            failed++;
            continue;
        }
        while (fgets(line, sizeof(line), file) != NULL)
            runLine(argv[1], line);
        fclose(file);
    }
    printf("harfbuzz %s: %d passed, %d failed, %d cases with command line options not run\n", hb_version_string(), passed, failed,
           skipped);
    return failed || passed == 0;
}
