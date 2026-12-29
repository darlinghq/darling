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

#include <CarbonCore/AVLTree.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>

#if !__LP64__
#include <algorithm>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

AVLCompareItemsUPP NewAVLCompareItemsUPP(AVLCompareItemsProcPtr userRoutine) { return userRoutine; }
AVLItemSizeUPP NewAVLItemSizeUPP(AVLItemSizeProcPtr userRoutine) { return userRoutine; }
AVLDisposeItemUPP NewAVLDisposeItemUPP(AVLDisposeItemProcPtr userRoutine) { return userRoutine; }
AVLWalkUPP NewAVLWalkUPP(AVLWalkProcPtr userRoutine) { return userRoutine; }
void DisposeAVLCompareItemsUPP(AVLCompareItemsUPP) {}
void DisposeAVLItemSizeUPP(AVLItemSizeUPP) {}
void DisposeAVLDisposeItemUPP(AVLDisposeItemUPP) {}
void DisposeAVLWalkUPP(AVLWalkUPP) {}

SInt32 InvokeAVLCompareItemsUPP(AVLTreePtr tree, const void* i1, const void* i2, AVLNodeType nd_typ, AVLCompareItemsUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(tree, i1, i2, nd_typ);
}

UInt32 InvokeAVLItemSizeUPP(AVLTreePtr tree, const void* itemPtr, AVLItemSizeUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(tree, itemPtr);
}

void InvokeAVLDisposeItemUPP(AVLTreePtr tree, const void* dataP, AVLDisposeItemUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(tree, dataP);
}

OSErr InvokeAVLWalkUPP(AVLTreePtr tree, const void* dataPtr, AVLVisitStage visitStage, AVLNodeType node, UInt32 level,
	SInt32 balance, void* refCon, AVLWalkUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(tree, dataPtr, visitStage, node, level, balance, refCon);
}

