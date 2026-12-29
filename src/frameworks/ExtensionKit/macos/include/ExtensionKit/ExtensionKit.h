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

#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

@class EXHostViewController, _EXHostViewController;

@protocol EXHostViewControllerDelegate <NSObject>
@optional
- (void)hostViewControllerDidActivate:(EXHostViewController *)viewController;
- (void)hostViewControllerWillDeactivate:(EXHostViewController *)viewController error:(nullable NSError *)error;
@end

// Shows the view of an app extension on macOS. Darling runs no app extensions, so only placeholderView is shown.
@interface EXHostViewController : NSViewController {
    __weak id<EXHostViewControllerDelegate> _delegate;
    NSView *_placeholderView;
}
@property (nonatomic, weak, nullable) id<EXHostViewControllerDelegate> delegate;
@property (nonatomic, strong, nullable) NSView *placeholderView;
- (nullable NSXPCConnection *)makeXPCConnectionWithError:(NSError * _Nullable * _Nullable)error;
@end

// GUESS: private ObjC counterpart of EXHostViewController imported by macOS apps (Freeform);
// superclass and placeholder/XPC shape mirror public EXHostViewController.
@interface _EXHostViewController : NSViewController {
    __weak id _delegate;
    NSView *_placeholderView;
}
@property (nonatomic, weak, nullable) id delegate;
@property (nonatomic, strong, nullable) NSView *placeholderView;
- (nullable NSXPCConnection *)makeXPCConnectionWithError:(NSError * _Nullable * _Nullable)error;
@end

NS_ASSUME_NONNULL_END
