// SFCertificateView, SFCertificatePanel and SFCertificateTrustPanel: defaults, content, and the answer of each way to leave a panel.
// clang -framework AppKit -framework Security -framework SecurityInterface securityinterface_certificate_panels.m
// With the argument "save" it also changes the trust settings of its own certificates for the current user, and removes them again.
// The system asks for a password then, which Darling cannot; without the argument, Darling keeps the settings in memory.
#import <AppKit/AppKit.h>
#import <Security/Security.h>
#import <SecurityInterface/SFCertificatePanel.h>
#import <SecurityInterface/SFCertificateTrustPanel.h>
#import <SecurityInterface/SFCertificateView.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// Two certificates made for this test with OpenSSL: a root, and one for leaf.example that it signed.
static NSString *const Root =
    @"MIIBgjCCASigAwIBAgIUKI/MsFHX29C4wv/wUxinvRJVFa4wCgYIKoZIzj0EAwIwJjESMBAGA1UEAwwJVGVzdCBSb290MRAwDgYDVQQKDAdEYX"
    @"JsaW5nMCAXDTI2MTIyNzEyMjcwMloYDzIxMjYxMjAzMTIyNzAyWjAmMRIwEAYDVQQDDAlUZXN0IFJvb3QxEDAOBgNVBAoMB0RhcmxpbmcwWTAT"
    @"BgcqhkjOPQIBBggqhkjOPQMBBwNCAAQdtlzuu8N3iwC0xMKRqg0j5308YHurhhIMTLQma7wu0KnALfNf9Z00+uXLXc6lTBGzN/A/DpHgJw0aot"
    @"4WwG/TozIwMDAdBgNVHQ4EFgQUY85zgSy3V3rh5yYGmrUGJFfadKMwDwYDVR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAgNIADBFAiAl5qOR6Yq9"
    @"BVRezlv9aDd6Xl+hufjbn7wiCTAWtvsCcgIhAKhwhidpptRLBK7G9kDIZ+vHKOksfGDQTyiQkGkbvrSQ";
static NSString *const Leaf =
    @"MIIBljCCATugAwIBAgIUHL4bE0cX9PUNNk6e08oCOmN3vOIwCgYIKoZIzj0EAwIwJjESMBAGA1UEAwwJVGVzdCBSb290MRAwDgYDVQQKDAdEYX"
    @"JsaW5nMCAXDTI2MTIyNzEyMjcwMloYDzIxMjYxMjAzMTIyNzAyWjApMRUwEwYDVQQDDAxsZWFmLmV4YW1wbGUxEDAOBgNVBAoMB0Rhcmxpbmcw"
    @"WTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAATymcTYOE6XnnU8nMJ5YMoiUqFPiOuAi78CK+mlLQRyQAisYnVQ7B0rNhn5j/61VhJDAX+lr6FX2Y"
    @"isc6oPPKUVo0IwQDAdBgNVHQ4EFgQU2gImN7zMB4iXcfstRyVynOyrCB0wHwYDVR0jBBgwFoAUY85zgSy3V3rh5yYGmrUGJFfadKMwCgYIKoZI"
    @"zj0EAwIDSQAwRgIhAJvMjrTESs+pmxe8GtTmZxAaLC52gO63cfurNnQ5GDGiAiEA2l8yXEG1ZUgSo2eRDHuysN4Rj3rCYVj6KDLKVjD6J9I=";

static int failures;
static void holds(const char *what, BOOL condition)
{
    if (!condition) {
        printf("FAIL %s\n", what);
        failures++;
    }
}

static SecCertificateRef certificate(NSString *text)
{
    NSData *data = [[[NSData alloc] initWithBase64EncodedString:text options:0] autorelease];
    return SecCertificateCreateWithData(NULL, (CFDataRef)data);
}

static void collect(NSView *view, Class kind, NSMutableArray *found)
{
    if ([view isKindOfClass:kind] && ![view isHiddenOrHasHiddenAncestor])
        [found addObject:view];
    for (NSView *subview in [view subviews])
        collect(subview, kind, found);
}

static NSArray *viewsIn(NSWindow *window, Class kind)
{
    NSMutableArray *found = [NSMutableArray array];
    collect([window contentView], kind, found);
    return found;
}

static NSButton *buttonIn(NSWindow *window, NSString *title)
{
    for (NSButton *button in viewsIn(window, [NSButton class]))
        if ([[button title] isEqualToString:title])
            return button;
    return nil;
}

