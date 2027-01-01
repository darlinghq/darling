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

#include "pipe_client.h"
#include "pipe_audio_info.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

/* PipeWire's spa/utils/string.h uses the xlocale API in a static helper. The
 * Darwin SDK hides those declarations under its feature macros, and including
 * xlocale.h here would pull in SDK integer typedefs that clash with the host
 * headers used by spa. Only the declarations the header compiles against are
 * needed; the helper is not used by this backend. */
#if defined(__APPLE__) && !defined(_DARLING_PW_XLOCALE_SHIM)
#define _DARLING_PW_XLOCALE_SHIM
typedef void *locale_t;
#ifndef LC_ALL_MASK
#define LC_ALL_MASK 0
#endif
extern locale_t newlocale(int category_set, const char *locale, locale_t base);
extern locale_t uselocale(locale_t locale);
#endif

/* Newer libspa headers return Linux-only errno values (ECHRNG) from inline helpers
 * that this backend does not call; the Darwin SDK does not define them. */
#ifndef ECHRNG
#define ECHRNG 44
#endif

#include <pipewire/core.h>
#include <pipewire/extensions/metadata.h>
#include <pipewire/keys.h>
#include <pipewire/loop.h>
#include <pipewire/node.h>
#include <pipewire/pipewire.h>
#include <pipewire/properties.h>
#include <pipewire/proxy.h>
#include <pipewire/stream.h>
#include <pipewire/thread-loop.h>
#include <pipewire/type.h>
#include <pipewire/version.h>
#include <spa/param/audio/format-utils.h>
#include <spa/param/audio/raw.h>
#include <spa/param/format-utils.h>
#include <spa/param/props.h>
#include <spa/param/video/format-utils.h>
#include <spa/param/video/raw.h>
#ifndef SPA_VIDEO_FORMAT_RGB24
#define SPA_VIDEO_FORMAT_RGB24 SPA_VIDEO_FORMAT_RGB
#endif
#ifndef SPA_VIDEO_FORMAT_BGR24
#define SPA_VIDEO_FORMAT_BGR24 SPA_VIDEO_FORMAT_BGR
#endif
#ifndef SPA_VIDEO_FORMAT_P010_10LE
#define SPA_VIDEO_FORMAT_P010_10LE SPA_VIDEO_FORMAT_UNKNOWN
#endif
#ifndef SPA_VIDEO_TRANSFER_SMPTE2084
#define SPA_VIDEO_TRANSFER_SMPTE2084 ((enum spa_video_transfer_function)16)
#endif
#ifndef SPA_VIDEO_TRANSFER_ARIB_STD_B67
#define SPA_VIDEO_TRANSFER_ARIB_STD_B67 ((enum spa_video_transfer_function)18)
#endif
#ifndef PW_KEY_AUDIO_POSITION
#define PW_KEY_AUDIO_POSITION "audio.position"
#endif
#include <spa/buffer/meta.h>
#include <spa/node/io.h>
#include <spa/pod/builder.h>
#include <spa/pod/parser.h>
#include <spa/utils/defs.h>
#include <spa/utils/dict.h>

struct darling_pw_stream
{
	struct pw_thread_loop* loop;
	struct pw_context* context;
	struct pw_core* core;
	struct pw_stream* stream;
	struct spa_hook listener;
	/* The thread that asks for realtime scheduling of the loop thread, and whether the loop thread has it. */
	pthread_t helper;
	int has_helper, realtime;
	/* The same for the thread that darling_pw_stream_raise_thread() was called on: its ids as /proc names them. */
	pthread_t raise_helper;
	int has_raise_helper, raised, raise_pid, raise_tid;

	struct darling_pw_stream_config config;
	struct darling_pw_stream_events events;
	void* user_data;
	int state;
	/* PipeWire ignores set_active() until the node has been created. Remember
	 * the caller's choice so it can be reapplied when that happens. */
	int want_active;
	/* There was a process event, a change of the state or a darling_pw_stream_wake() (guarded by the loop lock). */
	int woken;
	size_t bytes_per_frame;
	/* The clock of the graph, or NULL (guarded by the loop lock). */
	const struct spa_io_position* position;
	/* Audio playback: frames of the buffers queued and not handed out again (loop lock). */
	uint64_t unplayed;

	pthread_mutex_t format_mutex;
	struct darling_pw_format format;
	/* The buffer lent by darling_pw_stream_lend(). */
	void* lent;
	void* lent_data;
	size_t lent_capacity;
	void* lent_planes[4];
	size_t lent_plane_sizes[4];
};

struct connection_probe
{
	struct pw_thread_loop* loop;
	int done;
	int connected;
};

static void probe_info(void* data, const struct pw_core_info* info)
{
	struct connection_probe* probe = data;
	(void) info;
	probe->connected = 1;
	probe->done = 1;
	pw_thread_loop_signal(probe->loop, false);
}

static void probe_failed(void* data, uint32_t id, int seq, int res, const char* message)
{
	struct connection_probe* probe = data;
	(void) id; (void) seq; (void) res; (void) message;
	probe->done = 1;
	pw_thread_loop_signal(probe->loop, false);
}

static void probe_removed(void* data, uint32_t id)
{
	struct connection_probe* probe = data;
	(void) id;
	probe->done = 1;
	pw_thread_loop_signal(probe->loop, false);
}

static const struct pw_core_events probe_events = {
	.version = PW_VERSION_CORE_EVENTS,
	.info = probe_info,
	.error = probe_failed,
	.remove_id = probe_removed,
};

/* libpipewire needs pw_init() before any loop or context is made; every entry point
 * that starts one calls this first. */
static pthread_once_t pw_init_once = PTHREAD_ONCE_INIT;

static void pw_init_run(void)
{
	pw_init(NULL, NULL);
}

static void ensure_pw_init(void)
{
	pthread_once(&pw_init_once, pw_init_run);
}

int darling_pw_can_connect(void)
{
	ensure_pw_init();
	struct pw_thread_loop* loop;
	struct pw_context* context;
	struct pw_core* core;
	struct spa_hook listener;
	struct connection_probe probe;
	int connected = 0, i;

	loop = pw_thread_loop_new("darling-pipewire-probe", NULL);
	if (!loop)
		return 0;

	context = pw_context_new(pw_thread_loop_get_loop(loop), NULL, 0);
	if (!context)
	{
		pw_thread_loop_destroy(loop);
		return 0;
	}
	core = pw_context_connect(context, NULL, 0);
	if (!core)
	{
		pw_context_destroy(context);
		pw_thread_loop_destroy(loop);
		return 0;
	}

	probe.loop = loop;
	probe.done = 0;
	probe.connected = 0;
	pw_core_add_listener(core, &listener, &probe_events, &probe);

	/* The loop thread starts only after everything is set up, and is stopped again before
	 * anything is torn down, so no libpipewire object is touched from two threads. */
	pw_thread_loop_lock(loop);
	if (pw_thread_loop_start(loop) < 0)
	{
		pw_thread_loop_unlock(loop);
		pw_core_disconnect(core);
		pw_context_destroy(context);
		pw_thread_loop_destroy(loop);
		return 0;
	}
	pw_core_sync(core, PW_ID_CORE, 1);
	for (i = 0; i < 3 && !probe.done; i++)
		pw_thread_loop_timed_wait(loop, 1);
	connected = probe.connected;
	pw_thread_loop_unlock(loop);
	pw_thread_loop_stop(loop);

	spa_hook_remove(&listener);
	pw_core_disconnect(core);
	pw_context_destroy(context);
	pw_thread_loop_destroy(loop);
	return connected;
}

struct source_probe
{
	struct pw_thread_loop* loop;
	struct darling_pw_video_source* out;
	uint32_t max;
	uint32_t count;
	int done;
};

static const char* dict_value(const struct spa_dict* dict, const char* key)
{
	const struct spa_dict_item* item = spa_dict_lookup_item(dict, key);
	return item ? item->value : NULL;
}

static void source_global(void* data, uint32_t id, uint32_t permissions,
	const char* type, uint32_t version, const struct spa_dict* props)
{
	struct source_probe* probe = data;
	const char* media_class;
	const char* name;

	(void) permissions; (void) version;
	if (!type || strcmp(type, PW_TYPE_INTERFACE_Node) != 0 || !props)
		return;
	media_class = dict_value(props, PW_KEY_MEDIA_CLASS);
	if (!media_class || strcmp(media_class, "Video/Source") != 0)
		return;
	if (probe->count >= probe->max)
		return;

	name = dict_value(props, PW_KEY_NODE_DESCRIPTION);
	if (!name)
		name = dict_value(props, PW_KEY_NODE_NAME);
	if (!name)
		name = "Camera";
	probe->out[probe->count].id = id;
	snprintf(probe->out[probe->count].name, sizeof(probe->out[probe->count].name), "%s", name);
	probe->count++;
}

static const struct pw_registry_events source_registry_events = {
	.version = PW_VERSION_REGISTRY_EVENTS,
	.global = source_global,
};

static void source_done(void* data, uint32_t id, int seq)
{
	struct source_probe* probe = data;
	(void) id; (void) seq;
	probe->done = 1;
	pw_thread_loop_signal(probe->loop, false);
}

static const struct pw_core_events source_core_events = {
	.version = PW_VERSION_CORE_EVENTS,
	.done = source_done,
};

