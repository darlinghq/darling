/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "model.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
constexpr size_t MaxFileBytes = 1024 * 1024;
constexpr size_t MaxTensorElements = 512 * 1024;
constexpr size_t MaxTotalElements = 12 * 1024 * 1024;
constexpr uint64_t MaxProducts = 200000000;
constexpr unsigned MaxLayers = 256;

void check(bool valid, const char *reason)
{
    if (!valid)
        throw std::runtime_error(reason);
}

class Reader {
public:
    explicit Reader(const std::vector<unsigned char>& bytes) : bytes(bytes) {}

    uint16_t half()
    {
        check(remaining() >= 2, "truncated coefficient");
        const auto *p = bytes.data() + offset;
        offset += 2;
        return uint16_t(p[0]) | uint16_t(p[1]) << 8;
    }

    uint32_t word()
    {
        check(bytes.size() - offset >= 4, "truncated model");
        const auto *p = bytes.data() + offset;
        offset += 4;
        return uint32_t(p[0]) | uint32_t(p[1]) << 8 |
               uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    }

    size_t remaining() const { return bytes.size() - offset; }

private:
    const std::vector<unsigned char>& bytes;
    size_t offset = 0;
};

size_t elements(Shape shape)
{
    check(shape.h && shape.h <= 256 && shape.w && shape.w <= 256 &&
          shape.c && shape.c <= 256, "unsupported tensor dimension");
    const size_t count = size_t(shape.h) * shape.w * shape.c;
    check(count <= MaxTensorElements, "tensor exceeds element budget");
    return count;
}

bool equal(Shape a, Shape b)
{
    return a.h == b.h && a.w == b.w && a.c == b.c;
}

bool broadcast(unsigned a, unsigned b, unsigned out)
{
    return (a == b || a == 1 || b == 1) && out == std::max(a, b);
}

unsigned window(unsigned size, unsigned kernel, unsigned stride, bool same,
                unsigned& before)
{
    if (!same) {
        check(size >= kernel, "kernel exceeds unpadded input");
        return (size - kernel) / stride + 1;
    }
    const unsigned output = (size + stride - 1) / stride;
    const unsigned span = (output - 1) * stride + kernel;
    const unsigned padding = span > size ? span - size : 0;
    before = padding / 2;
    return output;
}

float coefficient(Reader& reader)
{
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
                  "packed coefficients require IEEE-754 binary32");
    const uint16_t bits = reader.half();
    const unsigned exponent = (bits >> 10) & 31;
    const unsigned fraction = bits & 1023;
    check(exponent != 31, "non-finite coefficient");
    const float magnitude = exponent ? std::ldexp(float(1024 + fraction), int(exponent) - 25)
                                     : std::ldexp(float(fraction), -24);
    check(magnitude <= 64, "coefficient out of range");
    return bits & 0x8000 ? -magnitude : magnitude;
}

