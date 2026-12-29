// Copyright (C) 2026 Lubos Dolezel

#include "MPSGraphImToColMSL.h"
#include <indium/indium.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace Indium;

static void check(bool passed, const std::string& message)
{
    if (!passed)
        throw std::runtime_error(message);
}

class DeviceEvents {
public:
    explicit DeviceEvents(Device& device) : device(device), thread([this] {
        while (running)
            this->device.pollEvents(UINT64_MAX);
    }) {}

    ~DeviceEvents()
    {
        running = false;
        device.wakeupEventLoop();
        thread.join();
    }
private:
    Device& device;
    std::atomic<bool> running{true};
    std::thread thread;
};

struct Context {
    Device& device;
    std::shared_ptr<CommandQueue> queue;
    std::string directory;
    std::map<std::string, std::shared_ptr<ComputePipelineState>> pipelines;

    std::shared_ptr<ComputePipelineState> pipeline(const std::string& variant)
    {
        auto& pipeline = pipelines[variant];
        if (pipeline)
            return pipeline;
        std::ifstream binary(directory + "/" + variant + ".spv", std::ios::binary);
        std::ifstream bindings(directory + "/" + variant + ".bindings");
        std::vector<char> spirv{std::istreambuf_iterator<char>(binary), std::istreambuf_iterator<char>()};
        check(!spirv.empty() && bindings.good(), "missing shader " + variant);
        LibraryReflection reflection;
        const std::string entry = "mpsgraph_columns";
        auto& function = reflection.functions[entry];
        function.functionType = FunctionType::Kernel;
        std::array<uint32_t, 3> gridIDs;
        check(bool(bindings >> gridIDs[0] >> gridIDs[1] >> gridIDs[2]), "invalid grid size specialization");
        function.gridSizeSpecializationIDs = gridIDs;
        for (unsigned i = 0; i < 3; i++) {
            BindingDescriptor binding;
            unsigned member;
            check(bool(bindings >> binding.index >> binding.internalIndex >> member), "invalid shader reflection");
            binding.type = BindingType::Buffer;
            binding.addressBlockMember = member;
            function.bindings.push_back(binding);
        }
        std::string error;
        auto library = device.newLibrary(spirv.data(), spirv.size(), reflection, &error);
        check(bool(library), variant + ": " + error);
        auto kernel = library->newFunction(entry);
        check(bool(kernel), variant + ": no compute function");
        pipeline = device.newComputePipelineState(kernel);
        check(bool(pipeline), variant + ": no compute pipeline");
        return pipeline;
    }

    void run(const std::string& type, bool fold, MPSGraphImToColParams params,
             const std::shared_ptr<Buffer>& input, const std::shared_ptr<Buffer>& output, size_t offset)
    {
        auto state = pipeline((fold ? "coltoim_" : "imtocol_") + type);
        auto command = queue->commandBuffer();
        auto encoder = command->computeCommandEncoder();
        encoder->setComputePipelineState(state);
        encoder->setBuffer(input, offset, 0);
        encoder->setBuffer(output, offset, 1);
        constexpr uint32_t width = 256;
        uint32_t threads = MPSGraphImToColThreads(fold, &params);
        encoder->setBytes(&params, sizeof(params), 2);
        encoder->dispatchThreadgroups({(threads + width - 1) / width, 1, 1}, {width, 1, 1});
        encoder->endEncoding();
        command->commit();
        command->waitUntilCompleted();
    }

    std::shared_ptr<Buffer> buffer(size_t bytes)
    {
        auto buffer = device.newBuffer(bytes, ResourceOptions::StorageModeShared);
        check(bool(buffer) && buffer->contents() != nullptr, "cannot allocate shared buffer");
        return buffer;
    }
};

struct Image {
    int batches, channels, height, width;
    int kh, kw, sy, sx, dy, dx, top, bottom, left, right;
    bool channelsLast;

    int rows() const { return (height + top + bottom - (kh - 1) * dy - 1) / sy + 1; }
    int cols() const { return (width + left + right - (kw - 1) * dx - 1) / sx + 1; }
    int imageCount() const { return batches * channels * height * width; }
    int columnCount() const { return batches * channels * kh * kw * rows() * cols(); }
    int pixel(int n, int c, int y, int x) const
    {
        return channelsLast ? ((n * height + y) * width + x) * channels + c
                            : ((n * channels + c) * height + y) * width + x;
    }

