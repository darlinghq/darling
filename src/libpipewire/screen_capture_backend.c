/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

/*
 * The shared screen-capture service. CoreGraphics, ScreenCaptureKit and
 * AVFoundation all reach the ScreenCast portal through this file, so a process
 * asks for consent once per cursor mode and reuses the resulting PipeWire
 * remote for every stream.
 */

#include "screen_capture_backend.h"
#include "screencast_portal.h"

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <darling_dbus.h>

#define PROBE_TIMEOUT_MS 1500
#define CALL_TIMEOUT_MS 15000
/* The user reads the dialog, and may have another one to answer first. */
#define DIALOG_TIMEOUT_MS 120000

struct portal_cache
{
	struct darling_screencast_session* session;
	const struct darling_screencast_stream* streams;
	uint32_t count;
	/* Which session of this mode it is. */
	unsigned int number;
};

struct darling_screen_capture_stream
{
	struct darling_pw_stream* pipe;
	struct darling_screen_capture_callbacks callbacks;
	void* user_data;
	pthread_t thread;
	atomic_int stop, detached;
	/* The copy of the frame the callback is given. */
	uint8_t* memory;
	size_t capacity;
	/* The frame in memory, width 0 while there is none. */
	struct darling_screen_capture_frame last;
	/* The source, and since when the stream has been started (nanoseconds, 0: not started). */
	uint32_t node_id;
	int cursor;
	unsigned int session;
	_Atomic int64_t started;
	/* What the portal told about it. */
	struct darling_screencast_stream place;
};

/* A source sends a frame when what it shows changes. A stream started on a still screen, after one that had the
 * same source, may get none: the newest frame of the source is kept, and given to a new stream that got nothing
 * of its own for a moment. Had the screen changed since, the source would have sent a frame. */
#define KEPT_FRAME_AFTER_NS 300000000
static struct
{
	uint32_t node_id;
	unsigned int session; /* a later session may have a node of the same id */
	struct darling_screen_capture_frame frame;
	uint8_t* memory;
} kept[2]; /* without and with the cursor */
static pthread_mutex_t kept_mutex = PTHREAD_MUTEX_INITIALIZER;

static int64_t monotonic_ns(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (int64_t) now.tv_sec * 1000000000 + now.tv_nsec;
}

/* Moves the newest frame of a closing stream aside. */
static void keep_frame(struct darling_screen_capture_stream* capture)
{
	if (!capture->last.width)
		return;
	pthread_mutex_lock(&kept_mutex);
	free(kept[capture->cursor].memory);
	kept[capture->cursor].node_id = capture->node_id;
	kept[capture->cursor].session = capture->session;
	kept[capture->cursor].frame = capture->last;
	kept[capture->cursor].memory = capture->memory;
	capture->memory = NULL;
	pthread_mutex_unlock(&kept_mutex);
}

/* Takes the kept frame of the stream's source into the stream. Returns 0 when there is none. */
static int take_kept_frame(struct darling_screen_capture_stream* capture)
{
	int taken = 0;

	pthread_mutex_lock(&kept_mutex);
	if (kept[capture->cursor].memory && kept[capture->cursor].node_id == capture->node_id
		&& kept[capture->cursor].session == capture->session)
	{
		free(capture->memory);
		capture->memory = kept[capture->cursor].memory;
		capture->last = kept[capture->cursor].frame;
		capture->capacity = 0;
		kept[capture->cursor].memory = NULL;
		taken = 1;
	}
	pthread_mutex_unlock(&kept_mutex);
	return taken;
}

static pthread_mutex_t portal_mutex = PTHREAD_MUTEX_INITIALIZER;
/* One session per cursor mode: the mode is fixed when SelectSources runs. */
static struct portal_cache portal_sessions[2];
static int capture_permitted;

static struct darling_screencast_portal_api portal_api_for(int timeout_ms)
{
	struct darling_screencast_portal_api api;

	api.dbus = darling_dbus_get(DARLING_DBUS_HOST_FALLBACK);
	api.getenv = getenv;
	api.timeout_ms = timeout_ms;
	return api;
}

/* Without a PipeWire daemon there is nothing to capture into. A program that has no runtime directory cannot look for
 * one, but needs none of its own either: the portal gives it a connection. */
