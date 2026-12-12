/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <QuickLookUI/QLPreviewView.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const NSUInteger maxPreviewSize = 16 * 1024 * 1024;
static const NSUInteger maxTextPreviewSize = 1024 * 1024;

static NSData *ReadPreviewData(NSURL *url) {
    if (![url isFileURL])
        return nil;

    const char *path = [url fileSystemRepresentation];
    if (!path)
        return nil;

    int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return nil;

    struct stat status;
    if (fstat(fd, &status) != 0 || !S_ISREG(status.st_mode) || status.st_size > maxPreviewSize) {
        close(fd);
        return nil;
    }

    NSFileHandle *handle = [[[NSFileHandle alloc] initWithFileDescriptor: fd closeOnDealloc: YES] autorelease];
    NSData *data = [handle readDataUpToLength: maxPreviewSize + 1 error: NULL];
    [handle closeFile];
    return [data length] <= maxPreviewSize ? data : nil;
}

@implementation QLPreviewView

- (void) dealloc {
    [_previewItem release];
    [_previewContent release];
    [super dealloc];
}

- (id<QLPreviewItem>) previewItem {
    return _previewItem;
}

- (void) setPreviewItem: (id<QLPreviewItem>) item {
    if (item != _previewItem) {
        [item retain];
        [_previewItem release];
        _previewItem = item;
        [self refreshPreviewItem];
    }
}

- (void) close {
    self.previewItem = nil;
}

- (void) refreshPreviewItem {
    [_previewContent removeFromSuperview];
    [_previewContent release];
    _previewContent = nil;

    NSData *data = ReadPreviewData(_previewItem.previewItemURL);
    if (!data)
        return;

    NSImage *image = [[[NSImage alloc] initWithData: data] autorelease];
    if (image) {
        NSImageView *imageView = [[NSImageView alloc] initWithFrame: self.bounds];
        imageView.image = image;
        imageView.imageScaling = NSImageScaleProportionallyDown;
        _previewContent = imageView;
    } else if ([data length] <= maxTextPreviewSize) {
        NSString *text = [[[NSString alloc] initWithData: data encoding: NSUTF8StringEncoding] autorelease];
        if (!text || ([data length] && memchr([data bytes], 0, [data length])))
            return;

        NSScrollView *scrollView = [[NSScrollView alloc] initWithFrame: self.bounds];
        scrollView.hasVerticalScroller = YES;
        NSTextView *textView = [[[NSTextView alloc] initWithFrame: scrollView.contentView.bounds] autorelease];
        textView.string = text;
        textView.editable = NO;
        textView.selectable = YES;
        textView.verticallyResizable = YES;
        textView.autoresizingMask = NSViewWidthSizable;
        scrollView.documentView = textView;
        _previewContent = scrollView;
    }

    if (_previewContent) {
        _previewContent.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [self addSubview: _previewContent];
    }
}

@end
