/* Copyright (C) 2026 Lubos Dolezel */

#ifndef UIF_TEXT_LINE_LIMITS_H
#define UIF_TEXT_LINE_LIMITS_H

#include <stdbool.h>
#include <stddef.h>

static inline bool UIFLineFits(bool firstLine, double bottom, double height)
{
    // QUIRK: the first line keeps its full height even when the container is shorter.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2).
    // Test: uifoundation_text_container_line_limits.
    return firstLine || height <= 0 || bottom <= height;
}

typedef struct {
    size_t start;
    size_t end;
    double width;
    bool space; // only spaces and tabs
} UIFLineCluster;

typedef UIFLineCluster (*UIFLineClusterAtIndex)(void *context, size_t index, size_t lower, size_t upper, double pen);

typedef struct {
    size_t start;
    size_t end;
    double prefixWidth;
    double suffixWidth;
    bool droppedSpace;
} UIFHiddenLineRange;

// Takes the next cluster of one side, with the spaces in front of it, if all of it fits in *width.
static inline bool UIFKeepWord(UIFHiddenLineRange *hidden, bool prefix, double *width,
        UIFLineClusterAtIndex clusterAtIndex, void *context)
{
    size_t lower = hidden->start, upper = hidden->end;
    double taken = 0;
    for (;;) {
        UIFLineCluster cluster = clusterAtIndex(context, prefix ? lower : upper - 1, lower, upper,
                prefix ? hidden->prefixWidth + taken : 0);
        taken += cluster.width;
        if ((cluster.start == lower && cluster.end == upper) || taken > *width)
            return false;
        if (prefix)
            lower = cluster.end;
        else
            upper = cluster.start;
        if (!cluster.space)
            break;
    }
    *width -= taken;
    hidden->start = lower;
    hidden->end = upper;
    if (prefix)
        hidden->prefixWidth += taken;
    else
        hidden->suffixWidth += taken;
    return true;
}

// Chooses the clusters hidden from [start, end) when the rest has to fit in width.
//
// QUIRK: in the middle the first cluster goes to the start of the line and each next one to the narrower side, the end
// on a tie. Spaces next to the ellipsis are hidden and their room is used for more text. When nothing fits, one cluster
// is kept anyway: the last for head truncation, else the first.
// Evidence: black-box observation on macOS 26.7.3 (tier 2), monospaced text.
// Test: uifoundation_text_container_line_limits.
static inline UIFHiddenLineRange UIFChooseHiddenLineRange(size_t start, size_t end, double width,
        bool keepPrefix, bool keepSuffix, UIFLineClusterAtIndex clusterAtIndex, void *context)
{
    UIFHiddenLineRange hidden = {start, end, 0, 0, false};
    // Where each side ended and how wide it was after its last cluster that is not a space.
    size_t textStart = start, textEnd = end;
    double prefixText = 0, suffixText = 0;
    bool prefixOpen = keepPrefix, suffixOpen = keepSuffix;

    while (prefixOpen || suffixOpen) {
        bool nothing = hidden.start == start && hidden.end == end;
        bool prefix = prefixOpen && (!suffixOpen || nothing || hidden.prefixWidth < hidden.suffixWidth);
        UIFLineCluster cluster = clusterAtIndex(context, prefix ? hidden.start : hidden.end - 1,
                hidden.start, hidden.end, prefix ? hidden.prefixWidth : 0);
        if ((cluster.start == hidden.start && cluster.end == hidden.end) || cluster.width > width) {
            if (prefix)
                prefixOpen = false;
            else
                suffixOpen = false;
            continue;
        }
        width -= cluster.width;
        if (prefix) {
            hidden.start = cluster.end;
            hidden.prefixWidth += cluster.width;
            if (!cluster.space) {
                textStart = hidden.start;
                prefixText = hidden.prefixWidth;
            }
        } else {
            hidden.end = cluster.start;
            hidden.suffixWidth += cluster.width;
            if (!cluster.space) {
                textEnd = hidden.end;
                suffixText = hidden.suffixWidth;
            }
        }
    }

    if (textStart != hidden.start || textEnd != hidden.end) {
        hidden.droppedSpace = true;
        width += hidden.prefixWidth - prefixText + hidden.suffixWidth - suffixText;
        hidden.start = textStart;
        hidden.end = textEnd;
        hidden.prefixWidth = prefixText;
        hidden.suffixWidth = suffixText;
        prefixOpen = keepPrefix;
        suffixOpen = keepSuffix;
        while (prefixOpen || suffixOpen) {
            bool prefix = prefixOpen && (!suffixOpen || hidden.prefixWidth < hidden.suffixWidth);
            if (!UIFKeepWord(&hidden, prefix, &width, clusterAtIndex, context)) {
                if (prefix)
                    prefixOpen = false;
                else
                    suffixOpen = false;
            }
        }
    }

    if (hidden.start == start && hidden.end == end) {
        UIFLineCluster cluster = clusterAtIndex(context, keepPrefix ? start : end - 1, start, end, 0);
        if (cluster.start != start || cluster.end != end) {
            if (keepPrefix) {
                hidden.start = cluster.end;
                hidden.prefixWidth = cluster.width;
            } else {
                hidden.end = cluster.start;
                hidden.suffixWidth = cluster.width;
            }
        }
    }
    return hidden;
}

#endif
