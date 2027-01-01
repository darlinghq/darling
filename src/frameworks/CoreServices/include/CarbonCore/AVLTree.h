/* Copyright (C) 2026 Lubos Dolezel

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

#ifndef _CC_AVLTREE_H
#define _CC_AVLTREE_H

#include <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
typedef UInt16 AVLVisitStage;
enum { kAVLPreOrder, kAVLInOrder, kAVLPostOrder };
typedef UInt16 AVLOrder;
enum { kLeftToRight, kRightToLeft };
typedef UInt16 AVLNodeType;
enum { kAVLIsTree, kAVLIsLeftBranch, kAVLIsRightBranch, kAVLIsLeaf, kAVLNullNode };

enum {
	errItemAlreadyInTree = -960,
	errNotValidTree = -961,
	errItemNotFoundInTree = -962,
	errCanNotInsertWhileWalkProcInProgress = -963,
	errTreeIsLocked = -964
};

#pragma pack(push, 2)
typedef struct AVLTreeStruct {
	OSType signature;
	unsigned long privateStuff[8];
} AVLTreeStruct;
#pragma pack(pop)
typedef AVLTreeStruct* AVLTreePtr;

typedef SInt32 (*AVLCompareItemsProcPtr)(AVLTreePtr, const void*, const void*, AVLNodeType);
typedef UInt32 (*AVLItemSizeProcPtr)(AVLTreePtr, const void*);
typedef void (*AVLDisposeItemProcPtr)(AVLTreePtr, const void*);
typedef OSErr (*AVLWalkProcPtr)(AVLTreePtr, const void*, AVLVisitStage, AVLNodeType, UInt32, SInt32, void*);
typedef AVLCompareItemsProcPtr AVLCompareItemsUPP;
typedef AVLItemSizeProcPtr AVLItemSizeUPP;
typedef AVLDisposeItemProcPtr AVLDisposeItemUPP;
typedef AVLWalkProcPtr AVLWalkUPP;

AVLCompareItemsUPP NewAVLCompareItemsUPP(AVLCompareItemsProcPtr userRoutine);
AVLItemSizeUPP NewAVLItemSizeUPP(AVLItemSizeProcPtr userRoutine);
AVLDisposeItemUPP NewAVLDisposeItemUPP(AVLDisposeItemProcPtr userRoutine);
AVLWalkUPP NewAVLWalkUPP(AVLWalkProcPtr userRoutine);
void DisposeAVLCompareItemsUPP(AVLCompareItemsUPP userUPP);
void DisposeAVLItemSizeUPP(AVLItemSizeUPP userUPP);
void DisposeAVLDisposeItemUPP(AVLDisposeItemUPP userUPP);
void DisposeAVLWalkUPP(AVLWalkUPP userUPP);
SInt32 InvokeAVLCompareItemsUPP(AVLTreePtr tree, const void* i1, const void* i2, AVLNodeType nd_typ, AVLCompareItemsUPP userUPP);
UInt32 InvokeAVLItemSizeUPP(AVLTreePtr tree, const void* itemPtr, AVLItemSizeUPP userUPP);
void InvokeAVLDisposeItemUPP(AVLTreePtr tree, const void* dataP, AVLDisposeItemUPP userUPP);
OSErr InvokeAVLWalkUPP(AVLTreePtr tree, const void* dataPtr, AVLVisitStage visitStage, AVLNodeType node, UInt32 level,
	SInt32 balance, void* refCon, AVLWalkUPP userUPP);

OSErr AVLInit(UInt32 flags, AVLCompareItemsUPP compareItemsProc, AVLItemSizeUPP sizeItemProc, AVLDisposeItemUPP disposeItemProc,
	void* refCon, AVLTreePtr* tree);
OSErr AVLDispose(AVLTreePtr* tree, AVLOrder order);
OSErr AVLWalk(AVLTreePtr tree, AVLWalkUPP walkProc, AVLOrder order, void* walkRefCon);
OSErr AVLCount(AVLTreePtr tree, UInt32* count);
OSErr AVLGetIndItem(AVLTreePtr tree, UInt32 index, void* dataPtr, UInt32* itemSize);
OSErr AVLInsert(AVLTreePtr tree, const void* data);
OSErr AVLRemove(AVLTreePtr tree, const void* key, void* dataPtr, UInt32* itemSize);
OSErr AVLFind(AVLTreePtr tree, const void* key, void* dataPtr, UInt32* itemSize);
OSErr AVLGetRefcon(AVLTreePtr tree, void** refCon);
#endif

#ifdef __cplusplus
}
#endif

#endif
