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
// Message ID ranges (the offset from WKR_MSG_BASE). Each work package of the design
// (vd-upstream/handover/webkit-oop-design.md, section 14) adds its messages only inside its own
// block of the enum below, so that they do not collide:
//
//   0x001-0x0FF  connection                                  WP-A
//   0x100-0x1FF  views and display                           WP-A
//   0x200-0x27F  loading and navigation                      WP-B (WP-C uses these too)
//   0x280-0x2FF  loading and navigation, WKWebView only      WP-C
//   0x300-0x37F  delegate questions, WebView                 WP-B
//   0x380-0x3FF  delegate questions, WKWebView               WP-C
//   0x400-0x4FF  input, focus, cursor, IME                   WP-D
//   0x500-0x5FF  JavaScript, script objects, DOM handles     WP-E
//   0x600-0x67F  preferences, cookies, data: WebView         WP-B
//   0x680-0x6FF  preferences, cookies, data: WKWebView       WP-C
//   0x700-0x7FF  ppc, HIWebView                              WP-F
//   0x800-0x8FF  test support                                WP-G
//   0x900-0xFFF  unassigned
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
	// runner -> client, with one port descriptor: a memory entry (read-only) of the view's two
	// frame buffers, to be mapped with vm_map. Buffer 1 starts `buffer distance` bytes after
	// buffer 0. Replaces the view's previous surface, which the client keeps showing until the
	// first frame of the new one.
	// Body: u32 surface ID, u32 pixel width, u32 pixel height, u32 stride, u64 byte size of the
	// whole region, f64 backing scale, u64 buffer distance.
	WKR_MSG_SURFACE = WKR_MSG_BASE + 0x104,
	// runner -> client: the named buffer holds a new frame. Body: u32 surface ID, u32 frame serial,
	// rect damage (in view points), u32 buffer index (0 or 1).
	WKR_MSG_FRAME_READY = WKR_MSG_BASE + 0x105,
	// client -> runner: the client shows the frame's buffer now and no longer reads the other one,
	// which the runner may write. Until the ack the runner writes neither.
	// Body: u32 surface ID, u32 frame serial.
	WKR_MSG_FRAME_ACK = WKR_MSG_BASE + 0x106,
	// client -> runner: the view was shown or hidden, or its window became key or not. A hidden
	// view is drawn at a low rate only.
	// Body: u32 visible, u32 window key, u32 window active.
	WKR_MSG_VIEW_STATE = WKR_MSG_BASE + 0x107,
	// client -> runner: -[WebView setDrawsBackground:]. Without a background the frames are
	// transparent where the page paints nothing. Body: u32 draws background.
	WKR_MSG_VIEW_DRAWS_BACKGROUND = WKR_MSG_BASE + 0x108,
	// Catalyst view creation. VIEW_CREATE body plus u32 persistent and string store UUID.
	// For a WKWebView, then: u32 count and that many strings, the URL schemes the application has
	// handlers for.
	// Use a separate message so older runners cannot silently use their default data store.
	WKR_MSG_VIEW_CREATE_CATALYST = WKR_MSG_BASE + 0x109,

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

	// --- WP-C: loading, WKWebView only (0x57520280-0x575202FF) -----------------------------

	// The application's WKURLSchemeHandler objects live in the client; the runner's web view
	// asks for them. The task ID is chosen by the runner.
	// runner -> client. Body: u32 task ID, request (WKRLegacyCoding.h).
	WKR_MSG_MODERN_SCHEME_START = WKR_MSG_BASE + 0x280,
	// runner -> client: the page no longer wants the task. Body: u32 task ID.
	WKR_MSG_MODERN_SCHEME_STOP = WKR_MSG_BASE + 0x281,
	// client -> runner. Body: u32 task ID, response (WKRLegacyCoding.h).
	WKR_MSG_MODERN_SCHEME_RESPONSE = WKR_MSG_BASE + 0x282,
	// client -> runner. Body: u32 task ID, blob data.
	WKR_MSG_MODERN_SCHEME_DATA = WKR_MSG_BASE + 0x283,
	// client -> runner. Body: u32 task ID.
	WKR_MSG_MODERN_SCHEME_FINISH = WKR_MSG_BASE + 0x284,
	// client -> runner. Body: u32 task ID, error (WKRLegacyCoding.h).
	WKR_MSG_MODERN_SCHEME_FAIL = WKR_MSG_BASE + 0x285,

	// --- WP-B: runner -> client (sync) delegate questions of WebView (0x57520300-0x5752037F)
	WKR_MSG_POLICY_FIRST = WKR_MSG_BASE + 0x300,
	// Frames are named by a "frame ref": u32 frame ID (WKR_MAIN_FRAME_ID for the main frame),
	// u32 parent frame ID (0 for the main frame), string frame name. A request and a response are
	// the fields of WKRLegacyWire.h.

	// runner -> client. Body: u32 count, then per frame (parents before children): frame ref,
	// string URL. The complete tree; frames not listed are gone.
	WKR_MSG_LEGACY_FRAME_TREE = WKR_MSG_BASE + 0x300,
	// runner -> client. Body: frame ref, u32 provisional, request (current), request (initial),
	// response (URL null if there is none), string unreachable URL.
	WKR_MSG_LEGACY_DATA_SOURCE = WKR_MSG_BASE + 0x301,
	// runner -> client: a frame load delegate event. Body: u32 WKR_FRAME_EVENT_*, frame ref,
	// string title (title event) or null, then the error: string domain, i64 code,
	// string description, string failing URL (all null/0 unless the event is a failure).
	// The start, commit, finish, failure and title events of the main frame are not sent this
	// way (they have their own messages).
	WKR_MSG_LEGACY_FRAME_EVENT = WKR_MSG_BASE + 0x302,
	// runner -> client. Body: u32 count, u32 index of the current item (0xFFFFFFFF: none), then
	// per item: u32 item ID, string URL, string original URL, string title, f64 last visited.
	WKR_MSG_LEGACY_HISTORY = WKR_MSG_BASE + 0x303,
	// runner -> client (sync, the decision may come later). Body: u32 decision ID,
	// u32 WKR_POLICY_*, frame ref, request, u32 navigation type, u32 modifier flags,
	// string original URL, string link URL, string new frame name, string MIME type.
	// Reply fields: u32 WKR_DECISION_*. WKR_DECISION_PENDING: the runner keeps its listener until
	// WKR_MSG_LEGACY_POLICY_DECIDED.
	WKR_MSG_LEGACY_POLICY = WKR_MSG_BASE + 0x304,
	// runner -> client (sync). Body: u32 WKR_PANEL_*, frame ref, string message, string default
	// text. Reply fields: u32 confirmed, string text (null if the prompt was cancelled).
	WKR_MSG_LEGACY_PANEL = WKR_MSG_BASE + 0x305,
	// runner -> client (sync). Body: request. Reply fields: u32 view ID of the new view (0: no
	// window is opened). The client creates that view (WKR_MSG_VIEW_CREATE) before it replies.
	WKR_MSG_LEGACY_CREATE_VIEW = WKR_MSG_BASE + 0x306,
	// runner -> client. Body: u32 WKR_UI_*, string text.
	WKR_MSG_LEGACY_UI_EVENT = WKR_MSG_BASE + 0x307,
	// runner -> client (sync if the client can change the request). Body: u32 resource ID,
	// frame ref, request, response (the redirect's; URL null otherwise).
	// Reply fields: u32 proceed, request (if proceed).
	WKR_MSG_LEGACY_WILL_SEND = WKR_MSG_BASE + 0x308,
	// runner -> client. Body: u32 WKR_RESOURCE_*, u32 resource ID, frame ref, response,
	// u64 length, string error domain, i64 error code, string error description.
	WKR_MSG_LEGACY_RESOURCE_EVENT = WKR_MSG_BASE + 0x309,
	// runner -> client. Body: f64 estimated progress.
	WKR_MSG_LEGACY_PROGRESS = WKR_MSG_BASE + 0x30A,
	// runner -> client, with view ID 0, as a download outlives its view (sync for the events
	// WKRLegacyWire.h marks). Body: u32 WKR_DOWNLOAD_*, u32 download ID (chosen by the runner),
	// u32 view ID of the web view it began in, request (begin: the first; will send: the next),
	// response (response event; the redirect's for will send), u64 length (data event), string
	// text, then the error: string domain, i64 code, string description, string failing URL.
	WKR_MSG_LEGACY_DOWNLOAD = WKR_MSG_BASE + 0x310,
	// runner -> client: a file input was activated. Body: u32 panel ID, u32 allow multiple files.
	// Answered by WKR_MSG_LEGACY_OPEN_PANEL_RESULT at any later time.
	WKR_MSG_LEGACY_OPEN_PANEL = WKR_MSG_BASE + 0x311,
	// runner -> client: the icon of the main frame's page. Body: string page URL, string icon
	// URL, blob image (TIFF).
	WKR_MSG_LEGACY_ICON = WKR_MSG_BASE + 0x312,
	// either direction, with view ID 0: the cookies of the sender changed. Body: blob changes (a
	// property list, see WKRCookies.m). The first message of a client has all its cookies.
	WKR_MSG_COOKIES = WKR_MSG_BASE + 0x313,
	// runner -> client: a page asked to be printed (window.print()). Body: frame ref.
	WKR_MSG_LEGACY_PRINT_FRAME = WKR_MSG_BASE + 0x314,

	// --- WP-C: delegate questions of WKWebView (0x57520380-0x575203FF) ----------------------

	// WKWebView (WKR_VIEW_KIND_MODERN). "value" is a serialized
	// script value (WKRValue.h; never an object or a reference). "action" is: string URL, string HTTP method, i32 navigation
	// type, u32 modifier flags, i32 button number, u32 source frame is main, u32 has target frame,
	// u32 target frame is main, u32 header count, then that many pairs of strings.
	//
	// client -> runner: the view's configuration; sent after VIEW_CREATE, before each load and
	// when it changes. Body: u32 JavaScript enabled, u32 scripts may open windows, f64 minimum
	// font size, string custom user agent (null: none), f64 page zoom, u32 script count, then
	// (string source, u32 injection time, u32 main frame only) each, u32 handler count, then a
	// string name each.
	WKR_MSG_MODERN_CONFIGURE = WKR_MSG_BASE + 0x380,
	// client -> runner. Body: u32 request ID, string script.
	WKR_MSG_MODERN_EVALUATE = WKR_MSG_BASE + 0x381,
	// client -> runner. Body: u32 question ID, u32 allow.
	WKR_MSG_MODERN_POLICY_DECISION = WKR_MSG_BASE + 0x382,
	// client -> runner. Body: u32 question ID, u32 OK, string text (prompt; null: cancelled).
	WKR_MSG_MODERN_PANEL_RESULT = WKR_MSG_BASE + 0x383,
	// client -> runner. Body: u32 navigation ID, string file URL, string read access URL.
	WKR_MSG_MODERN_LOAD_FILE = WKR_MSG_BASE + 0x384,
	// Client -> runner, opts into document scroll geometry for this view. No body.
	WKR_MSG_MODERN_OBSERVE_SCROLL = WKR_MSG_BASE + 0x385,
	// Client -> runner. Body: f64 document scroll X, f64 document scroll Y.
	WKR_MSG_MODERN_SCROLL_TO = WKR_MSG_BASE + 0x386,
	// Client -> runner. Body: u32 request ID, u32 asynchronous, string source,
	// u32 world (0 page, 1 default client, 2 named), string name, value arguments.
	WKR_MSG_MODERN_SCRIPT_IN_WORLD = WKR_MSG_BASE + 0x387,
	// Client -> runner. Body: u32 navigation ID, request, response, blob document bytes.
	WKR_MSG_MODERN_SIMULATED_LOAD = WKR_MSG_BASE + 0x388,
	// Runner -> opted-in client. Body: f64 document width and height, f64 scroll X and Y.
	WKR_MSG_MODERN_SCROLL_GEOMETRY = WKR_MSG_BASE + 0x39E,
	// runner -> client. Body: u32 request ID, u32 succeeded, then a value, or string error
	// domain, i64 code, string description.
	WKR_MSG_MODERN_EVALUATE_RESULT = WKR_MSG_BASE + 0x390,
	// runner -> client, answered by POLICY_DECISION at any later time. Body: u32 question ID,
	// action.
	WKR_MSG_MODERN_POLICY_ACTION = WKR_MSG_BASE + 0x391,
	// Body: u32 question ID, string URL, string MIME type, i64 expected length, i32 HTTP status
	// (0: not HTTP), u32 main frame, u32 can show MIME type, u32 header count, then pairs.
	WKR_MSG_MODERN_POLICY_RESPONSE = WKR_MSG_BASE + 0x392,
	// runner -> client, answered by PANEL_RESULT. Body: u32 question ID, u32 kind
	// (WKR_PANEL_*), string message, string default text, string frame URL, u32 main frame.
	WKR_MSG_MODERN_PANEL = WKR_MSG_BASE + 0x393,
	// Body: string handler name, value, string frame URL, u32 main frame.
	WKR_MSG_MODERN_SCRIPT_MESSAGE = WKR_MSG_BASE + 0x394,
	// runner -> client (sync). Body: action, then the window features x, y, width, height as
	// (u32 present, f64 value) each. Reply fields: u32 view ID (0: no window), f64 width,
	// f64 height, f64 backing scale. The runner creates the view with that ID itself (no
	// VIEW_CREATE), with the configuration WebKit gave it.
	WKR_MSG_MODERN_CREATE_VIEW = WKR_MSG_BASE + 0x395,
	// runner -> client: window.close(). No fields.
	WKR_MSG_MODERN_DID_CLOSE = WKR_MSG_BASE + 0x396,
	// runner -> client. Body: string URL, u32 loading.
	WKR_MSG_MODERN_STATE = WKR_MSG_BASE + 0x397,
	// runner -> client: the web content process of the view ended. No fields.
	WKR_MSG_MODERN_PROCESS_GONE = WKR_MSG_BASE + 0x398,
	// runner -> client. Body: u32 navigation ID, u32 frame ID.
	WKR_MSG_MODERN_DID_REDIRECT = WKR_MSG_BASE + 0x399,

	// --- WP-D: input, focus, cursor, IME (0x575204xx) ---------------------------------------
	// Points are in the view, top left origin. Modifiers are NSEventModifierFlags, types are
	// NSEventType values, timestamps are those of the client's NSEvent. The fields of the input
	// events are listed by the structures of WKRInputWire.h.
	WKR_MSG_INPUT_FIRST = WKR_MSG_BASE + 0x400,
	// client -> runner: WKRMouseInput.
	WKR_MSG_INPUT_MOUSE = WKR_MSG_BASE + 0x401,
	// client -> runner: WKRScrollInput.
	WKR_MSG_INPUT_SCROLL = WKR_MSG_BASE + 0x402,
	// client -> runner: WKRKeyInput (key down, key up and flags changed).
	WKR_MSG_INPUT_KEY = WKR_MSG_BASE + 0x403,
	// client -> runner. Body: u32 focused (the proxy view is the first responder).
	WKR_MSG_INPUT_FOCUS = WKR_MSG_BASE + 0x404,
	// client -> runner: input method composition. Body: string, u32 selected location, u32
	// selected length, u32 replacement location, u32 replacement length (WKR_NOT_FOUND: none).
	WKR_MSG_INPUT_MARKED_TEXT = WKR_MSG_BASE + 0x405,
	// client -> runner. Body: string, u32 replacement location, u32 replacement length.
	WKR_MSG_INPUT_INSERT_TEXT = WKR_MSG_BASE + 0x406,
	WKR_MSG_INPUT_UNMARK_TEXT = WKR_MSG_BASE + 0x407,
	// client -> runner (sync). Body: u32 location, u32 length. Reply fields: rect (of the first
	// line of the range, in the view), u32 actual location, u32 actual length.
	WKR_MSG_INPUT_TEXT_RECT = WKR_MSG_BASE + 0x408,
	// client -> runner: an editing action. Body: string selector name (copy:, paste:, ...).
	WKR_MSG_INPUT_COMMAND = WKR_MSG_BASE + 0x409,
	// client -> runner: an item of a context menu was chosen. Body: u32 menu ID, u32 item ID.
	WKR_MSG_INPUT_MENU_CHOICE = WKR_MSG_BASE + 0x40A,
	// client -> runner: something was dropped on the view. Body: f64 x, f64 y, u32 modifiers,
	// u32 file count, that many strings (paths), string URL, string text.
	WKR_MSG_INPUT_DROP = WKR_MSG_BASE + 0x40B,

	// runner -> client. Body: u32 kind (WKR_CURSOR_*); for WKR_CURSOR_IMAGE then blob image
	// (TIFF), f64 hot spot x, f64 hot spot y.
	WKR_MSG_INPUT_CURSOR = WKR_MSG_BASE + 0x421,
	// runner -> client. Body: string tool tip (null: none).
	WKR_MSG_INPUT_TOOLTIP = WKR_MSG_BASE + 0x422,
	// runner -> client. Body: u32 menu ID, then a menu: u32 item count, per item u32 item ID,
	// u32 flags (WKR_MENU_*), string title, menu (the submenu; count 0 if none).
	WKR_MSG_INPUT_CONTEXT_MENU = WKR_MSG_BASE + 0x423,
	// runner -> client: keyboard focus left the page. Body: u32 backwards.
	WKR_MSG_INPUT_FOCUS_OUT = WKR_MSG_BASE + 0x424,

	// --- WP-E: JavaScript, script objects, DOM handles (0x575205xx) -------------------------
	// Values and operations are those of WKRValue.h.
	// The DOM of the proxies is built on these operations on script objects.
	WKR_MSG_SCRIPT_FIRST = WKR_MSG_BASE + 0x500,
	// client -> runner (sync). Body: u32 operation (WKR_SCRIPT_*), u32 target handle (0: the window
	// object of the main frame), string name, u32 index, u32 value count, then the values.
	// Reply fields: one value.
	WKR_MSG_SCRIPT_CALL = WKR_MSG_SCRIPT_FIRST + 0x00,
	// client -> runner. Body: u32 handle, u32 references given back.
	WKR_MSG_SCRIPT_RELEASE = WKR_MSG_SCRIPT_FIRST + 0x01,
	// runner -> client (sync): a script uses an object of the client. Body: u32 operation
	// (WKR_CLIENT_*), u32 handle, string method name (WKRValue.h) or key, u32 value count, then the values.
	// Reply fields: string exception to raise (null for none), one value.
	WKR_MSG_SCRIPT_CLIENT_CALL = WKR_MSG_SCRIPT_FIRST + 0x02,
	// runner -> client. Body: u32 handle, u32 references given back.
	WKR_MSG_SCRIPT_RELEASE_CLIENT = WKR_MSG_SCRIPT_FIRST + 0x03,
	// runner -> client (sync): the window object of a frame was cleared for a new page, and the
	// client may now add its objects. Body: frame ref (WKRLegacyWire.h), one value (the window object). Reply fields: none.
	WKR_MSG_SCRIPT_DID_CLEAR_WINDOW = WKR_MSG_SCRIPT_FIRST + 0x04,

	// --- WP-B: preferences, cookies, data of WebView (0x57520600-0x5752067F) ----------------
	WKR_MSG_SETTINGS_FIRST = WKR_MSG_BASE + 0x600,
	// client -> runner. Body: string client bundle identifier (identity only: it names the data
	// directories), u32 delegate mask (WKR_DELEGATE_*), f64 text size multiplier, u32 editable,
	// string custom user agent, string application name for user agent,
	// string custom text encoding, u32 count, then per preference: string key,
	// u32 WKR_SETTING_*, then an i64 or a string.
	WKR_MSG_LEGACY_SETTINGS = WKR_MSG_BASE + 0x600,
	// client -> runner. Body: u32 frame ID, request.
	WKR_MSG_LEGACY_FRAME_LOAD_REQUEST = WKR_MSG_BASE + 0x601,
	// client -> runner. Body: u32 frame ID, blob data, string MIME type, string encoding,
	// string base URL.
	WKR_MSG_LEGACY_FRAME_LOAD_DATA = WKR_MSG_BASE + 0x602,
	// client -> runner. Body: u32 frame ID, u32 WKR_FRAME_ACTION_*.
	WKR_MSG_LEGACY_FRAME_ACTION = WKR_MSG_BASE + 0x603,
	// client -> runner. Body: u32 decision ID, u32 WKR_DECISION_*.
	WKR_MSG_LEGACY_POLICY_DECIDED = WKR_MSG_BASE + 0x604,
	// client -> runner (sync). Body: u32 frame ID. Reply fields: blob data of the data source.
	WKR_MSG_LEGACY_GET_DATA = WKR_MSG_BASE + 0x605,
	// client -> runner (sync). Body: string URL. Reply fields: string user agent.
	WKR_MSG_LEGACY_USER_AGENT = WKR_MSG_BASE + 0x606,
	// client -> runner (sync), no fields: takes up a view the client made while the runner
	// waits for it (WKR_MSG_LEGACY_CREATE_VIEW).
	WKR_MSG_LEGACY_ATTACH = WKR_MSG_BASE + 0x607,
	// client -> runner, with view ID 0. Body: u32 download ID, u32 WKR_DOWNLOAD_ACTION_*,
	// string path, u32 flag.
	WKR_MSG_LEGACY_DOWNLOAD_ACTION = WKR_MSG_BASE + 0x608,
	// client -> runner. Body: u32 panel ID, u32 file count (0: cancelled), that many strings
	// (paths).
	WKR_MSG_LEGACY_OPEN_PANEL_RESULT = WKR_MSG_BASE + 0x609,
	// client -> runner (sync). Body: u32 frame ID, u32 WKR_ARCHIVE_*. Reply fields: blob data of a
	// web archive (a property list; null for none).
	WKR_MSG_LEGACY_GET_ARCHIVE = WKR_MSG_BASE + 0x60A,
	// client -> runner. Body: u32 frame ID, u32 WKR_ARCHIVE_LOAD or WKR_ARCHIVE_ADD_SUBRESOURCE,
	// blob data of a web archive.
	WKR_MSG_LEGACY_SEND_ARCHIVE = WKR_MSG_BASE + 0x60B,
	// client -> runner (sync). Body: u32 frame ID, u32 WKR_PDF_*, rect. Reply fields: f64 width,
	// f64 height of the frame's document, blob PDF (null for none).
	WKR_MSG_LEGACY_GET_PDF = WKR_MSG_BASE + 0x60C,


	// --- WP-C: preferences, data stores of WKWebView (0x57520680-0x575206FF) ----------------

	// --- WP-F: ppc, HIWebView (0x575207xx) --------------------------------------------------

	// --- WP-G: test support (0x575208xx) ----------------------------------------------------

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

