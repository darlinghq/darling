/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKWebExtensionMatchPattern.h>

#if __LP64__

NSErrorDomain const WKWebExtensionMatchPatternErrorDomain = @"WKWebExtensionMatchPatternErrorDomain";

static NSMutableSet<NSString *> *registeredSchemes(void) {
    static NSMutableSet *schemes;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        schemes = [NSMutableSet setWithArray:@[@"http", @"https", @"webkit-extension"]];
    });
    return schemes;
}

static BOOL isRegistered(NSString *scheme) {
    NSMutableSet *schemes = registeredSchemes();
    @synchronized (schemes) {
        return [schemes containsObject:scheme];
    }
}

static BOOL matchesScheme(NSString *pattern, NSString *scheme) {
    return [pattern isEqualToString:scheme] || ([pattern isEqualToString:@"*"]
        && ([scheme isEqualToString:@"http"] || [scheme isEqualToString:@"https"]));
}

static NSString *domainPart(NSString *host) {
    if ([host hasPrefix:@"*."]) {
        return [host substringFromIndex:2];
    }
    return [host isEqualToString:@"*"] ? @"" : host;
}

static BOOL matchesHost(NSString *pattern, NSString *host) {
    if ([pattern isEqualToString:@"*"]) {
        return YES;
    }
    NSString *expected = domainPart(pattern).lowercaseString;
    NSString *actual = host.lowercaseString;
    return [actual isEqualToString:expected] || ([pattern hasPrefix:@"*."]
        && [actual hasSuffix:[@"." stringByAppendingString:expected]]);
}

static BOOL matchesPath(NSString *pattern, NSString *path) {
    NSUInteger position = 0;
    NSUInteger index = 0;
    NSUInteger wildcard = NSNotFound;
    NSUInteger matched = 0;
    while (position < path.length) {
        if (index < pattern.length && [pattern characterAtIndex:index] == '*') {
            wildcard = index++;
            matched = position;
        } else if (index < pattern.length && [pattern characterAtIndex:index] == [path characterAtIndex:position]) {
            ++index;
            ++position;
        } else if (wildcard != NSNotFound) {
            index = wildcard + 1;
            position = ++matched;
        } else {
            return NO;
        }
    }
    while (index < pattern.length && [pattern characterAtIndex:index] == '*') {
        ++index;
    }
    return index == pattern.length;
}

static WKWebExtensionMatchPatternError invalidComponent(NSString *scheme, NSString *host, NSString *path) API_AVAILABLE(macos(15.4), ios(18.4));

static WKWebExtensionMatchPatternError invalidComponent(NSString *scheme, NSString *host, NSString *path) {
    BOOL file = [scheme isEqualToString:@"file"];
    if (!scheme.length || !(file || [scheme isEqualToString:@"*"] || [scheme isEqualToString:@"ftp"] || isRegistered(scheme))) {
        return WKWebExtensionMatchPatternErrorInvalidScheme;
    }
    if (!host || (!host.length && !file)) {
        return WKWebExtensionMatchPatternErrorInvalidHost;
    }
    NSString *domain = domainPart(host);
    NSCharacterSet *invalidHost = [NSCharacterSet characterSetWithCharactersInString:@"*@/?# \\\r\n\t"];
    BOOL isIPv6 = [domain hasPrefix:@"["] && [domain hasSuffix:@"]"];
    if ([domain rangeOfCharacterFromSet:invalidHost].location != NSNotFound
        || (!isIPv6 && [domain rangeOfString:@":"].location != NSNotFound)
        || ([host hasPrefix:@"*."] && !domain.length)) {
        return WKWebExtensionMatchPatternErrorInvalidHost;
    }
    return [path hasPrefix:@"/"] ? 0 : WKWebExtensionMatchPatternErrorInvalidPath;
}

@implementation WKWebExtensionMatchPattern

+ (void)registerCustomURLScheme:(NSString *)urlScheme {
    NSRange match = [urlScheme rangeOfString:@"\\A[A-Za-z][A-Za-z0-9+.-]*\\z" options:NSRegularExpressionSearch];
    if (!urlScheme.length || match.location == NSNotFound) {
        [NSException raise:NSInvalidArgumentException format:@"Invalid URL scheme '%@'.", urlScheme];
    }
    NSMutableSet *schemes = registeredSchemes();
    @synchronized (schemes) {
        [schemes addObject:urlScheme.lowercaseString];
    }
}

+ (instancetype)allURLsMatchPattern {
    return [self matchPatternWithString:@"<all_urls>"];
}

+ (instancetype)allHostsAndSchemesMatchPattern {
    return [self matchPatternWithString:@"*://*/*"];
}

+ (instancetype)matchPatternWithString:(NSString *)string {
    return [[self alloc] initWithString:string error:NULL];
}

+ (instancetype)matchPatternWithScheme:(NSString *)scheme host:(NSString *)host path:(NSString *)path {
    return [[self alloc] initWithScheme:scheme host:host path:path error:NULL];
}

- (BOOL)_parseScheme:(NSString *)scheme host:(NSString *)host path:(NSString *)path error:(NSError **)error {
    WKWebExtensionMatchPatternError code = invalidComponent(scheme, host, path);
    if (error) {
        *error = code ? [NSError errorWithDomain:WKWebExtensionMatchPatternErrorDomain code:code userInfo:nil] : nil;
    }
    if (code) {
        return NO;
    }
    _scheme = [scheme copy];
    _host = [scheme isEqualToString:@"file"] && [host caseInsensitiveCompare:@"localhost"] == NSOrderedSame ? @"" : [host copy];
    _path = [path copy];
    _string = [[NSString alloc] initWithFormat:@"%@://%@%@", _scheme, _host, _path];
    return YES;
}