static NSButton *helpButtonIn(NSWindow *window)
{
    for (NSButton *button in viewsIn(window, [NSButton class]))
        if ([button bezelStyle] == NSBezelStyleHelpButton)
            return button;
    return nil;
}

static BOOL shows(NSWindow *window, NSString *text)
{
    for (NSTextField *field in viewsIn(window, [NSTextField class]))
        if ([[field stringValue] isEqualToString:text])
            return YES;
    return NO;
}

static NSInteger rowsIn(NSWindow *window)
{
    NSInteger rows = 0;
    for (NSTableView *table in viewsIn(window, [NSTableView class]))
        rows += [table numberOfRows];
    return rows;
}

static void press(NSWindow *window, NSString *characters, unsigned short code)
{
    NSEvent *event = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:[window windowNumber] context:nil
        characters:characters charactersIgnoringModifiers:characters isARepeat:NO keyCode:code];
    [NSApp postEvent:event atStart:NO];
}

// Runs the block once the panel is on screen, and ends the session with Aborted when the block does not end it.
enum { Aborted = 77 };
static int session;
static void onceModal(void (^act)(NSWindow *window))
{
    int mine = ++session;
    __block int step = 0;
    __block NSTimeInterval since = 0;
    NSTimer *timer = [NSTimer timerWithTimeInterval:.1 repeats:YES block:^(NSTimer *t) {
        NSTimeInterval now = [NSDate timeIntervalSinceReferenceDate];
        NSWindow *window = [NSApp modalWindow];
        if (mine != session) {
            [t invalidate];
        } else if (step == 0 && [window isVisible]) {
            step = 1;
            since = now;
        } else if (step == 1 && now - since > .5) {
            step = 2;
            since = now;
            act(window);
        } else if (step == 2 && now - since > .8) {
            step = 3;
            if (window != nil)
                [NSApp stopModalWithCode:Aborted];
        }
    }];
    [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
}

static void spin(NSTimeInterval seconds)
{
    NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while ([end timeIntervalSinceNow] > 0) {
        NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:.05] inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event != nil)
            [NSApp sendEvent:event];
    }
}

@interface Delegate : NSObject <NSWindowDelegate>
{
@public
    int ended, helped;
    NSInteger code;
    void *context;
    id sheet, helpSender;
    BOOL visible;
}
@end

@implementation Delegate
- (void)panelDidEnd:(NSWindow *)window returnCode:(NSInteger)returnCode contextInfo:(void *)contextInfo
{
    ended++;
    code = returnCode;
    context = contextInfo;
    sheet = window;
    visible = [window isVisible];
}
- (BOOL)certificatePanelShowHelp:(SFCertificatePanel *)sender
{
    helped++;
    helpSender = sender;
    return YES;
}
@end

static SecCertificateRef root, leaf;

static SecTrustRef newTrust(void)
{
    SecPolicyRef policy = SecPolicyCreateBasicX509();
    SecTrustRef trust = NULL;
    SecTrustCreateWithCertificates((CFArrayRef)@[(id)leaf, (id)root], policy, &trust);
    CFRelease(policy);
    return trust;
}

static void testView(void)
{
    SFCertificateView *view = [[[SFCertificateView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300)] autorelease];
    holds("superclass of the view", [view isKindOfClass:[NSVisualEffectView class]]);
    holds("new view", [view certificate] == NULL && [view detailsDisplayed] && ![view detailsDisclosed] && ![view isTrustDisplayed] && ![view isEditable] && ![view policiesDisclosed]);
    holds("one policy from the start", [[view policies] count] == 1);
    [view setCertificate:leaf];
    holds("certificate", [view certificate] == leaf);

    [view setEditableTrust:YES];
    holds("editable settings are displayed", [view isEditable] && [view isTrustDisplayed]);
    [view setDisplayTrust:NO];
    holds("hidden settings stay editable", [view isEditable] && ![view isTrustDisplayed]);
    [view setEditableTrust:NO];
    holds("not editable", ![view isEditable] && ![view isTrustDisplayed]);
    [view setEditableTrust:YES];
    [view setEditableTrust:NO];
    holds("still displayed", ![view isEditable] && [view isTrustDisplayed]);

    __block int notes = 0;
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:SFCertificateViewDisclosureStateDidChange object:view queue:nil usingBlock:^(NSNotification *note) {
        notes++;
    }];
    [view setDetailsDisclosed:YES];
    [view setPoliciesDisclosed:YES];
    [view setCertificate:root];
    holds("disclosed for the next certificate too", [view detailsDisclosed] && [view policiesDisclosed]);
    holds("no notification for a change by the program", notes == 0);
    [[NSNotificationCenter defaultCenter] removeObserver:observer];
    [view setDisplayDetails:NO];
    holds("hidden details stay open", ![view detailsDisplayed] && [view detailsDisclosed]);
    holds("frame", NSEqualRects([view frame], NSMakeRect(0, 0, 400, 300)));

    id ssl = [(id)SecPolicyCreateSSL(true, NULL) autorelease], basic = [(id)SecPolicyCreateBasicX509() autorelease];
    [view setPolicies:ssl];
    holds("one policy", [[view policies] count] == 1);
    [view setPolicies:@[ssl, basic]];
    holds("two policies", [[view policies] count] == 2);
    [view setPolicies:nil];
    holds("no policies", [[view policies] count] == 1);
}

