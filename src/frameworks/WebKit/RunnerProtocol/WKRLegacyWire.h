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

// Constants and the plain C encoders of the WP-B (legacy WebKit 1 API) messages of
// WKRProtocol.h, shared by the proxy and the runner.

#ifndef WKR_LEGACY_WIRE_H
#define WKR_LEGACY_WIRE_H

#include "WKRWire.h"

#ifdef __cplusplus
extern "C" {
#endif

// The delegate methods the client implements; the runner asks or tells only for those.
#define WKR_DELEGATE_NAVIGATION_POLICY 0x0001u
#define WKR_DELEGATE_NEW_WINDOW_POLICY 0x0002u
#define WKR_DELEGATE_MIME_POLICY       0x0004u
#define WKR_DELEGATE_ALERT             0x0008u
#define WKR_DELEGATE_CONFIRM           0x0010u
#define WKR_DELEGATE_PROMPT            0x0020u
#define WKR_DELEGATE_CREATE_VIEW       0x0040u
#define WKR_DELEGATE_WILL_SEND         0x0080u
#define WKR_DELEGATE_RESOURCES         0x0100u
#define WKR_DELEGATE_OPEN_PANEL        0x0200u
#define WKR_DELEGATE_PRINT             0x0400u

#define WKR_POLICY_NAVIGATION 1u
#define WKR_POLICY_NEW_WINDOW 2u
#define WKR_POLICY_MIME_TYPE  3u

#define WKR_DECISION_PENDING  0u
#define WKR_DECISION_USE      1u
#define WKR_DECISION_IGNORE   2u
#define WKR_DECISION_DOWNLOAD 3u

// WKR_PANEL_* (alert, confirm, prompt) are in WKRProtocol.h.

#define WKR_FRAME_EVENT_START            1u
#define WKR_FRAME_EVENT_REDIRECT         2u
#define WKR_FRAME_EVENT_COMMIT           3u
#define WKR_FRAME_EVENT_FINISH           4u
#define WKR_FRAME_EVENT_FAIL_PROVISIONAL 5u
#define WKR_FRAME_EVENT_FAIL             6u
#define WKR_FRAME_EVENT_TITLE            7u
#define WKR_FRAME_EVENT_LOCATION         8u   // a navigation within the page

#define WKR_FRAME_ACTION_STOP               1u
#define WKR_FRAME_ACTION_RELOAD             2u
#define WKR_FRAME_ACTION_RELOAD_FROM_ORIGIN 3u

#define WKR_UI_SHOW   1u
#define WKR_UI_CLOSE  2u
#define WKR_UI_STATUS 3u

#define WKR_RESOURCE_RESPONSE 2u
#define WKR_RESOURCE_DATA     3u
#define WKR_RESOURCE_FINISHED 4u
#define WKR_RESOURCE_FAILED   5u

// WKR_MSG_LEGACY_DOWNLOAD
#define WKR_DOWNLOAD_BEGIN              1u
#define WKR_DOWNLOAD_WILL_SEND          2u   // (sync) reply fields: u32 proceed, request (if proceed)
#define WKR_DOWNLOAD_RESPONSE           3u
#define WKR_DOWNLOAD_SHOULD_DECODE      4u   // (sync) text: the MIME type; reply field: u32 decode
#define WKR_DOWNLOAD_DECIDE_DESTINATION 5u   // (sync) text: the suggested file name; no reply fields
#define WKR_DOWNLOAD_CREATED            6u   // text: the path
#define WKR_DOWNLOAD_DATA               7u
#define WKR_DOWNLOAD_FINISHED           8u
#define WKR_DOWNLOAD_FAILED             9u

// WKR_MSG_LEGACY_DOWNLOAD_ACTION
#define WKR_DOWNLOAD_ACTION_CANCEL          1u
#define WKR_DOWNLOAD_ACTION_DESTINATION     2u   // path, flag: allow overwrite
#define WKR_DOWNLOAD_ACTION_DELETES_FILE    3u   // flag: delete the file upon failure
#define WKR_DOWNLOAD_ACTION_RELEASE         4u   // the client's object is gone
#define WKR_DOWNLOAD_ACTION_RESUME_DATA     5u   // (sync) reply field: blob resume data (null for none)

// WKR_MSG_LEGACY_GET_PDF
#define WKR_PDF_SIZE  0u   // no PDF, only the size of the frame's document
#define WKR_PDF_RECT  1u   // one page with the rectangle of the document (top left origin)
#define WKR_PDF_VIEW  2u   // one page with the rectangle of the web view
#define WKR_PDF_PAGES 3u   // the whole document laid out for printing, on pages of the rectangle's size without margins

// WKR_MSG_LEGACY_GET_ARCHIVE
#define WKR_ARCHIVE_PAGE         1u
#define WKR_ARCHIVE_SUBRESOURCES 2u   // the archive's subresources are all that the page has loaded

// WKR_MSG_LEGACY_SEND_ARCHIVE
#define WKR_ARCHIVE_LOAD            1u
#define WKR_ARCHIVE_ADD_SUBRESOURCE 2u   // the archive's main resource

#define WKR_SETTING_NUMBER 1u   // WKR_MSG_LEGACY_SETTINGS preference value types
#define WKR_SETTING_STRING 2u

typedef struct WKRFrameRef {
	uint32_t frameID;
	uint32_t parentID;
	char* name;          // malloc'ed by the reader; may be NULL
} WKRFrameRef;

void WKRWriteFrameRef(WKRWriter* w, uint32_t frameID, uint32_t parentID, const char* name);
// Fills out; the caller frees out->name. A frame ID of 0 fails the reader.
void WKRReadFrameRef(WKRReader* r, WKRFrameRef* out);
// Reads the count of a list whose elements take at least minimumSize bytes each. A count that
// cannot fit in the rest of the body fails the reader and returns 0.
uint32_t WKRReadCount(WKRReader* r, uint32_t minimumSize);

#ifdef __cplusplus
}
#endif

#endif