- (instancetype)initWithString:(NSString *)string error:(NSError **)error {
    if (!(self = [super init])) {
        return nil;
    }
    if ([string isEqualToString:@"<all_urls>"]) {
        _string = [string copy];
        _matchesAllURLs = YES;
        if (error) {
            *error = nil;
        }
        return self;
    }

    NSRange delimiter = string ? [string rangeOfString:@"://"] : NSMakeRange(NSNotFound, 0);
    if (delimiter.location == NSNotFound) {
        [self _parseScheme:nil host:nil path:nil error:error];
        return nil;
    }
    NSString *scheme = [string substringToIndex:delimiter.location];
    NSString *suffix = [string substringFromIndex:NSMaxRange(delimiter)];
    NSRange slash = [suffix rangeOfString:@"/"];
    NSString *host = slash.location == NSNotFound ? suffix : [suffix substringToIndex:slash.location];
    NSString *path = slash.location == NSNotFound ? nil : [suffix substringFromIndex:slash.location];
    return [self _parseScheme:scheme host:host path:path error:error] ? self : nil;
}

- (instancetype)initWithScheme:(NSString *)scheme host:(NSString *)host path:(NSString *)path error:(NSError **)error {
    if ((self = [super init]) && ![self _parseScheme:scheme host:host path:path error:error]) {
        return nil;
    }
    return self;
}

- (BOOL)matchesAllHosts {
    return _matchesAllURLs || [_host isEqualToString:@"*"];
}

- (BOOL)matchesURL:(NSURL *)url {
    return [self matchesURL:url options:WKWebExtensionMatchPatternOptionsNone];
}

- (BOOL)matchesURL:(NSURL *)url options:(WKWebExtensionMatchPatternOptions)options {
    NSURLComponents *parts = url ? [NSURLComponents componentsWithURL:url resolvingAgainstBaseURL:YES] : nil;
    NSString *scheme = parts.scheme.lowercaseString;
    if (!scheme || (options & WKWebExtensionMatchPatternOptionsMatchBidirectionally)) {
        return NO;
    }
    if (_matchesAllURLs) {
        // QUIRK: all URLs cover supported schemes rather than every parsable scheme.
        // Evidence: public WebKit, WebExtensionMatchPattern.cpp (supportedSchemes).
        // Test: wkwebview_values checks explicit FTP against <all_urls>.
        return isRegistered(scheme);
    }
    NSString *host = parts.host ?: @"";
    if ([scheme isEqualToString:@"file"] && [host caseInsensitiveCompare:@"localhost"] == NSOrderedSame) {
        host = @"";
    }
    NSString *path = parts.percentEncodedPath.length ? parts.percentEncodedPath : @"/";
    return ((options & WKWebExtensionMatchPatternOptionsIgnoreSchemes) || matchesScheme(_scheme, scheme))
        && matchesHost(_host, host)
        && ((options & WKWebExtensionMatchPatternOptionsIgnorePaths) || matchesPath(_path, path));
}

- (BOOL)matchesPattern:(WKWebExtensionMatchPattern *)pattern {
    return [self matchesPattern:pattern options:WKWebExtensionMatchPatternOptionsNone];
}

- (BOOL)matchesPattern:(WKWebExtensionMatchPattern *)pattern options:(WKWebExtensionMatchPatternOptions)options {
    if (!pattern) {
        return NO;
    }
    if ([self isEqual:pattern]) {
        return YES;
    }
    BOOL eitherDirection = options & WKWebExtensionMatchPatternOptionsMatchBidirectionally;
    if (_matchesAllURLs || pattern.matchesAllURLs) {
        return (_matchesAllURLs && ([pattern.scheme isEqualToString:@"*"] || isRegistered(pattern.scheme)))
            || (eitherDirection && pattern.matchesAllURLs && ([_scheme isEqualToString:@"*"] || isRegistered(_scheme)));
    }
    BOOL schemeMatches = (options & WKWebExtensionMatchPatternOptionsIgnoreSchemes)
        || matchesScheme(_scheme, pattern.scheme)
        || (eitherDirection && matchesScheme(pattern.scheme, _scheme));
    BOOL hostMatches = matchesHost(_host, domainPart(pattern.host))
        || (eitherDirection && matchesHost(pattern.host, domainPart(_host)));
    BOOL pathMatches = (options & WKWebExtensionMatchPatternOptionsIgnorePaths)
        || matchesPath(_path, pattern.path) || (eitherDirection && matchesPath(pattern.path, _path));
    return schemeMatches && hostMatches && pathMatches;
}

- (BOOL)isEqual:(id)object {
    return [object isKindOfClass:[WKWebExtensionMatchPattern class]] && [_string isEqualToString:[object string]];
}

- (NSUInteger)hash { return _string.hash; }
- (id)copyWithZone:(NSZone *)zone { return self; }
+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder {
    [coder encodeObject:_string forKey:@"string"];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    return [self initWithString:[coder decodeObjectOfClass:[NSString class] forKey:@"string"] error:NULL];
}

@end

#endif
