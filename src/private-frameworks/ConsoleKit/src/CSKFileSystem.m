#import <Foundation/Foundation.h>
#include <asl.h>

@interface CSKFileSystem : NSObject
+ (instancetype)sharedInstance;
+ (BOOL)doesURLPointToValidFile:(NSURL *)url;
+ (BOOL)isFileAtPathValidASLFile:(NSString *)path;
+ (BOOL)isFileAtPathValidLogArchive:(NSString *)path;
+ (BOOL)isFileAtPathValidKtraceLogFile:(NSString *)path;
- (void)asyncDeepFetchFilesAtURL:(NSURL *)url target:(id)target completionHandler:(void (^)(id target, NSArray<NSURL *> *files))completionHandler;
@end

@implementation CSKFileSystem

+ (instancetype)sharedInstance
{
	static CSKFileSystem *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [[CSKFileSystem alloc] init];
	});
	return shared;
}

+ (BOOL)doesURLPointToValidFile:(NSURL *)url
{
	if (!url.isFileURL)
		return NO;
	BOOL isDirectory = NO;
	if (![[NSFileManager defaultManager] fileExistsAtPath:url.path isDirectory:&isDirectory] || isDirectory)
		return NO;
	return [[NSFileManager defaultManager] isReadableFileAtPath:url.path];
}

+ (BOOL)isFileAtPathValidASLFile:(NSString *)path
{
	if (path == nil)
		return NO;
	asl_object_t store = asl_open_path(path.fileSystemRepresentation, 0);
	if (store == NULL)
		return NO;
	asl_release(store);
	return YES;
}

// A log archive is a directory bundle with the .logarchive extension (see log(1)).
+ (BOOL)isFileAtPathValidLogArchive:(NSString *)path
{
	BOOL isDirectory = NO;
	return [path.pathExtension caseInsensitiveCompare:@"logarchive"] == NSOrderedSame
		&& [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDirectory] && isDirectory;
}

// Darling cannot decode kernel trace files, so none is reported as one Console could open.
+ (BOOL)isFileAtPathValidKtraceLogFile:(NSString *)path
{
	return NO;
}

// Private selector; method signature (v40@0:8@16@24@?32) and completion block encoding
// (v24@?0@8@"NSArray"16) are from runtime metadata.
// GUESS: the completion handler gets target and the NSURLs of the regular files under url
// (url itself for a readable file), on a background queue. None of this has been observed on macOS.
// Test: tests/src/consolekit-sources.m
- (void)asyncDeepFetchFilesAtURL:(NSURL *)url target:(id)target completionHandler:(void (^)(id target, NSArray<NSURL *> *files))completionHandler
{
	if (completionHandler == nil)
		return;
	NSURL *root = [url copy];
	void (^handler)(id, NSArray<NSURL *> *) = [completionHandler copy];
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		NSMutableArray<NSURL *> *files = [NSMutableArray array];
		if (root != nil && root.isFileURL) {
			if ([CSKFileSystem doesURLPointToValidFile:root]) {
				[files addObject:root];
			} else {
				NSFileManager *fm = [NSFileManager defaultManager];
				NSDirectoryEnumerator *enumerator = [fm enumeratorAtURL:root
					includingPropertiesForKeys:@[NSURLIsRegularFileKey]
					options:0
					errorHandler:^BOOL(NSURL *itemURL, NSError *error) {
						(void)itemURL;
						(void)error;
						return YES;
					}];
				for (NSURL *item in enumerator) {
					NSNumber *isRegular = nil;
					if ([item getResourceValue:&isRegular forKey:NSURLIsRegularFileKey error:NULL] && isRegular.boolValue)
						[files addObject:item];
				}
			}
		}
		handler(target, [files copy]);
	});
}

@end
