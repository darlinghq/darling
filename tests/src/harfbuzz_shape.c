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
// A line of a test file is "font;options;code points;expected glyphs". The options are those of HarfBuzz's command line
// tool; the ones about shaping and its output are understood here, and lines with any other are left out. Their number is
// printed with the result.
#include <hb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed, failed, skipped;

struct options {
    hb_feature_t features[64];
    unsigned int featureCount;
    hb_variation_t variations[32];
    unsigned int variationCount;
    hb_direction_t direction;
    hb_script_t script;
    hb_language_t language;
    int clusterLevel; // -1: the default
    int xSize, ySize; // 0: the units per em
    unsigned int ppem;
    float ptem;
    unsigned int bufferFlags, serializeFlags;
    unsigned int before[32], beforeCount, after[32], afterCount;
};

// The value of "--name=value", or NULL if the word is not that option.
static const char *value(const char *word, const char *name)
{
    size_t length = strlen(name);
    return strncmp(word, name, length) == 0 && word[length] == '=' ? word + length + 1 : NULL;
}

static unsigned int codePoints(const char *list, unsigned int *to, unsigned int capacity)
{
    unsigned int count = 0;
    while (count < capacity && *list != 0) {
        if (list[0] == 'U' && list[1] == '+')
            list += 2;
        char *end;
        to[count] = (unsigned int) strtoul(list, &end, 16);
        if (end == list)
            break;
        count++;
        list = end;
        while (*list == ',' || *list == ' ')
            list++;
    }
    return count;
}