static int daemon_is_missing(void)
{
	return getenv("XDG_RUNTIME_DIR") != NULL && !darling_pw_can_connect();
}

int darling_screen_capture_available(void)
{
	struct darling_screencast_portal_api api = portal_api_for(PROBE_TIMEOUT_MS);
	uint32_t sources = 0;

	if (!api.dbus || daemon_is_missing())
		return 0;
	return darling_screencast_portal_properties(&api, &sources, NULL, NULL)
		== DARLING_SCREENCAST_OK && sources != 0;
}

int darling_screen_capture_supports_hdr(void)
{
	return darling_pw_runtime_supports_hdr();
}

int darling_screen_capture_permitted(void)
{
	int permitted;

	pthread_mutex_lock(&portal_mutex);
	permitted = capture_permitted;
	pthread_mutex_unlock(&portal_mutex);
	return permitted;
}

static int portal_error(int result)
{
	switch (result)
	{
		case DARLING_SCREENCAST_OK: return 0;
		case DARLING_SCREENCAST_CANCELLED: return -EACCES; /* the user said no */
		case DARLING_SCREENCAST_NOT_AVAILABLE: return -ENODEV;
		case DARLING_SCREENCAST_NO_STREAMS: return -ENODATA;
		default: return -EIO;
	}
}

/* Called with portal_mutex held. The next capture asks the user again. */
static void drop_portal_session(struct portal_cache* cache)
{
	darling_screencast_session_destroy(cache->session);
	cache->session = NULL;
	cache->number++;
}

/* Called with portal_mutex held. */
static int ensure_portal_session(int show_cursor)
{
	struct darling_screencast_portal_api api = portal_api_for(CALL_TIMEOUT_MS);
	struct darling_screencast_config config;
	struct portal_cache* cache = &portal_sessions[show_cursor ? 1 : 0];
	uint32_t source_types = 0, cursor_modes = 0;
	struct darling_screencast_session* session = NULL;
	int result;

	if (cache->session && darling_screencast_session_ended(cache->session))
		drop_portal_session(cache);
	if (cache->session)
		return 0;
	if (!api.dbus)
		return -ENODEV;
	/* Do not put a consent dialog in front of the user for a stream that cannot start. */
	if (daemon_is_missing())
		return -ENODEV;

	if (darling_screencast_portal_properties(&api, &source_types, &cursor_modes, NULL)
		!= DARLING_SCREENCAST_OK || source_types == 0)
		return -ENODEV;

	memset(&config, 0, sizeof(config));
	config.source_types = source_types & DARLING_SCREENCAST_SOURCE_MONITOR;
	if (!config.source_types)
		config.source_types = source_types;
	if (show_cursor && (cursor_modes & DARLING_SCREENCAST_CURSOR_EMBEDDED))
		config.cursor_mode = DARLING_SCREENCAST_CURSOR_EMBEDDED;
	else if (cursor_modes & DARLING_SCREENCAST_CURSOR_HIDDEN)
		config.cursor_mode = DARLING_SCREENCAST_CURSOR_HIDDEN;
	/* The user can choose every monitor in the one dialog, for a program that captures more than one. A portal
	 * that cannot share several gives one. */
	config.multiple = 1;
	config.persist_mode = 1;
	config.dialog_timeout_ms = DIALOG_TIMEOUT_MS;

	result = darling_screencast_session_create(&api, &config, &session);
	if (result != DARLING_SCREENCAST_OK)
		return portal_error(result);

	cache->session = session;
	cache->streams = darling_screencast_session_streams(session, &cache->count);
	capture_permitted = 1;
	return 0;
}

/* Locks portal_mutex and sees to a session. Captures that were asked for while a dialog was open have waited for the
 * lock: when that dialog gave no session, its answer is theirs too, and the user is not asked once more for each. */
static int lock_portal_session(int show_cursor)
{
	static atomic_uint failures;
	static int failure;
	unsigned int before = atomic_load(&failures);
	int result;

	pthread_mutex_lock(&portal_mutex);
	if (!portal_sessions[show_cursor ? 1 : 0].session && atomic_load(&failures) != before)
		return failure;
	result = ensure_portal_session(show_cursor);
	if (result != 0)
	{
		failure = result;
		atomic_fetch_add(&failures, 1);
	}
	return result;
}

