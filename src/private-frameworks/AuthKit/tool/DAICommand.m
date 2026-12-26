/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#import "DAICommand.h"
#import "DAICrypto.h"
#import "DAIError.h"
#import "DAIIdentityStore.h"
#import "DAIProvisioner.h"
#import "DAISignIn.h"
#import "DAIXcodeAccount.h"
#import "DarlingAnisetteClient.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sysexits.h>
#include <unistd.h>

// For --new-identity-on-refusal: each attempt registers a device with Apple.
enum { kDefaultNewIdentities = 5, kMaximumNewIdentities = 20 };

static NSString *const kUsage =
    @"usage: darling-appleid create-identity [--replace]\n"
    @"       darling-appleid sign-in [--output FILE | --xcode] [--new-identity-on-refusal[=N]]\n"
    @"\n"
    @"Darling's own tool for the machine identity that Apple's services expect of a computer, and for signing in to your own\n"
    @"Apple ID.\n"
    @"\n"
    @"create-identity  Creates a machine identity with the anisette server that you have configured, and stores it in\n"
    @"                 ~/Library/Application Support/org.darlinghq.AuthKit/identity.plist\n"
    @"  --replace      Replace an existing identity. The old one is kept as a backup in the same directory.\n"
    @"\n"
    @"sign-in          Asks for the Apple ID and the password on the terminal, and gets a token for the services that Xcode\n"
    @"                 uses. The token is as good as a password for these services: do not give it to anybody.\n"
    @"  --output FILE  Write the token to a new file, which only you can read. Without this option, and without --xcode, it\n"
    @"                 goes to the standard output, which must not be a terminal.\n"
    @"  --xcode        Store the account where xcodebuild and Xcode find it (the keychain and the preferences of\n"
    @"                 com.apple.dt.Xcode), instead of writing the token out. Cannot be combined with --output.\n"
    @"  --new-identity-on-refusal[=N]\n"
    @"                 If Apple refuses the machine identity (error -29004), create up to N new ones (5 if not given, at most\n"
    @"                 20) until it accepts one. Each registers a device with Apple. The accepted one is stored, and the old\n"
    @"                 one is kept as a backup.";

static NSString *const kNoServer =
    @"No anisette server is configured, and Darling has no default one.\n"
    @"An anisette server makes the machine data for your identity. Whoever runs it can use the identity, so a server of your\n"
    @"own, for example on this computer, is preferable. To set its address:\n"
    @"  defaults write org.darlinghq.AuthKit AnisetteServerURL https://anisette.example.org";

static NSString *const kBadServer =
    @"The setting AnisetteServerURL is not usable: it has to be an https URL (http only for this computer) without user name,\n"
    @"query and fragment.";

@implementation DAICommand

- (id)initWithTransport:(id<DAITransport>)transport console:(id<DAIConsole>)console
{
    self = [super init];
    if (self) {
        _transport = [transport retain];
        _console = [console retain];
    }
    return self;
}

- (void)dealloc
{
    [_transport release];
    [_console release];
    [super dealloc];
}

- (int)failWithError:(NSError *)error
{
    [_console showMessage:[error localizedDescription]];
    return 1;
}

// The base URL of the user's anisette server, or nil after telling the user what is wrong with the setting.
- (NSString *)configuredServer
{
    id setting = [DarlingAnisetteClient serverSetting];
    NSString *server = [DarlingAnisetteClient serverFromSetting:setting];

    if (server == nil) {
        [_console showMessage:setting ? kBadServer : kNoServer];
    }
    return server;
}

- (int)createIdentityReplacing:(BOOL)replacing
{
    NSString *server = [self configuredServer];
    NSError *error = nil;
    NSString *backup = nil;

    if (server == nil) {
        return 1;
    }
    // Before anything is created that could not be stored.
    if (!replacing && [DAIIdentityStore hasIdentity]) {
        [_console showMessage:[NSString stringWithFormat:@"There is a machine identity already: %@\n"
            @"Apple does not accept every new identity, so keep one that works. To replace it anyway, use --replace.",
            [DarlingAnisetteClient identityPath]]];
        return 1;
    }

    DAIProvisioner *provisioner = [[[DAIProvisioner alloc] initWithServer:server transport:_transport] autorelease];
    NSDictionary *identity = [provisioner createIdentityWithError:&error];

    if (identity == nil || ![DAIIdentityStore saveIdentity:identity replacing:replacing backupPath:&backup error:&error]) {
        return [self failWithError:error];
    }
    [_console showMessage:[@"Created the machine identity " stringByAppendingString:[DarlingAnisetteClient identityPath]]];
    if (backup) {
        [_console showMessage:[@"The old one was kept as " stringByAppendingString:backup]];
    }
    return 0;
}