int darling_pw_enumerate_video_sources(struct darling_pw_video_source* out, uint32_t max)
{
	struct pw_thread_loop* loop;
	struct pw_context* context;
	struct pw_core* core;
	struct pw_registry* registry;
	struct spa_hook core_listener, registry_listener;
	struct source_probe probe;
	int result = -ECONNREFUSED, i;

	if (!out || !max)
		return -EINVAL;
	ensure_pw_init();

	loop = pw_thread_loop_new("darling-pipewire-sources", NULL);
	if (!loop)
		return -ENOMEM;
	context = pw_context_new(pw_thread_loop_get_loop(loop), NULL, 0);
	if (!context)
		goto fail_thread;
	core = pw_context_connect(context, NULL, 0);
	if (!core)
		goto fail_context;

	memset(&probe, 0, sizeof(probe));
	probe.loop = loop;
	probe.out = out;
	probe.max = max;
	registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
	if (!registry)
		goto fail_core;
	pw_core_add_listener(core, &core_listener, &source_core_events, &probe);
	pw_registry_add_listener(registry, &registry_listener, &source_registry_events, &probe);

	pw_thread_loop_lock(loop);
	if (pw_thread_loop_start(loop) < 0)
	{
		pw_thread_loop_unlock(loop);
		result = -ENOMEM;
		goto fail_registry;
	}
	pw_core_sync(core, PW_ID_CORE, 1);
	for (i = 0; i < 3 && !probe.done; i++)
		pw_thread_loop_timed_wait(loop, 1);
	pw_thread_loop_unlock(loop);
	pw_thread_loop_stop(loop);
	result = (int) probe.count;

fail_registry:
	spa_hook_remove(&registry_listener);
	spa_hook_remove(&core_listener);

	/* Destroy the local proxy; newer PipeWire versions also expose a remote
	 * registry.destroy method, but that is not what this cleanup needs. */
	pw_proxy_destroy((struct pw_proxy*) registry);
	pw_core_disconnect(core);
	goto fail_context;

fail_core:
	pw_core_disconnect(core);
fail_context:
	pw_context_destroy(context);
fail_thread:
	pw_thread_loop_destroy(loop);
	return result;
}

struct audio_probe
{
	struct pw_thread_loop* loop;
	struct darling_pw_audio_node* out;
	uint32_t max;
	uint32_t count;
	int done;
	struct pw_metadata* metadata;
	struct spa_hook metadata_listener;
	char default_sink[128];
	char default_source[128];
	struct pw_registry* registry;
	struct pw_core* core;
	/* The registry only carries a fixed subset of a node's properties; the
	 * channel layout and rate are in the node's info, so each audio node is
	 * bound and a second round trip waits for its info. */
	struct audio_node_ref* refs;
	uint32_t nrefs;
	int sync_stage;
};

struct audio_node_ref
{
	struct audio_probe* probe;
	uint32_t id;
	struct pw_node* proxy;
	struct spa_hook listener;
};

static int audio_class_is_input(const char* media_class)
{
	return strncmp(media_class, "Audio/Source", 12) == 0;
}

/* An Audio/Duplex node is both a sink and a source: it gets one entry for each side. */
static int audio_class_is_duplex(const char* media_class)
{
	return strncmp(media_class, "Audio/Duplex", 12) == 0;
}

static int audio_metadata_property(void* data, uint32_t subject, const char* key,
	const char* type, const char* value)
{
	struct audio_probe* probe = data;

	(void) subject; (void) type;
	if (!key)
		return 0;
	if (strcmp(key, "default.audio.sink") == 0)
		darling_pw_default_name(value, probe->default_sink, sizeof(probe->default_sink));
	else if (strcmp(key, "default.audio.source") == 0)
		darling_pw_default_name(value, probe->default_source, sizeof(probe->default_source));
	pw_thread_loop_signal(probe->loop, false);
	return 0;
}

static const struct pw_metadata_events audio_metadata_events = {
	.version = PW_VERSION_METADATA_EVENTS,
	.property = audio_metadata_property,
};

static void audio_node_info(void* data, const struct pw_node_info* info)
{
	struct audio_node_ref* ref = data;
	struct audio_probe* probe = ref->probe;

	if (!info || !info->props)
		return;
	for (uint32_t i = 0; i < probe->count; i++)
	{
		struct darling_pw_audio_node* node = &probe->out[i];
		if (node->id != ref->id)
			continue;
		node->channels = darling_pw_audio_channels(dict_value(info->props, PW_KEY_AUDIO_CHANNELS),
			dict_value(info->props, PW_KEY_AUDIO_POSITION));
		node->rate = darling_pw_audio_rate(dict_value(info->props, PW_KEY_AUDIO_RATE));
	}
}

static const struct pw_node_events audio_node_events = {
	.version = PW_VERSION_NODE_EVENTS,
	.info = audio_node_info,
};

static void audio_global(void* data, uint32_t id, uint32_t permissions,
	const char* type, uint32_t version, const struct spa_dict* props)
{
	struct audio_probe* probe = data;
	const char* media_class;
	const char* name;
	const char* description;
	const char* value;
	struct darling_pw_audio_node* node;

	(void) permissions; (void) version;
	if (!type || !props)
		return;

	if (strcmp(type, PW_TYPE_INTERFACE_Node) == 0)
	{
		media_class = dict_value(props, PW_KEY_MEDIA_CLASS);
		if (!media_class || (strncmp(media_class, "Audio/Sink", 10) != 0
			&& strncmp(media_class, "Audio/Source", 12) != 0 && !audio_class_is_duplex(media_class)))
			return;
		/* refs is as long as the output array and keeps an entry for each node seen. */
		if (probe->count >= probe->max || probe->nrefs >= probe->max)
			return;

		node = &probe->out[probe->count++];
		memset(node, 0, sizeof(*node));
		node->id = id;
		node->input = audio_class_is_input(media_class);
		name = dict_value(props, PW_KEY_NODE_NAME);
		description = dict_value(props, PW_KEY_NODE_DESCRIPTION);
		snprintf(node->name, sizeof(node->name), "%s", name ? name : "");
		snprintf(node->description, sizeof(node->description), "%s",
			description ? description : (name ? name : (node->input ? "PipeWire Input" : "PipeWire Output")));
		node->channels = darling_pw_audio_channels(dict_value(props, PW_KEY_AUDIO_CHANNELS),
			dict_value(props, PW_KEY_AUDIO_POSITION));
		value = dict_value(props, PW_KEY_AUDIO_RATE);
		node->rate = darling_pw_audio_rate(value);
		{
			struct audio_node_ref* ref = &probe->refs[probe->nrefs++];
			ref->probe = probe;
			ref->id = id;
			ref->proxy = pw_registry_bind(probe->registry, id, type, PW_VERSION_NODE, 0);
			if (ref->proxy)
				pw_node_add_listener(ref->proxy, &ref->listener, &audio_node_events, ref);
		}
		if (audio_class_is_duplex(media_class) && probe->count < probe->max)
		{
			probe->out[probe->count] = *node;
			probe->out[probe->count++].input = 1;
		}
		return;
	}

	if (strcmp(type, PW_TYPE_INTERFACE_Metadata) == 0 && !probe->metadata)
	{
		const char* metadataName = dict_value(props, PW_KEY_METADATA_NAME);
		if (!metadataName || strcmp(metadataName, "default") != 0)
			return;
		probe->metadata = pw_registry_bind(probe->registry, id, type, PW_VERSION_METADATA, 0);
		if (probe->metadata)
			pw_metadata_add_listener(probe->metadata, &probe->metadata_listener,
				&audio_metadata_events, probe);
	}
}

static void audio_global_remove(void* data, uint32_t id)
{
	struct audio_probe* probe = data;

	for (uint32_t i = 0; i < probe->count; )
	{
		/* The node's proxy stays bound until the probe ends; its info
		 * callback finds no entry for the id any more. */
		if (probe->out[i].id == id)
			probe->out[i] = probe->out[--probe->count];
		else
			i++;
	}
}

static const struct pw_registry_events audio_registry_events = {
	.version = PW_VERSION_REGISTRY_EVENTS,
	.global = audio_global,
	.global_remove = audio_global_remove,
};

static void audio_done(void* data, uint32_t id, int seq)
{
	struct audio_probe* probe = data;
	(void) id; (void) seq;
	if (probe->sync_stage == 0)
	{
		/* Every global is known and bound; the node infos answer a bind before
		 * this second round trip returns. The metadata does so nearly always. */
		probe->sync_stage = 1;
		pw_core_sync(probe->core, PW_ID_CORE, 2);
		return;
	}
	probe->done = 1;
	pw_thread_loop_signal(probe->loop, false);
}

static const struct pw_core_events audio_core_events = {
	.version = PW_VERSION_CORE_EVENTS,
	.done = audio_done,
};

/* Whether there are nodes of a direction, and metadata, but no default yet */
static int audio_defaults_missing(const struct audio_probe* probe)
{
	if (!probe->metadata)
		return 0;
	for (uint32_t i = 0; i < probe->count; i++)
	{
		if (!(probe->out[i].input ? probe->default_source : probe->default_sink)[0])
			return 1;
	}
	return 0;
}

static void mark_audio_defaults(struct audio_probe* probe)
{
	int haveSinkDefault = 0, haveSourceDefault = 0;

	for (uint32_t i = 0; i < probe->count; i++)
	{
		struct darling_pw_audio_node* node = &probe->out[i];
		const char* wanted = node->input ? probe->default_source : probe->default_sink;
		if (wanted[0] && strcmp(wanted, node->name) == 0)
		{
			node->is_default = 1;
			if (node->input)
				haveSourceDefault = 1;
			else
				haveSinkDefault = 1;
		}
	}
	/* A session manager may not have published defaults yet. The first node of
	 * each direction is the one PipeWire's volume helper would follow. */
	for (uint32_t i = 0; i < probe->count; i++)
	{
		struct darling_pw_audio_node* node = &probe->out[i];
		if (node->input && !haveSourceDefault)
		{
			node->is_default = 1;
			haveSourceDefault = 1;
		}
		else if (!node->input && !haveSinkDefault)
		{
			node->is_default = 1;
			haveSinkDefault = 1;
		}
	}
}