int darling_screen_capture_request_access(void)
{
	int result;

	result = lock_portal_session(0);
	pthread_mutex_unlock(&portal_mutex);
	return result;
}

static int64_t rectangle_overlap(int32_t ax, int32_t ay, int32_t aw, int32_t ah,
	int32_t bx, int32_t by, int32_t bw, int32_t bh)
{
	int64_t left = ax > bx ? ax : bx;
	int64_t top = ay > by ? ay : by;
	int64_t right = (int64_t) ax + aw < (int64_t) bx + bw
		? (int64_t) ax + aw : (int64_t) bx + bw;
	int64_t bottom = (int64_t) ay + ah < (int64_t) by + bh
		? (int64_t) ay + ah : (int64_t) by + bh;

	if (right <= left || bottom <= top)
		return 0;
	return (right - left) * (bottom - top);
}

static int near_size(int32_t width, int32_t height, uint32_t other_width, uint32_t other_height)
{
	/* Fractional scales are rounded. */
	return llabs((int64_t) width - other_width) <= 1 && llabs((int64_t) height - other_height) <= 1;
}

/* Returns the only stream with the size of the display, or count when there is none or more than one. When none
 * fits, one that is turned by 90 degrees does, in case the portal tells the size from before the display was turned. */
static uint32_t stream_of_size(const struct darling_screencast_stream* streams, uint32_t count,
	uint32_t width, uint32_t height)
{
	uint32_t found = count, i;
	int best = 0;

	for (i = 0; i < count; i++)
	{
		int fit = near_size(streams[i].width, streams[i].height, width, height) ? 2
			: near_size(streams[i].height, streams[i].width, width, height) ? 1 : 0;

		if (fit > best)
		{
			best = fit;
			found = i;
		}
		else if (fit && fit == best)
			found = count;
	}
	return found;
}

/* Returns the stream of the requested rectangle, or count when there is none.
 * A zero-sized request means "any monitor". When no stream has a position, the
 * only one with the size of the rectangle is used. Without such a stream, or
 * with only_display, the best covering stream is used, else the first one.
 * Otherwise the portal must place a stream on the rectangle: it covers most of it or, with no size told, starts where it
 * does. */
static uint32_t select_stream(const struct darling_screencast_stream* streams, uint32_t count,
	int32_t x, int32_t y, uint32_t width, uint32_t height, int only_display)
{
	uint32_t best, i;
	int64_t best_score;

	if (!streams || count == 0)
		return 0;
	if (!width && !height)
		return 0;

	for (i = 0; i < count && !streams[i].has_position; i++)
		;
	if (i == count)
	{
		i = stream_of_size(streams, count, width, height);
		if (i < count)
			return i;
		only_display = 1;
	}
	best = only_display ? 0 : count;
	best_score = only_display ? 0 : (int64_t) width * height / 2;

	for (i = 0; i < count; i++)
	{
		int32_t sw = streams[i].width > 0 ? streams[i].width : 0;
		int32_t sh = streams[i].height > 0 ? streams[i].height : 0;
		int64_t score;

		if (!only_display && !streams[i].has_position)
			continue;
		if (!only_display && (!sw || !sh) && streams[i].x == x && streams[i].y == y)
			return i;
		score = rectangle_overlap(x, y, (int32_t) width, (int32_t) height,
			streams[i].x, streams[i].y, sw, sh);
		if (score > best_score)
		{
			best_score = score;
			best = i;
		}
	}
	return best;
}

/* How often the frame thread looks whether a started stream still has no frame. */
#define PUMP_WAIT_MS 100

/* Copies the next buffer of the stream into the capture's own memory and gives the buffer back. Returns 1 with
 * *frame filled, 0 when there is none. PipeWire's lock is held only for the copy. */
