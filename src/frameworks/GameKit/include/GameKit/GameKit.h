/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _GameKit_H_
#define _GameKit_H_

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

// Stub of GameKit. Darling has no Game Center service: the local player is
// never authenticated and every request fails with GKErrorNotSupported, as on
// macOS when Game Center is unavailable.
//
// Scoped to the Game Center classes applications commonly bind against, not to
// Apple's full API -- every entry point here fails, so an
// unreferenced declaration adds no behaviour and only implies support that does
// not exist. The delegate and listener protocols are declared only so that the
// classes applications write to adopt them can compile; nothing is delivered.

extern NSString *const GKErrorDomain;

// Only the code this stub ever returns. Callers compare against their own SDK's
// constants, so the numeric value is the part that matters.
typedef NS_ENUM(NSInteger, GKErrorCode) {
	GKErrorNotSupported = 16,
};

// Applications read these to follow a match and set the outcome of a participant, so the full set of
// the public values is kept. No match ever exists in this stub.
typedef NS_ENUM(NSInteger, GKTurnBasedMatchStatus) {
	GKTurnBasedMatchStatusUnknown = 0,
	GKTurnBasedMatchStatusOpen = 1,
	GKTurnBasedMatchStatusEnded = 2,
	GKTurnBasedMatchStatusMatching = 3,
};

typedef NS_ENUM(NSInteger, GKTurnBasedMatchOutcome) {
	GKTurnBasedMatchOutcomeNone = 0,
	GKTurnBasedMatchOutcomeQuit = 1,
	GKTurnBasedMatchOutcomeWon = 2,
	GKTurnBasedMatchOutcomeLost = 3,
	GKTurnBasedMatchOutcomeTied = 4,
	GKTurnBasedMatchOutcomeTimeExpired = 5,
	GKTurnBasedMatchOutcomeFirst = 6,
	GKTurnBasedMatchOutcomeSecond = 7,
	GKTurnBasedMatchOutcomeThird = 8,
	GKTurnBasedMatchOutcomeFourth = 9,
	GKTurnBasedMatchOutcomeCustomRange = 0x00FF0000,
};

// Received from callers via -setViewState:, so the case names are the vocabulary
// a caller writes against and the full set is kept.
typedef NS_ENUM(NSInteger, GKGameCenterViewControllerState) {
	GKGameCenterViewControllerStateDefault = -1,
	GKGameCenterViewControllerStateLeaderboards = 0,
	GKGameCenterViewControllerStateAchievements = 1,
	GKGameCenterViewControllerStateChallenges = 2,
	GKGameCenterViewControllerStateLocalPlayerProfile = 3,
	GKGameCenterViewControllerStateDashboard = 4,
};

@class GKTurnBasedParticipant;
@class GKTurnBasedMatch;
@class GKTurnBasedMatchmakerViewController;
@class GKGameCenterViewController;
@class GKAchievementViewController;

// The delegate and listener protocols are adopted by application classes. Nothing is ever delivered through
// them (there is no Game Center service), but the classes have to be able to declare their conformance.
@protocol GKGameCenterControllerDelegate <NSObject>
- (void)gameCenterViewControllerDidFinish:(GKGameCenterViewController *)gameCenterViewController;
@end

@protocol GKAchievementViewControllerDelegate <NSObject>
- (void)achievementViewControllerDidFinish:(GKAchievementViewController *)viewController;
@end

@protocol GKTurnBasedMatchmakerViewControllerDelegate <NSObject>
- (void)turnBasedMatchmakerViewControllerWasCancelled:(GKTurnBasedMatchmakerViewController *)viewController;
- (void)turnBasedMatchmakerViewController:(GKTurnBasedMatchmakerViewController *)viewController didFailWithError:(NSError *)error;
@optional
- (void)turnBasedMatchmakerViewController:(GKTurnBasedMatchmakerViewController *)viewController didFindMatch:(GKTurnBasedMatch *)match;
- (void)turnBasedMatchmakerViewController:(GKTurnBasedMatchmakerViewController *)viewController playerQuitForMatch:(GKTurnBasedMatch *)match;
@end

@class GKPlayer;

@protocol GKInviteEventListener <NSObject>
@optional
- (void)player:(GKPlayer *)player didRequestMatchWithPlayers:(NSArray<NSString *> *)playerIDsToInvite;
@end

@protocol GKTurnBasedEventListener <NSObject>
@optional
- (void)player:(GKPlayer *)player receivedTurnEventForMatch:(GKTurnBasedMatch *)match didBecomeActive:(BOOL)didBecomeActive;
- (void)player:(GKPlayer *)player matchEnded:(GKTurnBasedMatch *)match;
@end

@protocol GKLocalPlayerListener <GKInviteEventListener, GKTurnBasedEventListener>
@end

@interface GKPlayer : NSObject {
@package
	NSString *_playerID;
	NSString *_displayName;
	NSString *_alias;
}
@property (readonly, retain) NSString *playerID;
@property (readonly, retain) NSString *displayName;
@property (readonly, retain) NSString *alias;
+ (void)loadPlayersForIdentifiers:(NSArray<NSString *> *)identifiers withCompletionHandler:(void (^)(NSArray<GKPlayer *> *players, NSError *error))completionHandler;
@end