enum { DefaultButton, AlternateButton, NoAlternate, ReturnKey, EscapeKey, Close };

static NSInteger run(BOOL trustPanel, int how)
{
    SFCertificatePanel *panel = trustPanel ? [[SFCertificateTrustPanel alloc] init] : [[SFCertificatePanel alloc] init];
    [panel setDefaultButtonTitle:@"our default"];
    if (how == AlternateButton)
        [panel setAlternateButtonTitle:@"our other"];
    if (how == NoAlternate) {
        [panel setAlternateButtonTitle:@"our other"];
        [panel setAlternateButtonTitle:nil];
    }
    onceModal(^(NSWindow *window) {
        NSButton *yes = buttonIn(window, @"our default"), *no = buttonIn(window, @"our other");
        holds("default button", yes != nil);
        holds("alternate button", (no != nil) == (how == AlternateButton));
        holds("no close button", ([window styleMask] & NSWindowStyleMaskClosable) == 0);
        if (trustPanel)
            holds("message", shows(window, @"our message"));
        else
            holds("both certificates in the list", rowsIn(window) == 2);
        switch (how) {
        case AlternateButton: [no performClick:nil]; break;
        case ReturnKey: press(window, @"\r", 36); break;
        case EscapeKey: press(window, @"\e", 53); break;
        case Close: [window performClose:nil]; break;
        default: [yes performClick:nil];
        }
    });
    SecTrustRef trust = newTrust();
    NSInteger code = trustPanel ? [(SFCertificateTrustPanel *)panel runModalForTrust:trust message:@"our message"] : [panel runModalForTrust:trust showGroup:YES];
    session++;
    holds("hidden afterwards", ![panel isVisible]);
    CFRelease(trust);
    [panel release];
    return code;
}

static void testAnswers(void)
{
    for (int trustPanel = 0; trustPanel < 2; trustPanel++) {
        printf("%s\n", trustPanel ? "trust panel" : "certificate panel");
        holds("default button gives OK", run(trustPanel, DefaultButton) == NSModalResponseOK);
        holds("alternate button gives Cancel", run(trustPanel, AlternateButton) == NSModalResponseCancel);
        holds("without the alternate title", run(trustPanel, NoAlternate) == NSModalResponseOK);
        holds("the Return key does not answer", run(trustPanel, ReturnKey) == Aborted);
        holds("the Escape key refuses a trust panel only", run(trustPanel, EscapeKey) == (trustPanel ? NSModalResponseCancel : Aborted));
        holds("the panel cannot be closed", run(trustPanel, Close) == Aborted);
    }
}

