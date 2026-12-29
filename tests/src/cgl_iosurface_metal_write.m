// Copyright (C) 2026 Lubos Dolezel
//
// An IOSurface written by the CPU, by OpenGL and by Metal in turn holds what was written last at
// the next lock. On macOS all of them use the surface's memory. In Darling OpenGL and Metal may
// each hold a copy, which is written back when the surface is locked:
//  - a texture OpenGL only sampled must not be written over what Metal rendered;
//  - a texture OpenGL did render into must still be written back.
//
// Needs an offscreen OpenGL context. The Metal steps are skipped, saying so, without a Metal
// device.
#define GL_GLEXT_PROTOTYPES 1
#define GL_SILENCE_DEPRECATION 1
#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <Metal/Metal.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#import <OpenGL/glext.h>
#import <OpenGL/CGLIOSurface.h>
#include <stdio.h>
#include <string.h>

#define W 64
#define H 64

// Colors as BGRA pixels read as little-endian words.
#define RED 0xffff0000u
#define GREEN 0xff00ff00u
#define BLUE 0xff0000ffu
#define YELLOW 0xffffff00u

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static id<MTLCommandQueue> queue;

static uint32_t pixel(IOSurfaceRef surface)
{
	CHECK(IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
	uint32_t value = *(uint32_t*) IOSurfaceGetBaseAddress(surface);
	CHECK(IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
	return value;
}

static void fill(IOSurfaceRef surface, uint32_t value)
{
	CHECK(IOSurfaceLock(surface, 0, NULL) == kIOReturnSuccess);
	memset_pattern4(IOSurfaceGetBaseAddress(surface), &value, IOSurfaceGetBytesPerRow(surface) * H);
	CHECK(IOSurfaceUnlock(surface, 0, NULL) == kIOReturnSuccess);
}

static IOSurfaceRef makeSurface(uint32_t value)
{
	NSDictionary* properties = @{
		(id) kIOSurfaceWidth: @W,
		(id) kIOSurfaceHeight: @H,
		(id) kIOSurfaceBytesPerElement: @4,
		(id) kIOSurfacePixelFormat: @((uint32_t) 'BGRA'),
	};
	IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef) properties);
	CHECK(surface != NULL);
	fill(surface, value);
	return surface;
}

static GLuint glTextureOf(CGLContextObj context, IOSurfaceRef surface)
{
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_RECTANGLE_ARB, texture);
	CHECK(CGLTexImageIOSurface2D(context, GL_TEXTURE_RECTANGLE_ARB, GL_RGBA8, W, H, GL_BGRA,
		GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0) == kCGLNoError);
	return texture;
}

// Clears the texture through a framebuffer object. It is bound first, as a
// program that draws with it would, which is when Darling's copy takes up what others wrote, and
// flushed afterwards, which macOS needs before others see the rendering.
static void glClearTexture(GLuint texture, uint32_t color)
{
	glBindTexture(GL_TEXTURE_RECTANGLE_ARB, texture);
	GLuint framebuffer = 0;
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_RECTANGLE_ARB, texture, 0);
	CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
	glClearColor(((color >> 16) & 0xff) / 255.0f, ((color >> 8) & 0xff) / 255.0f, (color & 0xff) / 255.0f, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glDeleteFramebuffersEXT(1, &framebuffer);
	glFlush();
}

static void metalClear(id<MTLTexture> texture, uint32_t color)
{
	MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = texture;
	pass.colorAttachments[0].loadAction = MTLLoadActionClear;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	pass.colorAttachments[0].clearColor = MTLClearColorMake(((color >> 16) & 0xff) / 255.0,
		((color >> 8) & 0xff) / 255.0, (color & 0xff) / 255.0, 1);
	id<MTLCommandBuffer> commands = [queue commandBuffer];
	[[commands renderCommandEncoderWithDescriptor: pass] endEncoding];
	[commands commit];
	[commands waitUntilCompleted];
}

static id<MTLTexture> metalTextureOf(id<MTLDevice> device, IOSurfaceRef surface)
{
	MTLTextureDescriptor* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat: MTLPixelFormatBGRA8Unorm
		width: W height: H mipmapped: NO];
	descriptor.usage = MTLTextureUsageRenderTarget;
	id<MTLTexture> texture = [device newTextureWithDescriptor: descriptor iosurface: surface plane: 0];
	CHECK(texture != nil);
	return texture;
}

int main(void)
{
	@autoreleasepool {
		CGLPixelFormatAttribute attributes[] = { kCGLPFAAccelerated, 0 };
		CGLPixelFormatObj format = NULL;
		GLint count = 0;
		CGLContextObj context = NULL;
		CGLChoosePixelFormat(attributes, &format, &count);
		if (format == NULL || CGLCreateContext(format, NULL, &context) != kCGLNoError) {
			printf("FAIL: no OpenGL context\n");
			return 1;
		}
		CGLSetCurrentContext(context);

		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if (device == nil)
			printf("SKIP Metal steps: no Metal device\n");
		queue = [device newCommandQueue];

		// The CPU and OpenGL rendering.
		IOSurfaceRef surface = makeSurface(RED);
		GLuint texture = glTextureOf(context, surface);
		CHECK(pixel(surface) == RED);
		glClearTexture(texture, GREEN);
		CHECK(pixel(surface) == GREEN);
		fill(surface, BLUE);
		CHECK(pixel(surface) == BLUE);
		glClearTexture(texture, YELLOW);
		CHECK(pixel(surface) == YELLOW);

		if (device != nil) {
			// Then Metal as well, each in turn.
			id<MTLTexture> target = metalTextureOf(device, surface);
			metalClear(target, RED);
			CHECK(pixel(surface) == RED);
			glClearTexture(texture, GREEN);
			CHECK(pixel(surface) == GREEN);
			metalClear(target, BLUE);
			CHECK(pixel(surface) == BLUE);
			fill(surface, YELLOW);
			CHECK(pixel(surface) == YELLOW);
			metalClear(target, RED);
			CHECK(pixel(surface) == RED);
			glClearTexture(texture, BLUE);
			CHECK(pixel(surface) == BLUE);
			metalClear(target, GREEN);
			CHECK(pixel(surface) == GREEN);

			// A texture OpenGL only samples.
			IOSurfaceRef sampled = makeSurface(RED);
			GLuint sampledTexture = glTextureOf(context, sampled);
			CHECK(pixel(sampled) == RED);
			id<MTLTexture> sampledTarget = metalTextureOf(device, sampled);
			metalClear(sampledTarget, BLUE);
			CHECK(pixel(sampled) == BLUE);
			metalClear(sampledTarget, GREEN);
			CHECK(pixel(sampled) == GREEN);
			fill(sampled, YELLOW);
			CHECK(pixel(sampled) == YELLOW);
			metalClear(sampledTarget, RED);
			CHECK(pixel(sampled) == RED);
			glDeleteTextures(1, &sampledTexture);
			CFRelease(sampled);
		}

		glDeleteTextures(1, &texture);
		CGLSetCurrentContext(NULL);
		CGLDestroyContext(context);
		CGLDestroyPixelFormat(format);
		CFRelease(surface);
	}
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures ? 1 : 0;
}
