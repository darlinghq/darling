/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CHANNEL_EXPORT
#define CHANNEL_EXPORT __attribute__((visibility("default")))
#define CHANNEL_EXPORT_LOCAL
#endif

/* Rung 3 symbol names; real signatures/semantics UNKNOWN; GUESS no-op link/symbol stubs (do not call) */
CHANNEL_EXPORT void channel_abandon_message(void) {}
CHANNEL_EXPORT void channel_bytes_received(void) {}
CHANNEL_EXPORT void channel_bytes_sent(void) {}
CHANNEL_EXPORT void channel_commit_message(void) {}
CHANNEL_EXPORT void channel_create_asymmetric_endpoint_and_request(void) {}
CHANNEL_EXPORT void channel_dispatch_activate(void) {}
CHANNEL_EXPORT void channel_dispatch_cancel(void) {}
CHANNEL_EXPORT void channel_dispatch_create_from_reply(void) {}
CHANNEL_EXPORT void channel_dispatch_create_from_request(void) {}
CHANNEL_EXPORT void channel_dispatch_is_closed(void) {}
CHANNEL_EXPORT void channel_dispatch_set_cancel_handler(void) {}
CHANNEL_EXPORT void channel_dispatch_set_message_handler(void) {}
CHANNEL_EXPORT void channel_dispatch_try_activate(void) {}
CHANNEL_EXPORT void channel_get_readonly_shared_memory(void) {}
CHANNEL_EXPORT void channel_get_readwrite_shared_memory(void) {}
CHANNEL_EXPORT void channel_release(void) {}
CHANNEL_EXPORT void channel_reserve_aligned_message(void) {}
CHANNEL_EXPORT void channel_retain(void) {}
CHANNEL_EXPORT void channel_rt_close(void) {}
CHANNEL_EXPORT void channel_rt_create_from_reply(void) {}
CHANNEL_EXPORT void channel_rt_create_from_request(void) {}
CHANNEL_EXPORT void channel_rt_poll_closed(void) {}
CHANNEL_EXPORT void channel_rt_pop_message(void) {}
CHANNEL_EXPORT void channel_rt_probe_message(void) {}
CHANNEL_EXPORT void channel_rt_receive_message(void) {}
CHANNEL_EXPORT void channel_rt_unwire(void) {}
CHANNEL_EXPORT void channel_rt_wait_message(void) {}
CHANNEL_EXPORT void channel_rt_wire(void) {}
CHANNEL_EXPORT void channel_seqlock_read_try_end(void) {}
CHANNEL_EXPORT void channel_seqlock_read_try_start(void) {}
CHANNEL_EXPORT void channel_seqlock_write_end(void) {}
CHANNEL_EXPORT void channel_seqlock_write_start(void) {}

#ifdef CHANNEL_EXPORT_LOCAL
#undef CHANNEL_EXPORT
#undef CHANNEL_EXPORT_LOCAL
#endif
