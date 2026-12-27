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
#import <Security/Security.h>

/*
 What a successful sign-in has to write so that a developer account is found without arguments: a set of generic-password
 keychain items and the new value of the account-list preference. It is produced by a pure function (no keychain and no
 preferences), so the decision of what to write can be tested on its own.
*/
@interface DAIXcodeWritePlan : NSObject
{
    NSString *_identifier;
    NSArray *_keychainItems;
    NSDictionary *_accountList;
}

- (id)initWithIdentifier:(NSString *)identifier keychainItems:(NSArray *)keychainItems accountList:(NSDictionary *)accountList;

// The opaque identifier that ties the account entry to its keychain credential.
- (NSString *)identifier;

// The generic-password items to add or replace. Each is a dictionary with the string keys "service", "account" and "data".
- (NSArray *)keychainItems;

// The new value of the account-list preference (the DVTDeveloperAccountManagerAppleIDLists dictionary).
- (NSDictionary *)accountList;

@end

/*
 Stores a developer account where the developer tools look for it: three generic-password keychain items and an entry in the
 account-list preference of a preferences suite. The reads this mirrors were observed through the public NSUserDefaults and
 Security item APIs; the token necessarily ends up in the keychain as plain text, as it does for the original.
*/
@interface DAIXcodeAccount : NSObject

// The preferences suite the developer tools read the account list from.
+ (NSString *)defaultSuiteName;

// A fresh opaque identifier for a new account entry (an uppercase UUID string).
+ (NSString *)freshIdentifier;

// Decides what to write for a sign-in, without touching the keychain or the preferences. existingAccountList is the current
// value of the account-list preference, or nil. newIdentifier is used only when the user name is not already in the list; an
// existing entry's identifier is reused so that the credential is updated in place rather than duplicated. Other entries and
// other keys of the account list are preserved.
+ (DAIXcodeWritePlan *)planForUserName:(NSString *)userName
                                 token:(NSString *)token
                         alternateDSID:(NSString *)alternateDSID
                   existingAccountList:(NSDictionary *)existingAccountList
                         newIdentifier:(NSString *)newIdentifier;

// Reads the current account list from the preferences suite, or nil if there is none.
+ (NSDictionary *)accountListInSuite:(NSString *)suite;

// Writes the account list back to the preferences suite. Returns whether it succeeded.
+ (BOOL)writeAccountList:(NSDictionary *)accountList inSuite:(NSString *)suite error:(NSError **)error;

// Adds or replaces each generic-password item in the given keychain (NULL for the default keychain). The keychain argument is
// a seam for the test, which points it at a throwaway keychain instead of the login keychain.
+ (BOOL)writeKeychainItems:(NSArray *)keychainItems keychain:(SecKeychainRef)keychain error:(NSError **)error;

// The whole operation for a sign-in result (its "user_name", "token" and "alternate_dsid"): the keychain items first, so that
// no account entry is left pointing at a missing credential, then the account list. Returns the identifier of the stored
// account, or nil on failure. keychain is NULL for the default keychain.
+ (NSString *)storeResult:(NSDictionary *)result
                  inSuite:(NSString *)suite
                 keychain:(SecKeychainRef)keychain
                    error:(NSError **)error;

@end
