/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <UIKit/UIKit.h>
#import <AudioToolbox/AudioToolbox.h>

// GUESS: these classes only let an application link and create them. The Bluetooth MIDI controllers list no
// devices and the Inter-App Audio views draw nothing.
__attribute__((visibility("default")))
@interface CABTMIDICentralViewController : UITableViewController
@end

@implementation CABTMIDICentralViewController
@end

__attribute__((visibility("default")))
@interface CABTMIDILocalPeripheralViewController : UIViewController
@end

@implementation CABTMIDILocalPeripheralViewController
@end

__attribute__((visibility("default")))
@interface CAInterAppAudioTransportView : UIView {
    BOOL _enabled;
    BOOL _playing;
    BOOL _recording;
    BOOL _connected;
    UIColor *_labelColor;
    UIFont *_currentTimeLabelFont;
    UIColor *_rewindButtonColor;
    UIColor *_playButtonColor;
    UIColor *_pauseButtonColor;
    UIColor *_recordButtonColor;
}
@property (getter=isEnabled) BOOL enabled;
@property (readonly, getter=isPlaying) BOOL playing;
@property (readonly, getter=isRecording) BOOL recording;
@property (readonly, getter=isConnected) BOOL connected;
@property (nonatomic, strong) UIColor *labelColor;
@property (nonatomic, strong) UIFont *currentTimeLabelFont;
@property (nonatomic, strong) UIColor *rewindButtonColor;
@property (nonatomic, strong) UIColor *playButtonColor;
@property (nonatomic, strong) UIColor *pauseButtonColor;
@property (nonatomic, strong) UIColor *recordButtonColor;
- (void)setOutputAudioUnit:(AudioUnit)au;
@end

@implementation CAInterAppAudioTransportView
@synthesize enabled = _enabled, playing = _playing, recording = _recording, connected = _connected;
@synthesize labelColor = _labelColor, currentTimeLabelFont = _currentTimeLabelFont;
@synthesize rewindButtonColor = _rewindButtonColor, playButtonColor = _playButtonColor;
@synthesize pauseButtonColor = _pauseButtonColor, recordButtonColor = _recordButtonColor;
- (void)setOutputAudioUnit:(AudioUnit)au { (void)au; }
@end

__attribute__((visibility("default")))
@interface CAInterAppAudioSwitcherView : UIView {
    BOOL _showingAppNames;
}
@property (getter=isShowingAppNames) BOOL showingAppNames;
- (void)setOutputAudioUnit:(AudioUnit)au;
- (CGFloat)contentWidth;
@end

@implementation CAInterAppAudioSwitcherView
@synthesize showingAppNames = _showingAppNames;
- (void)setOutputAudioUnit:(AudioUnit)au { (void)au; }
- (CGFloat)contentWidth { return 0.0; }
@end
