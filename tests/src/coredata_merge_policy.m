// Copyright (C) 2026 Lubos Dolezel
//
/* A save without a conflict succeeds under every merge policy, and a conflict is
 * resolved for the object under the object trump and overwrite policies. */
#import <CoreData/CoreData.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

@interface CustomPolicy : NSMergePolicy
@end
@implementation CustomPolicy
@end

static NSString *value(NSPersistentStoreCoordinator *coordinator)
{
	NSManagedObjectContext *context = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType];
	context.persistentStoreCoordinator = coordinator;
	return [[[context executeFetchRequest:[NSFetchRequest fetchRequestWithEntityName:@"Item"] error:NULL] firstObject] valueForKey:@"value"];
}

int main(void)
{
	@autoreleasepool {
		NSAttributeDescription *attribute = [NSAttributeDescription new];
		attribute.name = @"value";
		attribute.attributeType = NSStringAttributeType;
		NSEntityDescription *entity = [NSEntityDescription new];
		entity.name = @"Item";
		entity.managedObjectClassName = @"NSManagedObject";
		entity.properties = @[attribute];
		NSManagedObjectModel *model = [NSManagedObjectModel new];
		model.entities = @[entity];
		NSPersistentStoreCoordinator *coordinator = [[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:model];
		NSURL *url = [NSURL fileURLWithPath:[@(getenv("TMPDIR") ?: "/tmp") stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]]];
		NSError *error = nil;
		CHECK([coordinator addPersistentStoreWithType:NSSQLiteStoreType configuration:nil URL:url options:nil error:&error]);

		NSArray *policies = @[NSErrorMergePolicy, NSMergeByPropertyStoreTrumpMergePolicy,
		                      NSMergeByPropertyObjectTrumpMergePolicy, NSOverwriteMergePolicy, NSRollbackMergePolicy,
		                      [[CustomPolicy alloc] initWithMergeType:NSMergeByPropertyStoreTrumpMergePolicyType]];
		NSManagedObjectContext *first = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType];
		first.persistentStoreCoordinator = coordinator;
		NSManagedObject *item = [NSEntityDescription insertNewObjectForEntityForName:@"Item" inManagedObjectContext:first];
		[item setValue:@"inserted" forKey:@"value"];
		CHECK([first save:&error]);
		for (NSUInteger i = 0; i < policies.count; i++) {
			first.mergePolicy = policies[i];
			NSString *text = [NSString stringWithFormat:@"update %lu", (unsigned long)i];
			[item setValue:text forKey:@"value"];
			if (![first save:&error]) {
				printf("FAIL policy %lu: %s\n", (unsigned long)i, error.description.UTF8String);
				return 1;
			}
			CHECK([value(coordinator) isEqualToString:text]);
		}

		for (NSMergePolicy *policy in @[NSMergeByPropertyObjectTrumpMergePolicy, NSOverwriteMergePolicy]) {
			NSManagedObjectContext *second = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType];
			second.persistentStoreCoordinator = coordinator;
			NSManagedObject *other = [second objectWithID:item.objectID];
			[other valueForKey:@"value"];
			[item setValue:[NSString stringWithFormat:@"theirs %@", policy] forKey:@"value"];
			CHECK([first save:&error]);
			[other setValue:@"mine" forKey:@"value"];
			second.mergePolicy = policy;
			CHECK([second save:&error]);
			CHECK([value(coordinator) isEqualToString:@"mine"]);
			[first refreshObject:item mergeChanges:NO];
		}

		NSManagedObjectContext *second = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType];
		second.persistentStoreCoordinator = coordinator;
		NSManagedObject *other = [second objectWithID:item.objectID];
		[other valueForKey:@"value"];
		first.mergePolicy = NSErrorMergePolicy;
		[item setValue:@"theirs" forKey:@"value"];
		CHECK([first save:&error]);
		[other setValue:@"mine" forKey:@"value"];
		error = nil;
		CHECK(![second save:&error] && error != nil);
		CHECK([value(coordinator) isEqualToString:@"theirs"]);
		printf("PASS\n");
	}
	return 0;
}