static int take_frame(struct darling_screen_capture_stream* capture, struct darling_screen_capture_frame* frame)
{
	struct darling_pw_lent_buffer lent;
	struct darling_pw_format format;
	size_t total = 0, offset = 0;
	uint32_t i;
	int result = 0;

	if (darling_pw_stream_lock(capture->pipe) != 0)
		return 0;
	if (darling_pw_stream_lend(capture->pipe, &lent) <= 0)
		goto out;
	for (i = 0; i < 4; i++)
		total += lent.plane_sizes[i];
	if (total > capture->capacity)
	{
		uint8_t* memory = realloc(capture->memory, total);

		if (!memory)
			goto give_back;
		capture->memory = memory;
		capture->capacity = total;
	}
	if (darling_pw_stream_get_format(capture->pipe, &format) != 0)
		goto give_back;

	capture->last.width = 0;
	memset(frame, 0, sizeof(*frame));
	frame->pts_ns = lent.pts_ns;
	frame->flags = lent.flags;
	frame->format = format.video_format;
	frame->width = format.width;
	frame->height = format.height;
	frame->transfer = format.transfer;
	frame->primaries = format.primaries;
	frame->hdr = format.hdr;
	for (i = 0; i < 4; i++)
	{
		if (!lent.plane_sizes[i])
			continue;
		if (darling_pw_stream_lent_read_plane(capture->pipe, i, capture->memory + offset, lent.plane_sizes[i]) != 0)
			goto give_back;
		frame->planes[i] = capture->memory + offset;
		frame->strides[i] = lent.plane_strides[i];
		frame->sizes[i] = lent.plane_sizes[i];
		offset += lent.plane_sizes[i];
	}
	capture->last = *frame;
	result = 1;

give_back:
	darling_pw_stream_lent_queue(capture->pipe, NULL, 0);
out:
	darling_pw_stream_unlock(capture->pipe);
	return result;
}

static void destroy_capture(struct darling_screen_capture_stream* capture)
{
	darling_pw_stream_destroy(capture->pipe);
	keep_frame(capture);
	free(capture->memory);
	free(capture);
}

/* Whether the sharing that the stream shows was stopped. */
static int sharing_stopped(struct darling_screen_capture_stream* capture)
{
	struct portal_cache* cache = &portal_sessions[capture->cursor];
	int stopped;

	/* Held while a dialog is open. */
	if (pthread_mutex_trylock(&portal_mutex) != 0)
		return 0;
	stopped = cache->number != capture->session || darling_screencast_session_ended(cache->session);
	pthread_mutex_unlock(&portal_mutex);
	return stopped;
}

/* The callbacks run on this thread, one of the program's own: PipeWire's thread must not run macOS code. */
static void* pump(void* argument)
{
	struct darling_screen_capture_stream* capture = argument;
	int failed = 0, delivered = 0;

	while (!atomic_load(&capture->stop))
	{
		struct darling_screen_capture_frame frame;

		/* The events before this wait are not lost: the stream remembers that it had one. */
		darling_pw_stream_wait_event(capture->pipe, PUMP_WAIT_MS);
		while (!atomic_load(&capture->stop) && take_frame(capture, &frame))
		{
			delivered = 1;
			if (capture->callbacks.frame)
				capture->callbacks.frame(&frame, capture->user_data);
		}
		int64_t started = atomic_load(&capture->started);
		if (!delivered && started && !atomic_load(&capture->stop) && monotonic_ns() - started > KEPT_FRAME_AFTER_NS
			&& darling_pw_stream_state(capture->pipe) == DARLING_PW_STATE_STREAMING && take_kept_frame(capture))
		{
			delivered = 1;
			if (capture->callbacks.frame)
				capture->callbacks.frame(&capture->last, capture->user_data);
		}
		int state = darling_pw_stream_state(capture->pipe);
		/* A stream whose source is gone is only paused, as one whose source changes its format. */
		if (!failed && !atomic_load(&capture->stop) && (state == DARLING_PW_STATE_ERROR
			|| (started && state != DARLING_PW_STATE_STREAMING && sharing_stopped(capture))))
		{
			failed = 1;
			if (capture->callbacks.error)
				capture->callbacks.error(-EIO, capture->user_data);
		}
	}
	/* Closed from a callback: nobody waits for this thread. */
	if (atomic_load(&capture->detached))
		destroy_capture(capture);
	return NULL;
}

