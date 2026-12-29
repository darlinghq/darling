// CFLAGS: -framework AppKit
// Copyright (C) 2026 Darling developers
//
// IOBluetoothUI.h, imported before AppKit, leaves the protocols of AppKit as they are. If a header of IOBluetoothUI declared an empty
// protocol of the same name, the compiler would ignore the one of AppKit and its methods. This is a test of the headers: it does
// not compile if a protocol is declared twice or a method is missing. Prints PASS.
#pragma clang diagnostic error "-Wduplicate-protocol"
#pragma clang diagnostic error "-Wobjc-method-access"
#import <IOBluetoothUI/IOBluetoothUI.h>
#import <AppKit/AppKit.h>
#include <stdio.h>

NSInteger rows(id<NSTableViewDataSource> source, NSTableView *table)
{
	return [source numberOfRowsInTableView:table];
}

BOOL selects(id<NSTableViewDelegate> delegate, NSTableView *table)
{
	return [delegate selectionShouldChangeInTableView:table];
}

void resized(id<NSWindowDelegate> delegate, NSNotification *note)
{
	[delegate windowDidResize:note];
}

void opening(id<NSMenuDelegate> delegate, NSMenu *menu)
{
	[delegate menuWillOpen:menu];
}

int main(void)
{
	printf("PASS\n");
	return 0;
}
