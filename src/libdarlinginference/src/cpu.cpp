/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "model.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

void packWeights(Layer& layer, Shape input, const std::vector<float>& original)
{
    if (layer.op == Depthwise) {
        layer.weights = original;
        return;
    }

    const unsigned taps = layer.kh * layer.kw;
    const unsigned outputs = layer.output.c;
    const unsigned blocks = (outputs + outputBlock - 1) / outputBlock;
    layer.weights.resize(size_t(blocks) * taps * input.c * outputBlock);
    for (unsigned o = 0; o < outputs; ++o)
        for (unsigned t = 0; t < taps; ++t)
            for (unsigned c = 0; c < input.c; ++c) {
                const size_t block = ((o / outputBlock * taps + t) * input.c + c) * outputBlock;
                layer.weights[block + o % outputBlock] = original[(o * taps + t) * input.c + c];
            }
}

namespace {
struct Tensor {
    Shape shape;
    std::vector<float> values;

    // Indices come from the validated shapes and bounded kernel loops.
    size_t pixel(unsigned y, unsigned x) const { return (size_t(y) * shape.w + x) * shape.c; }
    const float *at(unsigned y, unsigned x) const { return values.data() + pixel(y, x); }
    float *at(unsigned y, unsigned x) { return values.data() + pixel(y, x); }
};

class Workers {
    using Job = void (*)(void *, unsigned, unsigned);
    std::mutex mutex;
    std::condition_variable ready, done;
    std::array<std::thread, 3> threads;
    bool stopping = false;
    bool pending[3]{};
    unsigned active = 0, height = 0, remaining = 0;
    Job job = nullptr;
    void *context = nullptr;

    void worker(unsigned index)
    {
        std::unique_lock<std::mutex> lock(mutex);
        for (;;) {
            ready.wait(lock, [&] { return stopping || pending[index]; });
            if (stopping)
                return;
            const unsigned start = height * (index + 1) / active;
            const unsigned end = height * (index + 2) / active;
            lock.unlock();
            job(context, start, end);
            lock.lock();
            pending[index] = false;
            if (--remaining == 0)
                done.notify_one();
        }
    }

    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        ready.notify_all();
        for (auto& thread : threads)
            if (thread.joinable())
                thread.join();
    }

public:
    Workers()
    {
        try {
            for (unsigned i = 0; i < threads.size(); ++i)
                threads[i] = std::thread([this, i] { worker(i); });
        } catch (...) {
            stop();
            throw;
        }
    }

    ~Workers() { stop(); }

    template <class Function>
    void run(unsigned rows, unsigned partitions, Function& function)
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            active = partitions;
            height = rows;
            remaining = partitions - 1;
            for (unsigned i = 0; i < remaining; ++i)
                pending[i] = true;
            context = &function;
            job = [](void *ptr, unsigned begin, unsigned end) {
                (*static_cast<Function *>(ptr))(begin, end);
            };
        }
        ready.notify_all();
        function(0, rows / partitions);
        std::unique_lock<std::mutex> lock(mutex);
        done.wait(lock, [&] { return remaining == 0; });
    }
};

struct Execution {
    Workers *pool;
    unsigned threads;

    template <class Function>
    void rows(unsigned height, size_t work, Function function) const
    {
        const unsigned partitions = work < 45000 ? 1 : std::min(height, threads);
        if (partitions == 1)
            function(0, height);
        else
            pool->run(height, partitions, function);
    }
};

using Float4 = float __attribute__((vector_size(16)));

Float4 load4(const float *address)
{
    Float4 value;
    std::memcpy(&value, address, sizeof(value));
    return value;
}

struct Outputs {
    Float4 low{}, high{};

    void add(float value, const float *weights)
    {
        low += value * load4(weights);
        high += value * load4(weights + 4);
    }

    void store(float *dst, const float *bias, unsigned count) const
    {
        if (count == outputBlock) {
            const Float4 left = low + load4(bias);
            const Float4 right = high + load4(bias + 4);
            std::memcpy(dst, &left, sizeof(left));
            std::memcpy(dst + 4, &right, sizeof(right));
        } else {
            for (unsigned i = 0; i < count; ++i)
                dst[i] = bias[i] + (i < 4 ? low[i] : high[i - 4]);
        }
    }
};

