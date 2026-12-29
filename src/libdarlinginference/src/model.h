/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DARLING_INFERENCE_MODEL_H
#define DARLING_INFERENCE_MODEL_H

#include <darlinginference/inference.h>
#include <vector>

struct Shape {
    unsigned h, w, c;
    size_t size() const { return size_t(h) * w * c; }
};

enum Operation {
    Conv = 1, Depthwise, Transpose, Mean, Resize,
    Relu, HardSwish, Sigmoid, Add, Multiply
};

struct Layer {
    Operation op;
    unsigned a, b;
    Shape output;
    unsigned kh, kw, sy, sx, top, left;
    std::vector<float> weights, bias;
};

struct DIModel {
    Shape input;
    std::vector<Layer> layers;
    std::vector<unsigned> uses;
};

constexpr unsigned outputBlock = 8;
void packWeights(Layer& layer, Shape input, const std::vector<float>& original);
int report(int status, char *error, size_t capacity, const char *message) noexcept;

#endif
