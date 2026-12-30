// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

// NewDialog wants an item list; this one has no items (count minus one)
static Handle emptyItemList(void)
{
	Handle list = NULL;

	PtrToHand("\xff\xff", &list, 2);
	return list;
}

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

int main(void)
{
	const Rect bounds = { 50, 50, 210, 280 };
	DialogRef dialog = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, 1, (WindowRef) -1, false, 0, emptyItemList());
	TSMDocumentID document = NULL;
	InterfaceTypeList interfaces = { 'tsvc' };

	CHECK(dialog != NULL);
	if (!dialog)
		return 1;
	CHECK(NewTSMDocument(1, interfaces, &document, 0) == noErr && document);
	TSMTERecHandle tsmte = (TSMTERecHandle) NewHandleClear(sizeof(TSMTERec));

	CHECK(tsmte != NULL);
	if (tsmte && document)
	{
		(*tsmte)->textH = GetDialogTextEditHandle(dialog);
		SetTSMTEDialogDocumentID(dialog, document);
		SetTSMTEDialogTSMTERecHandle(dialog, tsmte);
		CHECK(IsTSMTEDialog(dialog));
		CHECK(GetTSMTEDialogDocumentID(dialog) == document);
		CHECK(GetTSMTEDialogTSMTERecHandle(dialog) == tsmte);
		SetTSMTEDialogTSMTERecHandle(dialog, NULL);
		SetTSMTEDialogDocumentID(dialog, NULL);
	}
	DisposeDialog(dialog);
	if (tsmte)
		DisposeHandle((Handle) tsmte);
	if (document)
		DeleteTSMDocument(document);
	if (!failures)
		puts("PASS carbon_cb_tsmte");
	return failures != 0;
}
