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

// The protocol between WebKit.framework's proxy slices (i386, ppc) and the WebKit runner, the
// private 64-bit helper of WebKit.framework that hosts the real web views for them.
//
// This header is shared by both ends and is compiled by clang (i386, x86_64, arm64) and by the
// GCC of the ppc toolchain: plain C, no C11, no compiler builtins.
//
// Transport: Mach messages, one receive right at each end (see WKRChannel.h).
//
// Wire format. The Mach header, the descriptors (ports, out-of-line memory) and the trailer are
// the kernel's business, in the byte order of each task. Everything after the descriptors - the
// message body - is defined here byte by byte and is the same for every architecture:
//
//   - integers are little-endian, of the width named (u8, u16, u32, u64, i32, i64);
//   - floating-point values are IEEE 754 binary64 (a CGFloat of any width is widened), sent as the
//     u64 of their bit pattern;
//   - booleans are a u32, 0 or 1;
//   - strings are a u32 byte count followed by that many bytes of UTF-8, no terminator, then
//     zero bytes up to a multiple of 4 (a null string has the count 0xFFFFFFFF and no bytes);
//   - byte blobs are encoded like strings, with arbitrary content;
//   - rectangles are four f64: x, y, width, height, in view points with the origin at the top
//     left (the proxy's WebView and the runner's views are flipped);
//   - fields are packed in the order listed for each message, each starting at a multiple of 4
//     bytes from the start of the body.
//
// No C struct is ever sent as is: each end encodes and decodes the fields one by one with
// WKRWire.h, so the byte order and the alignment rules of the compiler do not matter. The ppc
// slice, which is big-endian, converts; the little-endian slices do too, by the same code.
//
// Every body starts with the common header:
//
//   u32 magic          WKR_MAGIC
//   u32 version        WKR_PROTOCOL_VERSION of the sender
//   u32 serial         nonzero, increasing per sender
//   u32 replyTo        serial of the request answered, or 0
//   u32 viewID         the web view the message is about, or 0 for the connection
//   u32 flags          WKR_FLAG_*
//
// The message ID is the msgh_id of the Mach header (a WKR_MSG_* value). A message whose body is
// larger than WKR_INLINE_BODY_MAX travels as one out-of-line memory descriptor instead.
//
// Pixels: a frame buffer is 32 bits per pixel, premultiplied alpha, stored in memory as the bytes
// B, G, R, A for each pixel, rows top first, `stride` bytes apart. In Core Graphics terms that is
// kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little on every architecture, so neither
// end swaps pixels.

#ifndef WKR_PROTOCOL_H
#define WKR_PROTOCOL_H

#include <stdint.h>

#define WKR_MAGIC 0x31524b57u /* "WKR1" read as little-endian bytes */
#define WKR_PROTOCOL_VERSION 1u

#define WKR_HEADER_SIZE 24u
// Bodies up to this size are sent inline; larger ones out of line.
#define WKR_INLINE_BODY_MAX (16u * 1024u)
// The largest body either end accepts.
#define WKR_BODY_MAX (64u * 1024u * 1024u)

// flags of the common header
#define WKR_FLAG_WANTS_REPLY 0x1u   // the sender waits for a message with replyTo = serial

// Where the proxy finds the runner, inside WebKit.framework. Its absence means no runner was
// built (no 64-bit WebKit): the proxy then keeps the behaviour of the stub.
#define WKR_RUNNER_PATH "/System/Library/Frameworks/WebKit.framework/Versions/A/Helpers/WebKitRunner"
// The runner's first argument, followed by the bootstrap name to look up.
#define WKR_RUNNER_CHECKIN_ARG "--checkin"
// The bootstrap name a client checks in for its runner: prefix, client pid and a counter.
#define WKR_CHECKIN_NAME_PREFIX "org.darlinghq.WebKitRunner"

// Message IDs (msgh_id). Requests marked (sync) are sent with WKR_FLAG_WANTS_REPLY and answered
// with WKR_MSG_REPLY unless another reply is named. Ranges are left for the work packages listed
// in the design (vd-upstream/handover/webkit-oop-design.md); a receiver answers an ID it does not
// know with WKR_MSG_REPLY and status WKR_STATUS_UNSUPPORTED when a reply is wanted, and ignores it
// otherwise.
enum {
	// --- connection (0x5752xx00) ------------------------------------------------------------
	WKR_MSG_BASE = 0x57520000,