@interface GKLocalPlayer : GKPlayer {
@package
	BOOL _authenticated;
	void (^_authenticateHandler)(NSViewController *viewController, NSError *error);
}
@property (readonly, getter=isAuthenticated) BOOL authenticated;
@property (copy) void (^authenticateHandler)(NSViewController *viewController, NSError *error);
+ (GKLocalPlayer *)localPlayer;
// Deprecated by authenticateHandler (macOS 10.10).
- (void)authenticateWithCompletionHandler:(void (^)(NSError *error))completionHandler;
// Listeners are accepted and dropped: nothing in this stub ever delivers an event.
- (void)registerListener:(id<GKLocalPlayerListener>)listener;
@end

@interface GKAchievement : NSObject {
@package
	NSString *_identifier;
	double _percentComplete;
	BOOL _showsCompletionBanner;
	GKPlayer *_player;
}
@property (readonly, copy) NSString *identifier;
@property (assign) double percentComplete;
@property (assign) BOOL showsCompletionBanner;
// Always nil, but omitting it would raise doesNotRecognizeSelector:.
@property (readonly, retain) GKPlayer *player;
- (instancetype)initWithIdentifier:(NSString *)identifier;
+ (void)loadAchievementsWithCompletionHandler:(void (^)(NSArray<GKAchievement *> *achievements, NSError *error))completionHandler;
+ (void)reportAchievements:(NSArray<GKAchievement *> *)achievements withCompletionHandler:(void (^)(NSError *error))completionHandler;
@end

@interface GKMatchRequest : NSObject {
@package
	NSUInteger _minPlayers;
	NSUInteger _maxPlayers;
	NSUInteger _playerGroup;
	uint32_t _playerAttributes;
	NSArray<GKPlayer *> *_recipients;
}
@property (assign) NSUInteger minPlayers;
@property (assign) NSUInteger maxPlayers;
@property (assign) NSUInteger playerGroup;
@property (assign) uint32_t playerAttributes;
@property (retain) NSArray<GKPlayer *> *recipients;
@end

@interface GKTurnBasedMatch : NSObject {
@package
	NSString *_matchID;
	NSArray<GKTurnBasedParticipant *> *_participants;
	GKTurnBasedMatchStatus _status;
	GKTurnBasedParticipant *_currentParticipant;
	NSData *_matchData;
}
@property (readonly, retain) NSString *matchID;
@property (readonly, retain) NSArray<GKTurnBasedParticipant *> *participants;
@property (readonly) GKTurnBasedMatchStatus status;
@property (readonly, retain) GKTurnBasedParticipant *currentParticipant;
@property (readonly, retain) NSData *matchData;
+ (void)loadMatchesWithCompletionHandler:(void (^)(NSArray<GKTurnBasedMatch *> *matches, NSError *error))completionHandler;
- (void)loadMatchDataWithCompletionHandler:(void (^)(NSData *matchData, NSError *error))completionHandler;
- (void)endTurnWithNextParticipants:(NSArray<GKTurnBasedParticipant *> *)nextParticipants turnTimeout:(NSTimeInterval)timeout matchData:(NSData *)matchData completionHandler:(void (^)(NSError *error))completionHandler;
- (void)endMatchInTurnWithMatchData:(NSData *)matchData completionHandler:(void (^)(NSError *error))completionHandler;
- (void)participantQuitOutOfTurnWithOutcome:(GKTurnBasedMatchOutcome)matchOutcome withCompletionHandler:(void (^)(NSError *error))completionHandler;
- (void)participantQuitInTurnWithOutcome:(GKTurnBasedMatchOutcome)matchOutcome nextParticipants:(NSArray<GKTurnBasedParticipant *> *)nextParticipants turnTimeout:(NSTimeInterval)timeout matchData:(NSData *)matchData completionHandler:(void (^)(NSError *error))completionHandler;
@end

@interface GKTurnBasedParticipant : NSObject {
@package
	GKPlayer *_player;
	GKTurnBasedMatchOutcome _matchOutcome;
}
@property (readonly, retain) GKPlayer *player;
@property (assign) GKTurnBasedMatchOutcome matchOutcome;
@end

@interface GKGameCenterViewController : NSViewController {
@package
	id<GKGameCenterControllerDelegate> _gameCenterDelegate;
	GKGameCenterViewControllerState _viewState;
}
@property (assign) id<GKGameCenterControllerDelegate> gameCenterDelegate;
@property (assign) GKGameCenterViewControllerState viewState;
@end

// Deprecated on macOS in favour of GKGameCenterViewController, but applications still declare it.
@interface GKAchievementViewController : NSViewController {
@package
	id _achievementDelegate;
}
@property (assign) id<GKAchievementViewControllerDelegate> achievementDelegate;
@end

@interface GKTurnBasedMatchmakerViewController : NSViewController {
@package
	id<GKTurnBasedMatchmakerViewControllerDelegate> _turnBasedMatchmakerDelegate;
	BOOL _showExistingMatches;
}
@property (assign) id<GKTurnBasedMatchmakerViewControllerDelegate> turnBasedMatchmakerDelegate;
@property (assign) BOOL showExistingMatches;
- (instancetype)initWithMatchRequest:(GKMatchRequest *)request;
@end

// On macOS Game Center panels are hosted by GKDialogController rather than
// presented by the app itself.
@interface GKDialogController : NSObject {
@package
	NSWindow *_parentWindow;
}
+ (GKDialogController *)sharedDialogController;
- (BOOL)presentViewController:(NSViewController *)viewController;
- (void)dismiss:(id)sender;
@end

#endif
