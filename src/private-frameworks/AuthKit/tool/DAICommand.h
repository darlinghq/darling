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

#import "DAITransport.h"

@class DAISecret;

// The user's side of the program. Tests provide another implementation.
@protocol DAIConsole <NSObject>

// Shows a line of text to the user.
- (void)showMessage:(NSString *)message;

// Asks for a line of text. Returns nil if the user does not answer.
- (NSString *)readLineWithPrompt:(NSString *)prompt;

// The same for a secret, which is not shown while it is typed.
- (DAISecret *)readSecretWithPrompt:(NSString *)prompt;

// Whether what is written with writeOutput: would be shown on a terminal.
- (BOOL)outputIsTerminal;

// Writes to the standard output.
- (BOOL)writeOutput:(NSData *)output;

@end

/*
 The commands of darling-appleid, without the parts that belong to the process (see main.m).
*/
@interface DAICommand : NSObject
{
    id<DAITransport> _transport;
    id<DAIConsole> _console;
}

- (id)initWithTransport:(id<DAITransport>)transport console:(id<DAIConsole>)console;

// Runs the command that the arguments describe (without the name of the program) and returns the exit status:
// 0 for success, 1 for failure, 64 (EX_USAGE) if the arguments are not valid.
- (int)runWithArguments:(NSArray *)arguments;

@end
