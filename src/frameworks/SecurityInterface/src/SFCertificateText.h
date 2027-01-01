/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#import <Foundation/Foundation.h>
#import <Security/Security.h>

NSString *SFIndentation(NSUInteger level);
NSString *SFFormattedDate(NSDate *date);

// One of the two dates in what SecCertificateCopyValues gives, where it is a number of seconds.
NSDate *SFDateInValues(NSDictionary *values, CFStringRef key);

// Everything that is in the certificate, one line for each value.
NSString *SFDetailsOfCertificate(SecCertificateRef certificate);