int darling_pw_enumerate_audio_nodes(struct darling_pw_audio_node* out, uint32_t max)
{
	struct pw_thread_loop* loop;
	struct pw_context* context;
	struct pw_core* core;
	struct pw_registry* registry;
	struct spa_hook core_listener, registry_listener;
	struct audio_probe probe;
	int result = -ECONNREFUSED, i;

	if (!out || !max)
		return -EINVAL;
	ensure_pw_init();

	loop = pw_thread_loop_new("darling-pipewire-audio-nodes", NULL);
	if (!loop)
		return -ENOMEM;
	context = pw_context_new(pw_thread_loop_get_loop(loop), NULL, 0);
	if (!context)
		goto fail_thread;
	core = pw_context_connect(context, NULL, 0);
	if (!core)
		goto fail_context;

	memset(&probe, 0, sizeof(probe));
	probe.loop = loop;
	probe.out = out;
	probe.max = max;
	registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
	if (!registry)
		goto fail_core;
	probe.registry = registry;
	probe.core = core;
	probe.refs = calloc(max, sizeof(*probe.refs));
	if (!probe.refs)
	{
		result = -ENOMEM;
		goto fail_registry_early;
	}
	pw_core_add_listener(core, &core_listener, &audio_core_events, &probe);
	pw_registry_add_listener(registry, &registry_listener, &audio_registry_events, &probe);

	pw_thread_loop_lock(loop);
	if (pw_thread_loop_start(loop) < 0)
	{
		pw_thread_loop_unlock(loop);
		result = -ENOMEM;
		goto fail_registry;
	}
	pw_core_sync(core, PW_ID_CORE, 1);
	for (i = 0; i < 3 && !probe.done; i++)
		pw_thread_loop_timed_wait(loop, 1);
	/* The metadata is the session manager's, and the server passes its values
	 * on: a round trip to the server does not always bring them. */
	if (probe.done && audio_defaults_missing(&probe))
	{
		struct timespec deadline;
		pw_thread_loop_get_time(loop, &deadline, DARLING_PW_DEFAULTS_WAIT_NS);
		while (audio_defaults_missing(&probe)
			&& pw_thread_loop_timed_wait_full(loop, &deadline) == 0)
			;
	}
	pw_thread_loop_unlock(loop);
	pw_thread_loop_stop(loop);
	result = (int) probe.count;
	mark_audio_defaults(&probe);

fail_registry:
	for (uint32_t n = 0; n < probe.nrefs; n++)
	{
		if (probe.refs[n].proxy)
		{
			spa_hook_remove(&probe.refs[n].listener);
			pw_proxy_destroy((struct pw_proxy*) probe.refs[n].proxy);
		}
	}
	free(probe.refs);
	if (probe.metadata)
	{
		spa_hook_remove(&probe.metadata_listener);
		pw_proxy_destroy((struct pw_proxy*) probe.metadata);
	}
	spa_hook_remove(&registry_listener);
	spa_hook_remove(&core_listener);
	pw_proxy_destroy((struct pw_proxy*) registry);
	pw_core_disconnect(core);
	goto fail_context;

fail_registry_early:
	pw_proxy_destroy((struct pw_proxy*) registry);
fail_core:
	pw_core_disconnect(core);
fail_context:
	pw_context_destroy(context);
fail_thread:
	pw_thread_loop_destroy(loop);
	return result;
}

struct default_setter
{
	struct pw_thread_loop* loop;
	struct pw_registry* registry;
	struct pw_metadata* metadata;
	int done;
};

static void setter_global(void* data, uint32_t id, uint32_t permissions,
	const char* type, uint32_t version, const struct spa_dict* props)
{
	struct default_setter* setter = data;
	const char* name;

	(void) permissions; (void) version;
	if (!type || !props || setter->metadata || strcmp(type, PW_TYPE_INTERFACE_Metadata) != 0)
		return;
	name = dict_value(props, PW_KEY_METADATA_NAME);
	if (name && strcmp(name, "default") == 0)
		setter->metadata = pw_registry_bind(setter->registry, id, type, PW_VERSION_METADATA, 0);
}

static const struct pw_registry_events setter_registry_events = {
	.version = PW_VERSION_REGISTRY_EVENTS,
	.global = setter_global,
};

static void setter_done(void* data, uint32_t id, int seq)
{
	struct default_setter* setter = data;

	(void) id; (void) seq;
	setter->done = 1;
	pw_thread_loop_signal(setter->loop, false);
}

static const struct pw_core_events setter_core_events = {
	.version = PW_VERSION_CORE_EVENTS,
	.done = setter_done,
};

/* Called with the loop locked. */
static int setter_roundtrip(struct default_setter* setter, struct pw_core* core)
{
	setter->done = 0;
	pw_core_sync(core, PW_ID_CORE, 0);
	for (int i = 0; i < 3 && !setter->done; i++)
		pw_thread_loop_timed_wait(setter->loop, 1);
	return setter->done ? 0 : -ETIMEDOUT;
}

int darling_pw_set_default_audio_node(const char* name, int input)
{
	struct default_setter setter;
	struct pw_context* context = NULL;
	struct pw_core* core = NULL;
	struct spa_hook core_listener, registry_listener;
	char value[300];
	size_t length = 0;
	int result = -ECONNREFUSED;

	if (!name || !name[0])
		return -EINVAL;
	/* The value is a JSON object: { "name": "..." }. */
	length = (size_t) snprintf(value, sizeof(value), "{ \"name\": \"");
	for (; *name; name++)
	{
		if (length + 6 >= sizeof(value))
			return -EINVAL;
		if (*name == '"' || *name == '\\')
			value[length++] = '\\';
		value[length++] = *name;
	}
	snprintf(value + length, sizeof(value) - length, "\" }");

	ensure_pw_init();
	memset(&setter, 0, sizeof(setter));
	setter.loop = pw_thread_loop_new("darling-pipewire-set-default", NULL);
	if (!setter.loop)
		return -ENOMEM;
	context = pw_context_new(pw_thread_loop_get_loop(setter.loop), NULL, 0);
	if (context)
		core = pw_context_connect(context, NULL, 0);
	if (core)
		setter.registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
	if (setter.registry)
	{
		pw_core_add_listener(core, &core_listener, &setter_core_events, &setter);
		pw_registry_add_listener(setter.registry, &registry_listener, &setter_registry_events, &setter);
		pw_thread_loop_lock(setter.loop);
		if (pw_thread_loop_start(setter.loop) == 0 && setter_roundtrip(&setter, core) == 0)
		{
			result = -ENOENT;
			if (setter.metadata)
			{
				pw_metadata_set_property(setter.metadata, PW_ID_CORE,
					input ? "default.configured.audio.source" : "default.configured.audio.sink",
					"Spa:String:JSON", value);
				result = setter_roundtrip(&setter, core);
			}
		}
		pw_thread_loop_unlock(setter.loop);
		pw_thread_loop_stop(setter.loop);
		if (setter.metadata)
			pw_proxy_destroy((struct pw_proxy*) setter.metadata);
		spa_hook_remove(&registry_listener);
		spa_hook_remove(&core_listener);
		pw_proxy_destroy((struct pw_proxy*) setter.registry);
	}
	if (core)
		pw_core_disconnect(core);
	if (context)
		pw_context_destroy(context);
	pw_thread_loop_destroy(setter.loop);
	return result;
}

struct darling_pw_audio_monitor
{
	struct pw_thread_loop* loop;
	struct pw_context* context;
	struct pw_core* core;
	struct pw_registry* registry;
	struct spa_hook core_listener, registry_listener;
	struct pw_metadata* metadata;
	struct spa_hook metadata_listener;
	uint32_t metadata_id;
	/* The ids of the audio nodes seen, so that the removal of other objects is ignored. */
	uint32_t* nodes;
	uint32_t nnodes, capacity;
	/* Guarded by the loop lock. */
	int changed;
	int lost;
	/* Written when changed or lost is set; the caller's thread waits on the read end. */
	int wake[2];
};

static void monitor_wake(struct darling_pw_audio_monitor* monitor)
{
	const char byte = 0;

	/* A full pipe wakes the reader already. */
	(void) !write(monitor->wake[1], &byte, 1);
}

static void monitor_changed(struct darling_pw_audio_monitor* monitor)
{
	monitor->changed = 1;
	monitor_wake(monitor);
}

static int monitor_metadata_property(void* data, uint32_t subject, const char* key,
	const char* type, const char* value)
{
	(void) subject; (void) type; (void) value;
	/* A NULL key clears every property. */
	if (!key || strcmp(key, "default.audio.sink") == 0 || strcmp(key, "default.audio.source") == 0)
		monitor_changed(data);
	return 0;
}

static const struct pw_metadata_events monitor_metadata_events = {
	.version = PW_VERSION_METADATA_EVENTS,
	.property = monitor_metadata_property,
};

static void monitor_global(void* data, uint32_t id, uint32_t permissions,
	const char* type, uint32_t version, const struct spa_dict* props)
{
	struct darling_pw_audio_monitor* monitor = data;

	(void) permissions; (void) version;
	if (!type || !props)
		return;
	if (strcmp(type, PW_TYPE_INTERFACE_Node) == 0)
	{
		const char* media_class = dict_value(props, PW_KEY_MEDIA_CLASS);
		if (!media_class || (strncmp(media_class, "Audio/Sink", 10) != 0
			&& strncmp(media_class, "Audio/Source", 12) != 0 && !audio_class_is_duplex(media_class)))
			return;
		if (monitor->nnodes == monitor->capacity)
		{
			const uint32_t capacity = monitor->capacity ? monitor->capacity * 2 : 16;
			uint32_t* nodes = realloc(monitor->nodes, capacity * sizeof(*nodes));
			if (!nodes)
				return;
			monitor->nodes = nodes;
			monitor->capacity = capacity;
		}
		monitor->nodes[monitor->nnodes++] = id;
		monitor_changed(monitor);
	}
	else if (strcmp(type, PW_TYPE_INTERFACE_Metadata) == 0 && !monitor->metadata)
	{
		const char* name = dict_value(props, PW_KEY_METADATA_NAME);
		if (!name || strcmp(name, "default") != 0)
			return;
		monitor->metadata = pw_registry_bind(monitor->registry, id, type, PW_VERSION_METADATA, 0);
		if (monitor->metadata)
		{
			monitor->metadata_id = id;
			pw_metadata_add_listener(monitor->metadata, &monitor->metadata_listener,
				&monitor_metadata_events, monitor);
		}
	}
}

static void monitor_drop_metadata(struct darling_pw_audio_monitor* monitor)
{
	if (!monitor->metadata)
		return;
	spa_hook_remove(&monitor->metadata_listener);
	pw_proxy_destroy((struct pw_proxy*) monitor->metadata);
	monitor->metadata = NULL;
}

static void monitor_global_remove(void* data, uint32_t id)
{
	struct darling_pw_audio_monitor* monitor = data;

	if (monitor->metadata && id == monitor->metadata_id)
	{
		/* A restarted session manager publishes a new one. */
		monitor_drop_metadata(monitor);
		monitor_changed(monitor);
		return;
	}
	for (uint32_t i = 0; i < monitor->nnodes; i++)
	{
		if (monitor->nodes[i] != id)
			continue;
		monitor->nodes[i] = monitor->nodes[--monitor->nnodes];
		monitor_changed(monitor);
		return;
	}
}