	// runner -> client, to the checked-in port, with one port descriptor: a send right to the
	// runner's port. Body: u32 runner pid, u32 CPU type (mach/machine.h) of the runner.
	WKR_MSG_HELLO = WKR_MSG_BASE + 0x001,
	// client -> runner, with one port descriptor: a send right to the client's port.
	// Body: u32 client pid, u32 client CPU type, u32 big-endian (1 if the client is), string
	// client bundle path (may be null). The runner uses the bundle only for the client's identity:
	// the data directories and preference domain WebKit derives from the main bundle (WP-B).
	// Behaviour never depends on which application the client is.
	WKR_MSG_HELLO_ACK = WKR_MSG_BASE + 0x002,
	// either way (sync). Body: u64 cookie. Reply WKR_MSG_REPLY with status 0 and u64 cookie.
	WKR_MSG_PING = WKR_MSG_BASE + 0x003,
	// the answer to any request that wants one. Body: i32 status (WKR_STATUS_*), then the
	// request's result fields as documented with the request.
	WKR_MSG_REPLY = WKR_MSG_BASE + 0x004,
	// client -> runner: the client is going away; the runner exits once its views are gone.
	WKR_MSG_GOODBYE = WKR_MSG_BASE + 0x005,

	// --- views and display (0x575201xx), WP-A ----------------------------------------------
	// client -> runner (sync). viewID is chosen by the client. Body: u32 kind (WKR_VIEW_KIND_*),
	// f64 width, f64 height, f64 backing scale, string frame name, string group name.
	// Reply fields: none (the first surface follows as WKR_MSG_SURFACE).
	WKR_MSG_VIEW_CREATE = WKR_MSG_BASE + 0x101,
	WKR_MSG_VIEW_DESTROY = WKR_MSG_BASE + 0x102,
	// client -> runner. Body: f64 width, f64 height, f64 backing scale.
	WKR_MSG_VIEW_RESIZE = WKR_MSG_BASE + 0x103,
	// runner -> client, with one port descriptor: a memory entry (read-only) of the frame
	// buffer, to be mapped with vm_map. Replaces the previous buffer of the view.
	// Body: u32 surface ID, u32 pixel width, u32 pixel height, u32 stride, u64 byte size,
	// f64 backing scale.
	WKR_MSG_SURFACE = WKR_MSG_BASE + 0x104,
	// runner -> client: the buffer holds a new frame. Body: u32 surface ID, u32 frame serial,
	// rect damage. The runner does not write to the buffer again until it gets the ack.
	WKR_MSG_FRAME_READY = WKR_MSG_BASE + 0x105,
	// client -> runner: the frame was drawn and the buffer may be reused. Body: u32 surface ID,
	// u32 frame serial.
	WKR_MSG_FRAME_ACK = WKR_MSG_BASE + 0x106,
	// client -> runner: the view was shown or hidden, or its window became key or not.
	// Body: u32 visible, u32 window key, u32 window active.
	WKR_MSG_VIEW_STATE = WKR_MSG_BASE + 0x107,

	// --- loading and navigation (0x575202xx), WP-B / WP-C -----------------------------------
	// client -> runner. Body: u32 navigation ID (client chosen), string URL, string HTTP method
	// (null for GET), blob HTTP body (null for none), u32 header count, then that many pairs of
	// strings (name, value), u32 cache policy, f64 timeout.
	WKR_MSG_LOAD_REQUEST = WKR_MSG_BASE + 0x201,
	// client -> runner. Body: u32 navigation ID, blob data, string MIME type, string text
	// encoding name, string base URL. (loadHTMLString:baseURL: sends the UTF-8 of the string.)
	WKR_MSG_LOAD_DATA = WKR_MSG_BASE + 0x202,
	WKR_MSG_STOP_LOADING = WKR_MSG_BASE + 0x203,
	// client -> runner. Body: u32 navigation ID, u32 from origin.
	WKR_MSG_RELOAD = WKR_MSG_BASE + 0x204,
	// client -> runner. Body: u32 navigation ID, i32 steps (negative: back).
	WKR_MSG_GO = WKR_MSG_BASE + 0x205,

