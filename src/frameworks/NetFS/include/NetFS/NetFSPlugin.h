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

#ifndef _NETFS_NETFSPLUGIN_H_
#define _NETFS_NETFSPLUGIN_H_

#include <NetFS/NetFS.h>
#include <CoreFoundation/CFPlugInCOM.h>

__BEGIN_DECLS

typedef struct NetFSInterface NetFSInterface;

ULONG NetFSInterface_AddRef(void *interface);
ULONG NetFSInterface_Release(void *interface);
NetFSInterface *NetFS_CreateInterface(CFUUIDRef factoryID, void *interfaceFTbl);
HRESULT NetFSQueryInterface(void *interface, REFIID iid, LPVOID *ppv);

__END_DECLS

#endif