void pointwise(const Layer& layer, const Tensor& input, Tensor& output, const Execution& execution)
{
    const unsigned channels = input.shape.c;
    const unsigned outputs = output.shape.c;
    execution.rows(output.shape.h, output.values.size() * channels, [&](unsigned begin, unsigned end) {
        const unsigned width = output.shape.w;
        for (unsigned y = begin; y < end; ++y) {
            for (unsigned x = 0; x < width; ) {
                const float *src = input.at(y, x);
                float *dst = output.at(y, x);
                const bool pair = x + 1 < width;
                const float *weights = layer.weights.data();
                for (unsigned o = 0; o < outputs; o += outputBlock) {
                    Outputs first, second;
                    if (pair) {
                        for (unsigned c = 0; c < channels; ++c, weights += outputBlock) {
                            first.add(src[c], weights);
                            second.add(src[c + channels], weights);
                        }
                        second.store(dst + outputs + o, layer.bias.data() + o,
                                     std::min(outputBlock, outputs - o));
                    } else {
                        for (unsigned c = 0; c < channels; ++c, weights += outputBlock)
                            first.add(src[c], weights);
                    }
                    first.store(dst + o, layer.bias.data() + o, std::min(outputBlock, outputs - o));
                }
                x += pair ? 2 : 1;
            }
        }
    });
}

void convolution(const Layer& layer, const Tensor& input, Tensor& output, const Execution& execution)
{
    if (layer.kh == 1 && layer.kw == 1 && layer.sx == 1 && layer.sy == 1) {
        pointwise(layer, input, output, execution);
        return;
    }
    const unsigned channels = input.shape.c;
    const unsigned outputs = output.shape.c;
    const unsigned taps = layer.kh * layer.kw;
    execution.rows(output.shape.h, output.values.size() * taps * channels, [&](unsigned begin, unsigned end) {
        for (unsigned y = begin; y < end; ++y) {
            for (unsigned x = 0; x < output.shape.w; ++x) {
                const int startY = int(y * layer.sy) - int(layer.top);
                const int startX = int(x * layer.sx) - int(layer.left);
                const float *pixels[25]{};
                for (unsigned ky = 0; ky < layer.kh; ++ky)
                    for (unsigned kx = 0; kx < layer.kw; ++kx) {
                        const unsigned iy = unsigned(startY + int(ky));
                        const unsigned ix = unsigned(startX + int(kx));
                        if (iy < input.shape.h && ix < input.shape.w)
                            pixels[ky * layer.kw + kx] = input.at(iy, ix);
                    }
                float *dst = output.at(y, x);
                const float *weights = layer.weights.data();
                for (unsigned o = 0; o < outputs; o += outputBlock) {
                    Outputs sum;
                    for (unsigned t = 0; t < taps; ++t, weights += channels * outputBlock) {
                        const float *src = pixels[t];
                        if (src)
                            for (unsigned c = 0; c < channels; ++c)
                                sum.add(src[c], weights + c * outputBlock);
                    }
                    sum.store(dst + o, layer.bias.data() + o, std::min(outputBlock, outputs - o));
                }
            }
        }
    });
}

void depthwise(const Layer& layer, const Tensor& input, Tensor& output, const Execution& execution)
{
    const unsigned channels = input.shape.c;
    execution.rows(output.shape.h, output.values.size() * layer.kh * layer.kw, [&](unsigned begin, unsigned end) {
        for (unsigned y = begin; y < end; ++y) {
            for (unsigned x = 0; x < output.shape.w; ++x) {
                float *dst = output.at(y, x);
                std::fill_n(dst, channels, 0.0f);
                const int startY = int(y * layer.sy) - int(layer.top);
                const int startX = int(x * layer.sx) - int(layer.left);
                for (unsigned ky = 0; ky < layer.kh; ++ky)
                    for (unsigned kx = 0; kx < layer.kw; ++kx) {
                        const unsigned iy = unsigned(startY + int(ky));
                        const unsigned ix = unsigned(startX + int(kx));
                        if (iy >= input.shape.h || ix >= input.shape.w)
                            continue;
                        const float *src = input.at(iy, ix);
                        const float *weights = layer.weights.data() + (ky * layer.kw + kx) * channels;
                        unsigned c = 0;
                        for (; c + 4 <= channels; c += 4) {
                            const Float4 sum = load4(dst + c) + load4(src + c) * load4(weights + c);
                            std::memcpy(dst + c, &sum, sizeof(sum));
                        }
                        for (; c < channels; ++c)
                            dst[c] += src[c] * weights[c];
                    }
                for (unsigned c = 0; c < channels; ++c)
                    dst[c] += layer.bias[c];
            }
        }
    });
}

