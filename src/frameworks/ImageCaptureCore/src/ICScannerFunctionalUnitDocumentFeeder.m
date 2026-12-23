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

#import "ICScannerPrivate.h"

@implementation ICScannerFunctionalUnitDocumentFeeder

@synthesize duplexScanningEnabled = _duplexScanningEnabled;

- (BOOL)supportsDuplexScanning
{
    return _description->duplexSource != nil;
}

// SANE has no standard way to ask. A scan of an empty feeder ends with an error.
- (BOOL)documentLoaded
{
    return YES;
}

- (void)getSettings:(ICScanSettings *)settings overview:(BOOL)overview
{
    [super getSettings:settings overview:overview];
    if (_duplexScanningEnabled && _description->duplexSource) {
        settings->source = _description->duplexSource;
    }
}

@end