static const struct pw_registry_events monitor_registry_events = {
	.version = PW_VERSION_REGISTRY_EVENTS,
	.global = monitor_global,
	.global_remove = monitor_global_remove,
};

static void monitor_error(void* data, uint32_t id, int seq, int res, const char* message)
{
	struct darling_pw_audio_monitor* monitor = data;

	(void) seq; (void) message;
	if (id == PW_ID_CORE && res == -EPIPE)
	{
		monitor->lost = 1;
		monitor_wake(monitor);
	}
}

static const struct pw_core_events monitor_core_events = {
	.version = PW_VERSION_CORE_EVENTS,
	.error = monitor_error,
};

void darling_pw_audio_monitor_stop(struct darling_pw_audio_monitor* monitor)
{
	if (!monitor)
		return;
	if (monitor->loop)
		pw_thread_loop_stop(monitor->loop);
	monitor_drop_metadata(monitor);
	if (monitor->registry)
	{
		spa_hook_remove(&monitor->registry_listener);
		pw_proxy_destroy((struct pw_proxy*) monitor->registry);
	}
	if (monitor->core)
	{
		spa_hook_remove(&monitor->core_listener);
		pw_core_disconnect(monitor->core);
	}
	if (monitor->context)
		pw_context_destroy(monitor->context);
	if (monitor->loop)
		pw_thread_loop_destroy(monitor->loop);
	if (monitor->wake[0] >= 0)
		close(monitor->wake[0]);
	if (monitor->wake[1] >= 0)
		close(monitor->wake[1]);
	free(monitor->nodes);
	free(monitor);
}

int darling_pw_audio_monitor_start(struct darling_pw_audio_monitor** out)
{
	struct darling_pw_audio_monitor* monitor;

	if (!out)
		return -EINVAL;
	*out = NULL;
	ensure_pw_init();
	monitor = calloc(1, sizeof(*monitor));
	if (!monitor)
		return -ENOMEM;
	monitor->wake[0] = monitor->wake[1] = -1;
	/* The read end stays blocking: it is what the caller waits on. */
	/* This file is linked into Mach-O libraries too, where there is no pipe2(). */
	if (pipe(monitor->wake) != 0
		|| fcntl(monitor->wake[0], F_SETFD, FD_CLOEXEC) != 0
		|| fcntl(monitor->wake[1], F_SETFD, FD_CLOEXEC) != 0
		|| fcntl(monitor->wake[1], F_SETFL, O_NONBLOCK) != 0)
		goto fail;
	monitor->loop = pw_thread_loop_new("darling-pipewire-audio-monitor", NULL);
	if (!monitor->loop)
		goto fail;
	monitor->context = pw_context_new(pw_thread_loop_get_loop(monitor->loop), NULL, 0);
	if (!monitor->context)
		goto fail;
	monitor->core = pw_context_connect(monitor->context, NULL, 0);
	if (!monitor->core)
		goto fail;
	pw_core_add_listener(monitor->core, &monitor->core_listener, &monitor_core_events, monitor);
	monitor->registry = pw_core_get_registry(monitor->core, PW_VERSION_REGISTRY, 0);
	if (!monitor->registry)
		goto fail;
	pw_registry_add_listener(monitor->registry, &monitor->registry_listener,
		&monitor_registry_events, monitor);
	if (pw_thread_loop_start(monitor->loop) < 0)
		goto fail;
	*out = monitor;
	return 0;

fail:
	darling_pw_audio_monitor_stop(monitor);
	return -ECONNREFUSED;
}

int darling_pw_audio_monitor_fd(struct darling_pw_audio_monitor* monitor)
{
	return monitor ? monitor->wake[0] : -EINVAL;
}

int darling_pw_audio_monitor_check(struct darling_pw_audio_monitor* monitor)
{
	int result;

	if (!monitor)
		return -EINVAL;
	pw_thread_loop_lock(monitor->loop);
	result = monitor->lost ? -EPIPE : monitor->changed;
	monitor->changed = 0;
	pw_thread_loop_unlock(monitor->loop);
	return result;
}

static const struct spa_pod* build_audio_param(struct spa_pod_builder* builder,
	const struct darling_pw_stream_config* config)
{
	struct spa_audio_info_raw info;
	uint32_t positions[2];

	memset(&info, 0, sizeof(info));
	info.format = config->big_endian ? SPA_AUDIO_FORMAT_F32_BE : SPA_AUDIO_FORMAT_F32_LE;
	info.rate = config->rate ? config->rate : 44100;
	info.channels = config->channels ? config->channels : 2;
	if (info.channels == 1)
	{
		positions[0] = SPA_AUDIO_CHANNEL_MONO;
		info.position[0] = positions[0];
	}
	else if (info.channels == 2)
	{
		positions[0] = SPA_AUDIO_CHANNEL_FL;
		positions[1] = SPA_AUDIO_CHANNEL_FR;
		memcpy(info.position, positions, sizeof(positions));
	}
	else
		info.flags = SPA_AUDIO_FLAG_UNPOSITIONED;

	return spa_format_audio_raw_build(builder, SPA_PARAM_EnumFormat, &info);
}

/* Offer several raw formats so PipeWire can fixate on one the source actually
 * produces. All of them can be converted to the formats CoreVideo supports. */
static const uint32_t video_formats[] = {
	SPA_VIDEO_FORMAT_BGRx,
	SPA_VIDEO_FORMAT_RGBx,
	SPA_VIDEO_FORMAT_xRGB,
	SPA_VIDEO_FORMAT_xBGR,
	SPA_VIDEO_FORMAT_I420,
	SPA_VIDEO_FORMAT_NV12,
	SPA_VIDEO_FORMAT_YUY2,
	SPA_VIDEO_FORMAT_UYVY,
	SPA_VIDEO_FORMAT_RGB24,
	SPA_VIDEO_FORMAT_BGR24,
	SPA_VIDEO_FORMAT_P010_10LE,
};

#define DARLING_VIDEO_PARAM_COUNT (sizeof(video_formats) / sizeof(video_formats[0]))
#define DARLING_VIDEO_PARAM_SIZE 512

static int is_rgb_video_format(uint32_t format)
{
	switch (format)
	{
		case SPA_VIDEO_FORMAT_BGRx:
		case SPA_VIDEO_FORMAT_RGBx:
		case SPA_VIDEO_FORMAT_xRGB:
		case SPA_VIDEO_FORMAT_xBGR:
		case SPA_VIDEO_FORMAT_RGB24:
		case SPA_VIDEO_FORMAT_BGR24:
			return 1;
		default:
			return 0;
	}
}

static const struct spa_pod* build_video_param(struct spa_pod_builder* builder,
	const struct darling_pw_stream_config* config, uint32_t format)
{
	struct spa_pod_frame frame;
	struct spa_rectangle size, minimum, maximum;
	struct spa_fraction rate, min_rate, max_rate;

	size.width = config->width ? config->width : 640;
	size.height = config->height ? config->height : 480;
	minimum.width = 1;
	minimum.height = 1;
	maximum.width = 4096;
	maximum.height = 4096;
	rate.num = config->framerate ? config->framerate : 30;
	rate.denom = 1;
	min_rate.num = 0;
	min_rate.denom = 1;
	max_rate.num = config->framerate ? config->framerate * 4 : 120;
	max_rate.denom = 1;

	spa_pod_builder_push_object(builder, &frame, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat);
	spa_pod_builder_add(builder,
		SPA_FORMAT_mediaType, SPA_POD_Id(SPA_MEDIA_TYPE_video),
		SPA_FORMAT_mediaSubtype, SPA_POD_Id(SPA_MEDIA_SUBTYPE_raw),
		SPA_FORMAT_VIDEO_format, SPA_POD_Id(format),
		SPA_FORMAT_VIDEO_size, SPA_POD_CHOICE_RANGE_Rectangle(&size, &minimum, &maximum),
		SPA_FORMAT_VIDEO_framerate, SPA_POD_CHOICE_RANGE_Fraction(&rate, &min_rate, &max_rate),
		0);
	if (config->allow_hdr && format == SPA_VIDEO_FORMAT_P010_10LE)
	{
		spa_pod_builder_add(builder,
			SPA_FORMAT_VIDEO_colorMatrix, SPA_POD_Id(SPA_VIDEO_COLOR_MATRIX_BT2020),
			SPA_FORMAT_VIDEO_transferFunction, SPA_POD_Id(SPA_VIDEO_TRANSFER_SMPTE2084),
			SPA_FORMAT_VIDEO_colorPrimaries, SPA_POD_Id(SPA_VIDEO_COLOR_PRIMARIES_BT2020),
			0);
	}
	return (const struct spa_pod*) spa_pod_builder_pop(builder, &frame);
}

static enum darling_pw_video_format video_format_of(uint32_t format)
{
	switch (format)
	{
		case SPA_VIDEO_FORMAT_BGRx: return DARLING_PW_VIDEO_FORMAT_BGRX;
		case SPA_VIDEO_FORMAT_RGBx: return DARLING_PW_VIDEO_FORMAT_RGBX;
		case SPA_VIDEO_FORMAT_xRGB: return DARLING_PW_VIDEO_FORMAT_XRGB;
		case SPA_VIDEO_FORMAT_xBGR: return DARLING_PW_VIDEO_FORMAT_XBGR;
		case SPA_VIDEO_FORMAT_RGB24: return DARLING_PW_VIDEO_FORMAT_RGB24;
		case SPA_VIDEO_FORMAT_BGR24: return DARLING_PW_VIDEO_FORMAT_BGR24;
		case SPA_VIDEO_FORMAT_I420: return DARLING_PW_VIDEO_FORMAT_I420;
		case SPA_VIDEO_FORMAT_NV12: return DARLING_PW_VIDEO_FORMAT_NV12;
		case SPA_VIDEO_FORMAT_YUY2: return DARLING_PW_VIDEO_FORMAT_YUY2;
		case SPA_VIDEO_FORMAT_UYVY: return DARLING_PW_VIDEO_FORMAT_UYVY;
		default:
			if (SPA_VIDEO_FORMAT_P010_10LE != SPA_VIDEO_FORMAT_UNKNOWN
				&& format == SPA_VIDEO_FORMAT_P010_10LE)
				return DARLING_PW_VIDEO_FORMAT_P010;
			return DARLING_PW_VIDEO_FORMAT_UNKNOWN;
	}
}

