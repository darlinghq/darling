/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#include <AppKit/NSView.h>

@class SCNScene;
@class NSColor;

// A view that holds a scene and its presentation settings. There is no 3D rendering yet: drawing fills the
// view with the background color and nothing else, so the scene is never visible.
@interface SCNView : NSView
{
    SCNScene *_scene;
    NSColor *_backgroundColor;
    id _delegate;
    BOOL _rendersContinuously;
    BOOL _allowsCameraControl;
    BOOL _autoenablesDefaultLighting;
    BOOL _loops;
    BOOL _playing;
    BOOL _jitteringEnabled;
}

@property (nonatomic, retain) SCNScene *scene;
@property (nonatomic, retain) NSColor *backgroundColor;
@property (nonatomic, assign) id delegate;
@property (nonatomic) BOOL rendersContinuously;
@property (nonatomic) BOOL allowsCameraControl;
@property (nonatomic) BOOL autoenablesDefaultLighting;
@property (nonatomic) BOOL loops;
@property (nonatomic, getter=isPlaying) BOOL playing;
@property (nonatomic, getter=isJitteringEnabled) BOOL jitteringEnabled;

- (void)prepareObjects:(NSArray *)objects withCompletionHandler:(void (^)(BOOL success))completionHandler;
- (void)play:(id)sender;
- (void)pause:(id)sender;
- (void)stop:(id)sender;

@end
