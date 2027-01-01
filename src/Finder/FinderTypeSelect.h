/* Copyright (C) 2026 Lubos Dolezel */

#import <AppKit/AppKit.h>

NSString *FinderTypeSelectCharacters(NSEvent *event);
BOOL FinderTypeSelectCanContinue(NSTimeInterval lastTime, NSTimeInterval time);
NSString *FinderTypeSelectFold(NSString *text, CFLocaleRef locale);
BOOL FinderTypeSelectMatchesName(NSString *name, NSString *foldedPrefix, CFLocaleRef locale);
