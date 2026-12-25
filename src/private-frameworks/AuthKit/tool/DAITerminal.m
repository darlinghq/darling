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

#import "DAITerminal.h"
#import "DAICrypto.h"
#include <errno.h>
#include <readpassphrase.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { kMaximumAnswer = 1024 };

@implementation DAITerminal

- (void)showMessage:(NSString *)message
{
    fprintf(stderr, "%s\n", [message UTF8String]);
}

// readpassphrase() turns the echo on again when the user interrupts the program.
static DAISecret *Ask(NSString *prompt, int flags)
{
    DAISecret *answer = [DAISecret secretWithLength:kMaximumAnswer];

    if (readpassphrase([prompt UTF8String], [answer bytes], kMaximumAnswer, flags | RPP_REQUIRE_TTY) == NULL) {
        fprintf(stderr, "The terminal cannot be used: %s.\n", strerror(errno));
        return nil;
    }

    size_t length = strlen([answer bytes]);

    // A longer answer is cut off without a notice.
    if (length >= kMaximumAnswer - 1) {
        fprintf(stderr, "The answer is too long.\n");
        return nil;
    }
    [answer truncateToLength:length];
    return answer;
}

- (NSString *)readLineWithPrompt:(NSString *)prompt
{
    DAISecret *answer = Ask(prompt, RPP_ECHO_ON);

    return answer ? [[[NSString alloc] initWithBytes:[answer bytes] length:[answer length] encoding:NSUTF8StringEncoding] autorelease] : nil;
}

- (DAISecret *)readSecretWithPrompt:(NSString *)prompt
{
    return Ask(prompt, RPP_ECHO_OFF);
}

- (BOOL)outputIsTerminal
{
    return isatty(STDOUT_FILENO);
}

- (BOOL)writeOutput:(NSData *)output
{
    return fwrite([output bytes], 1, [output length], stdout) == [output length] && fflush(stdout) == 0;
}

@end