int darling_screen_capture_open_display(int32_t x, int32_t y, uint32_t width, uint32_t height,
	int only_display, int show_cursor, int allow_hdr, const struct darling_screen_capture_callbacks* callbacks,
	void* user_data, struct darling_screen_capture_stream** out)
{
	struct darling_screen_capture_stream* capture;
	struct darling_pw_stream_config config;
	struct darling_pw_stream* pipe = NULL;
	struct darling_screencast_stream stream;
	struct portal_cache* cache = &portal_sessions[show_cursor ? 1 : 0];
	unsigned int session;
	uint32_t index;
	int fd = -1, result;

	if (!out)
		return -EINVAL;
	*out = NULL;
	if (!callbacks)
		return -EINVAL;

	result = lock_portal_session(show_cursor);
	if (result != 0)
	{
		pthread_mutex_unlock(&portal_mutex);
		return result;
	}
	index = select_stream(cache->streams, cache->count, x, y, width, height, only_display);
	if (index >= cache->count)
	{
		pthread_mutex_unlock(&portal_mutex);
		return -ENODATA;
	}
	stream = cache->streams[index];
	session = cache->number;
	fd = darling_screencast_session_take_fd(cache->session);
	if (fd < 0)
		drop_portal_session(cache);
	pthread_mutex_unlock(&portal_mutex);

	if (fd < 0)
		return -EIO;
	capture = calloc(1, sizeof(*capture));
	if (!capture)
	{
		close(fd);
		return -ENOMEM;
	}
	capture->callbacks = *callbacks;
	capture->user_data = user_data;
	capture->place = stream;

	memset(&config, 0, sizeof(config));
	config.media = DARLING_PW_MEDIA_VIDEO;
	config.capture = 1;
	config.name = "darling-screen-capture";
	config.role = "Screen";
	/* ScreenCast v6 gives an object.serial for PW_KEY_TARGET_OBJECT. Older
	 * portals (including version 5) only announce a node id; that id is valid
	 * as pw_stream_connect()'s target in the PipeWire remote from the portal. */
	if (stream.serial != 0)
		config.target_object = stream.target_object;
	else
		config.target_id = stream.node_id;
	config.width = stream.width > 0 ? (uint32_t) stream.width : 0;
	config.height = stream.height > 0 ? (uint32_t) stream.height : 0;
	config.framerate = 30;
	config.rgb_only = !allow_hdr;
	config.allow_hdr = allow_hdr && darling_pw_runtime_supports_hdr();
	/* A compositor sends one buffer when a stream starts and, while the screen does not change, no more. A stream
	 * that ran from its connection and was then paused would have used that buffer up before the caller's start. */
	config.start_inactive = 1;

	/* The portal fd is owned by darling_pw_stream_create on every path. */
	/* No events: they would run on PipeWire's thread. */
	result = darling_pw_stream_create(&config, fd, NULL, NULL, &pipe);
	if (result != 0)
	{
		free(capture);
		return result;
	}
	capture->pipe = pipe;
	capture->node_id = stream.node_id;
	capture->session = session;
	capture->cursor = show_cursor ? 1 : 0;
	result = pthread_create(&capture->thread, NULL, pump, capture);
	if (result != 0)
	{
		destroy_capture(capture);
		return -result;
	}
	*out = capture;
	return 0;
}

int darling_screen_capture_open(int32_t x, int32_t y, uint32_t width, uint32_t height,
	int show_cursor, int allow_hdr, const struct darling_screen_capture_callbacks* callbacks,
	void* user_data, struct darling_screen_capture_stream** out)
{
	return darling_screen_capture_open_display(x, y, width, height, 1, show_cursor, allow_hdr,
		callbacks, user_data, out);
}

int darling_screen_capture_place(const struct darling_screen_capture_stream* stream, int32_t* x, int32_t* y,
	uint32_t* width, uint32_t* height)
{
	const struct darling_screencast_stream* place = &stream->place;
	int sized = place->width > 0 && place->height > 0;

	*x = place->has_position ? place->x : 0;
	*y = place->has_position ? place->y : 0;
	*width = sized ? (uint32_t) place->width : 0;
	*height = sized ? (uint32_t) place->height : 0;
	return place->has_position;
}

int darling_screen_capture_start(struct darling_screen_capture_stream* stream, int active)
{
	if (!stream)
		return -EINVAL;
	atomic_store(&stream->started, active ? monotonic_ns() : 0);
	return darling_pw_stream_set_active(stream->pipe, active);
}

