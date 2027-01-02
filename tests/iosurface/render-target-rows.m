/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Rendering into an IOSurface texture works for any height, also when the surface's rows end where its allocation
// does: a GPU that works on blocks of rows must not run past the memory it was given. Built for Darling and run in
// the guest with -framework Foundation -framework Metal -framework IOSurface; prints PASS or FAIL.

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <IOSurface/IOSurfacePriv.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <unistd.h>

static const char* source =
	"#include <metal_stdlib>\n"
	"using namespace metal;\n"
	"vertex float4 vs(uint i [[vertex_id]]) {\n"
	"	float2 corner = float2((i << 1) & 2, i & 2);\n"
	"	return float4(corner * float2(2, -2) + float2(-1, 1), 0, 1);\n"
	"}\n"
	"fragment float4 fs() { return float4(0.5, 0.25, 0, 0.5); }\n";

static int failures;

// Blends a full-screen triangle into a new surface and checks the last pixel of its last row.
static void render(id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLRenderPipelineState> pipeline,
	size_t width, size_t height, size_t bytesPerRow)
{
	IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef) @{
		(id) kIOSurfaceWidth: @(width), (id) kIOSurfaceHeight: @(height), (id) kIOSurfaceBytesPerElement: @4,
		(id) kIOSurfaceBytesPerRow: @(bytesPerRow), (id) kIOSurfacePixelFormat: @((unsigned) 'BGRA') });
	MTLTextureDescriptor* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat: MTLPixelFormatBGRA8Unorm
		width: width height: height mipmapped: NO];
	descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	id<MTLTexture> texture = [device newTextureWithDescriptor: descriptor iosurface: surface plane: 0];

	// Whether a draw past the memory faults depends on what is mapped after it, so also check that the DMA-BUF the
	// GPU gets, if there is one, holds whole blocks of four rows.
	_IOSurfaceDMABuf buffer = { .version = _IOSURFACE_DMABUF_VERSION };
	if (_IOSurfaceGetDMABuf(surface, 0, &buffer)) {
		off_t size = lseek(buffer.fd, 0, SEEK_END);
		off_t needed = (off_t) (buffer.offset + bytesPerRow * ((height + 3) / 4 * 4));
		printf("%s: %zux%zu DMA-BUF of %lld bytes for %lld\n", size >= needed ? "ok" : "FAIL", width, height,
			(long long) size, (long long) needed);
		if (size < needed)
			failures++;
	}

	MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = texture;
	pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	id<MTLCommandBuffer> commandBuffer = [queue commandBuffer];
	id<MTLRenderCommandEncoder> encoder = [commandBuffer renderCommandEncoderWithDescriptor: pass];
	[encoder setRenderPipelineState: pipeline];
	[encoder drawPrimitives: MTLPrimitiveTypeTriangle vertexStart: 0 vertexCount: 3];
	[encoder endEncoding];
	[commandBuffer commit];
	[commandBuffer waitUntilCompleted];

	IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL);
	const uint8_t* pixel = (const uint8_t*) IOSurfaceGetBaseAddress(surface) + (height - 1) * bytesPerRow + (width - 1) * 4;
	BOOL ok = commandBuffer.status == MTLCommandBufferStatusCompleted && pixel[1] != 0 && pixel[2] != 0;
	printf("%s: %zux%zu\n", ok ? "ok" : "FAIL", width, height);
	if (!ok)
		failures++;
	IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
	[texture release];
	CFRelease(surface);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		NSError* error = nil;
		id<MTLLibrary> library = [device newLibraryWithSource: @(source) options: nil error: &error];
		MTLRenderPipelineDescriptor* descriptor = [[MTLRenderPipelineDescriptor alloc] init];
		descriptor.vertexFunction = [library newFunctionWithName: @"vs"];
		descriptor.fragmentFunction = [library newFunctionWithName: @"fs"];
		MTLRenderPipelineColorAttachmentDescriptor* color = descriptor.colorAttachments[0];
		color.pixelFormat = MTLPixelFormatBGRA8Unorm;
		color.blendingEnabled = YES;
		color.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		color.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		id<MTLRenderPipelineState> pipeline = library ? [device newRenderPipelineStateWithDescriptor: descriptor
			error: &error] : nil;
		if (!pipeline) {
			printf("FAIL: no pipeline: %s\n", error.localizedDescription.UTF8String);
			return 1;
		}
		id<MTLCommandQueue> queue = [device newCommandQueue];

		// the heights leave one to three rows of the last block of four outside the surface
		render(device, queue, pipeline, 844, 1835, 3392);
		render(device, queue, pipeline, 1206, 1361, 4864);
		render(device, queue, pipeline, 1024, 33, 4096);
		render(device, queue, pipeline, 1024, 63, 4096);
		render(device, queue, pipeline, 128, 2, 512);
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures ? 1 : 0;
}
