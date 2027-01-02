/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#ifndef SP_REMOTE_PROTOCOL_H
#define SP_REMOTE_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Version 1 of the private pane protocol. One full-duplex Unix stream.
 * Each message starts with five u32s: magic ("SPRP"), version, payload
 * byte count, message type, and nonzero sequence (per sender, increasing,
 * wrapping from UINT32_MAX to 1). A reply's first word names the request
 * sequence, independently of the reply's own sequence.
 *
 * Scalars are u32, most significant byte first. q is a signed two's
 * complement word in units of 1/256; sizes in points are positive q.
 * rect = x:q y:q width:q height:q (nonnegative width and height).
 * b = 0 or 1. text = byte count + that many UTF-8 bytes (no terminator).
 * rgba = width height + 4*width*height bytes of premultiplied RGBA in
 * top-to-bottom rows (0,0 denotes no image). There is no alignment padding.
 *
 * The Frame payload describes a packed rectangle in pixel coordinates,
 * measured from the top left. The helper owns one shared staging area per
 * surface. It publishes only after all writes, and does not change the
 * area or its size until FrameTaken. The host copies the dirty rectangle
 * into private storage before acknowledging, even when the view is
 * hidden. The area may be reused after acknowledgment. To grow it, the
 * helper allocates a new object; it never truncates an advertised object.
 * Frame with replacement=1 carries one SCM_RIGHTS descriptor attached
 * to its first header byte. Other messages carry no descriptors. Each
 * endpoint must check descriptor presence, mapping size and per-surface
 * state before use. A surface's first frame and changes of pixel size
 * require a full rectangle.
 *
 * Input location and popup anchors are in local view points with a
 * bottom-left origin; the places of windows are screen points. Focus names
 * whether the proxy is first responder in the key window, and whether the
 * host application is active. Event modifiers are NSEvent's
 * device-independent bits (16 through 23); phase has the six NSEventPhase
 * bits. Timestamps are milliseconds since sender startup, modulo 2^32.
 *
 * A menu is a preorder sequence of items with zero-based depths. Menu
 * paths contain zero-based sibling indexes, including separators. A
 * path length of zero means cancellation or no highlight. Window
 * parents use zero for independent windows; surface 1 is the pane. Window
 * for a surface that is already shown changes its title, place, size,
 * limits and modality. An empty Tooltip takes the tool tip away.
 */
enum {
    SPRMagic = 0x53505250,
    SPRVersion = 1,
    SPRHeaderSize = 20,
    SPRMaxPayload = 1024 * 1024,
    SPRMaxText = 16384,
    SPRMaxSurface = 16,
    SPRMaxDimension = 4096,
    SPRMaxSharedBytes = 32 * 1024 * 1024,
    SPRMaxScale = 4 * 256,
    SPRMaxImageDimension = 128,
    SPRMaxMenuItems = 2048,
    SPRMaxMenuDepth = 8,
    SPRMaxHelpItems = 64
};

typedef enum { SPRFromHost, SPRFromHelper } SPRDirection;

typedef enum {
    SPROpen = 1,           // H -> P  path:text
    SPRLoaded,             // P -> H  request width:q height:q
    SPRLoadFailed,         // P -> H  request
    SPRSelect,             // H -> P  anchor:text
    SPRShouldLeave,        // H -> P  ()
    SPRLeaveAnswer,        // P -> H  request answer (0=stay, 1=leave, 2=the pane decides later)
    SPRLeave,              // H -> P  ()
    SPRLeft,               // P -> H  request
    SPRAnchor,             // H -> P  anchor:text
    SPRPaneSize,           // P -> H  width:q height:q
    SPRFitHeight,          // H -> P  maximum height:q
    SPRSwitchPane,         // P -> H  identifier:text (empty means grid)
    SPRHelpItems,          // P -> H  count (title:text anchor:text)*count
    SPRFrame,              // P -> H  surface width height x y w h replacement:b capacity
    SPRFrameTaken,         // H -> P  request surface
    SPRViewport,           // H -> P  surface width:q height:q scale:q x:q y:q (bottom left corner on the screen)
    SPRPointer,            // H -> P  surface event x:q y:q modifiers time button clicks pressure:q
    SPRScroll,             // H -> P  surface x:q y:q modifiers time dx:q dy:q preciseX:q preciseY:q precise:b phase momentum
    SPRKey,                // H -> P  surface event modifiers time keyCode repeat:b characters:text unmodified:text
    SPRFocus,              // H -> P  surface focus:b active:b entry (0=keep, 1=first, 2=last)
    SPRTabOut,             // P -> H  surface backwards:b
    SPREdit,               // H -> P  surface action
    SPREditState,          // P -> H  surface enabled action bitmask
    SPRText,               // H -> P  surface operation replaceStart replaceLength selectionStart selectionLength text
    SPRTextState,          // P -> H  surface selectedStart selectedLength markedStart markedLength candidate:rect
    SPRCursor,             // P -> H  surface kind hotspotX:q hotspotY:q image:rgba
    SPRTooltip,            // P -> H  surface tooltip:text
    SPRMenu,               // P -> H  surface anchor:rect position (0=none, otherwise root index+1) fontSize:q count items...
    SPRMenuChoice,         // H -> P  request pathLength indexes...
    SPRMenuHighlight,      // H -> P  request pathLength indexes...
    SPRCancelMenu,         // P -> H  request (sequence of SPRMenu)
    SPRWindow,             // P -> H  surface parent kind style width:q height:q minW:q minH:q maxW:q maxH:q x:q y:q flags title:text
    SPRRaiseWindow,        // P -> H  surface key:b
    SPRWindowGone,         // P -> H  surface
    SPRCloseWindow,        // H -> P  surface
    SPRWindowTaken,        // H -> P  request surface (acknowledges WindowGone)
    SPRLastType = SPRWindowTaken
} SPRType;

