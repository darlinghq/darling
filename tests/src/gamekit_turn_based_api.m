// CFLAGS: -framework Foundation -framework AppKit -framework GameKit
// Copyright (C) 2026 Lubos Dolezel
//
// The turn-based part of the GameKit API an application uses to track and finish a match, and the delegate and
// listener protocols it adopts. Values are those of the public GameKit headers.

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <GameKit/GameKit.h>
#include <stdio.h>

static int failures = 0;
#define check(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

@interface Listener : NSObject <GKLocalPlayerListener, GKTurnBasedMatchmakerViewControllerDelegate,
	GKGameCenterControllerDelegate, GKAchievementViewControllerDelegate>
@end

@implementation Listener
- (void)player:(GKPlayer *)player didRequestMatchWithPlayers:(NSArray *)playerIDsToInvite {}
- (void)player:(GKPlayer *)player receivedTurnEventForMatch:(GKTurnBasedMatch *)match didBecomeActive:(BOOL)didBecomeActive {}
- (void)player:(GKPlayer *)player matchEnded:(GKTurnBasedMatch *)match {}
- (void)turnBasedMatchmakerViewControllerWasCancelled:(GKTurnBasedMatchmakerViewController *)vc {}
- (void)turnBasedMatchmakerViewController:(GKTurnBasedMatchmakerViewController *)vc didFailWithError:(NSError *)error {}
- (void)gameCenterViewControllerDidFinish:(GKGameCenterViewController *)vc {}
- (void)achievementViewControllerDidFinish:(GKAchievementViewController *)vc {}
@end

int main(void)
{
	@autoreleasepool {
		check(GKTurnBasedMatchOutcomeNone == 0);
		check(GKTurnBasedMatchOutcomeQuit == 1);
		check(GKTurnBasedMatchOutcomeWon == 2);
		check(GKTurnBasedMatchOutcomeLost == 3);
		check(GKTurnBasedMatchOutcomeTied == 4);
		check(GKTurnBasedMatchOutcomeTimeExpired == 5);
		check(GKTurnBasedMatchStatusOpen == 1);
		check(GKTurnBasedMatchStatusEnded == 2);
		check(GKTurnBasedMatchStatusMatching == 3);

		// The adopting class conforms to the protocols, and the local player takes it as a listener.
		Listener *listener = [[[Listener alloc] init] autorelease];
		check([listener conformsToProtocol:@protocol(GKLocalPlayerListener)]);
		check([listener conformsToProtocol:@protocol(GKTurnBasedEventListener)]);
		check([listener conformsToProtocol:@protocol(GKTurnBasedMatchmakerViewControllerDelegate)]);
		check([listener conformsToProtocol:@protocol(GKGameCenterControllerDelegate)]);
		check([listener conformsToProtocol:@protocol(GKAchievementViewControllerDelegate)]);
		[[GKLocalPlayer localPlayer] registerListener:listener];

		GKTurnBasedParticipant *participant = [[[GKTurnBasedParticipant alloc] init] autorelease];
		check(participant.player == nil);
		check(participant.matchOutcome == GKTurnBasedMatchOutcomeNone);
		[participant setMatchOutcome:GKTurnBasedMatchOutcomeWon];
		check(participant.matchOutcome == GKTurnBasedMatchOutcomeWon);

		GKAchievementViewController *achievements = [[[GKAchievementViewController alloc] init] autorelease];
		check([achievements isKindOfClass:[NSViewController class]]);
		achievements.achievementDelegate = listener;
		check(achievements.achievementDelegate == listener);

		GKTurnBasedMatchmakerViewController *matchmaker = [[[GKTurnBasedMatchmakerViewController alloc]
			initWithMatchRequest:[[[GKMatchRequest alloc] init] autorelease]] autorelease];
		matchmaker.turnBasedMatchmakerDelegate = listener;
		check(matchmaker.turnBasedMatchmakerDelegate == listener);

		// Quitting a match completes asynchronously with GKErrorNotSupported, like the other requests.
		GKTurnBasedMatch *match = [[[GKTurnBasedMatch alloc] init] autorelease];
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block NSError *quitError = nil;
		[match participantQuitOutOfTurnWithOutcome:GKTurnBasedMatchOutcomeLost withCompletionHandler:^(NSError *error) {
			quitError = [error retain];
			dispatch_semaphore_signal(sem);
		}];
		check(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
		check([quitError code] == GKErrorNotSupported);
		__block NSError *quitInTurnError = nil;
		[match participantQuitInTurnWithOutcome:GKTurnBasedMatchOutcomeLost nextParticipants:@[participant]
			turnTimeout:0 matchData:[NSData data] completionHandler:^(NSError *error) {
			quitInTurnError = [error retain];
			dispatch_semaphore_signal(sem);
		}];
		check(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
		check([quitInTurnError code] == GKErrorNotSupported);
		[match participantQuitOutOfTurnWithOutcome:GKTurnBasedMatchOutcomeLost withCompletionHandler:nil];
	}
	return failures ? 1 : 0;
}
