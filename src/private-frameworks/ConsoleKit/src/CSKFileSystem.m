#import <Foundation/Foundation.h>
#include <asl.h>

@interface CSKFileSystem : NSObject
+ (instancetype)sharedInstance;
+ (BOOL)doesURLPointToValidFile:(NSURL *)url;
+ (BOOL)isFileAtPathValidASLFile:(NSString *)path;
+ (BOOL)isFileAtPathValidLogArchive:(NSString *)path;
+ (BOOL)isFileAtPathValidKtraceLogFile:(NSString *)path;
- (void)asyncDeepFetchFilesAtURL:(NSURL *)url target:(id)target completionHandler:(void (^)(NSArray<NSURL *> *files))completionHandler;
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

// Clean-room implementation matching the selector signature measured by ProbeConsoleKitSel
// (b52-safari-trace): instance method with encoding v40@0:8@16@24@?32. The probe crashed
// before callback delivery, so target handling, completion element type (NSURL), symlink
// behavior, and callback queue remain to be confirmed by a Console guest run (keep PR in draft).
- (void)asyncDeepFetchFilesAtURL:(NSURL *)url target:(id)target completionHandler:(void (^)(NSArray<NSURL *> *files))completionHandler
{
	(void)target;
	if (completionHandler == nil)
		return;
	NSURL *root = [url copy];
	void (^handler)(NSArray<NSURL *> *) = [completionHandler copy];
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
		handler([files copy]);
	});
}

@end
