// Copyright (C) 2027 Lubos Dolezel
//
// Many draws and dispatches through one pipeline, each with a buffer range and a texture of its own, give each the
// resources that were set for it: in consecutive frames, in command buffers that are in flight together, in command
// buffers that the program let go of right after the commit, and in one pass of several thousand draws.
// A command buffer keeps the resources it uses, and itself, until it has completed (MTLCommandBuffer, -commandBuffer).
// Exits 77 where there is no Metal device.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <string.h>

#define WIDTH 32
#define ROWS 128
#define TEXTURES 7

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static NSString *const source =
	@"#include <metal_stdlib>\n"
	"using namespace metal;\n"
	"struct Cell { float4 color; uint x, y; uint pad[2]; };\n"
	"struct Out { float4 position [[position]]; };\n"
	"vertex Out cell_vertex(uint id [[vertex_id]], constant Cell &cell [[buffer(0)]], constant float2 &size [[buffer(1)]]) {\n"
	"	float2 corner = float2(cell.x + (id & 1), cell.y + (id >> 1)) / size;\n"
	"	Out out;\n"
	"	out.position = float4(corner.x * 2 - 1, 1 - corner.y * 2, 0, 1);\n"
	"	return out;\n"
	"}\n"
	"fragment float4 cell_fragment(constant Cell &cell [[buffer(0)]], texture2d<float> shade [[texture(0)]]) {\n"
	"	return float4(cell.color.rgb, shade.read(uint2(0, 0)).r);\n"
	"}\n"
	"kernel void cell_kernel(constant Cell &cell [[buffer(0)]], device uint *result [[buffer(1)]],\n"
	"	texture2d<float> shade [[texture(0)]]) {\n"
	"	result[0] = cell.x * 1000 + uint(round(shade.read(uint2(0, 0)).r * 255));\n"
	"}\n";

typedef struct { float color[4]; uint32_t x, y, pad[2]; } Cell;
// the offset of a constant buffer is a multiple of 256 on some devices
#define STRIDE 256

static id<MTLDevice> device;
static id<MTLCommandQueue> queue;
static id<MTLRenderPipelineState> drawing;
static id<MTLComputePipelineState> computing;
static id<MTLTexture> shades[TEXTURES];

static uint8_t shade(unsigned i) { return (uint8_t)(30 + 30 * i); }

// what draw i of a frame leaves in its cell
static void expected(unsigned frame, unsigned i, uint8_t *rgba)
{
	rgba[0] = (uint8_t)(i * 3 + frame * 41);
	rgba[1] = (uint8_t)(i >> 8);
	rgba[2] = (uint8_t)(frame * 17 + 5);
	rgba[3] = shade((i + frame) % TEXTURES);
}

static id<MTLTexture> newTarget(void)
{
	MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat: MTLPixelFormatRGBA8Unorm
		width: WIDTH height: ROWS mipmapped: NO];
	d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	d.storageMode = MTLStorageModePrivate;
	return [device newTextureWithDescriptor: d];
}