/* Menu item = depth flags state indent keyModifiers title:text key:text
 * tooltip:text image:rgba. Attributed titles carry their plain string.
 * State 2 is mixed. Custom view snapshots use the image field and are
 * disabled. Disabled and separator items cannot be chosen. */
enum { SPRMenuEnabled = 1, SPRMenuSeparator = 2, SPRMenuCustomView = 4 };
enum { SPRWindowOrdinary, SPRWindowPanel, SPRWindowModal, SPRWindowSheet };
enum { SPRWindowOpaque = 1, SPRWindowTakesKeys = 2 };
enum {
    SPRMouseDown, SPRMouseUp, SPRMouseDrag, SPRMouseMove, SPRMouseEnter,
    SPRMouseExit, SPRRightDown, SPRRightUp, SPRRightDrag, SPROtherDown,
    SPROtherUp, SPROtherDrag
};
enum { SPRKeyDown, SPRKeyUp, SPRKeyFlags };
enum { SPRUndo, SPRRedo, SPRCut, SPRCopy, SPRPaste, SPRDelete, SPRSelectAll, SPREditCount };
/* UINT32_MAX denotes an absent range and is only valid with length zero. */
enum { SPRInsertText, SPRMarkText, SPRUnmarkText };
enum {
    SPRCursorArrow, SPRCursorIBeam, SPRCursorCrosshair, SPRCursorOpenHand,
    SPRCursorClosedHand, SPRCursorPointingHand, SPRCursorLeft, SPRCursorRight,
    SPRCursorLeftRight, SPRCursorUp, SPRCursorDown, SPRCursorUpDown,
    SPRCursorDisappearing, SPRCursorNotAllowed, SPRCursorCopy, SPRCursorLink,
    SPRCursorContextual, SPRCursorVerticalIBeam, SPRCursorImage
};

typedef struct {
    const uint8_t *bytes;
    size_t left;
    bool ok;
} SPRReader;

typedef struct {
    uint8_t *bytes;
    size_t left;
    bool ok;
} SPRWriter;

typedef struct {
    uint32_t length;
    SPRType type;
    uint32_t sequence;
} SPRHeader;

SPRReader SPRRead(const void *bytes, size_t length);
const uint8_t *SPRReadBytes(SPRReader *reader, size_t length);
uint32_t SPRReadWord(SPRReader *reader);
double SPRReadPoint(SPRReader *reader);
const uint8_t *SPRReadText(SPRReader *reader, uint32_t *length);
bool SPRReadHeader(const void *bytes, size_t length, SPRDirection direction, SPRHeader *header);
bool SPRValidatePayload(SPRType type, const void *bytes, size_t length);
bool SPRDecode(const void *bytes, size_t length, SPRDirection direction, SPRHeader *header);

SPRWriter SPRWrite(void *bytes, size_t capacity);
void SPRWriteBytes(SPRWriter *writer, const void *bytes, size_t length);
void SPRWriteWord(SPRWriter *writer, uint32_t value);
void SPRWritePoint(SPRWriter *writer, double value);
void SPRWriteText(SPRWriter *writer, const void *bytes, size_t length);
bool SPREncodeHeader(void *bytes, size_t capacity, SPRDirection direction,
    SPRType type, uint32_t sequence, const void *payload, size_t length);

#endif