void parse(Reader& reader, DIModel& model)
{
    check(reader.word() == 0x47455350 && reader.word() == 2, "unknown model format");
    model.input = {reader.word(), reader.word(), reader.word()};
    size_t total = elements(model.input);
    check(model.input.c == 3, "expected RGB input");
    const unsigned count = reader.word();
    check(count && count <= MaxLayers && count <= reader.remaining() / 44, "invalid layer count");
    model.layers.reserve(count);
    model.uses.resize(count + 1);
    ++model.uses.back();

    auto shape = [&](unsigned id) { return id ? model.layers[id - 1].output : model.input; };
    uint64_t products = 0;
    for (unsigned index = 0; index < count; ++index) {
        Layer layer{};
        const unsigned operation = reader.word();
        check(operation >= Conv && operation <= Multiply, "unknown operation");
        layer.op = static_cast<Operation>(operation);
        layer.a = reader.word();
        layer.b = reader.word();
        check(layer.a <= index && layer.b <= index, "input is not available");
        layer.output = {reader.word(), reader.word(), reader.word()};
        const size_t outputCount = elements(layer.output);
        total += outputCount;
        check(total <= MaxTotalElements, "graph exceeds element budget");
        layer.kh = reader.word();
        layer.kw = reader.word();
        layer.sy = reader.word();
        layer.sx = reader.word();
        const unsigned same = reader.word();
        const Shape in = shape(layer.a);
        const Shape out = layer.output;

        if (layer.op <= Transpose) {
            check(layer.b == 0 && same <= 1, "invalid convolution fields");
            check(layer.kh && layer.kh <= 5 && layer.kw && layer.kw <= 5 &&
                  layer.sy && layer.sy <= 2 && layer.sx && layer.sx <= 2,
                  "unsupported convolution geometry");
            const size_t area = layer.kh * layer.kw;
            if (layer.op == Transpose) {
                check(!same && layer.kh == 2 && layer.kw == 2 &&
                      layer.sy == 2 && layer.sx == 2 && out.h == in.h * 2 && out.w == in.w * 2,
                      "unsupported transposed convolution geometry");
                products += uint64_t(outputCount) * in.c;
            } else {
                const unsigned h = window(in.h, layer.kh, layer.sy, same, layer.top);
                const unsigned w = window(in.w, layer.kw, layer.sx, same, layer.left);
                check(out.h == h && out.w == w, "incorrect convolution output shape");
                products += uint64_t(outputCount) * area * (layer.op == Depthwise ? 1 : in.c);
            }
            if (layer.op == Depthwise)
                check(out.c == in.c, "depth multiplier must be one");
            const size_t kernelCount = area * out.c * (layer.op == Depthwise ? 1 : in.c);
            check(products <= MaxProducts, "graph exceeds convolution budget");
            check(kernelCount + out.c <= reader.remaining() / 2, "truncated coefficients");
            std::vector<float> original(kernelCount);
            for (float& value : original)
                value = coefficient(reader);
            layer.bias.resize(out.c);
            for (float& value : layer.bias)
                value = coefficient(reader);
            packWeights(layer, in, original);
        } else {
            check(!(layer.kh || layer.kw || layer.sy || layer.sx || same), "unexpected kernel fields");
            const bool binary = layer.op == Add || layer.op == Multiply;
            check(binary || layer.b == 0, "unexpected second input");
            if (binary) {
                const Shape rhs = shape(layer.b);
                check(broadcast(in.h, rhs.h, out.h) && broadcast(in.w, rhs.w, out.w) &&
                      broadcast(in.c, rhs.c, out.c), "invalid broadcast");
            } else if (layer.op == Mean) {
                check(equal(out, {1, 1, in.c}), "invalid mean shape");
            } else if (layer.op == Resize) {
                check(out.c == in.c, "resize changed channels");
            } else {
                check(equal(out, in), "invalid unary output shape");
            }
        }
        ++model.uses[layer.a];
        if (layer.op == Add || layer.op == Multiply)
            ++model.uses[layer.b];
        model.layers.push_back(std::move(layer));
    }
    const auto& last = model.layers.back();
    check(last.op == Sigmoid && equal(last.output, {model.input.h, model.input.w, 1}),
          "expected input-sized probability mask");
    check(reader.remaining() == 0, "unexpected trailing data");
}
}

int report(int status, char *error, size_t capacity, const char *message) noexcept
{
    if (error && capacity)
        std::snprintf(error, capacity, "%s", message);
    return status;
}

int di_load(const char *path, DIModel **result, char *error, size_t capacity)
{
    if (result)
        *result = nullptr;
    if (!path || !result)
        return report(DI_INVALID_ARGUMENT, error, capacity, "missing path or result");
    try {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        check(bool(file), "cannot open model");
        const auto size = file.tellg();
        check(size >= 0 && size <= std::streamoff(MaxFileBytes), "invalid file size");
        std::vector<unsigned char> bytes(static_cast<size_t>(size));
        file.seekg(0);
        if (!bytes.empty())
            file.read(reinterpret_cast<char *>(bytes.data()), size);
        check(bool(file) && file.peek() == std::char_traits<char>::eof() && !file.bad(),
              "model changed or could not be read");
        auto model = std::make_unique<DIModel>();
        Reader reader(bytes);
        parse(reader, *model);
        *result = model.release();
        return report(DI_OK, error, capacity, "");
    } catch (const std::bad_alloc&) {
        return report(DI_EXECUTION_FAILED, error, capacity, "cannot allocate model");
    } catch (const std::exception& failure) {
        return report(DI_INVALID_MODEL, error, capacity, failure.what());
    } catch (...) {
        return report(DI_EXECUTION_FAILED, error, capacity, "cannot load model");
    }
}

void di_free(DIModel *model) { delete model; }

void di_dimensions(const DIModel *model, unsigned *height, unsigned *width)
{
    if (height)
        *height = model ? model->input.h : 0;
    if (width)
        *width = model ? model->input.w : 0;
}
