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

@class PKInstallRequest;

// Carries out an install request. On macOS the work is done by the install daemon; on Darling the client runs
// Darling's installer engine in the process, with the rights the process has inside the prefix.
@interface PKInstallClient : NSObject {
    PKInstallRequest *_request;
    __unsafe_unretained id _delegate;
    NSUInteger _options;
}

- (instancetype)initWithRequest:(PKInstallRequest *)request delegate:(id)delegate options:(NSUInteger)options error:(NSError **)error;

@property (nonatomic, readonly, strong) PKInstallRequest *request;
@property (nonatomic, readonly, assign) id delegate;

@end

// What the install client tells its delegate. The delegate may implement any of these; the state values of the
// progress callback are not established (the delegate of the stock first-launch installer ignores them).
@protocol PKInstallClientDelegate <NSObject>
@optional
- (void)installClientDidBegin:(PKInstallClient *)client;
- (void)installClient:(PKInstallClient *)client currentState:(NSInteger)state package:(id)package progress:(double)progress timeRemaining:(double)timeRemaining;
- (void)installClientDidFinish:(PKInstallClient *)client;
- (void)installClient:(PKInstallClient *)client didFailWithError:(NSError *)error;
@end