    MPSGraphImToColParams params(bool fold) const
    {
        const int64_t sizes[] = { batches, channels, kh, kw, rows(), cols() };
        int64_t shape[4];
        MPSGraphImToColParams p{};
        check(MPSGraphColumnLayout(sizes, shape, p.columnStride), "valid column geometry");
        check(shape[0] == batches && shape[1] == channels * kh * kw && shape[2] == rows() && shape[3] == cols(),
              "column shape");
        std::copy(std::begin(sizes), std::end(sizes), p.columnSize);
        p.count = fold ? imageCount() : columnCount();
        p.imageHeight = height;
        p.imageWidth = width;
        p.imageChannels = channels;
        p.channelsLast = channelsLast;
        p.strideY = sy;
        p.strideX = sx;
        p.dilationY = dy;
        p.dilationX = dx;
        p.padTop = top;
        p.padLeft = left;
        return p;
    }
};

struct BFloat {
    uint16_t bits;

    explicit BFloat(long double value = 0)
    {
        float narrowed = static_cast<float>(value);
        uint32_t word;
        std::memcpy(&word, &narrowed, sizeof(word));
        bits = (word + 0x7fff + ((word >> 16) & 1)) >> 16;
    }

    explicit operator long double() const
    {
        uint32_t word = uint32_t(bits) << 16;
        float value;
        std::memcpy(&value, &word, sizeof(value));
        return value;
    }
};

// The reference visits patches in the forward direction and scatters them into a wide sum.
template <class T, unsigned components = 1>
static void compare(Context& ctx, const std::string& type, const Image& image, bool adjoint = false)
{
    constexpr size_t offset = 32;
    const size_t ni = image.imageCount() * components, nc = image.columnCount() * components;
    auto x = ctx.buffer(ni * sizeof(T) + 2 * offset);
    auto y = ctx.buffer(nc * sizeof(T) + 2 * offset);
    auto im = ctx.buffer(ni * sizeof(T) + 2 * offset);
    auto col = ctx.buffer(nc * sizeof(T) + 2 * offset);
    std::memset(im->contents(), 0x9a, ni * sizeof(T) + 2 * offset);
    std::memset(col->contents(), 0x9a, nc * sizeof(T) + 2 * offset);
    auto data = [](const std::shared_ptr<Buffer>& buffer) {
        return reinterpret_cast<T*>(static_cast<unsigned char*>(buffer->contents()) + offset);
    };
    T* imageValues = data(x);
    T* columnValues = data(y);
    T* folded = data(im);
    T* unfolded = data(col);
    std::mt19937 random(35171);
    for (size_t i = 0; i < ni; i++)
        imageValues[i] = type == "bool" ? T(random() % 2) : T(int(random() % 29) - 14);
    for (size_t i = 0; i < nc; i++) {
        if (type == "bool")
            columnValues[i] = T(random() % 2);
        else if (adjoint)
            columnValues[i] = T((int(random() % 29) - 14) / 32.0);
        else if (type[0] == 'f' || type[0] == 'b' || type[0] == 'c')
            columnValues[i] = T((1 + random() % 31) / 53.0);
        else
            columnValues[i] = T(1 + random() % 13);
    }

    ctx.run(type, false, image.params(false), x, col, offset);
    ctx.run(type, true, image.params(true), y, im, offset);
    std::vector<long double> sums(ni, 0);
    size_t i = 0;
    for (int n = 0; n < image.batches; n++)
        for (int c = 0; c < image.channels; c++)
            for (int ky = 0; ky < image.kh; ky++)
                for (int kx = 0; kx < image.kw; kx++)
                    for (int by = 0; by < image.rows(); by++)
                        for (int bx = 0; bx < image.cols(); bx++)
                            for (unsigned component = 0; component < components; component++, i++) {
                                const int py = by * image.sy + ky * image.dy - image.top;
                                const int px = bx * image.sx + kx * image.dx - image.left;
                                T expected(0);
                                if (py >= 0 && py < image.height && px >= 0 && px < image.width) {
                                    const size_t pixel = image.pixel(n, c, py, px) * components + component;
                                    expected = imageValues[pixel];
                                    sums[pixel] += static_cast<long double>(columnValues[i]);
                                }
                                check(std::memcmp(&unfolded[i], &expected, sizeof(T)) == 0,
                                      type + " unfold at " + std::to_string(i));
                            }
    for (i = 0; i < ni; i++) {
        const T expected = type == "bool" ? T(sums[i] != 0) : T(sums[i]);
        if (type == "f32" || type == "c32") {
            const long double error = std::abs(static_cast<long double>(folded[i]) - sums[i]);
            check(sums[i] == 0 ? error == 0 : error / std::abs(sums[i]) < 1e-6,
                  type + " relative folding error at " + std::to_string(i));
        } else {
            check(std::memcmp(&folded[i], &expected, sizeof(T)) == 0, type + " fold at " + std::to_string(i));
        }
    }
    for (auto buffer : {im, col}) {
        const auto* bytes = static_cast<const unsigned char*>(buffer->contents());
        const size_t end = offset + (buffer == im ? ni : nc) * sizeof(T);
        for (i = 0; i < offset; i++)
            check(bytes[i] == 0x9a && bytes[end + i] == 0x9a, "output guard bytes");
    }
    if (adjoint) {
        long double xy = 0, yx = 0;
        for (i = 0; i < ni; i++)
            xy += static_cast<long double>(folded[i]) * static_cast<long double>(imageValues[i]);
        for (i = 0; i < nc; i++)
            yx += static_cast<long double>(columnValues[i]) * static_cast<long double>(unfolded[i]);
        check(std::abs(xy - yx) <= 1e-6 * std::max(std::abs(xy), 1.0L), "random adjoint identity");
    }
}

