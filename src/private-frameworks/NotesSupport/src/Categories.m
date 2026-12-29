/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>

@implementation NSObject (ICObservation)
- (void)ic_addObserver:(NSObject *)observer forKeyPath:(NSString *)keyPath context:(void *)context
{
	[self addObserver:observer
	       forKeyPath:keyPath
	          options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld
	          context:context];
}
@end

@implementation NSArray (ICPassingTest)
- (NSArray *)ic_objectsPassingTest:(BOOL (^)(id, NSUInteger, BOOL *))test
{
	return [self objectsAtIndexes:[self indexesOfObjectsPassingTest:test]];
}

- (id)ic_objectPassingTest:(BOOL (^)(id, NSUInteger, BOOL *))test
{
	NSUInteger index = [self indexOfObjectPassingTest:test];
	return index == NSNotFound ? nil : [self objectAtIndex:index];
}
@end