int darling_screen_capture_wait(struct darling_screen_capture_stream* stream, int timeout_ms)
{
	return stream ? darling_pw_stream_wait(stream->pipe, timeout_ms) : -EINVAL;
}

struct darling_pw_stream* darling_screen_capture_pipe(struct darling_screen_capture_stream* stream)
{
	return stream ? stream->pipe : NULL;
}

void darling_screen_capture_close(struct darling_screen_capture_stream* stream)
{
	if (!stream)
		return;
	atomic_store(&stream->stop, 1);
	if (pthread_equal(pthread_self(), stream->thread))
	{
		atomic_store(&stream->detached, 1);
		pthread_detach(stream->thread);
		return;
	}
	/* The thread may be waiting for a frame that a still screen does not send. */
	darling_pw_stream_wake(stream->pipe);
	/* No callback runs once this returns. No pause first: the source is not asked to stop and restart. */
	pthread_join(stream->thread, NULL);
	destroy_capture(stream);
}

static inline uint8_t clamp_u8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

static void yuv_to_rgb8(int y10, int cb10, int cr10, enum darling_pw_transfer_function transfer, uint8_t* red, uint8_t* green, uint8_t* blue)
{
	/* P010 carries 10-bit video-range values in the high bits. For PQ/HDR we
	 * tone-map luminance into 8-bit sRGB-ish output so existing BGRA consumers
	 * still get a viewable frame; HDR metadata is preserved on the frame. */
	double y = (y10 - 64.0) / 876.0;
	double cb = (cb10 - 512.0) / 896.0;
	double cr = (cr10 - 512.0) / 896.0;
	double r = y + 1.4746 * cr;
	double g = y - 0.16455312684366 * cb - 0.57135312684366 * cr;
	double b = y + 1.8814 * cb;
	if (r < 0) r = 0; if (g < 0) g = 0; if (b < 0) b = 0;
	if (transfer == DARLING_PW_TRANSFER_PQ || transfer == DARLING_PW_TRANSFER_HLG)
	{
		/* Simple exposure/tone map for HDR -> SDR preview. */
		double luma = 0.2627 * r + 0.6780 * g + 0.0593 * b;
		double scale = 1.0 / (1.0 + luma);
		r *= scale * 1.8; g *= scale * 1.8; b *= scale * 1.8;
	}
	*red = clamp_u8((int)(r * 255.0 + 0.5));
	*green = clamp_u8((int)(g * 255.0 + 0.5));
	*blue = clamp_u8((int)(b * 255.0 + 0.5));
}

