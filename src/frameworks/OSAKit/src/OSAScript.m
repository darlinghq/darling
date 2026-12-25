/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <OSAKit/OSAScript.h>
#import "OSAKitPrivate.h"
#include <OpenScripting/OpenScripting.h>
#import <darling-stub-forwarding.h>

// An OSAScript is a script of its language instance's scripting component, driven through the OSA calls.
static void setErrorInfo(NSDictionary **errorInfo, NSString *message, NSInteger number)
{
    if (errorInfo != NULL)
        *errorInfo = [NSDictionary dictionaryWithObjectsAndKeys:
            message, OSAScriptErrorMessageKey,
            message, OSAScriptErrorBriefMessageKey,
            [NSNumber numberWithInteger:number], OSAScriptErrorNumberKey,
            [NSValue valueWithRange:NSMakeRange(0, 0)], OSAScriptErrorRangeKey,
            nil];
}

// A descriptor that takes over the data of an AEDesc
static NSAppleEventDescriptor *descriptorTaking(AEDesc *desc)
{
    return [[[NSAppleEventDescriptor alloc] initWithAEDescNoCopy:desc] autorelease];
}

static NSAppleEventDescriptor *errorPart(ComponentInstance component, OSType selector, DescType type)
{
    AEDesc desc;
    AEInitializeDesc(&desc);
    if (OSAScriptError(component, selector, type, &desc) != noErr)
        return nil;
    return descriptorTaking(&desc);
}

// The error dictionary of a failed OSA call: for a script error, what OSAScriptError tells about it
static void setOSAError(NSDictionary **errorInfo, ComponentInstance component, OSAError err)
{
    if (errorInfo == NULL)
        return;
    if (err != errOSAScriptError) {
        *errorInfo = [NSDictionary dictionaryWithObject:[NSNumber numberWithInteger:err] forKey:OSAScriptErrorNumberKey];
        return;
    }
    NSMutableDictionary *info = [NSMutableDictionary dictionary];
    NSString *message = [errorPart(component, kOSAErrorMessage, typeUnicodeText) stringValue];
    if (message != nil)
        [info setObject:message forKey:OSAScriptErrorMessageKey];
    NSString *brief = [errorPart(component, kOSAErrorBriefMessage, typeUnicodeText) stringValue];
    if (brief != nil)
        [info setObject:brief forKey:OSAScriptErrorBriefMessageKey];
    NSAppleEventDescriptor *number = errorPart(component, kOSAErrorNumber, typeSInt32);
    if (number != nil)
        [info setObject:[NSNumber numberWithInt:[number int32Value]] forKey:OSAScriptErrorNumberKey];
    NSAppleEventDescriptor *range = [errorPart(component, kOSAErrorRange, typeOSAErrorRange) coerceToDescriptorType:typeAERecord];
    if (range != nil) {
        NSInteger start = [[range descriptorForKeyword:keyOSASourceStart] int32Value];
        NSInteger end = [[range descriptorForKeyword:keyOSASourceEnd] int32Value];
        [info setObject:[NSValue valueWithRange:NSMakeRange(start, end > start ? end - start : 0)] forKey:OSAScriptErrorRangeKey];
    }
    NSAppleEventDescriptor *app = errorPart(component, kOSAErrorApp, typeWildCard);
    if ([app descriptorType] == typeProcessSerialNumber)
        [info setObject:[[NSProcessInfo processInfo] processName] forKey:OSAScriptErrorAppNameKey];
    else if ([app stringValue] != nil)
        [info setObject:[app stringValue] forKey:OSAScriptErrorAppNameKey];
    *errorInfo = info;
}

// The descriptor of a script value, which is disposed of; a null descriptor when there is no value
static NSAppleEventDescriptor *takeValue(ComponentInstance component, OSAID value, NSDictionary **errorInfo)
{
    if (value == kOSANullScript)
        return [NSAppleEventDescriptor nullDescriptor];
    AEDesc desc;
    AEInitializeDesc(&desc);
    OSAError err = OSACoerceToDesc(component, value, typeWildCard, kOSAModeNull, &desc);
    OSADispose(component, value);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        return nil;
    }
    return descriptorTaking(&desc);
}

