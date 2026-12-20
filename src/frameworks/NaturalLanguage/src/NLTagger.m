/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <NaturalLanguage/NLTagger.h>
#import <objc/runtime.h>

// Preserve the fragile Objective-C ivar layout while tracking per-instance UTF-16 ranges.
static char NLTaggerMetadataKey;

static NSMutableAttributedString *NLTaggerMetadata(NLTagger *tagger, NSString *text, BOOL create)
{
    NSMutableAttributedString *metadata = objc_getAssociatedObject(tagger, &NLTaggerMetadataKey);
    if (metadata && ![metadata.string isEqualToString:text]) {
        objc_setAssociatedObject(tagger, &NLTaggerMetadataKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        metadata = nil;
    }
    if (!metadata && create) {
        metadata = [[[NSMutableAttributedString alloc] initWithString:text] autorelease];
        objc_setAssociatedObject(tagger, &NLTaggerMetadataKey, metadata, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return metadata;
}

static BOOL NLTaggerContainsRange(NSString *text, NSRange range)
{
    NSUInteger length = text.length;
    return range.length > 0 && range.location < length && range.length <= length - range.location;
}

static BOOL NLTaggerSupportsMetadataScheme(NLTagScheme scheme)
{
    return [scheme isEqualToString:NLTagSchemeLanguage] || [scheme isEqualToString:NLTagSchemeScript];
}

static NLTag NLTaggerMetadataTag(NSAttributedString *metadata, NLTagScheme scheme, NSUInteger index)
{
    return index < metadata.length ? [metadata attribute:scheme atIndex:index effectiveRange:NULL] : nil;
}

// The other schemes currently have no tag model. The token ranges still come from NLTokenizer.
// GUESS: the omit options are applied only for the word unit, and a token is classified by its characters:
// all whitespace and newlines is whitespace, all punctuation is punctuation, all symbols is other, anything
// else is a word. The documentation names the four token types but not how a token is assigned to one.
// NLTaggerJoinNames and NLTaggerJoinContractions are ignored.
@implementation NLTagger

@synthesize tagSchemes = _tagSchemes;

- (instancetype)initWithTagSchemes:(NSArray<NLTagScheme> *)tagSchemes
{
    if ((self = [super init])) {
        _tagSchemes = [tagSchemes copy];
    }
    return self;
}

- (void)dealloc
{
    [_tagSchemes release];
    [_string release];
    [super dealloc];
}

- (NSString *)string
{
    return _string;
}

- (void)setString:(NSString *)string
{
    if (_string != string) {
        [_string release];
        _string = [string retain];
        objc_setAssociatedObject(self, &NLTaggerMetadataKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
}

- (NLLanguage)dominantLanguage
{
    NSAttributedString *metadata = NLTaggerMetadata(self, _string, NO);
    if (!metadata) {
        return NLLanguageUndetermined;
    }

    NSMutableDictionary<NLLanguage, NSNumber *> *counts = [NSMutableDictionary dictionary];
    NSMutableArray<NLLanguage> *languages = [NSMutableArray array];
    for (NSUInteger index = 0; index < metadata.length;) {
        NSRange range;
        NLLanguage language = [metadata attribute:NLTagSchemeLanguage atIndex:index effectiveRange:&range];
        if (language && ![language isEqualToString:NLLanguageUndetermined]) {
            NSNumber *count = [counts objectForKey:language];
            if (!count) {
                [languages addObject:language];
            }
            [counts setObject:@(count.unsignedIntegerValue + range.length) forKey:language];
        }
        index = NSMaxRange(range);
    }

    NLLanguage dominant = NLLanguageUndetermined;
    NSUInteger largest = 0;
    for (NLLanguage language in languages) {
        NSUInteger count = [counts objectForKey:language].unsignedIntegerValue;
        if (count > largest) {
            dominant = language;
            largest = count;
        }
    }
    return dominant;
}

// The omit option that applies to a word-unit token, or 0 for a word.
static NLTaggerOptions NLTaggerOmitOptionForToken(NSString *token)
{
    NSCharacterSet *sets[] = {
        [NSCharacterSet whitespaceAndNewlineCharacterSet],
        [NSCharacterSet punctuationCharacterSet],
        [NSCharacterSet symbolCharacterSet],
    };
    NLTaggerOptions options[] = {NLTaggerOmitWhitespace, NLTaggerOmitPunctuation, NLTaggerOmitOther};
    for (int i = 0; i < 3; i++) {
        if ([[token stringByTrimmingCharactersInSet:sets[i]] length] == 0) {
            return options[i];
        }
    }
    return NLTaggerOmitWords;
}

// The ranges of the tokens of the string for unit that meet range, less the tokens the options omit.
static NSArray<NSValue *> *NLTaggerTokenRanges(NSString *string, NSRange range, NLTokenUnit unit, NLTaggerOptions options)
{
    NLTokenizer *tokenizer = [[NLTokenizer alloc] initWithUnit:unit];
    tokenizer.string = string;
    NSArray<NSValue *> *tokens = [tokenizer tokensForRange:range];
    [tokenizer release];
    NLTaggerOptions omit = options & (NLTaggerOmitWords | NLTaggerOmitPunctuation | NLTaggerOmitWhitespace | NLTaggerOmitOther);
    if (unit != NLTokenUnitWord || omit == 0) {
        return tokens;
    }
    NSMutableArray<NSValue *> *kept = [NSMutableArray array];
    for (NSValue *token in tokens) {
        NSString *text = [string substringWithRange:[token rangeValue]];
        if (!(omit & NLTaggerOmitOptionForToken(text))) {
            [kept addObject:token];
        }
    }
    return kept;
}

+ (NSArray<NLTagScheme> *)availableTagSchemesForUnit:(NLTokenUnit)unit language:(NLLanguage)language
{
    if (unit < NLTokenUnitWord || unit > NLTokenUnitDocument) {
        return @[];
    }
    return @[ NLTagSchemeLanguage, NLTagSchemeScript ];
}

- (void)setLanguage:(NLLanguage)language range:(NSRange)range
{
    if (!NLTaggerContainsRange(_string, range) || language.length == 0) {
        return;
    }
    NSMutableAttributedString *metadata = NLTaggerMetadata(self, _string, YES);
    [metadata addAttribute:NLTagSchemeLanguage value:[[language copy] autorelease] range:range];
}

- (void)setOrthography:(NSOrthography *)orthography range:(NSRange)range
{
    if (!orthography || !NLTaggerContainsRange(_string, range)) {
        return;
    }
    NSMutableAttributedString *metadata = NLTaggerMetadata(self, _string, YES);
    NSString *script = [orthography dominantScript];
    NLLanguage language = [orthography dominantLanguage];
    if (script.length > 0) {
        [metadata addAttribute:NLTagSchemeScript value:[[script copy] autorelease] range:range];
    } else {
        [metadata removeAttribute:NLTagSchemeScript range:range];
    }
    if (language.length > 0) {
        [metadata addAttribute:NLTagSchemeLanguage value:[[language copy] autorelease] range:range];
    } else {
        [metadata removeAttribute:NLTagSchemeLanguage range:range];
    }
}

- (NSRange)tokenRangeAtIndex:(NSUInteger)characterIndex unit:(NLTokenUnit)unit
{
    NLTokenizer *tokenizer = [[NLTokenizer alloc] initWithUnit:unit];
    tokenizer.string = _string;
    NSRange range = [tokenizer tokenRangeAtIndex:characterIndex];
    [tokenizer release];
    return range;
}

- (NSRange)tokenRangeForRange:(NSRange)range unit:(NLTokenUnit)unit
{
    NLTokenizer *tokenizer = [[NLTokenizer alloc] initWithUnit:unit];
    tokenizer.string = _string;
    NSRange result = [tokenizer tokenRangeForRange:range];
    [tokenizer release];
    return result;
}

- (NLTag)tagAtIndex:(NSUInteger)characterIndex
               unit:(NLTokenUnit)unit
             scheme:(NLTagScheme)scheme
         tokenRange:(NSRangePointer)tokenRange
{
    if (!NLTaggerSupportsMetadataScheme(scheme)) {
        NSLog(@"Stub called: %@ in %@", NSStringFromSelector(_cmd), [self class]);
        return nil;
    }
    if (![_tagSchemes containsObject:scheme]) {
        return nil;
    }
    NLTag tag = NLTaggerMetadataTag(NLTaggerMetadata(self, _string, NO), scheme, characterIndex);
    if (!tag) {
        return nil;
    }
    NSRange range = [self tokenRangeAtIndex:characterIndex unit:unit];
    if (range.location == NSNotFound) {
        return nil;
    }
    if (tokenRange) {
        *tokenRange = range;
    }
    return tag;
}

- (NSArray<NLTag> *)tagsInRange:(NSRange)range
                           unit:(NLTokenUnit)unit
                         scheme:(NLTagScheme)scheme
                        options:(NLTaggerOptions)options
                    tokenRanges:(NSArray<NSValue *> **)tokenRanges
{
    BOOL usesMetadata = NLTaggerSupportsMetadataScheme(scheme);
    if (!usesMetadata) {
        NSLog(@"Stub called: %@ in %@", NSStringFromSelector(_cmd), [self class]);
    }
    NSAttributedString *metadata = usesMetadata && [_tagSchemes containsObject:scheme]
        ? NLTaggerMetadata(self, _string, NO) : nil;
    NSArray<NSValue *> *tokens = NLTaggerTokenRanges(_string, range, unit, options);
    NSMutableArray<NLTag> *tags = [NSMutableArray arrayWithCapacity:tokens.count];
    for (NSValue *token in tokens) {
        [tags addObject:NLTaggerMetadataTag(metadata, scheme, token.rangeValue.location) ?: @""];
    }
    if (tokenRanges) {
        *tokenRanges = tokens;
    }
    return tags;
}

- (void)enumerateTagsInRange:(NSRange)range
                        unit:(NLTokenUnit)unit
                      scheme:(NLTagScheme)scheme
                     options:(NLTaggerOptions)options
                  usingBlock:(void (NS_NOESCAPE ^)(NLTag tag, NSRange tokenRange, BOOL *stop))block
{
    if (!block) {
        return;
    }
    BOOL usesMetadata = NLTaggerSupportsMetadataScheme(scheme);
    if (!usesMetadata) {
        NSLog(@"Stub called: %@ in %@", NSStringFromSelector(_cmd), [self class]);
    }
    NSAttributedString *metadata = usesMetadata && [_tagSchemes containsObject:scheme]
        ? [[NLTaggerMetadata(self, _string, NO) copy] autorelease] : nil;
    BOOL stop = NO;
    for (NSValue *token in NLTaggerTokenRanges(_string, range, unit, options)) {
        NSRange tokenRange = token.rangeValue;
        block(NLTaggerMetadataTag(metadata, scheme, tokenRange.location), tokenRange, &stop);
        if (stop) {
            break;
        }
    }
}

@end