int darling_pw_runtime_version(uint32_t* major, uint32_t* minor, uint32_t* micro)
{
	const char* header = pw_get_headers_version();
	const char* library = pw_get_library_version();
	uint32_t maj = 0, min = 0, mic = 0;
	int have = 0;

	/* Prefer the runtime library version; fall back to headers when the
	 * runtime symbol is unavailable or returns an unexpected format. */
	if (library && sscanf(library, "%u.%u.%u", &maj, &min, &mic) == 3)
		have = 1;
	else if (header && sscanf(header, "%u.%u.%u", &maj, &min, &mic) == 3)
		have = 1;
	if (!have)
		return -ENOENT;
	if (major)
		*major = maj;
	if (minor)
		*minor = min;
	if (micro)
		*micro = mic;
	return 0;
}

int darling_pw_runtime_supports_hdr(void)
{
	uint32_t major = 0, minor = 0, micro = 0;

	/* PipeWire 1.6+ exposes the colorimetry/transfer metadata used for HDR
	 * capture streams; P010 is also needed for 10-bit HDR payloads. */
	if (SPA_VIDEO_FORMAT_P010_10LE == SPA_VIDEO_FORMAT_UNKNOWN)
		return 0;
	if (darling_pw_runtime_version(&major, &minor, &micro) != 0)
		return 0;
	return major > 1 || (major == 1 && minor >= 6);
}

static void on_param_changed(void* data, uint32_t id, const struct spa_pod* param)
{
	struct darling_pw_stream* stream = data;
	uint32_t media_type = 0, media_subtype = 0;

	if (id != SPA_PARAM_Format || !param)
		return;
	if (stream->events.param_changed)
		stream->events.param_changed(stream->user_data, id, param);
	if (spa_format_parse(param, &media_type, &media_subtype) < 0)
		return;
	if (media_type != SPA_MEDIA_TYPE_video || media_subtype != SPA_MEDIA_SUBTYPE_raw)
		return;

	struct spa_video_info_raw info;
	memset(&info, 0, sizeof(info));
	if (spa_format_video_raw_parse(param, &info) >= 0)
	{
		pthread_mutex_lock(&stream->format_mutex);
		stream->format.video_format = video_format_of(info.format);
		stream->format.width = info.size.width;
		stream->format.height = info.size.height;
		stream->format.framerate_num = info.framerate.num;
		stream->format.framerate_denom = info.framerate.denom;
		stream->format.transfer = DARLING_PW_TRANSFER_UNKNOWN;
		stream->format.primaries = DARLING_PW_PRIMARIES_UNKNOWN;
		switch (info.color_primaries)
		{
			case SPA_VIDEO_COLOR_PRIMARIES_BT709: stream->format.primaries = DARLING_PW_PRIMARIES_BT709; break;
			case SPA_VIDEO_COLOR_PRIMARIES_BT2020: stream->format.primaries = DARLING_PW_PRIMARIES_BT2020; break;
			default: break;
		}
		switch (info.transfer_function)
		{
			case SPA_VIDEO_TRANSFER_SRGB: stream->format.transfer = DARLING_PW_TRANSFER_SRGB; break;
			case SPA_VIDEO_TRANSFER_BT709: stream->format.transfer = DARLING_PW_TRANSFER_SDR_VIDEO; break;
			case SPA_VIDEO_TRANSFER_SMPTE2084: stream->format.transfer = DARLING_PW_TRANSFER_PQ; break;
			case SPA_VIDEO_TRANSFER_ARIB_STD_B67: stream->format.transfer = DARLING_PW_TRANSFER_HLG; break;
			default: break;
		}
		stream->format.hdr = stream->format.video_format == DARLING_PW_VIDEO_FORMAT_P010
			|| stream->format.transfer == DARLING_PW_TRANSFER_PQ
			|| stream->format.transfer == DARLING_PW_TRANSFER_HLG
			|| stream->format.primaries == DARLING_PW_PRIMARIES_BT2020;
		pthread_mutex_unlock(&stream->format_mutex);
	}
}

static void on_process(void* data)
{
	struct darling_pw_stream* stream = data;

	stream->woken = 1;
	pw_thread_loop_signal(stream->loop, false);
	if (stream->events.process)
		stream->events.process(stream->user_data);
}

static void on_state_changed(void* data, enum pw_stream_state old_state,
	enum pw_stream_state state, const char* error)
{
	struct darling_pw_stream* stream = data;
	(void) old_state;
	(void) error;

	stream->state = (int) state;
	stream->woken = 1;
	pw_thread_loop_signal(stream->loop, false);
	/* The node now exists, so an activation requested while it was still
	 * connecting can take effect. */
	if (state == PW_STREAM_STATE_PAUSED || state == PW_STREAM_STATE_STREAMING)
		pw_stream_set_active(stream->stream, stream->want_active != 0);
	if (stream->events.state_changed)
		stream->events.state_changed(stream->user_data, (int) state);
}

/* PipeWire calls this on the loop, before it unmaps a previous area. */
static void on_io_changed(void* data, uint32_t id, void* area, uint32_t size)
{
	struct darling_pw_stream* stream = data;

	if (id == SPA_IO_Position)
		stream->position = size >= sizeof(struct spa_io_position) ? area : NULL;
}

static void on_remove_buffer(void* data, struct pw_buffer* buffer)
{
	struct darling_pw_stream* stream = data;

	stream->unplayed -= (uintptr_t) buffer->user_data;
	buffer->user_data = NULL;
	/* A lent buffer may be filled without the lock: it must not be queued once it is gone. */
	if (stream->lent == buffer)
		stream->lent = NULL;
}

static const struct pw_stream_events stream_events = {
	.version = PW_VERSION_STREAM_EVENTS,
	.process = on_process,
	.state_changed = on_state_changed,
	.io_changed = on_io_changed,
	.remove_buffer = on_remove_buffer,
	.param_changed = on_param_changed,
};

/* Realtime scheduling for the loop thread of an audio stream, from rtkit. Only PipeWire's code and ours runs on that
 * thread (a stream with callbacks of its caller does not get it). The loop lock must not inherit priorities: a
 * caller may hold it while it runs the program's code, which would then be realtime and killed by RLIMIT_RTTIME if
 * it hangs. */
#define RT_PRIORITY 10 /* under PipeWire's own data loop */
#define RT_TIME_USEC 200000 /* the most rtkit accepts */
#define RT_BUS_MS 500 /* for the bus to accept us, and again for its answer */
#define RT_TURN_MS 200 /* for another stream's request to end */
/* rtkit allows a user 25 threads, and 25 requests in 20 s, which the desktop's audio needs too. */
#define RT_THREADS 2 /* alive at once */
#define RT_REQUESTS 4 /* in RT_WINDOW_SECONDS: every start of a device makes a new stream */
#define RT_WINDOW_SECONDS 20

static pthread_mutex_t rt_mutex = PTHREAD_MUTEX_INITIALIZER;
/* The limits above hold for each kind of request: loop threads (realtime) and raised threads. rtkit may allow one
 * and refuse the other, so a refusal ends only its own kind. */
struct rt_budget
{
	int threads, requests, failed;
	time_t window;
};
static struct rt_budget loop_budget, raise_budget;
static int rt_logged; /* one line per process */

struct loop_thread
{
	struct pw_thread_loop* loop;
	int pid, tid; /* as /proc names them */
};

static void read_own_ids(int* pid, int* tid)
{
	char link[64] = "";

	if (readlink("/proc/thread-self", link, sizeof(link) - 1) <= 0 || sscanf(link, "%d/task/%d", pid, tid) != 2)
		*tid = 0;
}

static int read_loop_thread(struct spa_loop* loop, bool async, uint32_t seq, const void* data, size_t size,
	void* user_data)
{
	struct loop_thread* thread = user_data;

	/* Until the loop thread has entered the loop, pw_loop_invoke() runs this on the caller. */
	if (!pw_thread_loop_in_thread(thread->loop))
		return -EAGAIN;
	read_own_ids(&thread->pid, &thread->tid);
	return 0;
}

/* rtkit knows threads by their ids outside every PID namespace. A guest is in one but sees the host's /proc; with a
 * /proc of its own namespace the ids would name some other process. */
static int host_ids(int pid, int tid)
{
	char ns[32] = "";

	if (!tid)
		return 0;
	/* "pid:[4026531836]" is the initial PID namespace (PROC_PID_INIT_INO in the kernel). */
	return pid != getpid() || (readlink("/proc/self/ns/pid", ns, sizeof(ns) - 1) > 0
		&& strcmp(ns, "pid:[4026531836]") == 0);
}

/* Asks rtkit to schedule a thread of this process SCHED_RR, or else at the best nice level that it gives; returns
 * NULL or why not. sd-bus, because libdbus cannot authenticate from the user namespace of a guest. */