static BOOL isTextStorageType(NSString *type)
{
    return [type isEqualToString:OSAStorageTextType];
}

@implementation OSAScript

@synthesize date = _date;

+ (instancetype)scriptWithSource:(NSString *)source language:(OSALanguage *)language
{
    return [[[self alloc] initWithSource:source language:language] autorelease];
}

+ (instancetype)scriptWithSource:(NSString *)source fromURL:(NSURL *)url languageInstance:(OSALanguageInstance *)instance usingStorageOptions:(OSAStorageOptions)storageOptions
{
    return [[[self alloc] initWithSource:source fromURL:url languageInstance:instance usingStorageOptions:storageOptions] autorelease];
}

+ (instancetype)scriptWithDataDescriptor:(NSAppleEventDescriptor *)data fromURL:(NSURL *)url languageInstance:(OSALanguageInstance *)instance usingStorageOptions:(OSAStorageOptions)storageOptions error:(NSDictionary **)errorInfo
{
    return [[[self alloc] initWithScriptDataDescriptor:data fromURL:url languageInstance:instance usingStorageOptions:storageOptions error:errorInfo] autorelease];
}

- (instancetype)init
{
    return [self initWithSource:@""];
}

- (instancetype)initWithSource:(NSString *)source
{
    return [self initWithSource:source fromURL:nil languageInstance:nil usingStorageOptions:OSANull];
}

- (instancetype)initWithSource:(NSString *)source language:(OSALanguage *)language
{
    OSALanguageInstance *instance = language != nil ? [OSALanguageInstance languageInstanceWithLanguage:language] : nil;
    return [self initWithSource:source fromURL:nil languageInstance:instance usingStorageOptions:OSANull];
}

- (instancetype)initWithSource:(NSString *)source fromURL:(NSURL *)url languageInstance:(OSALanguageInstance *)instance usingStorageOptions:(OSAStorageOptions)storageOptions
{
    self = [super init];
    if (self == nil)
        return nil;
    _source = [(source ?: @"") copy];
    _url = [url copy];
    _languageInstance = [(instance ?: [OSALanguageInstance languageInstanceWithLanguage:[OSALanguage defaultLanguage]]) retain];
    return self;
}

- (instancetype)initWithContentsOfURL:(NSURL *)url error:(NSDictionary **)errorInfo
{
    return [self initWithContentsOfURL:url languageInstance:nil usingStorageOptions:OSANull error:errorInfo];
}

// A file holds stored script data, which is loaded, or source text.
- (instancetype)initWithContentsOfURL:(NSURL *)url languageInstance:(OSALanguageInstance *)instance usingStorageOptions:(OSAStorageOptions)storageOptions error:(NSDictionary **)errorInfo
{
    if (url == nil) {
        setErrorInfo(errorInfo, @"No script location was given.", errOSASystemError);
        [self release];
        return nil;
    }
    NSError *readError = nil;
    NSData *data = [NSData dataWithContentsOfURL:url options:0 error:&readError];
    if (data == nil) {
        setErrorInfo(errorInfo, [readError localizedDescription] ?: @"The script could not be read.", errOSASystemError);
        [self release];
        return nil;
    }
    AEDesc desc;
    AEInitializeDesc(&desc);
    DescType storage = 0;
    if (AECreateDesc(typeOSAGenericStorage, [data bytes], [data length], &desc) == noErr
        && OSAGetStorageType(desc.dataHandle, &storage) == noErr) {
        self = [self initWithScriptDataDescriptor:descriptorTaking(&desc) fromURL:url languageInstance:instance
            usingStorageOptions:storageOptions error:errorInfo];
        return self;
    }
    AEDisposeDesc(&desc);
    NSString *source = [[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] autorelease];
    if (source == nil) {
        setErrorInfo(errorInfo, @"The script is neither a stored script nor text.", errOSABadStorageType);
        [self release];
        return nil;
    }
    return [self initWithSource:source fromURL:url languageInstance:instance usingStorageOptions:storageOptions];
}

