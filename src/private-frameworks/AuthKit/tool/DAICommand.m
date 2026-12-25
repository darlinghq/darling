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
#import "DAIError.h"
#import "DAIIdentityStore.h"
#import "DAIProvisioner.h"
#import "DarlingAnisetteClient.h"
#include <sysexits.h>

static NSString *const kUsage =
    @"usage: darling-appleid create-identity [--replace]\n"
    @"\n"
    @"Darling's own tool for the machine identity that Apple's services expect of a computer.\n"
    @"\n"
    @"create-identity  Creates a machine identity with the anisette server that you have configured, and stores it in\n"
    @"                 ~/Library/Application Support/org.darlinghq.AuthKit/identity.plist\n"
    @"  --replace      Replace an existing identity. The old one is kept as a backup in the same directory.";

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
    [_console showMessage:kUsage];
    return EX_USAGE;
}

@end