static const char* request_rtkit(int pid, int tid, int realtime)
{
	void* systemd = dlopen("libsystemd.so.0", RTLD_NOW | RTLD_LOCAL);
	int (*open_system)(void**);
	int (*set_timeout)(void*, uint64_t);
	int (*is_ready)(void*);
	int (*process)(void*, void**);
	int (*wait)(void*, uint64_t);
	int (*call_method)(void*, const char*, const char*, const char*, const char*, void*, void*, const char*, ...);
	void* (*unref)(void*);
	int (*get_property)(void*, const char*, const char*, const char*, const char*, void*, char, void*);
	int32_t nice_level = 0;
	int64_t rtkit_most;
	struct rlimit limit;
	struct timespec now;
	int64_t end, left;
	void* bus = NULL;
	int result;

	if (!systemd)
		return "libsystemd is not there";
	*(void**) &open_system = dlsym(systemd, "sd_bus_open_system");
	*(void**) &set_timeout = dlsym(systemd, "sd_bus_set_method_call_timeout");
	*(void**) &call_method = dlsym(systemd, "sd_bus_call_method");
	*(void**) &is_ready = dlsym(systemd, "sd_bus_is_ready");
	*(void**) &process = dlsym(systemd, "sd_bus_process");
	*(void**) &wait = dlsym(systemd, "sd_bus_wait");
	*(void**) &unref = dlsym(systemd, "sd_bus_unref");
	*(void**) &get_property = dlsym(systemd, "sd_bus_get_property_trivial");
	if (!open_system || !set_timeout || !call_method || !is_ready || !process || !wait || !unref || !get_property)
		return "libsystemd is too old";

	result = open_system(&bus);
	/* The time limit of a call does not cover a bus that never answers the authentication. */
	clock_gettime(CLOCK_MONOTONIC, &now);
	end = (int64_t) now.tv_sec * 1000 + now.tv_nsec / 1000000 + RT_BUS_MS;
	while (result >= 0 && (result = is_ready(bus)) == 0)
	{
		result = process(bus, NULL);
		if (result != 0)
			continue;
		clock_gettime(CLOCK_MONOTONIC, &now);
		left = end - ((int64_t) now.tv_sec * 1000 + now.tv_nsec / 1000000);
		result = left > 0 ? wait(bus, (uint64_t) left * 1000) : -ETIMEDOUT;
	}
	if (result >= 0)
		result = set_timeout(bus, RT_BUS_MS * 1000);
	if (result >= 0 && realtime)
	{
		/* Only once rtkit answers: a lowered hard limit cannot be raised again. */
		result = get_property(bus, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
			"org.freedesktop.RealtimeKit1", "RTTimeUSecMax", NULL, 'x', &rtkit_most);
		if (result >= 0)
		{
			/* rtkit demands a limit on the time a realtime thread runs without blocking. Neither limit is raised. */
			if (getrlimit(RLIMIT_RTTIME, &limit) != 0)
				result = -errno;
			else
			{
				if (limit.rlim_cur > RT_TIME_USEC)
					limit.rlim_cur = RT_TIME_USEC;
				if (limit.rlim_max > RT_TIME_USEC)
					limit.rlim_max = RT_TIME_USEC;
				if (setrlimit(RLIMIT_RTTIME, &limit) != 0)
					result = -errno;
			}
		}
		if (result >= 0)
			result = call_method(bus, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
				"org.freedesktop.RealtimeKit1", "MakeThreadRealtimeWithPID", NULL, NULL, "ttu",
				(uint64_t) pid, (uint64_t) tid, (uint32_t) RT_PRIORITY);
	}
	else if (result >= 0)
	{
		result = get_property(bus, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
			"org.freedesktop.RealtimeKit1", "MinNiceLevel", NULL, 'i', &nice_level);
		if (result >= 0 && nice_level < 0)
			result = call_method(bus, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
				"org.freedesktop.RealtimeKit1", "MakeThreadHighPriorityWithPID", NULL, NULL, "tti",
				(uint64_t) pid, (uint64_t) tid, nice_level);
	}
	if (bus)
		unref(bus);
	return result < 0 ? strerror(-result) : NULL;
}

/* One request at a time: after a failure the process does not ask for that kind again. The wait for another request
 * is short, so that a stream's destruction stays bounded and a child forked during a request, which inherits the locked
 * mutex, does not hang; a thread whose wait runs out stays at normal priority. Returns 1 when rtkit did it. */
static int ask_rtkit(struct rt_budget* budget, int pid, int tid, int realtime)
{
	struct timespec now;
	const char* why;
	int done = 0;

	/* pthread_mutex_timedlock() measures on CLOCK_REALTIME. */
	clock_gettime(CLOCK_REALTIME, &now);
	now.tv_nsec += RT_TURN_MS * 1000000;
	now.tv_sec += now.tv_nsec / 1000000000;
	now.tv_nsec %= 1000000000;
	if (pthread_mutex_timedlock(&rt_mutex, &now) != 0)
		return 0;
	clock_gettime(CLOCK_MONOTONIC, &now);
	if (now.tv_sec - budget->window > RT_WINDOW_SECONDS)
	{
		budget->window = now.tv_sec;
		budget->requests = 0;
	}
	if (!budget->failed && __atomic_load_n(&budget->threads, __ATOMIC_RELAXED) < RT_THREADS
		&& budget->requests < RT_REQUESTS)
	{
		budget->requests++;
		why = host_ids(pid, tid) ? request_rtkit(pid, tid, realtime) : "the host's id of the thread is not known";
		if (!why)
		{
			done = 1;
			__atomic_add_fetch(&budget->threads, 1, __ATOMIC_RELAXED);
		}
		else
		{
			budget->failed = 1;
			if (!rt_logged)
				fprintf(stderr, "darling-pwclient: no %s priority for audio: %s\n",
					realtime ? "realtime" : "higher", why);
			rt_logged = 1;
		}
	}
	pthread_mutex_unlock(&rt_mutex);
	return done;
}

/* Runs on its own thread, so that neither the caller nor the loop waits for the bus. */
static void* make_loop_realtime(void* data)
{
	struct darling_pw_stream* stream = data;
	struct loop_thread thread = { .loop = stream->loop };
	int result, tries = 0;

	while ((result = pw_loop_invoke(pw_thread_loop_get_loop(stream->loop), read_loop_thread, 0, NULL, 0, true,
		&thread)) == -EAGAIN && ++tries < 100)
		usleep(1000);
	/* The loop thread is late: nothing was refused, so only this stream goes without. */
	if (result == -EAGAIN)
		return NULL;
	stream->realtime = ask_rtkit(&loop_budget, thread.pid, result >= 0 ? thread.tid : 0, 1);
	return NULL;
}

static void* raise_thread(void* data)
{
	struct darling_pw_stream* stream = data;

	stream->raised = ask_rtkit(&raise_budget, stream->raise_pid, stream->raise_tid, 0);
	return NULL;
}

static int start_helper(pthread_t* helper, void* (*run)(void*), struct darling_pw_stream* stream)
{
	sigset_t all, old;
	int started;

	/* No signal of the program is for this thread, as for PipeWire's own. */
	sigfillset(&all);
	pthread_sigmask(SIG_SETMASK, &all, &old);
	started = pthread_create(helper, NULL, run, stream) == 0;
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	return started;
}

void darling_pw_stream_raise_thread(struct darling_pw_stream* stream)
{
	struct sched_param param;
	int policy;

	if (!stream || stream->has_raise_helper || stream->raised || stream->config.media != DARLING_PW_MEDIA_AUDIO)
		return;
	/* A nice level is inherited. With this flag, threads and processes that the program starts from this thread,
	 * such as from its IOProc, begin at nice 0 again. */
	policy = sched_getscheduler(0);
	if (policy < 0 || sched_getparam(0, &param) != 0
		|| sched_setscheduler(0, policy | SCHED_RESET_ON_FORK, &param) != 0)
		return;
	read_own_ids(&stream->raise_pid, &stream->raise_tid);
	stream->has_raise_helper = start_helper(&stream->raise_helper, raise_thread, stream);
}

static void format_latency(char* out, size_t size, uint32_t frames, uint32_t rate)
{
	snprintf(out, size, "%u/%u", frames, rate);
}

int darling_pw_stream_create(const struct darling_pw_stream_config* config,
	int remote_fd, const struct darling_pw_stream_events* events, void* user_data,
	struct darling_pw_stream** out)
{
	struct darling_pw_stream* stream;
	struct pw_properties* props;
	uint8_t audio_param_area[1024];
	uint8_t video_param_area[DARLING_VIDEO_PARAM_SIZE * DARLING_VIDEO_PARAM_COUNT];
	struct spa_pod_builder builder;
	const struct spa_pod* params[DARLING_VIDEO_PARAM_COUNT];
	size_t n_params = 0, i;
	uint32_t target_id;
	const char* name;
	int remote = remote_fd >= 0;
	int flags = PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS;

	/* Ownership of remote_fd transfers to this function on entry: every exit
	 * path, including these early ones, is responsible for closing it. */
	if (!config || !out)
	{
		if (remote_fd >= 0)
			close(remote_fd);
		return -EINVAL;
	}
	*out = NULL;
	ensure_pw_init();

	stream = calloc(1, sizeof(*stream));
	if (!stream)
	{
		if (remote_fd >= 0)
			close(remote_fd);
		return -ENOMEM;
	}
	stream->config = *config;
	if (events)
		stream->events = *events;
	stream->user_data = user_data;
	stream->state = (int) PW_STREAM_STATE_UNCONNECTED;
	stream->want_active = !config->start_inactive;
	if (config->start_inactive)
		flags |= PW_STREAM_FLAG_INACTIVE;
	stream->format.framerate_denom = 1;
	stream->bytes_per_frame = config->media == DARLING_PW_MEDIA_AUDIO
		? (config->channels ? config->channels : 2) * sizeof(float) : 4;
	pthread_mutex_init(&stream->format_mutex, NULL);

	stream->loop = pw_thread_loop_new(config->name ? config->name : "darling-pipewire", NULL);
	if (!stream->loop)
		goto fail;

	stream->context = pw_context_new(pw_thread_loop_get_loop(stream->loop), NULL, 0);
	if (!stream->context)
		goto fail;

	stream->core = remote_fd >= 0
		? pw_context_connect_fd(stream->context, remote_fd, NULL, 0)
		: pw_context_connect(stream->context, NULL, 0);
	if (!stream->core)
		goto fail;

	/* A portal fd connects to the graph that contains the stream nodes
	 * announced by the portal, so a ScreenCast node id is meaningful there.
	 * Camera portals leave target_id at zero and let that graph choose its
	 * single stream. */
	target_id = config->target_id;
	/* When the user stops the sharing, the stream must not go on with another source, such as a camera. */
	if (remote && (target_id != 0 || (config->target_object && config->target_object[0] != '\0')))
		flags |= PW_STREAM_FLAG_DONT_RECONNECT;
	remote_fd = -1;