template <class T, size_t count>
static void testBits(Context& ctx, const std::string& type, const T (&bits)[count])
{
    const Image image{1, 1, 1, int(count), 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, false};
    auto in = ctx.buffer(sizeof(bits));
    auto out = ctx.buffer(sizeof(bits));
    std::memcpy(in->contents(), bits, sizeof(bits));
    for (bool fold : {false, true}) {
        ctx.run(type, fold, image.params(fold), in, out, 0);
        check(std::memcmp(out->contents(), bits, sizeof(bits)) == 0, type + " copy preserves bits");
    }
}

static void testHalfSum(Context& ctx)
{
    // At the middle pixel, both patch values contribute. Cover subnormals, ties and overflow.
    constexpr uint16_t cases[][3] = {
        {0x0001, 0x0001, 0x0002},
        {0x03ff, 0x0001, 0x0400},
        {0x8400, 0x03ff, 0x8001},
        {0x3c00, 0x1000, 0x3c00},
        {0x3c01, 0x1000, 0x3c02},
        {0x7bff, 0x4c00, 0x7c00},
        {0xfbff, 0xcc00, 0xfc00},
    };
    constexpr int n = sizeof(cases) / sizeof(cases[0]);
    const Image image{n, 1, 1, 3, 1, 2, 1, 1, 1, 1, 0, 0, 0, 0, false};
    auto in = ctx.buffer(image.columnCount() * sizeof(uint16_t));
    auto out = ctx.buffer(image.imageCount() * sizeof(uint16_t));
    auto* columns = static_cast<uint16_t*>(in->contents());
    auto* pixels = static_cast<uint16_t*>(out->contents());
    for (int i = 0; i < n; i++) {
        columns[4 * i] = columns[4 * i + 3] = 0;
        columns[4 * i + 1] = cases[i][0];
        columns[4 * i + 2] = cases[i][1];
    }
    ctx.run("f16", true, image.params(true), in, out, 0);
    for (int i = 0; i < n; i++)
        check(pixels[3 * i + 1] == cases[i][2], "half sum round-to-nearest-even");
}