namespace
{
struct Node;
using Branch = std::unique_ptr<Node>;

struct Node
{
	Branch left, right;
	unsigned height = 1;
	UInt32 count = 1;
	std::vector<UInt8> data;
};

struct Tree
{
	AVLTreeStruct record{};
	Branch root;
	AVLCompareItemsUPP compare;
	AVLItemSizeUPP size;
	AVLDisposeItemUPP dispose;
	void* context;
	unsigned callbacks = 0;
	unsigned walks = 0;
	bool disposing = false;
	bool disposed = false;
	// Held across the callbacks of this tree only, so that they may wait for users of other trees
	std::recursive_mutex lock;
};

struct Callback
{
	unsigned& depth;
	explicit Callback(unsigned& counter) : depth(counter) { ++depth; }
	~Callback() { --depth; }
};

std::mutex treesLock;
std::unordered_map<AVLTreePtr, std::shared_ptr<Tree>> trees;

// The tree of a reference, locked; null when there is none
class LockedTree
{
	std::shared_ptr<Tree> tree;
	std::unique_lock<std::recursive_mutex> guard;
public:
	explicit LockedTree(AVLTreePtr ref)
	{
		{
			std::lock_guard<std::mutex> lock(treesLock);
			auto it = trees.find(ref);
			if (it == trees.end())
				return;
			tree = it->second;
		}
		guard = std::unique_lock<std::recursive_mutex>(tree->lock);
	}
	explicit operator bool() const { return tree && !tree->disposed; }
	Tree* operator->() const { return tree.get(); }
	Tree& operator*() const { return *tree; }
};

unsigned height(const Branch& branch) { return branch ? branch->height : 0; }
UInt32 count(const Branch& branch) { return branch ? branch->count : 0; }
SInt32 balance(const Node& node) { return (SInt32) height(node.right) - (SInt32) height(node.left); }

void update(Node& node)
{
	node.height = 1 + std::max(height(node.left), height(node.right));
	node.count = 1 + count(node.left) + count(node.right);
}

void rotate(Branch& root, bool left)
{
	Branch top = std::move(left ? root->right : root->left);
	(left ? root->right : root->left) = std::move(left ? top->left : top->right);
	update(*root);
	(left ? top->left : top->right) = std::move(root);
	update(*top);
	root = std::move(top);
}

void rebalance(Branch& node)
{
	update(*node);
	SInt32 offset = balance(*node);
	if (offset > 1)
	{
		if (balance(*node->right) < 0)
			rotate(node->right, false);
		rotate(node, true);
	}
	else if (offset < -1)
	{
		if (balance(*node->left) > 0)
			rotate(node->left, true);
		rotate(node, false);
	}
}

SInt32 compare(Tree& tree, const void* key, const Node& node, AVLNodeType type)
{
	Callback guard(tree.callbacks);
	return InvokeAVLCompareItemsUPP(&tree.record, key, node.data.data(), type, tree.compare);
}

OSErr insert(Tree& tree, Branch& branch, const void* data, AVLNodeType type)
{
	if (!branch)
	{
		auto item = std::make_unique<Node>();
		Callback guard(tree.callbacks);
		auto size = InvokeAVLItemSizeUPP(&tree.record, data, tree.size);
		item->data.resize(size);
		if (size)
			memcpy(item->data.data(), data, size);
		branch = std::move(item);
		return noErr;
	}

	SInt32 relation = compare(tree, data, *branch, type);
	if (!relation)
		return errItemAlreadyInTree;
	OSErr error = relation < 0 ? insert(tree, branch->left, data, kAVLIsLeftBranch)
		: insert(tree, branch->right, data, kAVLIsRightBranch);
	if (error == noErr)
		rebalance(branch);
	return error;
}

Branch extractFirst(Branch& branch)
{
	if (!branch->left)
	{
		Branch first = std::move(branch);
		branch = std::move(first->right);
		return first;
	}
	Branch first = extractFirst(branch->left);
	rebalance(branch);
	return first;
}

Branch remove(Tree& tree, Branch& branch, const void* key, AVLNodeType type)
{
	if (!branch)
		return {};
	Branch item;
	SInt32 relation = compare(tree, key, *branch, type);
	if (relation < 0)
		item = remove(tree, branch->left, key, kAVLIsLeftBranch);
	else if (relation > 0)
		item = remove(tree, branch->right, key, kAVLIsRightBranch);
	else
	{
		item = std::move(branch);
		if (!item->left || !item->right)
			branch = std::move(item->left ? item->left : item->right);
		else
		{
			branch = extractFirst(item->right);
			branch->left = std::move(item->left);
			branch->right = std::move(item->right);
		}
	}
	if (item && branch)
		rebalance(branch);
	return item;
}

void copyItem(const Node& node, void* data, UInt32* size)
{
	if (size)
		*size = node.data.size();
	if (data && !node.data.empty())
		memcpy(data, node.data.data(), node.data.size());
}

OSErr walk(Tree& tree, Branch& branch, AVLOrder order, AVLWalkUPP callback, void* context, AVLNodeType type, UInt32 level)
{
	if (!branch)
		return noErr;
	if (!branch->left && !branch->right)
		type = kAVLIsLeaf;
	Branch& first = order == kLeftToRight ? branch->left : branch->right;
	Branch& last = order == kLeftToRight ? branch->right : branch->left;
	auto notify = [&](AVLVisitStage stage) {
		return InvokeAVLWalkUPP(&tree.record, branch->data.data(), stage, type, level, balance(*branch), context, callback);
	};
	OSErr error = notify(kAVLPreOrder);
	if (!error)
		error = walk(tree, first, order, callback, context, order == kLeftToRight ? kAVLIsLeftBranch : kAVLIsRightBranch, level + 1);
	if (!error)
		error = notify(kAVLInOrder);
	if (!error)
		error = walk(tree, last, order, callback, context, order == kLeftToRight ? kAVLIsRightBranch : kAVLIsLeftBranch, level + 1);
	return error ? error : notify(kAVLPostOrder);
}

void dispose(Tree& tree, const Branch& branch, AVLOrder order)
{
	if (!branch)
		return;
	dispose(tree, order == kLeftToRight ? branch->left : branch->right, order);
	dispose(tree, order == kLeftToRight ? branch->right : branch->left, order);
	InvokeAVLDisposeItemUPP(&tree.record, branch->data.data(), tree.dispose);
}
}