static void testContent(void)
{
    SFCertificatePanel *shared = [SFCertificatePanel sharedCertificatePanel];
    SFCertificateTrustPanel *trustPanel = [SFCertificateTrustPanel sharedCertificateTrustPanel];
    holds("shared panels", shared == [SFCertificatePanel sharedCertificatePanel] && trustPanel == [SFCertificateTrustPanel sharedCertificateTrustPanel] && (id)shared != (id)trustPanel);
    holds("kinds", [trustPanel isKindOfClass:[SFCertificatePanel class]] && [shared isKindOfClass:[NSPanel class]]);
    holds("help from the start", [shared showsHelp] && [shared helpAnchor] == nil);
    holds("policies", [[shared policies] count] == 1);
    holds("no informative text", [trustPanel informativeText] == nil);

    for (int count = 1; count < 3; count++)
        for (int group = 0; group < 2; group++) {
            SFCertificatePanel *panel = [[[SFCertificatePanel alloc] init] autorelease];
            NSArray *certificates = count == 1 ? @[(id)leaf] : @[(id)leaf, (id)root];
            [panel setDefaultButtonTitle:@"our default"];
            onceModal(^(NSWindow *window) {
                holds("list of the group", rowsIn(window) == (group ? count : 0));
                holds("first certificate", CFEqual([[panel certificateView] certificate], leaf));
                [buttonIn(window, @"our default") performClick:nil];
            });
            holds("answer", [panel runModalForCertificates:certificates showGroup:group] == NSModalResponseOK);
            session++;
        }
    holds("nothing to show", [[[[SFCertificatePanel alloc] init] autorelease] runModalForCertificates:@[] showGroup:NO] == NSModalResponseCancel);

    // The certificates of a trust panel appear on request; the only button without a known title or style is the one for that.
    SFCertificateTrustPanel *panel = [[[SFCertificateTrustPanel alloc] init] autorelease];
    [panel setDefaultButtonTitle:@"our default"];
    [panel setAlternateButtonTitle:@"our other"];
    [panel setInformativeText:@"our explanation"];
    onceModal(^(NSWindow *window) {
        holds("informative text", shows(window, @"our explanation"));
        holds("no certificates yet", rowsIn(window) == 0 && [viewsIn(window, [SFCertificateView class]) count] == 0);
        for (NSButton *button in viewsIn(window, [NSButton class]))
            if (![[button title] hasPrefix:@"our"] && [button bezelStyle] != NSBezelStyleHelpButton && ![[button keyEquivalent] isEqualToString:@"\e"]) {
                [button performClick:nil];
                break;
            }
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 400 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            holds("certificates on request", rowsIn(window) == 2 && [viewsIn(window, [SFCertificateView class]) count] == 1);
            holds("editable", [[panel certificateView] isTrustDisplayed] && [[panel certificateView] isEditable]);
            [buttonIn(window, @"our default") performClick:nil];
        });
    });
    SecTrustRef trust = newTrust();
    holds("answer with certificates", [panel runModalForTrust:trust message:nil] == NSModalResponseOK);
    CFRelease(trust);
    session++;
}

static void testHelp(void)
{
    for (int shown = 0; shown < 2; shown++) {
        Delegate *delegate = [[[Delegate alloc] init] autorelease];
        SFCertificatePanel *panel = [[[SFCertificatePanel alloc] init] autorelease];
        [panel setShowsHelp:shown];
        [panel setHelpAnchor:@"anchor"];
        [panel setDelegate:delegate];
        [panel setDefaultButtonTitle:@"our default"];
        holds("help properties", [panel showsHelp] == shown && [[panel helpAnchor] isEqualToString:@"anchor"]);
        onceModal(^(NSWindow *window) {
            NSButton *help = helpButtonIn(window);
            holds("help button", (help != nil) == shown);
            [help performClick:nil];
            [buttonIn(window, @"our default") performClick:nil];
        });
        [panel runModalForCertificates:@[(id)leaf] showGroup:NO];
        session++;
        holds("the delegate shows help", delegate->helped == shown && (!shown || delegate->helpSender == panel));
        [panel setDelegate:nil];
    }
}