void transpose(const Layer& layer, const Tensor& input, Tensor& output, const Execution& execution)
{
    const unsigned channels = input.shape.c;
    execution.rows(output.shape.h, output.values.size() * channels, [&](unsigned begin, unsigned end) {
        for (unsigned y = begin; y < end; ++y)
            for (unsigned x = 0; x < output.shape.w; ++x) {
                float *dst = output.at(y, x);
                const float *src = input.at(y / 2, x / 2);
                const unsigned tap = (y % 2) * 2 + x % 2;
                for (unsigned o = 0; o < output.shape.c; o += outputBlock) {
                    const float *weights = layer.weights.data() + (o / outputBlock * 4 + tap) * channels * outputBlock;
                    if (output.shape.c == 1) {
                        float sum = 0;
                        for (unsigned c = 0; c < channels; ++c)
                            sum += src[c] * weights[c * outputBlock];
                        dst[0] = sum + layer.bias[0];
                    } else {
                        Outputs sum;
                        for (unsigned c = 0; c < channels; ++c)
                            sum.add(src[c], weights + c * outputBlock);
                        sum.store(dst + o, layer.bias.data() + o, std::min(outputBlock, output.shape.c - o));
                    }
                }
            }
    });
}

void mean(const Tensor& input, Tensor& output)
{
    const unsigned channels = input.shape.c;
    const unsigned area = input.shape.h * input.shape.w;
    for (unsigned i = 0; i < area; ++i)
        for (unsigned c = 0; c < channels; ++c)
            output.values[c] += input.values[i * channels + c];
    for (float& value : output.values)
        value /= float(area);
}

struct Sample {
    unsigned low, high;
    float fraction;
};

Sample sample(unsigned out, unsigned inputSize, unsigned outputSize)
{
    const float scale = float(inputSize) / float(outputSize);
    const float position = std::clamp((float(out) + 0.5f) * scale - 0.5f,
                                      0.0f, float(inputSize - 1));
    const unsigned low = unsigned(position);
    return {low, std::min(low + 1, inputSize - 1), position - float(low)};
}

void resize(const Tensor& input, Tensor& output, const Execution& execution)
{
    execution.rows(output.shape.h, output.values.size(), [&](unsigned begin, unsigned end) {
        for (unsigned y = begin; y < end; ++y) {
            const Sample sy = sample(y, input.shape.h, output.shape.h);
            for (unsigned x = 0; x < output.shape.w; ++x) {
                const Sample sx = sample(x, input.shape.w, output.shape.w);
                const float *tl = input.at(sy.low, sx.low);
                const float *tr = input.at(sy.low, sx.high);
                const float *bl = input.at(sy.high, sx.low);
                const float *br = input.at(sy.high, sx.high);
                float *dst = output.at(y, x);
                for (unsigned c = 0; c < output.shape.c; ++c) {
                    const float top = tl[c] + (tr[c] - tl[c]) * sx.fraction;
                    const float bottom = bl[c] + (br[c] - bl[c]) * sx.fraction;
                    dst[c] = top + (bottom - top) * sy.fraction;
                }
            }
        }
    });
}

