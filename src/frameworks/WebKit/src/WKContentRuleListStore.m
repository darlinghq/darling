/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <WebKit/WKContentRuleListStore.h>
#import <WebKit/WKError.h>
#import "WKStoreInternal.h"
#import "WKStubForwarding.h"

#if __LP64__ && __BLOCKS__

static dispatch_queue_t ruleListQueue(void) {
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        queue = dispatch_queue_create("org.darlinghq.WebKit.ContentRules", DISPATCH_QUEUE_SERIAL);
    });
    return queue;
}

static BOOL isString(id value) {
    return [value isKindOfClass:[NSString class]] && [value length] != 0;
}

static BOOL validRuleList(NSData *data) {
    if (!data) {
        return NO;
    }
    id root = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    if (![root isKindOfClass:[NSArray class]]) {
        return NO;
    }

    NSSet *simpleActions = [NSSet setWithArray:@[@"block", @"block-cookies", @"make-https", @"ignore-previous-rules"]];
    for (id rule in root) {
        if (![rule isKindOfClass:[NSDictionary class]]) {
            return NO;
        }
        NSDictionary *trigger = rule[@"trigger"];
        NSDictionary *action = rule[@"action"];
        if (![trigger isKindOfClass:[NSDictionary class]] || ![action isKindOfClass:[NSDictionary class]]) {
            return NO;
        }

        NSString *filter = trigger[@"url-filter"];
        if (!isString(filter) || ![NSRegularExpression regularExpressionWithPattern:filter options:0 error:NULL]) {
            return NO;
        }

        NSString *type = action[@"type"];
        if (!isString(type)) {
            return NO;
        }
        if ([simpleActions containsObject:type]) {
            continue;
        }
        if ([type isEqual:@"css-display-none"] && isString(action[@"selector"])) {
            continue;
        }
        return NO;
    }
    return YES;
}

// Encode the identifier as one path component, including identifiers containing '/' or '..'.
static NSString *filenameForIdentifier(NSString *identifier) {
    NSData *bytes = [identifier dataUsingEncoding:NSUTF8StringEncoding];
    if (!bytes) {
        return nil;
    }
    NSString *encoded = [[bytes base64EncodedStringWithOptions:0] stringByReplacingOccurrencesOfString:@"/" withString:@"_"];
    return [@"RuleList-" stringByAppendingString:encoded];
}

static NSString *identifierForFilename(NSString *filename) {
    if (![filename hasPrefix:@"RuleList-"]) {
        return nil;
    }
    NSString *encoded = [[filename substringFromIndex:[@"RuleList-" length]]
        stringByReplacingOccurrencesOfString:@"_" withString:@"/"];
    NSData *bytes = [[NSData alloc] initWithBase64EncodedString:encoded options:0];
    return bytes ? [[NSString alloc] initWithData:bytes encoding:NSUTF8StringEncoding] : nil;
}

static NSError *ruleListError(WKErrorCode code, NSError *underlying) {
    return [NSError errorWithDomain:WKErrorDomain code:code userInfo:
        underlying ? @{NSUnderlyingErrorKey: underlying} : nil];
}

@implementation WKContentRuleListStore {
    NSURL *_directory;
}

+ (instancetype)defaultStore {
    static WKContentRuleListStore *store;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSURL *library = [[[NSFileManager defaultManager] URLsForDirectory:NSLibraryDirectory
            inDomains:NSUserDomainMask] firstObject];
        store = [self storeWithURL:[library URLByAppendingPathComponent:@"WebKit/ContentRuleLists" isDirectory:YES]];
    });
    return store;
}

+ (instancetype)storeWithURL:(NSURL *)url {
    WKContentRuleListStore *store = [[self alloc] init];
    store->_directory = [url copy];
    return store;
}

- (NSURL *)_URLForIdentifier:(NSString *)identifier {
    NSString *filename = filenameForIdentifier(identifier);
    return filename && _directory.isFileURL ? [_directory URLByAppendingPathComponent:filename isDirectory:NO] : nil;
}

- (void)compileContentRuleListForIdentifier:(NSString *)identifier encodedContentRuleList:(NSString *)encodedContentRuleList completionHandler:(void (^)(WKContentRuleList *, NSError *))handler {
    NSString *name = [identifier copy];
    NSData *rules = [encodedContentRuleList dataUsingEncoding:NSUTF8StringEncoding];
    dispatch_async(ruleListQueue(), ^{
        NSURL *file = [self _URLForIdentifier:name];
        NSError *cause = nil;
        WKContentRuleList *list = nil;
        if (file && validRuleList(rules)
            && [[NSFileManager defaultManager] createDirectoryAtURL:_directory withIntermediateDirectories:YES attributes:nil error:&cause]
            && [rules writeToURL:file options:NSDataWritingAtomic error:&cause]) {
            list = [[WKContentRuleList alloc] _initWithIdentifier:name];
        }
        NSError *error = list ? nil : ruleListError(WKErrorContentRuleListStoreCompileFailed, cause);
        if (handler) {
            dispatch_async(dispatch_get_main_queue(), ^{ handler(list, error); });
        }
    });
}

- (void)lookUpContentRuleListForIdentifier:(NSString *)identifier completionHandler:(void (^)(WKContentRuleList *, NSError *))handler {
    NSString *name = [identifier copy];
    dispatch_async(ruleListQueue(), ^{
        NSURL *file = [self _URLForIdentifier:name];
        NSError *cause = nil;
        NSData *ruleData = file ? [NSData dataWithContentsOfURL:file options:0 error:&cause] : nil;
        WKContentRuleList *list = validRuleList(ruleData) ? [[WKContentRuleList alloc] _initWithIdentifier:name] : nil;
        NSError *error = list ? nil : ruleListError(WKErrorContentRuleListStoreLookUpFailed, cause);
        if (handler) {
            dispatch_async(dispatch_get_main_queue(), ^{ handler(list, error); });
        }
    });
}

- (void)removeContentRuleListForIdentifier:(NSString *)identifier completionHandler:(void (^)(NSError *))handler {
    NSString *name = [identifier copy];
    dispatch_async(ruleListQueue(), ^{
        NSURL *file = [self _URLForIdentifier:name];
        NSError *cause = nil;
        BOOL removed = file && [[NSFileManager defaultManager] removeItemAtURL:file error:&cause];
        NSError *error = removed ? nil : ruleListError(WKErrorContentRuleListStoreRemoveFailed, cause);
        if (handler) {
            dispatch_async(dispatch_get_main_queue(), ^{ handler(error); });
        }
    });
}

- (void)getAvailableContentRuleListIdentifiers:(void (^)(NSArray<NSString *> *))handler {
    dispatch_async(ruleListQueue(), ^{
        NSArray *files = _directory.isFileURL ? [[NSFileManager defaultManager] contentsOfDirectoryAtURL:_directory
            includingPropertiesForKeys:nil options:0 error:NULL] : nil;
        NSMutableArray<NSString *> *names = [NSMutableArray array];
        for (NSURL *file in files) {
            NSString *identifier = identifierForFilename(file.lastPathComponent);
            if (identifier) {
                [names addObject:identifier];
            }
        }
        if (handler) {
            NSArray *result = [names sortedArrayUsingSelector:@selector(compare:)];
            dispatch_async(dispatch_get_main_queue(), ^{ handler(result); });
        }
    });
}

@end

#else

#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation WKContentRuleListStore
WK_FORWARD_UNIMPLEMENTED_SELECTORS
@end

#endif
