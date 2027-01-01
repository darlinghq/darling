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

#ifndef QT_CONTROLLER_H
#define QT_CONTROLLER_H

#include <QuickTime/QuickTime.h>

/* Geometry of the controller drawn by Darling, in pixels. */
enum {
    qtControllerHeight = 16,
    qtControllerDefaultWidth = 200,
    qtControllerButtonWidth = 16,
    qtControllerThumbWidth = 6,
    qtControllerSliderInset = 4
};

/* The state behind an opaque MovieController handle. Rectangles are in the
 * local coordinates of the port. */
struct qt_controller {
    /* The component instance that is the program's MovieController. */
    MovieController instance;
    Movie movie;
    CGrafPtr port;
    Rect movie_area;
    Rect bar;
    Boolean visible;
    Boolean attached;
    Boolean active;
    Boolean keys_enabled;
    Boolean looping;
    Boolean palindrome;
    Boolean play_selection;
    Boolean use_badge;
    Boolean play_every_frame;
    TimeRecord selection_begin;
    TimeRecord selection_duration;
    SInt32 flags;
    /* The flags the movie was placed with, and its own size (empty without
     * video). */
    SInt32 placement;
    short movie_width, movie_height;
    /* What the last drawing showed. */
    TimeValue drawn_time;
    Boolean drawn_playing;
    Boolean stale;
    MCActionFilterUPP filter;
    MCActionFilterWithRefConUPP filter_with_refcon;
    long refcon;
    struct qt_controller *next;
};

#endif