static void testSheets(void)
{
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 700, 500) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    [window setReleasedWhenClosed:NO];
    [window makeKeyAndOrderFront:nil];
    SEL ended = @selector(panelDidEnd:returnCode:contextInfo:);
    int context;
    for (int kind = 0; kind < 4; kind++) {
        Delegate *delegate = [[[Delegate alloc] init] autorelease];
        SFCertificatePanel *panel = kind >= 2 ? [[[SFCertificateTrustPanel alloc] init] autorelease] : [[[SFCertificatePanel alloc] init] autorelease];
        [panel setDefaultButtonTitle:@"our default"];
        [panel setAlternateButtonTitle:@"our other"];
        SecTrustRef trust = newTrust();
        if (kind == 0)
            [panel beginSheetForWindow:window modalDelegate:delegate didEndSelector:ended contextInfo:&context certificates:@[(id)leaf, (id)root] showGroup:NO];
        else if (kind == 1)
            [panel beginSheetForWindow:window modalDelegate:delegate didEndSelector:ended contextInfo:&context trust:trust showGroup:YES];
        else
            [(SFCertificateTrustPanel *)panel beginSheetForWindow:window modalDelegate:delegate didEndSelector:ended contextInfo:&context trust:trust message:@"our message"];
        spin(1);
        NSWindow *sheet = [window attachedSheet];
        holds("attached", sheet != nil && delegate->ended == 0);
        [buttonIn(sheet, kind == 3 ? @"our other" : @"our default") performClick:nil];
        spin(1);
        holds("the delegate is told once", delegate->ended == 1 && delegate->sheet == panel && delegate->context == &context);
        holds("code of a sheet", delegate->code == (kind == 3 ? NSModalResponseCancel : NSModalResponseOK));
        holds("gone when the delegate is told", !delegate->visible && [window attachedSheet] == nil);
        CFRelease(trust);
    }
    [window release];
}

// The trust settings of the two certificates in memory, for systems where nobody can authorize a change of the real ones.
static BOOL inMemory;
static NSMutableDictionary *memory;

static id keyOf(SecCertificateRef which)
{
    return CFEqual(which, root) ? @"root" : @"leaf";
}

static OSStatus copyInMemory(SecCertificateRef which, SecTrustSettingsDomain domain, CFArrayRef *settings)
{
    *settings = (CFArrayRef)[[memory objectForKey:keyOf(which)] copy];
    return *settings ? errSecSuccess : errSecItemNotFound;
}

static OSStatus setInMemory(SecCertificateRef which, SecTrustSettingsDomain domain, CFTypeRef settings)
{
    holds("settings of the user", domain == kSecTrustSettingsDomainUser);
    [memory setObject:[[(NSArray *)settings copy] autorelease] forKey:keyOf(which)];
    return errSecSuccess;
}

static OSStatus removeInMemory(SecCertificateRef which, SecTrustSettingsDomain domain)
{
    holds("something to remove", [memory objectForKey:keyOf(which)] != nil);
    [memory removeObjectForKey:keyOf(which)];
    return errSecSuccess;
}

// From <mach-o/dyld_priv.h>: redirects the calls that one loaded image makes.
struct dyld_interpose_tuple {
    const void *replacement;
    const void *replacee;
};
extern void dyld_dynamic_interpose(const struct mach_header *image, const struct dyld_interpose_tuple tuples[], size_t count);

static BOOL keepInMemory(void)
{
    static const struct dyld_interpose_tuple tuples[] = {
        {copyInMemory, SecTrustSettingsCopyTrustSettings},
        {setInMemory, SecTrustSettingsSetTrustSettings},
        {removeInMemory, SecTrustSettingsRemoveTrustSettings},
    };
    Dl_info info;
    if (!dladdr((const void *)[SFCertificateView class], &info))
        return NO;
    memory = [[NSMutableDictionary alloc] init];
    inMemory = YES;
    dyld_dynamic_interpose(info.dli_fbase, tuples, 3);
    return YES;
}

static BOOL trusted(void)
{
    if (inMemory)
        return [[[[memory objectForKey:@"leaf"] firstObject] objectForKey:(id)kSecTrustSettingsResult] unsignedIntValue] == kSecTrustSettingsResultTrustAsRoot;
    SecTrustRef trust = newTrust();
    BOOL result = SecTrustEvaluateWithError(trust, NULL);
    CFRelease(trust);
    return result;
}

static NSArray *settingsOf(SecCertificateRef which)
{
    CFArrayRef settings = NULL;
    if (inMemory)
        copyInMemory(which, kSecTrustSettingsDomainUser, &settings);
    else
        SecTrustSettingsCopyTrustSettings(which, kSecTrustSettingsDomainUser, &settings);
    return [(NSArray *)settings autorelease];
}

// Chooses an entry of the trust menu the way a user does: 0 as before, 1 always, 2 never.
static void choose(NSView *view, NSInteger entry)
{
    NSMutableArray *menus = [NSMutableArray array];
    collect(view, [NSPopUpButton class], menus);
    holds("one trust menu", [menus count] == 1);
    [[[menus firstObject] menu] performActionForItemAtIndex:entry];
}