// Draws the cells first..first+count of a frame, one draw each, and copies the picture to the buffer that it returns
static id<MTLBuffer> encodeFrame(id<MTLCommandBuffer> commands, unsigned frame, unsigned count, unsigned repeat)
{
	id<MTLBuffer> cells = [[device newBufferWithLength: count * STRIDE options: MTLResourceStorageModeShared] autorelease];
	for (unsigned i = 0; i < count; i++)
	{
		uint8_t rgba[4];
		expected(frame, i, rgba);
		Cell cell = { { rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, 1 }, i % WIDTH, i / WIDTH, { 0, 0 } };
		memcpy((uint8_t *)cells.contents + i * STRIDE, &cell, sizeof(cell));
	}
	id<MTLTexture> target = [newTarget() autorelease];
	MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = target;
	pass.colorAttachments[0].loadAction = MTLLoadActionClear;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor: pass];
	[encoder setRenderPipelineState: drawing];
	const float size[2] = { WIDTH, ROWS };
	[encoder setVertexBytes: size length: sizeof(size) atIndex: 1];
	for (unsigned r = 0; r < repeat; r++)
		for (unsigned i = 0; i < count; i++)
		{
			[encoder setVertexBuffer: cells offset: i * STRIDE atIndex: 0];
			[encoder setFragmentBuffer: cells offset: i * STRIDE atIndex: 0];
			[encoder setFragmentTexture: shades[(i + frame) % TEXTURES] atIndex: 0];
			[encoder drawPrimitives: MTLPrimitiveTypeTriangleStrip vertexStart: 0 vertexCount: 4];
		}
	[encoder endEncoding];
	id<MTLBuffer> pixels = [device newBufferWithLength: WIDTH * ROWS * 4 options: MTLResourceStorageModeShared];
	id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
	[blit copyFromTexture: target sourceSlice: 0 sourceLevel: 0 sourceOrigin: MTLOriginMake(0, 0, 0)
		sourceSize: MTLSizeMake(WIDTH, ROWS, 1) toBuffer: pixels destinationOffset: 0
		destinationBytesPerRow: WIDTH * 4 destinationBytesPerImage: WIDTH * ROWS * 4];
	[blit endEncoding];
	return pixels;
}

static void checkFrame(const char *what, id<MTLBuffer> pixels, unsigned frame, unsigned count)
{
	const uint8_t *got = pixels.contents;
	unsigned wrong = 0, first = 0;
	for (unsigned i = 0; i < count; i++)
	{
		uint8_t want[4];
		expected(frame, i, want);
		if (memcmp(got + 4 * i, want, 4) && !wrong++)
			first = i;
	}
	if (!wrong)
		return;
	uint8_t want[4];
	expected(frame, first, want);
	got += 4 * first;
	printf("FAIL %s: frame %u: %u of %u draws are wrong, the first is %u: %u,%u,%u,%u instead of %u,%u,%u,%u\n", what, frame,
		wrong, count, first, got[0], got[1], got[2], got[3], want[0], want[1], want[2], want[3]);
	failures++;
}

static void consecutiveFrames(void)
{
	for (unsigned frame = 0; frame < 8; frame++)
		@autoreleasepool {
			id<MTLCommandBuffer> commands = [queue commandBuffer];
			id<MTLBuffer> pixels = encodeFrame(commands, frame, 600, 1);
			[commands commit];
			[commands waitUntilCompleted];
			CHECK(commands.status == MTLCommandBufferStatusCompleted);
			checkFrame("consecutive frames", pixels, frame, 600);
			[pixels release];
		}
}

// keep: whether the program holds on to the command buffers until they have completed
static void framesInFlight(const char *what, BOOL keep)
{
	enum { FRAMES = 6 };
	for (unsigned round = 0; round < 4; round++)
	{
		id<MTLBuffer> pixels[FRAMES];
		id<MTLCommandBuffer> kept[FRAMES];
		for (unsigned i = 0; i < FRAMES; i++)
			@autoreleasepool {
				id<MTLCommandBuffer> commands = [queue commandBuffer];
				pixels[i] = encodeFrame(commands, round * FRAMES + i, 400, 1);
				[commands commit];
				kept[i] = keep ? [commands retain] : nil;
			}
		@autoreleasepool {
			// the command buffers of a queue run in the order of their commits
			id<MTLCommandBuffer> last = [queue commandBuffer];
			[last commit];
			[last waitUntilCompleted];
		}
		for (unsigned i = 0; i < FRAMES; i++)
		{
			CHECK(!keep || kept[i].status == MTLCommandBufferStatusCompleted);
			checkFrame(what, pixels[i], round * FRAMES + i, 400);
			[pixels[i] release];
			[kept[i] release];
		}
	}
}

// 6000 draws in one pass, twice
static void manyInOnePass(void)
{
	for (unsigned frame = 0; frame < 2; frame++)
		@autoreleasepool {
			id<MTLCommandBuffer> commands = [queue commandBuffer];
			id<MTLBuffer> pixels = encodeFrame(commands, frame, 3000, 2);
			[commands commit];
			[commands waitUntilCompleted];
			checkFrame("one pass of 6000 draws", pixels, frame, 3000);
			[pixels release];
		}
}