static void benchmark(Context& ctx)
{
    const Image image{1, 4, 1024, 1024, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, false};
    auto x = ctx.buffer(image.imageCount() * sizeof(float));
    auto columns = ctx.buffer(image.columnCount() * sizeof(float));
    auto folded = ctx.buffer(image.imageCount() * sizeof(float));
    std::fill_n(static_cast<float*>(x->contents()), image.imageCount(), 1.0f);
    std::fill_n(static_cast<float*>(columns->contents()), image.columnCount(), -1.0f);
    std::fill_n(static_cast<float*>(folded->contents()), image.imageCount(), -1.0f);
    ctx.pipeline("imtocol_f32");
    ctx.pipeline("coltoim_f32");
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    ctx.run("f32", false, image.params(false), x, columns, 0);
    const auto middle = Clock::now();
    ctx.run("f32", true, image.params(true), columns, folded, 0);
    const auto end = Clock::now();
    const double forward = std::chrono::duration<double>(middle - start).count();
    const double backward = std::chrono::duration<double>(end - middle).count();
    const auto* values = static_cast<const float*>(folded->contents());
    for (int c = 0; c < image.channels; c++)
        for (int y = 0; y < image.height; y++)
            for (int x = 0; x < image.width; x++) {
                const int rows = y == 0 || y == image.height - 1 ? 2 : 3;
                const int cols = x == 0 || x == image.width - 1 ? 2 : 3;
                check(values[image.pixel(0, c, y, x)] == float(rows * cols), "benchmark round trip");
            }
    std::cout << "1024 x 1024 x 4, 3 x 3: imToCol " << forward << " s, colToIm " << backward
              << " s, total " << forward + backward << " s\n";
    check(forward + backward < 1.0, "benchmark exceeds one second");
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    Indium::init(nullptr, 0, false);
    int status = 0;
    try {
        auto device = Indium::createSystemDefaultDevice();
        check(bool(device), "no Vulkan device");
        DeviceEvents events(*device);
        Context ctx{*device, device->newCommandQueue(), argv[1], {}};
        for (unsigned channels : {1, 2, 3, 4, 5}) {
            for (bool nhwc : {false, true}) {
                const Image odd{2, int(channels), 9, 13, 3, 2, 2, 3, 2, 3, 1, 0, 2, 4, nhwc};
                compare<float>(ctx, "f32", odd);
                compare<float>(ctx, "f32", odd, true);
                compare<_Float16>(ctx, "f16", odd);
                const Image overlap{2, int(channels), 5, 7, 3, 3, 1, 1, 1, 1, 2, 0, 1, 3, nhwc};
                compare<float>(ctx, "f32", overlap);
                compare<float>(ctx, "f32", overlap, true);
                compare<_Float16>(ctx, "f16", overlap);
                compare<BFloat>(ctx, "bf16", overlap);
            }
        }
        const Image overlap{2, 5, 5, 7, 3, 3, 1, 1, 1, 1, 2, 0, 1, 3, true};
        compare<uint8_t>(ctx, "i8", overlap);
        compare<uint16_t>(ctx, "i16", overlap);
        compare<uint32_t>(ctx, "i32", overlap);
        compare<uint64_t>(ctx, "i64", overlap);
        compare<uint8_t>(ctx, "u8", overlap);
        compare<uint16_t>(ctx, "u16", overlap);
        compare<uint32_t>(ctx, "u32", overlap);
        compare<uint64_t>(ctx, "u64", overlap);
        compare<uint8_t>(ctx, "bool", overlap);
        compare<float, 2>(ctx, "c32", overlap);
        compare<_Float16, 2>(ctx, "c16", overlap);
        constexpr uint32_t floatBits[] = {0x80000000, 0x7fc01234, 0xff800000, 0x00000001, 0x7f800000};
        constexpr uint16_t halfBits[] = {0x8000, 0x7e35, 0xfc00, 0x0001, 0x7c00};
        constexpr uint16_t bfloatBits[] = {0x8000, 0x7fc5, 0xff80, 0x0001, 0x7f80};
        testBits(ctx, "f32", floatBits);
        testBits(ctx, "f16", halfBits);
        testBits(ctx, "bf16", bfloatBits);
        testHalfSum(ctx);
        std::cout << "PASS 28 kernels, shape, bit copies, overlap and randomized adjoint\n";
        benchmark(ctx);
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        status = 1;
    }
    return status;
}