void unary(Operation op, const Tensor& input, Tensor& output, const Execution& execution)
{
    execution.rows(output.shape.h, output.values.size(), [&](unsigned begin, unsigned end) {
        const size_t rowSize = size_t(output.shape.w) * output.shape.c;
        for (size_t i = begin * rowSize; i < end * rowSize; ++i) {
            const float value = input.values[i];
            switch (op) {
            case Relu: output.values[i] = std::max(value, 0.0f); break;
            case HardSwish: output.values[i] = value * std::clamp(value + 3, 0.0f, 6.0f) / 6; break;
            case Sigmoid: output.values[i] = 1.0f / (1.0f + std::exp(-value)); break;
            default: break;
            }
        }
    });
}

void binary(Operation op, const Tensor& left, const Tensor& right, Tensor& output,
            const Execution& execution)
{
    execution.rows(output.shape.h, output.values.size(), [&](unsigned begin, unsigned end) {
        for (unsigned y = begin; y < end; ++y) {
            for (unsigned x = 0; x < output.shape.w; ++x) {
                const float *a = left.at(left.shape.h == 1 ? 0 : y, left.shape.w == 1 ? 0 : x);
                const float *b = right.at(right.shape.h == 1 ? 0 : y, right.shape.w == 1 ? 0 : x);
                float *dst = output.at(y, x);
                for (unsigned c = 0; c < output.shape.c; ++c) {
                    const float l = a[left.shape.c == 1 ? 0 : c];
                    const float r = b[right.shape.c == 1 ? 0 : c];
                    dst[c] = op == Add ? l + r : l * r;
                }
            }
        }
    });
}
}

int di_run(const DIModel *model, const float *rgb, size_t rgb_count,
           float *mask, size_t mask_count, unsigned workers, char *error, size_t capacity)
{
    if (!model || !rgb || !mask || rgb_count != model->input.size() ||
        mask_count != rgb_count / 3 || !workers || workers > 4)
        return report(DI_INVALID_ARGUMENT, error, capacity, "invalid input, output or worker count");
    for (size_t i = 0; i < rgb_count; ++i)
        if (!(rgb[i] >= 0 && rgb[i] <= 1))
            return report(DI_INVALID_ARGUMENT, error, capacity, "expected finite RGB values in [0,1]");

    try {
        Workers *pool = nullptr;
        std::unique_lock<std::mutex> reservation;
        if (workers > 1) {
            // Reserve before starting the pool so concurrent first calls can run alone.
            static std::mutex invocation;
            reservation = std::unique_lock<std::mutex>(invocation, std::try_to_lock);
            if (reservation.owns_lock()) {
                static Workers shared;
                pool = &shared;
            } else {
                workers = 1;
            }
        }
        const Execution execution{pool, workers};
        std::vector<Tensor> tensors;
        tensors.reserve(model->layers.size() + 1);
        tensors.push_back({model->input, std::vector<float>(rgb, rgb + rgb_count)});
        auto uses = model->uses;

        auto release = [&](unsigned id) {
            if (--uses[id] == 0)
                std::vector<float>().swap(tensors[id].values);
        };
        for (const Layer& layer : model->layers) {
            const Tensor& a = tensors[layer.a];
            Tensor output{layer.output, std::vector<float>(layer.output.size())};
            switch (layer.op) {
            case Conv: convolution(layer, a, output, execution); break;
            case Depthwise: depthwise(layer, a, output, execution); break;
            case Transpose: transpose(layer, a, output, execution); break;
            case Mean: mean(a, output); break;
            case Resize: resize(a, output, execution); break;
            case Relu:
            case HardSwish:
            case Sigmoid: unary(layer.op, a, output, execution); break;
            case Add:
            case Multiply:
                binary(layer.op, a, tensors[layer.b], output, execution);
                release(layer.b);
                break;
            }
            release(layer.a);
            if (uses[tensors.size()] == 0)
                std::vector<float>().swap(output.values);
            tensors.push_back(std::move(output));
        }
        for (float value : tensors.back().values)
            if (!std::isfinite(value))
                return report(DI_EXECUTION_FAILED, error, capacity, "non-finite probability");
        std::copy_n(tensors.back().values.data(), mask_count, mask);
        return report(DI_OK, error, capacity, "");
    } catch (const std::exception& failure) {
        return report(DI_EXECUTION_FAILED, error, capacity, failure.what());
    } catch (...) {
        return report(DI_EXECUTION_FAILED, error, capacity, "inference failed");
    }
}