#pragma mark Signing in

// Checks what can be checked before the user types a password. Returns the reason why the output is not possible, or nil.
- (NSString *)problemWithOutput:(NSString *)path
{
    struct stat info;

    if (path == nil) {
        return [_console outputIsTerminal] ? @"The token is a secret and is not shown on a terminal. Use --output FILE." : nil;
    }
    if (lstat([path fileSystemRepresentation], &info) == 0) {
        return [NSString stringWithFormat:@"%@ exists already. It is not overwritten.", path];
    }

    NSString *directory = [path stringByDeletingLastPathComponent];

    directory = [directory length] ? directory : @".";
    if (access([directory fileSystemRepresentation], W_OK | X_OK) != 0) {
        return [NSString stringWithFormat:@"No file can be created in %@: %s.", directory, strerror(errno)];
    }
    return nil;
}

// Returns the reason for a failure, or nil.
- (NSString *)writeOutput:(NSData *)output toPath:(NSString *)path
{
    if (path == nil) {
        return [_console writeOutput:output] ? nil : @"The token could not be written.";
    }

    // Only a new file: one that appeared in the meantime could belong to somebody else, or be a link.
    int descriptor = open([path fileSystemRepresentation], O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);

    if (descriptor < 0) {
        return [NSString stringWithFormat:@"%@ could not be created: %s.", path, strerror(errno)];
    }

    BOOL written = fchmod(descriptor, 0600) == 0
        && write(descriptor, [output bytes], [output length]) == (ssize_t)[output length] && fsync(descriptor) == 0;
    int code = errno;

    if (close(descriptor) != 0 && written) {
        written = NO;
        code = errno;
    }
    if (!written) {
        unlink([path fileSystemRepresentation]);
        return [NSString stringWithFormat:@"%@ could not be written: %s.", path, strerror(code)];
    }
    return nil;
}

// An Apple ID is an e-mail address or a telephone number. It becomes part of an XML document.
static BOOL IsUserName(NSString *name)
{
    return [name length] != 0 && [name length] <= 256
        && [name rangeOfCharacterFromSet:[NSCharacterSet controlCharacterSet]].location == NSNotFound;
}

- (int)signInWritingTo:(NSString *)path xcode:(BOOL)xcode newIdentities:(int)newIdentities
{
    // With --xcode the token is not written out, so the only thing to check beforehand is the terminal rule of --output.
    NSString *problem = xcode ? nil : [self problemWithOutput:path];
    NSError *error = nil;

    if (problem) {
        [_console showMessage:problem];
        return 1;
    }

    NSString *server = [self configuredServer];

    if (server == nil) {
        return 1;
    }

    NSDictionary *identity = [DAIIdentityStore identityWithError:&error];
    DarlingAnisetteClient *client = identity
        ? [[[DarlingAnisetteClient alloc] initWithServer:server identity:identity] autorelease] : nil;

    if (client == nil) {
        return [self failWithError:error ?: DAIMakeError(DAIErrorGeneral, @"The machine identity %@ is not valid.",
            [DarlingAnisetteClient identityPath])];
    }

    NSString *userName = [[_console readLineWithPrompt:@"Apple ID: "]
        stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];

    if (!IsUserName(userName)) {
        [_console showMessage:@"That is not an Apple ID. The sign-in was stopped."];
        return 1;
    }

    // Only the hash is kept, for the second sign-in after a code.
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    DAISecret *password = [_console readSecretWithPrompt:@"Password: "];
    DAISecret *hash = [password length] ? [DAISHA256(password) retain] : nil;

    [pool drain];
    [hash autorelease];
    if (hash == nil) {
        [_console showMessage:@"No password was entered. The sign-in was stopped."];
        return 1;
    }

    NSDictionary *newIdentity = nil, *result = nil;

    for (int created = 0;; created++) {
        DAISignIn *signIn = [[[DAISignIn alloc] initWithTransport:_transport client:client console:_console userName:userName
                                                     passwordHash:hash error:&error] autorelease];

        result = [signIn resultWithError:&error];

        // An accepted identity is worth keeping even if the sign-in fails after that.
        if (newIdentity && [signIn identityAccepted]) {
            NSError *storeError = nil;
            NSString *backup = nil;

            if ([DAIIdentityStore saveIdentity:newIdentity replacing:YES backupPath:&backup error:&storeError]) {
                [_console showMessage:@"Apple accepted the new machine identity, and it was stored."];
                if (backup) {
                    [_console showMessage:[@"The old one was kept as " stringByAppendingString:backup]];
                }
            } else {
                [_console showMessage:[storeError localizedDescription]];
            }
        }
        // Nothing but a refused identity is tried again.
        if (result || [error code] != DAIErrorIdentityRefused || created == newIdentities) {
            break;
        }
        [_console showMessage:[NSString stringWithFormat:@"Apple refuses the machine identity (error -29004). Creating a new one "
            @"(%d of at most %d).", created + 1, newIdentities]];

        DAIProvisioner *provisioner = [[[DAIProvisioner alloc] initWithServer:server transport:_transport] autorelease];

        newIdentity = [provisioner createIdentityWithError:&error];
        if (newIdentity == nil) {
            break;
        }
        client = [[[DarlingAnisetteClient alloc] initWithServer:server identity:newIdentity] autorelease];
    }

    if (result == nil) {
        [self failWithError:error];
        if ([error code] == DAIErrorIdentityRefused) {
            [_console showMessage:newIdentities ? @"None of the new identities was accepted. They were not stored."
                : @"To create a new one: darling-appleid create-identity --replace, or use the option --new-identity-on-refusal."];
        }
        return 1;
    }

    if (xcode) {
        NSString *identifier = [DAIXcodeAccount storeResult:result inSuite:[DAIXcodeAccount defaultSuiteName]
                                                   keychain:NULL error:&error];

        if (identifier == nil) {
            return [self failWithError:error];
        }
        [_console showMessage:@"Signed in. The account is stored where xcodebuild and Xcode find it: the keychain items "
            @"Xcode-Username, Xcode-Token and Xcode-AlternateDSID, and the preferences of com.apple.dt.Xcode."];
        return 0;
    }

    NSData *output = [NSPropertyListSerialization dataWithPropertyList:result format:NSPropertyListXMLFormat_v1_0 options:0 error:NULL];

    problem = output ? [self writeOutput:output toPath:path] : @"The token could not be written as a property list.";
    if (problem) {
        [_console showMessage:problem];
        return 1;
    }
    [_console showMessage:path ? [@"Signed in. The token was written to " stringByAppendingString:path] : @"Signed in."];
    return 0;
}

