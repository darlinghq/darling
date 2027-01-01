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

#import "SFTrustSettings.h"

static BOOL IsSelfSigned(SecCertificateRef certificate)
{
    NSData *issuer = [(NSData *)SecCertificateCopyNormalizedIssuerSequence(certificate) autorelease];
    NSData *subject = [(NSData *)SecCertificateCopyNormalizedSubjectSequence(certificate) autorelease];
    return issuer != nil && [issuer isEqual:subject];
}

// The usage that a policy stands for in the trust settings: the policy, and the host or mail address it checks.
static NSMutableDictionary *UsageOfPolicy(id policy)
{
    NSMutableDictionary *usage = [NSMutableDictionary dictionaryWithObject:policy forKey:(id)kSecTrustSettingsPolicy];
    NSDictionary *properties = [(NSDictionary *)SecPolicyCopyProperties((SecPolicyRef)policy) autorelease];
    id name = [properties objectForKey:(id)kSecPolicyName];
    if ([name isKindOfClass:[NSString class]])
        [usage setObject:name forKey:(id)kSecTrustSettingsPolicyString];
    return usage;
}

static NSString *OIDOfPolicy(id policy)
{
    return policy == nil ? nil : [[(NSDictionary *)SecPolicyCopyProperties((SecPolicyRef)policy) autorelease] objectForKey:(id)kSecPolicyOid];
}

typedef NS_ENUM(NSInteger, SettingScope) {
    SettingScopeOther,
    SettingScopeWider, // the usage and more: every use, or every host
    SettingScopeSame,
};

static SettingScope ScopeOfSetting(NSDictionary *setting, NSDictionary *usage)
{
    for (id key in @[(id)kSecTrustSettingsApplication, (id)kSecTrustSettingsKeyUsage, (id)kSecTrustSettingsAllowedError])
        if ([setting objectForKey:key])
            return SettingScopeOther;
    NSString *settingOID = OIDOfPolicy([setting objectForKey:(id)kSecTrustSettingsPolicy]), *usageOID = OIDOfPolicy([usage objectForKey:(id)kSecTrustSettingsPolicy]);
    NSString *settingName = [setting objectForKey:(id)kSecTrustSettingsPolicyString], *usageName = [usage objectForKey:(id)kSecTrustSettingsPolicyString];
    if ((settingOID != nil && ![settingOID isEqual:usageOID]) || (settingName != nil && ![settingName isEqual:usageName]))
        return SettingScopeOther;
    return settingOID != nil && (settingName != nil || usageName == nil) ? SettingScopeSame : SettingScopeWider;
}

static SFTrustChoice ChoiceOfSetting(NSDictionary *setting)
{
    NSNumber *result = [setting objectForKey:(id)kSecTrustSettingsResult];
    // Without a result, the certificate is a trusted root.
    switch (result ? [result unsignedIntValue] : kSecTrustSettingsResultTrustRoot) {
    case kSecTrustSettingsResultTrustRoot:
    case kSecTrustSettingsResultTrustAsRoot:
        return SFTrustChoiceAlways;
    case kSecTrustSettingsResultDeny:
        return SFTrustChoiceNever;
    default:
        return SFTrustChoiceDefault;
    }
}

static NSArray *UsagesOfPolicies(NSArray *policies)
{
    NSMutableArray *usages = [NSMutableArray array];
    for (id policy in policies)
        [usages addObject:UsageOfPolicy(policy)];
    return usages;
}

// The settings of the user, or nil when there are none. An empty list, which means that the certificate is a trusted root, is
// returned as the setting it stands for.
static NSMutableArray *UserSettings(SecCertificateRef certificate, OSStatus *status)
{
    CFArrayRef settings = NULL;
    *status = SecTrustSettingsCopyTrustSettings(certificate, kSecTrustSettingsDomainUser, &settings);
    if (*status == errSecItemNotFound)
        *status = errSecSuccess;
    if (settings == NULL)
        return nil;
    NSMutableArray *result = [[(NSArray *)settings mutableCopy] autorelease];
    CFRelease(settings);
    if ([result count] == 0)
        [result addObject:@{(id)kSecTrustSettingsResult: @(kSecTrustSettingsResultTrustRoot)}];
    return result;
}

SFTrustChoice SFReadTrustChoice(SecCertificateRef certificate, NSArray *policies)
{
    SFTrustChoice result = SFTrustChoiceDefault;
    OSStatus status;
    NSArray *settings = UserSettings(certificate, &status);
    if (status != errSecSuccess)
        NSLog(@"SecurityInterface: the trust settings cannot be read (%d)", (int)status);
    BOOL first = YES;
    for (NSDictionary *usage in UsagesOfPolicies(policies)) {
        SFTrustChoice choice = SFTrustChoiceDefault;
        for (NSDictionary *setting in settings) {
            SettingScope scope = ScopeOfSetting(setting, usage);
            if (scope == SettingScopeOther || ChoiceOfSetting(setting) == SFTrustChoiceDefault)
                continue;
            choice = scope == SettingScopeSame ? ChoiceOfSetting(setting) : SFTrustChoiceMixed;
            break; // an evaluation uses the first one that decides
        }
        result = first || result == choice ? choice : SFTrustChoiceMixed;
        first = NO;
    }
    return result;
}

OSStatus SFSaveTrustChoice(SecCertificateRef certificate, NSArray *policies, SFTrustChoice choice)
{
    if (choice == SFTrustChoiceMixed)
        return errSecParam;
    OSStatus status;
    NSMutableArray *settings = UserSettings(certificate, &status);
    if (status != errSecSuccess)
        return status;
    if (settings == nil)
        settings = [NSMutableArray array];
    BOOL hadSettings = [settings count] > 0;

    for (NSDictionary *usage in UsagesOfPolicies(policies)) {
        for (NSInteger i = [settings count] - 1; i >= 0; i--)
            if (ScopeOfSetting([settings objectAtIndex:i], usage) == SettingScopeSame)
                [settings removeObjectAtIndex:i];
        if (choice == SFTrustChoiceDefault)
            continue;
        NSMutableDictionary *setting = [[usage mutableCopy] autorelease];
        SecTrustSettingsResult result = choice == SFTrustChoiceNever ? kSecTrustSettingsResultDeny
            : IsSelfSigned(certificate) ? kSecTrustSettingsResultTrustRoot : kSecTrustSettingsResultTrustAsRoot;
        [setting setObject:@(result) forKey:(id)kSecTrustSettingsResult];
        [settings insertObject:setting atIndex:0];
    }

    // An empty list would mean "always trust".
    if ([settings count] > 0)
        status = SecTrustSettingsSetTrustSettings(certificate, kSecTrustSettingsDomainUser, (CFArrayRef)settings);
    else if (hadSettings)
        status = SecTrustSettingsRemoveTrustSettings(certificate, kSecTrustSettingsDomainUser);
    return status;
}
