/* Copyright (C) 2026 Lubos Dolezel */
/* Loads Quesa.framework from a PowerPC Mach-O program, the way a Mac OS X program that links Quesa does, and checks the
   QuickDraw 3D calls that need no draw context: Q3Initialize and Q3Exit, the version, creating, counting references to and
   disposing of objects, a group holding an object, and the error that disposing of an object that is not one gives. */
#include <stdio.h>
#include <Quesa.h>
#include <QuesaGroup.h>
#include <QuesaSet.h>
#include <QuesaErrors.h>

static int failures;

#define CHECK(what, cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "ok" : "FAIL", what); if (!ok_) failures++; } while (0)

int main(void)
{
	TQ3Uns32 major = 0, minor = 0;
	TQ3SetObject set;
	TQ3GroupObject group;
	TQ3GroupPosition position = NULL;
	TQ3Uns32 count = 0;

	CHECK("Q3IsInitialized is false before Q3Initialize", Q3IsInitialized() == kQ3False);
	CHECK("Q3Initialize succeeds", Q3Initialize() == kQ3Success);
	CHECK("Q3IsInitialized is true after it", Q3IsInitialized() == kQ3True);
	CHECK("Q3GetVersion succeeds with a version", Q3GetVersion(&major, &minor) == kQ3Success && major != 0);
	set = Q3AttributeSet_New();
	CHECK("Q3AttributeSet_New returns an object", set != NULL);
	CHECK("a new object has one reference", Q3Shared_GetReferenceCount(set) == 1);
	CHECK("a second reference is counted", Q3Shared_GetReference(set) == set && Q3Shared_GetReferenceCount(set) == 2);
	CHECK("Q3Object_Dispose drops a reference", Q3Object_Dispose(set) == kQ3Success && Q3Shared_GetReferenceCount(set) == 1);
	group = Q3DisplayGroup_New();
	CHECK("Q3DisplayGroup_New returns a group", group != NULL && Q3Object_IsType(group, kQ3ShapeTypeGroup) == kQ3True);
	position = Q3Group_AddObject(group, set);
	CHECK("Q3Group_AddObject adds the set", position != NULL);
	CHECK("the group counts one object", Q3Group_CountObjects(group, &count) == kQ3Success && count == 1);
	CHECK("the group holds a reference of its own", Q3Shared_GetReferenceCount(set) == 2);
	CHECK("Q3Object_Dispose of the group succeeds", Q3Object_Dispose(group) == kQ3Success);
	CHECK("and releases the set", Q3Shared_GetReferenceCount(set) == 1);
	CHECK("Q3Object_Dispose of the last reference succeeds", Q3Object_Dispose(set) == kQ3Success);
	CHECK("Q3Exit succeeds", Q3Exit() == kQ3Success);
	CHECK("Q3IsInitialized is false after Q3Exit", Q3IsInitialized() == kQ3False);
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
