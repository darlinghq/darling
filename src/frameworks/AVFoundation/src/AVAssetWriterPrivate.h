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

#import <AVFoundation/AVAssetWriter.h>
#import <AVFoundation/AVAssetWriterInput.h>
#import <CoreVideo/CoreVideo.h>
#import "AVAssetWriterMux.h"

// Private to AVFoundation: what AVAssetWriter and its inputs exchange.

// AVError codes the writer reports in AVFoundationErrorDomain.
enum {
	AVAWErrorUnknown = -11800,
	AVAWErrorFileAlreadyExists = -11823,
	AVAWErrorEncoderNotFound = -11833,
	AVAWErrorOperationNotSupported = -11838,
	AVAWErrorInvalidSourceMedia = -11850,
};

NSError *AVAWMakeError(NSInteger code, NSString *description);

// One compressed sample, in the time scale of its source.
@interface AVAWPacket : NSObject {
	NSData *data;
	CMTime pts, dts, duration;
	BOOL keyFrame;
}
@property (nonatomic, retain) NSData *data;
@property (nonatomic) CMTime pts, dts, duration;
@property (nonatomic) BOOL keyFrame;
@end

// What the mux needs to declare the track, known once the first compressed sample exists.
@interface AVAWTrackFormat : NSObject {
	AVAWMuxCodec codec;
	BOOL audio;
	int width, height;
	int sampleRate, channels;
	CMTimeScale timeScale;
	NSData *extradata;
}
@property (nonatomic) AVAWMuxCodec codec;
@property (nonatomic) BOOL audio;
@property (nonatomic) int width, height; // video
@property (nonatomic) int sampleRate, channels; // audio
@property (nonatomic) CMTimeScale timeScale;
@property (nonatomic, retain) NSData *extradata;
@end

@interface AVAssetWriter (Private)
// Called by an input, on any thread, for each compressed sample in decode order.
- (void)_input:(AVAssetWriterInput *)input didProduce:(AVAWPacket *)packet format:(AVAWTrackFormat *)format;
- (void)_failWithError:(NSError *)error;
// An input was marked finished; the header can no longer wait for it when it has produced nothing.
- (void)_inputDidFinish:(AVAssetWriterInput *)input;
@end

@interface AVAssetWriterInput (Private)
- (void)_setWriter:(AVAssetWriter *)writer; // not retained
- (BOOL)_hasFormat;
- (BOOL)_isFinished;
- (int)_stream;
- (void)_setStream:(int)stream;
- (AVAWTrackFormat *)_format;
// The size the encoder is configured for, from the output settings.
- (int)_outputWidth;
- (int)_outputHeight;
- (BOOL)_appendPixelBuffer:(CVPixelBufferRef)pixelBuffer presentationTime:(CMTime)pts duration:(CMTime)duration;
// Blocks until every frame handed to the encoder has produced its packet, then releases the encoder.
- (void)_drainEncoder;
// Stops the encoder and the media data requests without waiting (the writer failed or was cancelled).
- (void)_shutDown;
@end
