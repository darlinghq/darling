/* Copyright (C) 2026 Lubos Dolezel */
#import <Foundation/Foundation.h>
#include <LaunchServices/LSInfo.h>
#include <assert.h>

#if __has_include(<LaunchServices/LSRecord.h>)
#import <LaunchServices/LSRecord.h>
#else
@interface LSApplicationRecord : NSObject
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
- (instancetype)initWithPersistentIdentifier:(NSData *)identifier;
@property (nonatomic, readonly) NSData *persistentIdentifier;
@property (nonatomic, readonly) NSURL *URL;
@end
#endif

extern NSUUID *_LSPersistentIdentifierGetKnowledgeUUID4CoreDevice(NSData *identifier);
extern uint64_t _LSPersistentIdentifierGetSequenceNumber4CoreDevice(NSData *identifier);

static LSApplicationRecord *makeRecord(const char *path)
{
	NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path] isDirectory:YES];
	assert(LSRegisterURL((CFURLRef)url, true) == noErr);
	NSError *error = nil;
	LSApplicationRecord *record = [[[LSApplicationRecord alloc] initWithURL:url
	    allowPlaceholder:NO error:&error] autorelease];
	assert(record && !error);
	return record;
}

int main(int argc, char **argv)
{
	assert(argc == 3); // Two distinct, valid fixture app bundles.
	@autoreleasepool {
		LSApplicationRecord *a = makeRecord(argv[1]);
		LSApplicationRecord *b = makeRecord(argv[2]);
		NSData *idA = [a persistentIdentifier];
		NSData *idB = [b persistentIdentifier];
		assert(idA && idB && ![idA isEqualToData:idB]);
		assert([idA isEqualToData:[makeRecord(argv[1]) persistentIdentifier]]);
		NSUUID *registry = _LSPersistentIdentifierGetKnowledgeUUID4CoreDevice(idA);
		assert(registry && [registry isEqual:_LSPersistentIdentifierGetKnowledgeUUID4CoreDevice(idB)]);
		uint64_t sequence = _LSPersistentIdentifierGetSequenceNumber4CoreDevice(idA);
		assert(sequence && sequence != _LSPersistentIdentifierGetSequenceNumber4CoreDevice(idB));
		LSApplicationRecord *reconstructed = [[[LSApplicationRecord alloc] initWithPersistentIdentifier:idA] autorelease];
		assert(reconstructed && [[reconstructed URL] isEqual:[a URL]]);
		assert(![[[LSApplicationRecord alloc] initWithPersistentIdentifier:[NSData data]] autorelease]);
		assert(!_LSPersistentIdentifierGetKnowledgeUUID4CoreDevice([NSData data]));
		assert(!_LSPersistentIdentifierGetSequenceNumber4CoreDevice([NSData data]));
	}
	puts("PASS: committed application identifiers resolve and share a persistent registry UUID");
	return 0;
}