	name = config->name ? config->name : "Darling";
	/* The stream is a client of the graph, not a device: PipeWire derives its
	 * media class (Stream/Output/Audio, Stream/Input/Video, ...) from the type,
	 * category and direction below. Declaring a device class such as Audio/Sink
	 * here would make the session manager treat the node as something to link
	 * other streams to, and nothing would ever be connected to it. */
	/* pw_properties_new() is variadic and lives in the host libpipewire: on arm64
	 * Darwin the arguments after the first go on the stack, where the host reads
	 * registers. A NULL key reads no variadic argument and gives empty properties;
	 * pw_properties_set() has fixed arguments. */
	props = pw_properties_new(NULL, NULL);
	if (!props)
		goto fail;
	/* The node's name is the program's where there is one: volume controls show it. */
	pw_properties_set(props, PW_KEY_NODE_NAME, config->application_name ? config->application_name : name);
	pw_properties_set(props, PW_KEY_MEDIA_NAME, name);
	pw_properties_set(props, PW_KEY_MEDIA_TYPE, config->media == DARLING_PW_MEDIA_AUDIO ? "Audio" : "Video");
	pw_properties_set(props, PW_KEY_MEDIA_CATEGORY, config->capture ? "Capture" : "Playback");
	if (config->role)
		pw_properties_set(props, PW_KEY_MEDIA_ROLE, config->role);
	if (config->application_name)
		pw_properties_set(props, PW_KEY_APP_NAME, config->application_name);
	if (config->application_id)
		pw_properties_set(props, PW_KEY_APP_ID, config->application_id);
	/* ScreenCast v6 streams are selected by object serial rather than by the
	 * node id returned in the request response. */
	if (config->target_object && config->target_object[0] != '\0')
		pw_properties_set(props, PW_KEY_TARGET_OBJECT, config->target_object);
	if (config->latency_frames && config->rate)
	{
		char latency[32];
		format_latency(latency, sizeof(latency), config->latency_frames, config->rate);
		pw_properties_set(props, PW_KEY_NODE_LATENCY, latency);
	}

	/* A simple stream makes a connection of its own to the daemon, whatever the remote of the portal is. */
	stream->stream = remote
		? pw_stream_new(stream->core, name, props)
		: pw_stream_new_simple(pw_thread_loop_get_loop(stream->loop), name, props, &stream_events, stream);
	if (!stream->stream)
		goto fail;
	if (remote)
		pw_stream_add_listener(stream->stream, &stream->listener, &stream_events, stream);

	if (config->media == DARLING_PW_MEDIA_AUDIO)
	{
		builder = SPA_POD_BUILDER_INIT(audio_param_area, sizeof(audio_param_area));
		params[0] = build_audio_param(&builder, config);
		n_params = 1;
	}
	else
	{
		for (i = 0; i < DARLING_VIDEO_PARAM_COUNT; i++)
		{
			if (config->rgb_only && !is_rgb_video_format(video_formats[i]))
				continue;
			if (video_formats[i] == SPA_VIDEO_FORMAT_P010_10LE
				&& (!config->allow_hdr || !darling_pw_runtime_supports_hdr()))
				continue;
			builder = SPA_POD_BUILDER_INIT(video_param_area + i * DARLING_VIDEO_PARAM_SIZE,
				DARLING_VIDEO_PARAM_SIZE);
			params[n_params] = build_video_param(&builder, config, video_formats[i]);
			if (!params[n_params])
				goto fail;
			n_params++;
		}
	}
	if (!params[0])
		goto fail;

	if (pw_stream_connect(stream->stream,
		config->capture ? PW_DIRECTION_INPUT : PW_DIRECTION_OUTPUT,
		target_id ? target_id : PW_ID_ANY,
		(enum pw_stream_flags) flags, params, n_params) < 0)
		goto fail;

	/* Started last: everything above ran before the loop thread existed. */
	if (pw_thread_loop_start(stream->loop) < 0)
		goto fail;

	if (config->media == DARLING_PW_MEDIA_AUDIO && !events)
		stream->has_helper = start_helper(&stream->helper, make_loop_realtime, stream);

	*out = stream;
	return 0;

fail:
	if (remote_fd >= 0)
		close(remote_fd);
	if (stream->stream)
		pw_stream_destroy(stream->stream);
	if (stream->core)
		pw_core_disconnect(stream->core);
	if (stream->context)
		pw_context_destroy(stream->context);
	if (stream->loop)
	{
		pw_thread_loop_stop(stream->loop);
		pw_thread_loop_destroy(stream->loop);
	}
	pthread_mutex_destroy(&stream->format_mutex);
	free(stream);
	return -errno;
}

void darling_pw_stream_release_thread(struct darling_pw_stream* stream)
{
	/* rtkit refuses a thread that has ended, as it does the process, and a later thread can get its id. */
	if (stream && stream->has_raise_helper)
	{
		pthread_join(stream->raise_helper, NULL);
		stream->has_raise_helper = 0;
	}
}

void darling_pw_stream_destroy(struct darling_pw_stream* stream)
{
	if (!stream)
		return;

	/* The helper uses the loop. Each waits for RT_TURN_MS and three times RT_BUS_MS at most. */
	if (stream->has_helper)
		pthread_join(stream->helper, NULL);
	if (stream->has_raise_helper)
		pthread_join(stream->raise_helper, NULL);

	pw_thread_loop_lock(stream->loop);
	pw_stream_destroy(stream->stream);
	pw_core_disconnect(stream->core);
	pw_thread_loop_unlock(stream->loop);

	pw_context_destroy(stream->context);
	pw_thread_loop_stop(stream->loop);
	pw_thread_loop_destroy(stream->loop);
	if (stream->realtime)
		__atomic_sub_fetch(&loop_budget.threads, 1, __ATOMIC_RELAXED);
	if (stream->raised)
		__atomic_sub_fetch(&raise_budget.threads, 1, __ATOMIC_RELAXED);
	pthread_mutex_destroy(&stream->format_mutex);
	free(stream);
}

int darling_pw_stream_lock(struct darling_pw_stream* stream)
{
	if (!stream)
		return -EINVAL;
	pw_thread_loop_lock(stream->loop);
	return 0;
}

void darling_pw_stream_unlock(struct darling_pw_stream* stream)
{
	if (stream)
		pw_thread_loop_unlock(stream->loop);
}

int darling_pw_stream_wait(struct darling_pw_stream* stream, int timeout_ms)
{
	struct timespec deadline;
	int result;

	if (!stream)
		return -EINVAL;
	pw_thread_loop_lock(stream->loop);
	/* Every state change signals the loop, so the wait has to run against one
	 * deadline rather than counting wake-ups. */
	pw_thread_loop_get_time(stream->loop, &deadline,
		(int64_t) (timeout_ms > 0 ? timeout_ms : 0) * 1000000);
	while (stream->state != (int) PW_STREAM_STATE_STREAMING
		&& stream->state != (int) PW_STREAM_STATE_ERROR)
	{
		if (pw_thread_loop_timed_wait_full(stream->loop, &deadline) != 0)
			break;
	}
	result = stream->state == (int) PW_STREAM_STATE_STREAMING ? 0 : -ETIMEDOUT;
	pw_thread_loop_unlock(stream->loop);
	return result;
}

int darling_pw_stream_wait_event(struct darling_pw_stream* stream, int timeout_ms)
{
	struct timespec deadline;
	int result;

	if (!stream)
		return -EINVAL;
	pw_thread_loop_lock(stream->loop);
	pw_thread_loop_get_time(stream->loop, &deadline,
		(int64_t) (timeout_ms > 0 ? timeout_ms : 0) * 1000000);
	while (!stream->woken)
	{
		if (pw_thread_loop_timed_wait_full(stream->loop, &deadline) != 0)
			break;
	}
	result = stream->woken;
	stream->woken = 0;
	pw_thread_loop_unlock(stream->loop);
	return result;
}

void darling_pw_stream_wake(struct darling_pw_stream* stream)
{
	if (!stream)
		return;
	pw_thread_loop_lock(stream->loop);
	stream->woken = 1;
	pw_thread_loop_signal(stream->loop, false);
	pw_thread_loop_unlock(stream->loop);
}

int darling_pw_stream_set_active(struct darling_pw_stream* stream, int active)
{
	int result = 0;

	if (!stream)
		return -EINVAL;
	pw_thread_loop_lock(stream->loop);
	stream->want_active = active != 0;
	if (stream->state == (int) PW_STREAM_STATE_PAUSED
		|| stream->state == (int) PW_STREAM_STATE_STREAMING)
		result = pw_stream_set_active(stream->stream, stream->want_active);
	pw_thread_loop_unlock(stream->loop);
	return result;
}

int darling_pw_stream_flush(struct darling_pw_stream* stream)
{
	int result;

	if (!stream)
		return -EINVAL;
	pw_thread_loop_lock(stream->loop);
	result = pw_stream_flush(stream->stream, false);
	pw_thread_loop_unlock(stream->loop);
	return result;
}

int darling_pw_stream_set_latency(struct darling_pw_stream* stream, uint32_t frames)
{
	char latency[32];
	struct spa_dict_item item;
	int result;

	if (!stream || !frames || !stream->config.rate)
		return -EINVAL;
	format_latency(latency, sizeof(latency), frames, stream->config.rate);
	item = SPA_DICT_ITEM_INIT(PW_KEY_NODE_LATENCY, latency);
	pw_thread_loop_lock(stream->loop);
	result = pw_stream_update_properties(stream->stream, &SPA_DICT_INIT(&item, 1));
	pw_thread_loop_unlock(stream->loop);
	return result < 0 ? result : 0;
}

/* Some producers leave chunk.stride unset. Derive the minimum row size so the
 * converter can still address each row without touching adjacent planes. */
static uint32_t default_video_stride(const struct darling_pw_format* format, uint32_t plane)
{
	uint32_t width = format->width ? format->width : 640;
	uint32_t chroma = (width + 1) / 2;

	switch (format->video_format)
	{
		case DARLING_PW_VIDEO_FORMAT_I420:
			return plane == 0 ? width : chroma;
		case DARLING_PW_VIDEO_FORMAT_NV12:
			return plane == 0 ? width : chroma * 2;
		case DARLING_PW_VIDEO_FORMAT_P010:
			return plane == 0 ? width * 2 : chroma * 4;
		case DARLING_PW_VIDEO_FORMAT_YUY2:
		case DARLING_PW_VIDEO_FORMAT_UYVY:
			return width * 2;
		case DARLING_PW_VIDEO_FORMAT_RGB24:
		case DARLING_PW_VIDEO_FORMAT_BGR24:
			return width * 3;
		default:
			return width * 4;
	}
}

static int is_audio_playback(const struct darling_pw_stream* stream)
{
	return stream->config.media == DARLING_PW_MEDIA_AUDIO && !stream->config.capture;
}