static void dispatches(void)
{
	enum { BUFFERS = 6, COUNT = 300 };
	for (unsigned round = 0; round < 3; round++)
		@autoreleasepool {
			id<MTLBuffer> results[BUFFERS];
			id<MTLCommandBuffer> commands = nil;
			for (unsigned b = 0; b < BUFFERS; b++)
			{
				commands = [queue commandBuffer];
				id<MTLBuffer> cells = [[device newBufferWithLength: COUNT * STRIDE options: MTLResourceStorageModeShared] autorelease];
				results[b] = [[device newBufferWithLength: COUNT * STRIDE options: MTLResourceStorageModeShared] autorelease];
				memset(results[b].contents, 0, COUNT * STRIDE);
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				[encoder setComputePipelineState: computing];
				for (unsigned i = 0; i < COUNT; i++)
				{
					((Cell *)((uint8_t *)cells.contents + i * STRIDE))->x = (round * BUFFERS + b) * COUNT + i;
					[encoder setBuffer: cells offset: i * STRIDE atIndex: 0];
					[encoder setBuffer: results[b] offset: i * STRIDE atIndex: 1];
					[encoder setTexture: shades[i % TEXTURES] atIndex: 0];
					[encoder dispatchThreadgroups: MTLSizeMake(1, 1, 1) threadsPerThreadgroup: MTLSizeMake(1, 1, 1)];
				}
				[encoder endEncoding];
				[commands commit];
			}
			[commands waitUntilCompleted];
			unsigned wrong = 0;
			for (unsigned b = 0; b < BUFFERS; b++)
				for (unsigned i = 0; i < COUNT; i++)
				{
					uint32_t got;
					memcpy(&got, (uint8_t *)results[b].contents + i * STRIDE, sizeof(got));
					wrong += got != ((round * BUFFERS + b) * COUNT + i) * 1000 + shade(i % TEXTURES);
				}
			if (wrong)
			{
				printf("FAIL dispatches: round %u: %u are wrong\n", round, wrong);
				failures++;
			}
		}
}

int main(void)
{
	@autoreleasepool {
		device = MTLCreateSystemDefaultDevice();
		if (!device)
		{
			printf("SKIP: no Metal device\n");
			return 77;
		}
		queue = [device newCommandQueue];
		NSError *error = nil;
		id<MTLLibrary> library = [device newLibraryWithSource: source options: nil error: &error];
		if (!library)
		{
			printf("FAIL: the shaders do not compile: %s\n", error.localizedDescription.UTF8String);
			return 1;
		}
		MTLRenderPipelineDescriptor *d = [[MTLRenderPipelineDescriptor new] autorelease];
		d.vertexFunction = [[library newFunctionWithName: @"cell_vertex"] autorelease];
		d.fragmentFunction = [[library newFunctionWithName: @"cell_fragment"] autorelease];
		d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
		drawing = [device newRenderPipelineStateWithDescriptor: d error: &error];
		computing = [device newComputePipelineStateWithFunction: [[library newFunctionWithName: @"cell_kernel"] autorelease]
			error: &error];
		if (!drawing || !computing)
		{
			printf("FAIL: no pipeline: %s\n", error.localizedDescription.UTF8String);
			return 1;
		}
		for (unsigned i = 0; i < TEXTURES; i++)
		{
			MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat: MTLPixelFormatR8Unorm
				width: 1 height: 1 mipmapped: NO];
			shades[i] = [device newTextureWithDescriptor: t];
			const uint8_t byte = shade(i);
			[shades[i] replaceRegion: MTLRegionMake2D(0, 0, 1, 1) mipmapLevel: 0 withBytes: &byte bytesPerRow: 1];
		}

		consecutiveFrames();
		framesInFlight("frames in flight", YES);
		framesInFlight("frames in flight, let go of", NO);
		manyInOnePass();
		dispatches();
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