static int read_rgb_pixel(const struct darling_screen_capture_frame* frame,
	uint32_t x, uint32_t y, uint8_t* red, uint8_t* green, uint8_t* blue)
{
	const uint8_t* pixel;
	size_t offset;
	uint32_t bytes;

	if (frame->format == DARLING_PW_VIDEO_FORMAT_P010)
	{
		const uint16_t* py;
		const uint16_t* puv;
		size_t offy, offuv;
		uint32_t cx = x / 2, cy = y / 2;
		int y10, cb10, cr10;
		if (!frame->planes[0] || !frame->planes[1])
			return -EINVAL;
		if (frame->strides[0] < frame->width * 2 || frame->strides[1] < frame->width * 2)
			return -EINVAL;
		offy = (size_t) y * frame->strides[0] + (size_t) x * 2;
		offuv = (size_t) cy * frame->strides[1] + (size_t) cx * 4;
		if ((frame->sizes[0] && offy + 2 > frame->sizes[0]) || (frame->sizes[1] && offuv + 4 > frame->sizes[1]))
			return -EINVAL;
		py = (const uint16_t*) ((const uint8_t*) frame->planes[0] + offy);
		puv = (const uint16_t*) ((const uint8_t*) frame->planes[1] + offuv);
		y10 = (int) (py[0] >> 6);
		cb10 = (int) (puv[0] >> 6);
		cr10 = (int) (puv[1] >> 6);
		yuv_to_rgb8(y10, cb10, cr10, frame->transfer, red, green, blue);
		return 0;
	}

	switch (frame->format)
	{
		case DARLING_PW_VIDEO_FORMAT_BGRX:
		case DARLING_PW_VIDEO_FORMAT_RGBX:
		case DARLING_PW_VIDEO_FORMAT_XRGB:
		case DARLING_PW_VIDEO_FORMAT_XBGR:
			bytes = 4;
			break;
		case DARLING_PW_VIDEO_FORMAT_RGB24:
		case DARLING_PW_VIDEO_FORMAT_BGR24:
			bytes = 3;
			break;
		default:
			return -EINVAL;
	}
	if (frame->strides[0] < (uint32_t) frame->width * bytes)
		return -EINVAL;
	offset = (size_t) y * frame->strides[0] + (size_t) x * bytes;
	if (frame->sizes[0] && offset + bytes > frame->sizes[0])
		return -EINVAL;
	pixel = (const uint8_t*) frame->planes[0] + offset;

	switch (frame->format)
	{
		case DARLING_PW_VIDEO_FORMAT_BGRX:
			*blue = pixel[0]; *green = pixel[1]; *red = pixel[2]; return 0;
		case DARLING_PW_VIDEO_FORMAT_RGBX:
			*red = pixel[0]; *green = pixel[1]; *blue = pixel[2]; return 0;
		case DARLING_PW_VIDEO_FORMAT_XRGB:
			*red = pixel[1]; *green = pixel[2]; *blue = pixel[3]; return 0;
		case DARLING_PW_VIDEO_FORMAT_XBGR:
			*blue = pixel[1]; *green = pixel[2]; *red = pixel[3]; return 0;
		case DARLING_PW_VIDEO_FORMAT_RGB24:
			*red = pixel[0]; *green = pixel[1]; *blue = pixel[2]; return 0;
		case DARLING_PW_VIDEO_FORMAT_BGR24:
			*blue = pixel[0]; *green = pixel[1]; *red = pixel[2]; return 0;
		default:
			return -EINVAL;
	}
}

int darling_screen_capture_convert_bgra_rect(const struct darling_screen_capture_frame* frame,
	uint8_t* destination, uint32_t destination_stride,
	uint32_t surface_width, uint32_t surface_height,
	int32_t source_x, int32_t source_y, uint32_t source_width, uint32_t source_height,
	uint32_t destination_x, uint32_t destination_y,
	uint32_t destination_width, uint32_t destination_height)
{
	uint32_t x, y;

	if (!frame || !destination || !destination_width || !destination_height
		|| !source_width || !source_height || !frame->planes[0]
		|| !frame->width || !frame->height)
		return -EINVAL;
	if (source_x < 0 || source_y < 0
		|| (int64_t) source_x + source_width > frame->width
		|| (int64_t) source_y + source_height > frame->height)
		return -EINVAL;
	if ((uint64_t) destination_x + destination_width > surface_width
		|| (uint64_t) destination_y + destination_height > surface_height
		|| destination_stride < (uint64_t) surface_width * 4)
		return -EINVAL;

	for (y = 0; y < destination_height; y++)
	{
		uint32_t sample_y = (uint32_t) source_y
			+ (uint32_t) ((uint64_t) y * source_height / destination_height);
		uint8_t* row = destination + (size_t) (destination_y + y) * destination_stride
			+ (size_t) destination_x * 4;

		for (x = 0; x < destination_width; x++)
		{
			uint32_t sample_x = (uint32_t) source_x
				+ (uint32_t) ((uint64_t) x * source_width / destination_width);
			uint8_t red = 0, green = 0, blue = 0;
			int result = read_rgb_pixel(frame, sample_x, sample_y, &red, &green, &blue);

			if (result != 0)
				return result;
			row[x * 4 + 0] = blue;
			row[x * 4 + 1] = green;
			row[x * 4 + 2] = red;
			row[x * 4 + 3] = 255;
		}
	}
	return 0;
}

int darling_screen_capture_convert_bgra(const struct darling_screen_capture_frame* frame,
	uint8_t* destination, uint32_t destination_stride,
	uint32_t destination_width, uint32_t destination_height)
{
	return darling_screen_capture_convert_bgra_rect(frame, destination, destination_stride,
		destination_width, destination_height, 0, 0,
		frame ? frame->width : 0, frame ? frame->height : 0,
		0, 0, destination_width, destination_height);
}