OSErr AVLInit(UInt32 flags, AVLCompareItemsUPP compareItemsProc, AVLItemSizeUPP sizeItemProc, AVLDisposeItemUPP disposeItemProc,
	void* refCon, AVLTreePtr* tree)
{
	if (!tree)
		return paramErr;
	*tree = nullptr;
	if (!compareItemsProc || !sizeItemProc || flags)
		return paramErr;
	try
	{
		auto state = std::make_shared<Tree>();
		state->record.signature = 0x74726565;
		state->compare = compareItemsProc;
		state->size = sizeItemProc;
		state->dispose = disposeItemProc;
		state->context = refCon;
		AVLTreePtr ref = &state->record;
		std::lock_guard<std::mutex> lock(treesLock);
		trees.emplace(ref, std::move(state));
		*tree = ref;
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSErr AVLDispose(AVLTreePtr* tree, AVLOrder order)
{
	if (!tree || order > kRightToLeft)
		return paramErr;
	LockedTree state(*tree);
	if (!state)
		return errNotValidTree;
	if (state->disposing || state->walks || state->callbacks)
		return errTreeIsLocked;
	state->disposing = true;
	if (state->dispose)
		dispose(*state, state->root, order);
	state->disposed = true;
	{
		std::lock_guard<std::mutex> lock(treesLock);
		trees.erase(*tree);
	}
	*tree = nullptr;
	return noErr;
}

OSErr AVLWalk(AVLTreePtr tree, AVLWalkUPP walkProc, AVLOrder order, void* walkRefCon)
{
	if (!walkProc || order > kRightToLeft)
		return paramErr;
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	if (state->disposing)
		return errTreeIsLocked;
	Callback guard(state->walks);
	// QUIRK: the root is at level one and every node, also a leaf, is visited in all three stages; the disposal of a tree
	// goes children first. Observed on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_avl_tree.
	return walk(*state, state->root, order, walkProc, walkRefCon, kAVLIsTree, 1);
}

OSErr AVLCount(AVLTreePtr tree, UInt32* itemCount)
{
	if (!itemCount)
		return paramErr;
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	*itemCount = count(state->root);
	return noErr;
}

OSErr AVLGetIndItem(AVLTreePtr tree, UInt32 index, void* dataPtr, UInt32* itemSize)
{
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	// Indices start at one.
	for (const Node* node = state->root.get(); node && index; )
	{
		UInt32 rank = 1 + count(node->left);
		if (index == rank)
		{
			copyItem(*node, dataPtr, itemSize);
			return noErr;
		}
		if (index < rank)
			node = node->left.get();
		else
		{
			index -= rank;
			node = node->right.get();
		}
	}
	return errItemNotFoundInTree;
}

OSErr AVLInsert(AVLTreePtr tree, const void* data)
{
	if (!data)
		return paramErr;
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	if (state->walks)
		return errCanNotInsertWhileWalkProcInProgress;
	if (state->callbacks || state->disposing)
		return errTreeIsLocked;
	try
	{
		return insert(*state, state->root, data, kAVLIsTree);
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSErr AVLRemove(AVLTreePtr tree, const void* key, void* dataPtr, UInt32* itemSize)
{
	if (!key)
		return paramErr;
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	if (state->walks || state->callbacks || state->disposing)
		return errTreeIsLocked;
	Branch item = remove(*state, state->root, key, kAVLIsTree);
	if (!item)
		return errItemNotFoundInTree;
	copyItem(*item, dataPtr, itemSize);
	// QUIRK: the disposal routine is called also when the item was copied out. Observed on Mac OS X 10.14.4 (i386, tier 2).
	// Test: carboncore_avl_tree.
	if (state->dispose)
	{
		Callback guard(state->callbacks);
		InvokeAVLDisposeItemUPP(tree, item->data.data(), state->dispose);
	}
	return noErr;
}

OSErr AVLFind(AVLTreePtr tree, const void* key, void* dataPtr, UInt32* itemSize)
{
	if (!key)
		return paramErr;
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	AVLNodeType type = kAVLIsTree;
	for (const Node* node = state->root.get(); node; )
	{
		SInt32 relation = compare(*state, key, *node, type);
		if (!relation)
		{
			copyItem(*node, dataPtr, itemSize);
			return noErr;
		}
		type = relation < 0 ? kAVLIsLeftBranch : kAVLIsRightBranch;
		node = (relation < 0 ? node->left : node->right).get();
	}
	return errItemNotFoundInTree;
}

OSErr AVLGetRefcon(AVLTreePtr tree, void** refCon)
{
	if (!refCon)
		return paramErr;
	LockedTree state(tree);
	if (!state)
		return errNotValidTree;
	*refCon = state->context;
	return noErr;
}
#endif
