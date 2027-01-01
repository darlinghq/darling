/*
 This file is part of Darling.

 Copyright (C) 2019-2026 Lubos Dolezel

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

#import <Speech/SFSpeechRecognitionRequest.h>

@implementation SFSpeechRecognitionRequest

@synthesize taskHint = _taskHint;
@synthesize shouldReportPartialResults = _shouldReportPartialResults;
@synthesize contextualStrings = _contextualStrings;
@synthesize interactionIdentifier = _interactionIdentifier;
@synthesize requiresOnDeviceRecognition = _requiresOnDeviceRecognition;
@synthesize addsPunctuation = _addsPunctuation;

- (instancetype)init
{
    if ((self = [super init]))
    {
        _shouldReportPartialResults = YES;
        _contextualStrings = [[NSArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_contextualStrings release];
    [_interactionIdentifier release];
    [super dealloc];
}

@end
