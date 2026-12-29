#import <Foundation/Foundation.h>
#import <NetworkExtension/NetworkExtension.h>
#include <stdio.h>
#include <stdlib.h>

static int failures = 0;

static void expect(BOOL cond, const char *msg)
{
	if (!cond) {
		fprintf(stderr, "FAIL: %s\n", msg);
		failures++;
	}
}

static void pumpMainRunLoopUntil(BOOL (^done)(void))
{
	NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5.0];
	while (!done() && [deadline timeIntervalSinceNow] > 0) {
		[[NSRunLoop mainRunLoop] runMode:NSDefaultRunLoopMode
		                      beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];
	}
}

int main(void)
{
	@autoreleasepool {
		expect([NEVPNErrorDomain isEqualToString:@"NEVPNErrorDomain"], "NEVPNErrorDomain");
		expect([NEVPNStatusDidChangeNotification isEqualToString:@"com.apple.networkextension.statuschanged"],
		       "NEVPNStatusDidChangeNotification");
		expect([NEVPNConfigurationChangeNotification isEqualToString:@"com.apple.networkextension.app-configuration-changed"],
		       "NEVPNConfigurationChangeNotification");

		NEVPNProtocolIKEv2 *ike = [[[NEVPNProtocolIKEv2 alloc] init] autorelease];
		expect(ike.deadPeerDetectionRate == NEVPNIKEv2DeadPeerDetectionRateMedium, "default DPD");
		expect(ike.certificateType == NEVPNIKEv2CertificateTypeRSA, "default cert type");
		expect(ike.IKESecurityAssociationParameters.encryptionAlgorithm == NEVPNIKEv2EncryptionAlgorithmAES256, "default IKE enc");
		expect(ike.IKESecurityAssociationParameters.integrityAlgorithm == NEVPNIKEv2IntegrityAlgorithmSHA256, "default IKE int");
		expect(ike.IKESecurityAssociationParameters.diffieHellmanGroup == NEVPNIKEv2DiffieHellmanGroup14, "default IKE DH");
		expect(ike.IKESecurityAssociationParameters.lifetimeMinutes == 60, "default IKE lifetime");
		expect(ike.childSecurityAssociationParameters.lifetimeMinutes == 30, "default child lifetime");

		ike.serverAddress = @"vpn.example.test";
		ike.serverCertificateCommonName = @"vpn.example.test";
		ike.remoteIdentifier = @"vpn.example.test";
		ike.enablePFS = YES;
		ike.authenticationMethod = NEVPNIKEAuthenticationMethodCertificate;
		ike.certificateType = NEVPNIKEv2CertificateTypeECDSA256;
		ike.useExtendedAuthentication = YES;
		ike.username = @"tester";
		ike.deadPeerDetectionRate = NEVPNIKEv2DeadPeerDetectionRateLow;
		ike.IKESecurityAssociationParameters.diffieHellmanGroup = NEVPNIKEv2DiffieHellmanGroup20;
		ike.childSecurityAssociationParameters.encryptionAlgorithm = NEVPNIKEv2EncryptionAlgorithmAES256GCM;

		NEProxySettings *proxy = [[[NEProxySettings alloc] init] autorelease];
		proxy.autoProxyConfigurationEnabled = YES;
		proxy.proxyAutoConfigurationURL = [NSURL URLWithString:@"https://proxy.example.test/pac"];
		proxy.HTTPEnabled = YES;
		proxy.HTTPServer = [[[NEProxyServer alloc] initWithAddress:@"127.0.0.1" port:8080] autorelease];
		ike.proxySettings = proxy;

		NEVPNProtocolIKEv2 *ikeCopy = [[ike copy] autorelease];
		expect([ikeCopy.serverAddress isEqualToString:@"vpn.example.test"], "copy serverAddress");
		expect(ikeCopy.IKESecurityAssociationParameters.diffieHellmanGroup == NEVPNIKEv2DiffieHellmanGroup20, "copy IKE DH");
		expect(ikeCopy.childSecurityAssociationParameters.encryptionAlgorithm == NEVPNIKEv2EncryptionAlgorithmAES256GCM, "copy child enc");
		expect(ikeCopy.proxySettings.HTTPServer.port == 8080, "copy proxy HTTPServer port");
		expect(ikeCopy.IKESecurityAssociationParameters != ike.IKESecurityAssociationParameters, "deep copy IKE SA");

		NEOnDemandRuleConnect *rule = [[[NEOnDemandRuleConnect alloc] init] autorelease];
		expect(rule.action == NEOnDemandRuleActionConnect, "connect rule action");
		expect(rule.interfaceTypeMatch == NEOnDemandRuleInterfaceTypeAny, "default interfaceTypeMatch");
		rule.probeURL = [NSURL URLWithString:@"https://vpn.example.test/status"];
		NEOnDemandRuleConnect *ruleCopy = [[rule copy] autorelease];
		expect(ruleCopy.action == NEOnDemandRuleActionConnect, "copied rule action");
		expect([[ruleCopy.probeURL absoluteString] isEqualToString:@"https://vpn.example.test/status"], "copied probeURL");
		expect([[[[NEOnDemandRuleDisconnect alloc] init] autorelease] action] == NEOnDemandRuleActionDisconnect, "disconnect rule action");
		expect([[[[NEOnDemandRuleIgnore alloc] init] autorelease] action] == NEOnDemandRuleActionIgnore, "ignore rule action");
		NEOnDemandRuleEvaluateConnection *evalRule = [[[NEOnDemandRuleEvaluateConnection alloc] init] autorelease];
		expect(evalRule.action == NEOnDemandRuleActionEvaluateConnection, "eval rule action");
		evalRule.connectionRules = @[ @"example.test" ];

		// NSSecureCoding round-trip for protocol, proxy settings, and evaluate rule.
		NSError *archErr = nil;
		NSData *ikeData = [NSKeyedArchiver archivedDataWithRootObject:ike requiringSecureCoding:YES error:&archErr];
		expect(ikeData != nil && archErr == nil, "archive IKEv2 protocol");
		archErr = nil;
		NEVPNProtocolIKEv2 *ikeDecoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[NEVPNProtocolIKEv2 class] fromData:ikeData error:&archErr];
		expect(ikeDecoded != nil && archErr == nil, "unarchive IKEv2 protocol");
		expect([ikeDecoded.serverAddress isEqualToString:@"vpn.example.test"], "decoded serverAddress");
		expect(ikeDecoded.IKESecurityAssociationParameters.diffieHellmanGroup == NEVPNIKEv2DiffieHellmanGroup20, "decoded IKE DH");
		expect(ikeDecoded.proxySettings.HTTPServer.port == 8080, "decoded proxy port");

		archErr = nil;
		NSData *evalData = [NSKeyedArchiver archivedDataWithRootObject:evalRule requiringSecureCoding:YES error:&archErr];
		expect(evalData != nil && archErr == nil, "archive eval rule");
		archErr = nil;
		NEOnDemandRuleEvaluateConnection *evalDecoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[NEOnDemandRuleEvaluateConnection class] fromData:evalData error:&archErr];
		expect(evalDecoded != nil && archErr == nil && evalDecoded.action == NEOnDemandRuleActionEvaluateConnection, "decoded eval rule action");
		expect(evalDecoded.connectionRules.count == 1 && [evalDecoded.connectionRules[0] isEqualToString:@"example.test"], "decoded connectionRules");

		NEVPNManager *mgr = [NEVPNManager sharedManager];
		expect(mgr != nil && mgr == [NEVPNManager sharedManager], "sharedManager singleton");
		expect(mgr.isEnabled, "default enabled YES");
		expect(!mgr.isOnDemandEnabled, "default onDemandEnabled NO");
		expect(mgr.connection != nil && mgr.connection.status == NEVPNStatusInvalid, "initial status Invalid");

		__block BOOL saveNoProtoDone = NO;
		__block BOOL saveNoProtoInvalid = NO;
		[mgr saveToPreferencesWithCompletionHandler:^(NSError *err) {
			saveNoProtoInvalid = (err != nil &&
			                      [err.domain isEqualToString:NEVPNErrorDomain] &&
			                      err.code == NEVPNErrorConfigurationInvalid);
			saveNoProtoDone = YES;
		}];
		pumpMainRunLoopUntil(^BOOL { return saveNoProtoDone; });
		expect(saveNoProtoDone && saveNoProtoInvalid,
		       "save without protocol fails with ConfigurationInvalid");

		__block int statusNotifs = 0;
		__block int configNotifs = 0;
		id obs = [[NSNotificationCenter defaultCenter]
		    addObserverForName:NEVPNStatusDidChangeNotification
		                object:mgr.connection
		                 queue:nil
		            usingBlock:^(NSNotification *n) { (void)n; statusNotifs++; }];
		id cfgObs = [[NSNotificationCenter defaultCenter]
		    addObserverForName:NEVPNConfigurationChangeNotification
		                object:mgr
		                 queue:nil
		            usingBlock:^(NSNotification *n) { (void)n; configNotifs++; }];

		mgr.localizedDescription = @"Test VPN";
		mgr.protocol = ike;
		expect(mgr.protocolConfiguration == ike && mgr.protocol == ike, "protocol alias matches protocolConfiguration");
		mgr.onDemandEnabled = YES;
		mgr.onDemandRules = @[ rule ];

		// Unsaved configuration still fails startVPNTunnel with ConfigurationInvalid.
		NSError *unsavedErr = nil;
		expect(![mgr.connection startVPNTunnelAndReturnError:&unsavedErr], "unsaved startVPNTunnel returns NO");
		expect([unsavedErr.domain isEqualToString:NEVPNErrorDomain] && unsavedErr.code == NEVPNErrorConfigurationInvalid,
		       "unsaved startVPNTunnel error code ConfigurationInvalid");
		expect(![mgr.connection startVPNTunnelAndReturnError:NULL], "startVPNTunnel NULL error safe");

		__block BOOL saveDone = NO;
		__block BOOL saveOk = NO;
		[mgr saveToPreferencesWithCompletionHandler:^(NSError *err) {
			saveOk = (err == nil);
			saveDone = YES;
		}];
		pumpMainRunLoopUntil(^BOOL { return saveDone; });
		expect(saveDone && saveOk, "save succeeds");
		expect(mgr.connection.status == NEVPNStatusDisconnected, "status becomes Disconnected after save");
		expect(statusNotifs == 1, "status change notification posted");
		expect(configNotifs == 1, "config change notification posted on save");

		// Nil completion handler is safe.
		[mgr saveToPreferencesWithCompletionHandler:nil];
		pumpMainRunLoopUntil(^BOOL { return configNotifs >= 2; });
		expect(configNotifs == 2, "nil completion handler still saves and notifies");

		mgr.localizedDescription = @"Unsaved";
		__block BOOL loadDone = NO;
		__block BOOL loadOk = NO;
		[mgr loadFromPreferencesWithCompletionHandler:^(NSError *err) {
			loadOk = (err == nil);
			loadDone = YES;
		}];
		pumpMainRunLoopUntil(^BOOL { return loadDone; });
		expect(loadDone && loadOk, "load succeeds");
		expect([mgr.localizedDescription isEqualToString:@"Test VPN"], "load restores localizedDescription");
		expect(mgr.isOnDemandEnabled && mgr.onDemandRules.count == 1, "load restores onDemandRules");

		NSError *startErr = nil;
		expect(![mgr.connection startVPNTunnelAndReturnError:&startErr], "startVPNTunnel returns NO");
		expect([startErr.domain isEqualToString:NEVPNErrorDomain] && startErr.code == NEVPNErrorConnectionFailed,
		       "startVPNTunnel error code ConnectionFailed");
		mgr.enabled = NO;
		startErr = nil;
		expect(![mgr.connection startVPNTunnelAndReturnError:&startErr], "disabled startVPNTunnel returns NO");
		expect([startErr.domain isEqualToString:NEVPNErrorDomain] && startErr.code == NEVPNErrorConfigurationDisabled,
		       "disabled startVPNTunnel error code ConfigurationDisabled");
		[mgr.connection stopVPNTunnel];

		__block BOOL remDone = NO;
		[mgr removeFromPreferencesWithCompletionHandler:^(NSError *err) {
			(void)err;
			remDone = YES;
		}];
		pumpMainRunLoopUntil(^BOOL { return remDone; });
		expect(remDone && mgr.protocolConfiguration == nil && mgr.connection.status == NEVPNStatusInvalid,
		       "remove resets configuration and status");
		expect(statusNotifs == 2, "status change notification posted on remove");
		expect(configNotifs == 3, "config change notification posted on remove");
		[[NSNotificationCenter defaultCenter] removeObserver:obs];
		[[NSNotificationCenter defaultCenter] removeObserver:cfgObs];
	}
	if (failures > 0) {
		fprintf(stderr, "FAILED (%d)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