// Returns whether the arguments of sign-in are valid. --output and --xcode are alternatives and cannot be combined.
static BOOL ParseSignInArguments(NSArray *arguments, NSString **path, BOOL *xcode, int *newIdentities)
{
    static NSString *const kNewIdentity = @"--new-identity-on-refusal";
    BOOL counted = NO;

    for (NSUInteger i = 1; i < [arguments count]; i++) {
        NSString *argument = [arguments objectAtIndex:i];

        if ([argument isEqual:@"--output"] && *path == nil && !*xcode && i + 1 < [arguments count]
            && [[arguments objectAtIndex:i + 1] length]) {
            *path = [arguments objectAtIndex:++i];
        } else if ([argument isEqual:@"--xcode"] && !*xcode && *path == nil) {
            *xcode = YES;
        } else if ([argument isEqual:kNewIdentity] && !counted) {
            *newIdentities = kDefaultNewIdentities;
            counted = YES;
        } else if ([argument hasPrefix:[kNewIdentity stringByAppendingString:@"="]] && !counted) {
            NSString *number = [argument substringFromIndex:[kNewIdentity length] + 1];

            // The comparison refuses anything that is not just a number.
            *newIdentities = [number intValue];
            counted = YES;
            if (*newIdentities < 1 || *newIdentities > kMaximumNewIdentities
                || ![number isEqual:[NSString stringWithFormat:@"%d", *newIdentities]]) {
                return NO;
            }
        } else {
            return NO;
        }
    }
    return YES;
}

#pragma mark -

- (int)runWithArguments:(NSArray *)arguments
{
    NSString *command = [arguments firstObject];

    if ([arguments count] == 1 && ([command isEqual:@"--help"] || [command isEqual:@"-h"] || [command isEqual:@"help"])) {
        [_console showMessage:kUsage];
        return 0;
    }
    if ([command isEqual:@"create-identity"]) {
        if ([arguments count] == 1) {
            return [self createIdentityReplacing:NO];
        }
        if ([arguments count] == 2 && [[arguments objectAtIndex:1] isEqual:@"--replace"]) {
            return [self createIdentityReplacing:YES];
        }
    }
    if ([command isEqual:@"sign-in"]) {
        NSString *path = nil;
        BOOL xcode = NO;
        int newIdentities = 0;

        if (ParseSignInArguments(arguments, &path, &xcode, &newIdentities)) {
            return [self signInWritingTo:path xcode:xcode newIdentities:newIdentities];
        }
    }
    [_console showMessage:kUsage];
    return EX_USAGE;
}

@end