// WKR_MSG_LEGACY_PANEL and WKR_MSG_MODERN_PANEL kind
enum {
	WKR_PANEL_ALERT = 1,
	WKR_PANEL_CONFIRM = 2,
	WKR_PANEL_PROMPT = 3
};

// WKR_MSG_PROGRESS state
enum {
	WKR_PROGRESS_STARTED = 1,
	WKR_PROGRESS_CHANGED = 2,
	WKR_PROGRESS_FINISHED = 3
};

#define WKR_MAIN_FRAME_ID 1u

// "no range" in the text input messages
#define WKR_NOT_FOUND 0xFFFFFFFFu

// WKR_MSG_INPUT_CURSOR kind
enum {
	WKR_CURSOR_ARROW = 0,
	WKR_CURSOR_IBEAM,
	WKR_CURSOR_POINTING_HAND,
	WKR_CURSOR_CROSSHAIR,
	WKR_CURSOR_OPEN_HAND,
	WKR_CURSOR_CLOSED_HAND,
	WKR_CURSOR_RESIZE_LEFT,
	WKR_CURSOR_RESIZE_RIGHT,
	WKR_CURSOR_RESIZE_UP,
	WKR_CURSOR_RESIZE_DOWN,
	WKR_CURSOR_RESIZE_LEFT_RIGHT,
	WKR_CURSOR_RESIZE_UP_DOWN,
	WKR_CURSOR_IMAGE = 0x100
};

// flags of a context menu item
#define WKR_MENU_SEPARATOR 0x1u
#define WKR_MENU_ENABLED 0x2u
#define WKR_MENU_CHECKED 0x4u
#define WKR_MENU_MIXED 0x8u

#endif
