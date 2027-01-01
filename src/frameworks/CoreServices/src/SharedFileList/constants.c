/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#include <SharedFileList/SharedFileList.h>

struct OpaqueLSSharedFileListItemRef { char _dummy; };
static struct OpaqueLSSharedFileListItemRef _insertItemLast = { };
static struct OpaqueLSSharedFileListItemRef _insertItemBeforeFirst = { };

LSSharedFileListItemRef kLSSharedFileListItemLast = &_insertItemLast;
LSSharedFileListItemRef kLSSharedFileListItemBeforeFirst = &_insertItemBeforeFirst;
// Observed via clean-room probe (in6-probe8-20261226, p-qt-cs) on macOS 26: sym_same=0, val_same=1, non-NULL.
LSSharedFileListItemRef _kLSSharedFileListItemBeforeFirst = &_insertItemBeforeFirst;

// Values observed as CFStrings via dlsym in a clean-room probe (in6-probe5-20261226) on macOS 26.
const CFStringRef _kLSSharedFileListFavoriteItems = CFSTR("com.apple.LSSharedFileList.FavoriteItems");
const CFStringRef _kLSSharedFileListRecentApplicationItems = CFSTR("com.apple.LSSharedFileList.RecentApplications");
const CFStringRef _kLSSharedFileListRecentDocumentItems = CFSTR("com.apple.LSSharedFileList.RecentDocuments");
const CFStringRef _kLSSharedFileListRecentServerItems = CFSTR("com.apple.LSSharedFileList.RecentServers");
const CFStringRef _kLSSharedFileListRecentItemsMaxAmount = CFSTR("com.apple.LSSharedFileList.MaxAmount");
// Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26.
// Only the key string is provided; no behavior is claimed.
const CFStringRef kLSSharedFileListApplicationRecentDocuments =
    CFSTR("com.apple.LSSharedFileList.ApplicationRecentDocuments");