	// runner -> client: frame load progress of the main frame (subframes: WP-B, with frame
	// handles). Body: u32 navigation ID (0 if started by the page), u32 frame ID (1: main),
	// string URL.
	WKR_MSG_DID_START_PROVISIONAL = WKR_MSG_BASE + 0x221,
	// Body: u32 navigation ID, u32 frame ID, string URL, string MIME type.
	WKR_MSG_DID_COMMIT = WKR_MSG_BASE + 0x222,
	// Body: u32 navigation ID, u32 frame ID.
	WKR_MSG_DID_FINISH = WKR_MSG_BASE + 0x223,
	// Body: u32 navigation ID, u32 frame ID, u32 provisional (1: failed before commit), then the
	// error: string domain, i64 code, string localized description, string failing URL.
	WKR_MSG_DID_FAIL = WKR_MSG_BASE + 0x224,
	// Body: u32 frame ID, string title.
	WKR_MSG_DID_RECEIVE_TITLE = WKR_MSG_BASE + 0x225,
	// Body: f64 estimated progress, u32 state (WKR_PROGRESS_*).
	WKR_MSG_PROGRESS = WKR_MSG_BASE + 0x226,
	// Body: u32 can go back, u32 can go forward.
	WKR_MSG_BACK_FORWARD_STATE = WKR_MSG_BASE + 0x227,

	// runner -> client (sync) policy and UI delegate questions: WP-B / WP-C, 0x575203xx.
	WKR_MSG_POLICY_FIRST = WKR_MSG_BASE + 0x300,
	// input, focus, cursor, IME: WP-D, 0x575204xx.
	WKR_MSG_INPUT_FIRST = WKR_MSG_BASE + 0x400,
	// JavaScript, script objects, DOM handles: WP-E, 0x575205xx. Values and operations are those of
	// WKRValue.h.
	// The DOM of the proxies is built on these operations on script objects.
	WKR_MSG_SCRIPT_FIRST = WKR_MSG_BASE + 0x500,
	// client -> runner (sync). Body: u32 operation (WKR_SCRIPT_*), u32 target handle (0: the window
	// object of the main frame), string name, u32 index, u32 value count, then the values.
	// Reply fields: one value.
	WKR_MSG_SCRIPT_CALL = WKR_MSG_SCRIPT_FIRST + 0x00,
	// client -> runner. Body: u32 handle, u32 references given back.
	WKR_MSG_SCRIPT_RELEASE = WKR_MSG_SCRIPT_FIRST + 0x01,
	// runner -> client (sync): a script uses an object of the client. Body: u32 operation
	// (WKR_CLIENT_*), u32 handle, string script name (or key), u32 value count, then the values.
	// Reply fields: string exception to raise (null for none), one value.
	WKR_MSG_SCRIPT_CLIENT_CALL = WKR_MSG_SCRIPT_FIRST + 0x02,
	// runner -> client. Body: u32 handle, u32 references given back.
	WKR_MSG_SCRIPT_RELEASE_CLIENT = WKR_MSG_SCRIPT_FIRST + 0x03,
	// runner -> client (sync): the window object of a frame was cleared for a new page, and the
	// client may now add its objects. Body: u32 frame ID. Reply fields: none.
	WKR_MSG_SCRIPT_DID_CLEAR_WINDOW = WKR_MSG_SCRIPT_FIRST + 0x04,
	// preferences, cookies, data stores: WP-B / WP-C, 0x575206xx.
	WKR_MSG_SETTINGS_FIRST = WKR_MSG_BASE + 0x600,

	WKR_MSG_LAST = WKR_MSG_BASE + 0xFFF
};

// WKR_MSG_REPLY status
enum {
	WKR_STATUS_OK = 0,
	WKR_STATUS_UNSUPPORTED = -1,  // the receiver does not know the message
	WKR_STATUS_NO_VIEW = -2,      // no view with that viewID
	WKR_STATUS_BAD_MESSAGE = -3,  // the body could not be decoded
	WKR_STATUS_FAILED = -4        // the request was understood and could not be carried out
};

// WKR_MSG_VIEW_CREATE kind
enum {
	WKR_VIEW_KIND_LEGACY = 1,   // a WebView (WebKit 1 API)
	WKR_VIEW_KIND_MODERN = 2    // a WKWebView
};

// WKR_MSG_PROGRESS state
enum {
	WKR_PROGRESS_STARTED = 1,
	WKR_PROGRESS_CHANGED = 2,
	WKR_PROGRESS_FINISHED = 3
};

#define WKR_MAIN_FRAME_ID 1u

#endif
