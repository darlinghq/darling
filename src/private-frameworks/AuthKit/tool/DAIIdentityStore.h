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

#import <Foundation/Foundation.h>

/*
 The file with the machine identity, +[DarlingAnisetteClient identityPath]. The file has mode 0600 and its directory 0700.
 An identity cannot be made again, and Apple does not accept every new one, so nothing here deletes one.
*/
@interface DAIIdentityStore : NSObject

// Whether there is a file, readable and valid or not.
+ (BOOL)hasIdentity;

// The contents, which are not checked, or nil and an error.
+ (NSDictionary *)identityWithError:(NSError **)error;

// Writes a complete new file and then puts it in place, so that there is never a part of one. If there is an identity
// already, it is an error of the kind DAIErrorIdentityExists, or, with replacing, the old file is kept as a backup.
// The path of the backup is stored in *backupPath, or nil if there was no old file.
+ (BOOL)saveIdentity:(NSDictionary *)identity
           replacing:(BOOL)replacing
          backupPath:(NSString **)backupPath
               error:(NSError **)error;

@end