// Returns 0 if the line asks for something this program does not do.
static int parseOptions(char *text, struct options *options)
{
    memset(options, 0, sizeof(*options));
    options->clusterLevel = -1;
    options->direction = HB_DIRECTION_INVALID;
    options->script = HB_SCRIPT_INVALID;
    options->language = HB_LANGUAGE_INVALID;
    options->serializeFlags = HB_BUFFER_SERIALIZE_FLAG_DEFAULT;
    for (char *word = strtok(text, " "); word != NULL; word = strtok(NULL, " ")) {
        const char *v;
        if ((v = value(word, "--features")) != NULL || (v = value(word, "--variations")) != NULL ||
                (strcmp(word, "--variations") == 0 && (v = strtok(NULL, " ")) != NULL)) {
            int features = word[2] == 'f';
            while (*v != 0) {
                size_t length = strcspn(v, ",");
                if (features) {
                    if (options->featureCount >= 64 ||
                            !hb_feature_from_string(v, (int) length, &options->features[options->featureCount++]))
                        return 0;
                } else if (options->variationCount >= 32 ||
                        !hb_variation_from_string(v, (int) length, &options->variations[options->variationCount++])) {
                    return 0;
                }
                v += length + (v[length] == ',');
            }
        } else if ((v = value(word, "--direction")) != NULL) {
            options->direction = hb_direction_from_string(v, -1);
        } else if ((v = value(word, "--script")) != NULL) {
            options->script = hb_script_from_string(v, -1);
        } else if ((v = value(word, "--language")) != NULL) {
            options->language = hb_language_from_string(v, -1);
        } else if ((v = value(word, "--cluster-level")) != NULL) {
            options->clusterLevel = atoi(v);
        } else if ((v = value(word, "--font-size")) != NULL) {
            // "size" or "x,y"
            const char *comma = strchr(v, ',');
            options->xSize = atoi(v);
            options->ySize = comma != NULL ? atoi(comma + 1) : options->xSize;
        } else if ((v = value(word, "--font-ppem")) != NULL) {
            options->ppem = (unsigned int) atoi(v);
        } else if ((v = value(word, "--font-ptem")) != NULL) {
            options->ptem = strtof(v, NULL);
        } else if ((v = value(word, "--unicodes-before")) != NULL) {
            options->beforeCount = codePoints(v, options->before, 32);
        } else if ((v = value(word, "--unicodes-after")) != NULL) {
            options->afterCount = codePoints(v, options->after, 32);
        } else if (strcmp(word, "--font-funcs=ot") == 0 || strcmp(word, "--shapers=ot") == 0 ||
                strcmp(word, "--shaper=ot") == 0 || strcmp(word, "--verify") == 0) {
            // what is built; --verify has the shaper check itself and does not change the expected glyphs
        } else if (strcmp(word, "--no-glyph-names") == 0) {
            options->serializeFlags |= HB_BUFFER_SERIALIZE_FLAG_NO_GLYPH_NAMES;
        } else if (strcmp(word, "--no-positions") == 0) {
            options->serializeFlags |= HB_BUFFER_SERIALIZE_FLAG_NO_POSITIONS;
        } else if (strcmp(word, "--no-clusters") == 0) {
            options->serializeFlags |= HB_BUFFER_SERIALIZE_FLAG_NO_CLUSTERS;
        } else if (strcmp(word, "--show-extents") == 0) {
            options->serializeFlags |= HB_BUFFER_SERIALIZE_FLAG_GLYPH_EXTENTS;
        } else if (strcmp(word, "--show-flags") == 0) {
            options->serializeFlags |= HB_BUFFER_SERIALIZE_FLAG_GLYPH_FLAGS;
        } else if (strcmp(word, "--unsafe-to-concat") == 0) {
            options->bufferFlags |= HB_BUFFER_FLAG_PRODUCE_UNSAFE_TO_CONCAT;
        } else if (strcmp(word, "--safe-to-insert-tatweel") == 0) {
            options->bufferFlags |= HB_BUFFER_FLAG_PRODUCE_SAFE_TO_INSERT_TATWEEL;
        } else if (strcmp(word, "--remove-default-ignorables") == 0) {
            options->bufferFlags |= HB_BUFFER_FLAG_REMOVE_DEFAULT_IGNORABLES;
        } else if (strcmp(word, "--bot") == 0) {
            options->bufferFlags |= HB_BUFFER_FLAG_BOT;
        } else {
            return 0;
        }
    }
    return 1;
}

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
    struct options options;
    if (!parseOptions(fields[1], &options)) {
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
    if (options.xSize != 0)
        hb_font_set_scale(font, options.xSize, options.ySize);
    hb_font_set_ppem(font, options.ppem, options.ppem);
    if (options.ptem != 0)
        hb_font_set_ptem(font, options.ptem);
    hb_font_set_variations(font, options.variations, options.variationCount);
    if (options.clusterLevel >= 0)
        hb_buffer_set_cluster_level(buffer, (hb_buffer_cluster_level_t) options.clusterLevel);
    // upstream's test runner asks for these two on top of the line's own options
    hb_buffer_set_flags(buffer, (hb_buffer_flags_t) (options.bufferFlags | HB_BUFFER_FLAG_PRODUCE_UNSAFE_TO_CONCAT |
                                        HB_BUFFER_FLAG_PRODUCE_SAFE_TO_INSERT_TATWEEL));
    // the text around the shaped part is its context
    hb_buffer_add_codepoints(buffer, options.before, (int) options.beforeCount, options.beforeCount, 0);
    unsigned int length = 0;
    static unsigned int text[2048];
    unsigned int textLength = codePoints(fields[2], text, 2048);
    for (; length < textLength; length++)
        hb_buffer_add(buffer, text[length], length);
    hb_buffer_set_content_type(buffer, HB_BUFFER_CONTENT_TYPE_UNICODE);
    hb_buffer_add_codepoints(buffer, options.after, (int) options.afterCount, 0, 0);
    if (options.direction != HB_DIRECTION_INVALID)
        hb_buffer_set_direction(buffer, options.direction);
    if (options.script != HB_SCRIPT_INVALID)
        hb_buffer_set_script(buffer, options.script);
    if (options.language != HB_LANGUAGE_INVALID)
        hb_buffer_set_language(buffer, options.language);
    hb_buffer_guess_segment_properties(buffer);
    hb_shape(font, buffer, options.features, options.featureCount);

    char got[8192] = "";
    unsigned int count = hb_buffer_get_length(buffer), from = 0;
    size_t used = 0;
    while (from < count) {
        unsigned int bytes = 0;
        from += hb_buffer_serialize_glyphs(buffer, from, count, got + used, sizeof(got) - used - 1, &bytes, font,
                HB_BUFFER_SERIALIZE_FORMAT_TEXT, (hb_buffer_serialize_flags_t) options.serializeFlags);
        if (bytes == 0)
            break;
        used += bytes;
    }
    got[used] = 0;
    fields[3][strcspn(fields[3], "\r\n")] = 0;
    // "*": only that the line can be shaped
    if (strcmp(fields[3], "*") == 0 || strcmp(got, fields[3]) == 0) {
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
    printf("harfbuzz %s: %d passed, %d failed, %d cases with other command line options not run\n", hb_version_string(), passed, failed,
           skipped);
    return failed || passed == 0;
}