- (instancetype)initWithScriptDataDescriptor:(NSAppleEventDescriptor *)data fromURL:(NSURL *)url languageInstance:(OSALanguageInstance *)instance usingStorageOptions:(OSAStorageOptions)storageOptions error:(NSDictionary **)errorInfo
{
    self = [self initWithSource:nil fromURL:url languageInstance:instance usingStorageOptions:storageOptions];
    if (self == nil)
        return nil;
    // the source of a loaded script is the component's
    [_source release];
    _source = nil;
    ComponentInstance component = [_languageInstance componentInstance];
    OSAError err = errOSACantOpenComponent;
    OSAID script = kOSANullScript;
    if (component != NULL)
        err = OSALoad(component, [data aeDesc], (storageOptions & OSAPreventGetSource) ? kOSAModePreventGetSource : kOSAModeNull, &script);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        [self release];
        return nil;
    }
    _scriptID = script;
    return self;
}

- (void)disposeScript
{
    if (_scriptID != kOSANullScript)
        OSADispose([_languageInstance componentInstance], (OSAID) _scriptID);
    _scriptID = kOSANullScript;
}

- (void)dealloc
{
    [self disposeScript];
    [_source release];
    [_url release];
    [_languageInstance release];
    [_date release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithSource:[self source] fromURL:_url languageInstance:_languageInstance usingStorageOptions:OSANull];
}

- (NSString *)source
{
    if (_source == nil && _scriptID != kOSANullScript) {
        AEDesc desc;
        AEInitializeDesc(&desc);
        if (OSAGetSource([_languageInstance componentInstance], (OSAID) _scriptID, typeUnicodeText, &desc) == noErr)
            _source = [[descriptorTaking(&desc) stringValue] copy];
    }
    return [[_source retain] autorelease];
}

- (NSString *)sourceAndReturnError:(NSDictionary **)errorInfo
{
    return [self source];
}

- (NSURL *)url
{
    return [[_url retain] autorelease];
}

- (OSALanguage *)language
{
    return [_languageInstance language];
}

- (void)setLanguage:(OSALanguage *)language
{
    [self setLanguageInstance:[OSALanguageInstance languageInstanceWithLanguage:language]];
}

- (OSALanguageInstance *)languageInstance
{
    return [[_languageInstance retain] autorelease];
}

// OSALanguageInstance does not conform to NSCopying, so the declared copy attribute is a retain.
- (void)setLanguageInstance:(OSALanguageInstance *)instance
{
    if (instance == nil)
        instance = [OSALanguageInstance languageInstanceWithLanguage:[OSALanguage defaultLanguage]];
    [instance retain];
    if (instance != _languageInstance) {
        [self source];
        [self disposeScript];
    }
    [_languageInstance release];
    _languageInstance = instance;
}

- (BOOL)isCompiled
{
    return _scriptID != kOSANullScript;
}

- (BOOL)hasOpenHandler
{
    if (_scriptID == kOSANullScript)
        return NO;
    AEDescList names;
    AEInitializeDesc(&names);
    if (OSAGetHandlerNames([_languageInstance componentInstance], kOSAModeNull, (OSAID) _scriptID, &names) != noErr)
        return NO;
    NSAppleEventDescriptor *list = descriptorTaking(&names);
    for (NSInteger i = 1; i <= [list numberOfItems]; i++) {
        if ([[[list descriptorAtIndex:i] stringValue] caseInsensitiveCompare:@"open"] == NSOrderedSame)
            return YES;
    }
    return NO;
}

- (BOOL)compileAndReturnError:(NSDictionary **)errorInfo
{
    if (_scriptID != kOSANullScript)
        return YES;
    ComponentInstance component = [_languageInstance componentInstance];
    if (component == NULL) {
        setErrorInfo(errorInfo, @"The scripting component could not be opened.", errOSACantOpenComponent);
        return NO;
    }
    OSAID script = kOSANullScript;
    // a script context, so that events can be sent to it
    OSAError err = OSACompile(component, [[NSAppleEventDescriptor descriptorWithString:_source] aeDesc],
        kOSAModeCompileIntoContext, &script);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        return NO;
    }
    _scriptID = script;
    return YES;
}