// A trust panel for a host. The user makes a choice for the leaf and for the root, and leaves with the button.
static NSInteger chooseInPanel(NSInteger forLeaf, NSInteger forRoot, NSString *button)
{
    id policy = [(id)SecPolicyCreateSSL(true, CFSTR("leaf.example")) autorelease];
    SecTrustRef trust = NULL;
    SecTrustCreateWithCertificates((CFArrayRef)@[(id)leaf, (id)root], policy, &trust);
    SFCertificateTrustPanel *panel = [[[SFCertificateTrustPanel alloc] init] autorelease];
    [panel setDefaultButtonTitle:@"our default"];
    [panel setAlternateButtonTitle:@"our other"];
    [[panel certificateView] setPoliciesDisclosed:YES];
    onceModal(^(NSWindow *window) {
        choose([panel certificateView], forLeaf);
        [buttonIn(window, @"Show certificates") performClick:nil];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            [[viewsIn(window, [NSTableView class]) firstObject] selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
            holds("the root is shown", CFEqual([[panel certificateView] certificate], root));
            choose([panel certificateView], forRoot);
            holds("nothing saved before the answer", settingsOf(root) == nil || forRoot == 0);
            [buttonIn(window, button) performClick:nil];
        });
    });
    NSInteger code = [panel runModalForTrust:trust message:@"our message"];
    session++;
    CFRelease(trust);
    return code;
}

static BOOL isForHostOnly(NSArray *settings, SecTrustSettingsResult result)
{
    NSDictionary *setting = [settings firstObject];
    return [settings count] == 1 && [setting objectForKey:(id)kSecTrustSettingsPolicy] != nil && [[setting objectForKey:(id)kSecTrustSettingsPolicyString] isEqual:@"leaf.example"]
        && [[setting objectForKey:(id)kSecTrustSettingsResult] unsignedIntValue] == result;
}

static void testSaving(void)
{
    if (settingsOf(leaf) != nil || settingsOf(root) != nil) {
        printf("SKIP save: there are trust settings already\n");
        return;
    }
    SFCertificateView *view = [[[SFCertificateView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300)] autorelease];
    [view setCertificate:leaf];
    [view setEditableTrust:YES];
    [view setPoliciesDisclosed:YES];
    holds("not trusted before", !trusted());
    choose(view, 1);
    holds("not saved yet", settingsOf(leaf) == nil);
    [view saveTrustSettings];
    holds("always trusted", trusted());
    holds("for the policy of the view only", [[settingsOf(leaf) firstObject] objectForKey:(id)kSecTrustSettingsPolicy] != nil);
    choose(view, 2);
    [view saveTrustSettings];
    holds("never trusted", !trusted() && [settingsOf(leaf) count] == 1);
    choose(view, 0);
    [view saveTrustSettings];
    holds("as before", !trusted() && settingsOf(leaf) == nil);

    holds("refused", chooseInPanel(1, 1, @"our other") == NSModalResponseCancel);
    holds("nothing saved when refused", settingsOf(leaf) == nil && settingsOf(root) == nil);
    holds("accepted", chooseInPanel(2, 1, @"our default") == NSModalResponseOK);
    holds("leaf never trusted for the host", isForHostOnly(settingsOf(leaf), kSecTrustSettingsResultDeny));
    holds("root trusted for the host", isForHostOnly(settingsOf(root), kSecTrustSettingsResultTrustRoot));
    [view setCertificate:root];
    choose(view, 2);
    [view saveTrustSettings];
    holds("other settings are kept", [settingsOf(root) count] == 2);
    choose(view, 0);
    [view saveTrustSettings];
    holds("only the setting for the host is left", isForHostOnly(settingsOf(root), kSecTrustSettingsResultTrustRoot));
    chooseInPanel(0, 0, @"our default");
    holds("all removed", settingsOf(leaf) == nil && settingsOf(root) == nil);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        root = certificate(Root);
        leaf = certificate(Leaf);
        holds("certificates", root != NULL && leaf != NULL);
        if (failures == 0) {
            testView();
            testAnswers();
            testContent();
            testHelp();
            testSheets();
            if (argc > 1 && strcmp(argv[1], "save") == 0) {
                testSaving();
            } else if (access("/Volumes/SystemRoot", F_OK) == 0) {
                holds("settings in memory", keepInMemory());
                testSaving();
            }
        }
    }
    printf(failures ? "FAIL %d\n" : "PASS\n", failures);
    return failures != 0;
}