/* The stream frames that one cycle of the graph takes, rounded up; 0 when unknown. */
static uint32_t cycle_frames(const struct darling_pw_stream* stream)
{
	const struct spa_io_clock* clock;
	uint64_t frames;

	if (!stream->position)
		return 0;
	clock = &stream->position->clock;
	/* The bound keeps the multiplications below from overflowing. */
	if (!clock->rate.denom || (clock->rate.num && clock->duration > UINT32_MAX / clock->rate.num))
		return 0;
	frames = (clock->duration * clock->rate.num * stream->config.rate + clock->rate.denom - 1)
		/ clock->rate.denom;
	return (uint32_t) frames;
}

/* A video source marks a buffer whose memory holds no picture, or an old one, for example when only the pointer moved. */
static int has_no_picture(struct spa_buffer* buffer)
{
	const struct spa_chunk* chunk = buffer->datas[0].chunk;
	const struct spa_meta_header* header = spa_buffer_find_meta_data(buffer, SPA_META_Header, sizeof(*header));

	return (chunk && ((chunk->flags & SPA_CHUNK_FLAG_CORRUPTED) || chunk->size == 0))
		|| (header && (header->flags & SPA_META_HEADER_FLAG_CORRUPTED));
}

int darling_pw_stream_dequeue(struct darling_pw_stream* stream,
	struct darling_pw_buffer* out, void** cookie)
{
	struct pw_buffer* buffer;
	struct spa_data* data;
	const struct spa_meta_header* header;
	uint32_t i, planes;

	if (!stream || !out || !cookie)
		return -EINVAL;

	memset(out, 0, sizeof(*out));
	out->pts_ns = -1;

	for (;;)
	{
		buffer = pw_stream_dequeue_buffer(stream->stream);
		if (!buffer)
			return 0;
		stream->unplayed -= (uintptr_t) buffer->user_data;
		buffer->user_data = NULL;
		data = &buffer->buffer->datas[0];
		if (data->data && !(stream->config.capture && stream->config.media == DARLING_PW_MEDIA_VIDEO
				&& has_no_picture(buffer->buffer)))
			break;
		pw_stream_queue_buffer(stream->stream, buffer);
		if (!data->data)
			return 0;
	}

	planes = buffer->buffer->n_datas;
	if (planes > 4)
		planes = 4;
	for (i = 0; i < planes; i++)
	{
		struct spa_data* plane = &buffer->buffer->datas[i];
		uint32_t offset, available, size;

		if (!plane->data)
			continue;
		offset = plane->chunk ? plane->chunk->offset : 0;
		if (offset > plane->maxsize)
			offset = 0;
		available = plane->maxsize - offset;
		size = plane->chunk ? plane->chunk->size : available;
		if (size > available)
			size = available;
		out->planes[i] = (uint8_t *) plane->data + offset;
		out->plane_strides[i] = plane->chunk ? plane->chunk->stride : 0;
		if (!out->plane_strides[i] && stream->config.media == DARLING_PW_MEDIA_VIDEO)
			out->plane_strides[i] = default_video_stride(&stream->format, i);
		out->plane_sizes[i] = size;
		if (stream->config.capture)
			out->filled += size;
	}
	{
		uint32_t offset = data->chunk ? data->chunk->offset : 0;
		if (offset > data->maxsize)
			offset = 0;
		out->capacity = data->maxsize - offset;
	}
	out->data = out->planes[0];
	out->stride = out->plane_strides[0];
	out->requested_frames = buffer->requested > UINT32_MAX ? UINT32_MAX : (uint32_t) buffer->requested;
	/* PipeWire asks nothing of a second free buffer, or less than the cycle will take. */
	if (is_audio_playback(stream))
	{
		const uint32_t cycle = cycle_frames(stream);
		if (out->requested_frames < cycle)
			out->requested_frames = cycle;
	}

	/* Prefer the producer's presentation timestamp; fall back to the graph
	 * cycle time (also monotonic nanoseconds) when no header is enabled. */
	header = spa_buffer_find_meta_data(buffer->buffer, SPA_META_Header, sizeof(*header));
	if (header && header->pts >= 0)
	{
		out->pts_ns = header->pts;
		out->flags = header->flags;
	}
	else if (buffer->time > 0)
		out->pts_ns = (int64_t) buffer->time;

	*cookie = buffer;
	return 1;
}

int darling_pw_stream_queue(struct darling_pw_stream* stream, void* cookie, size_t used_bytes)
{
	struct pw_buffer* buffer = cookie;
	struct spa_data* data;

	if (!stream || !buffer)
		return -EINVAL;
	data = &buffer->buffer->datas[0];

	if (!stream->config.capture)
	{
		if (used_bytes > data->maxsize)
			used_bytes = data->maxsize;
		if (data->chunk)
		{
			data->chunk->offset = 0;
			data->chunk->size = used_bytes;
		}
		buffer->size = stream->bytes_per_frame ? used_bytes / stream->bytes_per_frame : 0;
		if (is_audio_playback(stream))
		{
			buffer->user_data = (void*) (uintptr_t) buffer->size;
			stream->unplayed += buffer->size;
		}
	}
	else
	{
		buffer->size = 0;
	}
	return pw_stream_queue_buffer(stream->stream, buffer);
}

int darling_pw_stream_lend(struct darling_pw_stream* stream, struct darling_pw_lent_buffer* out)
{
	struct darling_pw_buffer buffer;
	void* cookie = NULL;
	int result;

	if (!stream || !out || stream->lent)
		return -EINVAL;
	result = darling_pw_stream_dequeue(stream, &buffer, &cookie);
	if (result <= 0)
		return result;
	stream->lent = cookie;
	stream->lent_data = buffer.data;
	stream->lent_capacity = buffer.capacity;
	out->capacity = buffer.capacity > UINT32_MAX ? UINT32_MAX : (uint32_t) buffer.capacity;
	out->filled = buffer.filled > out->capacity ? out->capacity : (uint32_t) buffer.filled;
	out->requested_frames = buffer.requested_frames;
	for (int i = 0; i < 4; i++)
	{
		stream->lent_planes[i] = buffer.planes[i];
		stream->lent_plane_sizes[i] = buffer.planes[i] ? buffer.plane_sizes[i] : 0;
		out->plane_sizes[i] = (uint32_t) stream->lent_plane_sizes[i];
		out->plane_strides[i] = buffer.plane_strides[i];
	}
	out->flags = buffer.flags;
	out->pts_ns = buffer.pts_ns;
	return 1;
}

int darling_pw_stream_lent_read(struct darling_pw_stream* stream, void* data, uint32_t bytes)
{
	if (!stream || !stream->lent || !data || bytes > stream->lent_capacity)
		return -EINVAL;
	memcpy(data, stream->lent_data, bytes);
	return 0;
}

int darling_pw_stream_lent_read_plane(struct darling_pw_stream* stream, uint32_t plane, void* data, uint32_t bytes)
{
	if (!stream || !stream->lent || plane >= 4 || !data || bytes > stream->lent_plane_sizes[plane])
		return -EINVAL;
	if (bytes)
		memcpy(data, stream->lent_planes[plane], bytes);
	return 0;
}

int darling_pw_stream_lent_queue(struct darling_pw_stream* stream, const void* data, uint32_t bytes)
{
	void* cookie;

	if (!stream || !stream->lent || (bytes && !data) || bytes > stream->lent_capacity)
		return -EINVAL;
	if (bytes && !stream->config.capture)
		memcpy(stream->lent_data, data, bytes);
	cookie = stream->lent;
	stream->lent = NULL;
	return darling_pw_stream_queue(stream, cookie, bytes);
}

int darling_pw_stream_get_time(struct darling_pw_stream* stream, struct darling_pw_time* out)
{
	/* A library older than the headers leaves the newer fields as they are. */
	struct pw_time time = {0};
	int result;

	if (!stream || !out)
		return -EINVAL;
	result = pw_stream_get_time_n(stream->stream, &time, sizeof(time));
	if (result < 0)
		return result;
	out->now_ns = time.now;
	out->ticks = time.ticks;
	out->rate_num = time.rate.num;
	out->rate_denom = time.rate.denom;
	out->delay_ticks = time.delay;
	/* time.delay is as of time.now and counts nothing that waits in the stream. time.queued
	 * would miss the buffer that PipeWire has taken but not played yet. */
	if (is_audio_playback(stream) && stream->config.rate && time.rate.num && time.rate.denom)
	{
		uint64_t frames = stream->unplayed + time.buffered;
		struct timespec now;
		int64_t age_ns;
#if PW_CHECK_VERSION(1, 1, 0)
		/* The resampler asked for less than a cycle takes: it still holds the difference. */
		const uint32_t cycle = cycle_frames(stream);

		if (time.size && time.size < cycle)
			frames += cycle - time.size;
#endif

		clock_gettime(CLOCK_MONOTONIC, &now);
		age_ns = (int64_t) now.tv_sec * 1000000000 + now.tv_nsec - time.now;
		if (frames <= INT32_MAX)
			out->delay_ticks += (int64_t) (frames * time.rate.denom
				/ ((uint64_t) time.rate.num * stream->config.rate));
		if (age_ns > 0 && age_ns < 1000000000)
			out->delay_ticks -= (int64_t) ((uint64_t) age_ns * time.rate.denom
				/ ((uint64_t) time.rate.num * 1000000000));
	}
	else if (stream->config.media == DARLING_PW_MEDIA_AUDIO && time.rate.num && time.rate.denom)
	{
		/* What was recorded time.delay before time.now is older than that by now. */
		struct timespec now;
		int64_t age_ns;

		clock_gettime(CLOCK_MONOTONIC, &now);
		age_ns = (int64_t) now.tv_sec * 1000000000 + now.tv_nsec - time.now;
		if (age_ns > 0 && age_ns < 1000000000)
			out->delay_ticks += (int64_t) ((uint64_t) age_ns * time.rate.denom
				/ ((uint64_t) time.rate.num * 1000000000));
	}
	return 0;
}

int darling_pw_stream_get_format(struct darling_pw_stream* stream, struct darling_pw_format* out)
{
	if (!stream || !out)
		return -EINVAL;
	pthread_mutex_lock(&stream->format_mutex);
	*out = stream->format;
	pthread_mutex_unlock(&stream->format_mutex);
	return 0;
}

int darling_pw_stream_state(struct darling_pw_stream* stream)
{
	return stream ? stream->state : (int) PW_STREAM_STATE_ERROR;
}