- (NSAppleEventDescriptor *)executeAndReturnError:(NSDictionary **)errorInfo
{
    if (![self compileAndReturnError:errorInfo])
        return nil;
    ComponentInstance component = [_languageInstance componentInstance];
    OSAID value = kOSANullScript;
    OSAError err = OSAExecute(component, (OSAID) _scriptID, kOSANullScript, kOSAModeNull, &value);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        return nil;
    }
    return takeValue(component, value, errorInfo);
}

- (NSAppleEventDescriptor *)executeAppleEvent:(NSAppleEventDescriptor *)event error:(NSDictionary **)errorInfo
{
    if (![self compileAndReturnError:errorInfo])
        return nil;
    ComponentInstance component = [_languageInstance componentInstance];
    OSAID value = kOSANullScript;
    OSAError err = OSAExecuteEvent(component, [event aeDesc], (OSAID) _scriptID, kOSAModeNull, &value);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        return nil;
    }
    return takeValue(component, value, errorInfo);
}

- (NSAppleEventDescriptor *)executeAndReturnDisplayValue:(NSAttributedString **)displayValue error:(NSDictionary **)errorInfo
{
    if (displayValue != NULL)
        *displayValue = nil;
    if (![self compileAndReturnError:errorInfo])
        return nil;
    ComponentInstance component = [_languageInstance componentInstance];
    OSAID value = kOSANullScript;
    OSAError err = OSAExecute(component, (OSAID) _scriptID, kOSANullScript, kOSAModeNull, &value);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        return nil;
    }
    if (displayValue != NULL && value != kOSANullScript) {
        AEDesc text;
        AEInitializeDesc(&text);
        if (OSADisplay(component, value, typeUnicodeText, kOSAModeNull, &text) == noErr)
            *displayValue = [[[NSAttributedString alloc] initWithString:[descriptorTaking(&text) stringValue]] autorelease];
    }
    return takeValue(component, value, errorInfo);
}

- (NSAttributedString *)richTextSource
{
    return [[[NSAttributedString alloc] initWithString:[self source] ?: @""] autorelease];
}

- (NSAttributedString *)richTextFromDescriptor:(NSAppleEventDescriptor *)descriptor
{
    return [_languageInstance richTextFromDescriptor:descriptor];
}

- (NSAttributedString *)richTextFromDescriptorForLog:(NSAppleEventDescriptor *)descriptor
{
    return [self richTextFromDescriptor:descriptor];
}

- (NSData *)compiledDataForType:(NSString *)type usingStorageOptions:(OSAStorageOptions)storageOptions error:(NSDictionary **)errorInfo
{
    if (isTextStorageType(type))
        return [[self source] dataUsingEncoding:NSUTF8StringEncoding];
    if (![type isEqualToString:OSAStorageScriptType]) {
        setErrorInfo(errorInfo, @"Script bundles and applications cannot be made.", errOSABadStorageType);
        return nil;
    }
    if (![self compileAndReturnError:errorInfo])
        return nil;
    ComponentInstance component = [_languageInstance componentInstance];
    AEDesc desc;
    AEInitializeDesc(&desc);
    OSAError err = OSAStore(component, (OSAID) _scriptID, typeOSAGenericStorage,
        (storageOptions & OSAPreventGetSource) ? kOSAModePreventGetSource : kOSAModeNull, &desc);
    if (err != noErr) {
        setOSAError(errorInfo, component, err);
        return nil;
    }
    return [descriptorTaking(&desc) data];
}

- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)type error:(NSDictionary **)errorInfo
{
    return [self writeToURL:url ofType:type usingStorageOptions:OSANull error:errorInfo];
}

- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)type usingStorageOptions:(OSAStorageOptions)storageOptions error:(NSDictionary **)errorInfo
{
    if (url == nil) {
        setErrorInfo(errorInfo, @"No script location was given.", errOSASystemError);
        return NO;
    }
    NSData *data = [self compiledDataForType:type usingStorageOptions:storageOptions error:errorInfo];
    if (data == nil)
        return NO;
    NSError *writeError = nil;
    if (![data writeToURL:url options:NSDataWritingAtomic error:&writeError]) {
        setErrorInfo(errorInfo, [writeError localizedDescription] ?: @"The script could not be saved.", errOSASystemError);
        return NO;
    }
    return YES;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
