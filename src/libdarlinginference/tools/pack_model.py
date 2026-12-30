# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pack either pinned MediaPipe TFLite file without additional Python packages."""
import argparse
import hashlib
from pathlib import Path
import struct

PINS = {
    "191ac9529ae506ee0beefa6b2c945a172dab9d07d1e802a290a4e4038226658b",
    "490e9ea734313e0de10fa0cd9e3c6133e36ea4db2b7a49bde9ef019f72796b8e",
}

# BuiltinOperator values from the public TFLite schema.
ADD, POOL, CONV, DEPTHWISE, DEQUANTIZE = 0, 1, 3, 4, 6
LOGISTIC, MUL, RELU, RESIZE, CUSTOM, MEAN, HARD_SWISH = 14, 18, 19, 23, 32, 40, 117


def require(condition):
    if not condition:
        raise ValueError("unexpected source model structure")


class Table:
    """Read fields from an already hash-verified FlatBuffer."""

    def __init__(self, data, offset):
        self.data = data
        self.offset = offset
        self.vtable = offset - self.read("i", offset)
        self.vtable_size = self.read("H", self.vtable)

    def read(self, kind, offset):
        return struct.unpack_from("<" + kind, self.data, offset)[0]

    def field(self, index):
        entry = 4 + 2 * index
        if entry < self.vtable_size:
            relative = self.read("H", self.vtable + entry)
            if relative:
                return self.offset + relative
        return None

    def scalar(self, index, kind="i", default=0):
        field = self.field(index)
        return default if field is None else self.read(kind, field)

    def target(self, offset):
        return offset + self.read("I", offset)

    def table(self, index):
        return Table(self.data, self.target(self.field(index)))

    def vector(self, index):
        field = self.field(index)
        if field is None:
            return 0, 0
        start = self.target(field)
        return start + 4, self.read("I", start)

    def ints(self, index):
        start, count = self.vector(index)
        return struct.unpack_from(f"<{count}i", self.data, start)

    def bytes(self, index):
        start, count = self.vector(index)
        return self.data[start:start + count]

    def tables(self, index):
        start, count = self.vector(index)
        return [Table(self.data, self.target(start + i * 4)) for i in range(count)]


def pack_model(content):
    require(content[4:8] == b"TFL3")
    model = Table(content, struct.unpack_from("<I", content)[0])
    graph, = model.tables(2)
    require(model.scalar(0) == 3)
    codes, buffers, tensors = model.tables(1), model.tables(4), graph.tables(0)
    input_index, = graph.ints(1)
    output_index, = graph.ints(2)

    def shape(index):
        return tensors[index].ints(0)

    def image_shape(index):
        batch, h, w, c = shape(index)
        require(batch == 1 and tensors[index].scalar(1, "b") == 0)
        return h, w, c

    def constant(index, kind, size):
        tensor = tensors[index]
        require(tensor.scalar(1, "b") == kind)
        data = buffers[tensor.scalar(2)].bytes(0)
        count = size
        for dimension in shape(index):
            count *= dimension
        require(len(data) == count)
        return data

    weights = {}
    ids = {input_index: 0}
    records = []
    for op in graph.tables(3):
        opcode = codes[op.scalar(0)]
        code = max(opcode.scalar(0, "b"), opcode.scalar(3))
        args = op.ints(1)
        dst, = op.ints(2)
        if code == DEQUANTIZE:
            src, = args
            require(shape(dst) == shape(src) and tensors[dst].scalar(1, "b") == 0)
            weights[dst] = constant(src, 1, 2)
            continue

        out = image_shape(dst)
        h, w, c = image_shape(args[0])
        kh = kw = sy = sx = same = b = 0
        data = b""
        spec = op.table(4) if op.field(4) is not None else None
        if code in (CONV, DEPTHWISE, CUSTOM):
            _, kernel, bias = args
            require(shape(bias) == (out[2],))
            _, kh, kw, _ = shape(kernel)
            if code == CUSTOM:
                require(opcode.bytes(1) == b"Convolution2DTransposeBias")
                require(op.bytes(5) == struct.pack("<3I", 1, 2, 2))
                require(shape(kernel) == (out[2], 2, 2, c) and out[:2] == (h * 2, w * 2))
                kind, sy, sx = 3, 2, 2
            else:
                kind = 1 if code == CONV else 2
                fused = 3 if code == CONV else 4
                expected = (out[2], kh, kw, c) if code == CONV else (1, kh, kw, c)
                require(shape(kernel) == expected)
                if code == DEPTHWISE:
                    require(spec.scalar(3) == 1)
                require(spec.scalar(fused, "b") == 0)
                require(spec.scalar(fused + 1, default=1) == spec.scalar(fused + 2, default=1) == 1)
                padding = spec.scalar(0, "b")
                require(padding in (0, 1))
                same, sy, sx = int(padding == 0), spec.scalar(2), spec.scalar(1)
            data = weights[kernel] + weights[bias]
        elif code in (POOL, MEAN):
            kind = 4
            require(out == (1, 1, c))
            if code == POOL:
                require(len(args) == 1 and spec.scalar(0, "b") == 1 and spec.scalar(5, "b") == 0)
                require(tuple(spec.scalar(i) for i in (1, 2, 3, 4)) == (w, h, w, h))
            else:
                require(len(args) == 2 and spec.scalar(0, "B") == 1)
                require(constant(args[1], 2, 4) == struct.pack("<2i", 1, 2))
        elif code == RESIZE:
            kind = 5
            require(len(args) == 2 and spec.scalar(2, "B") == 0 and spec.scalar(3, "B") == 1)
            require(constant(args[1], 2, 4) == struct.pack("<2i", *out[:2]))
        elif code in (RELU, HARD_SWISH, LOGISTIC):
            kind = {RELU: 6, HARD_SWISH: 7, LOGISTIC: 8}[code]
            require(len(args) == 1)
        elif code in (ADD, MUL):
            kind = 9 if code == ADD else 10
            require(len(args) == 2 and spec.scalar(0, "b") == 0)
            b = ids[args[1]]
        else:
            raise ValueError(f"unsupported builtin operator {code}")
        records.append(struct.pack("<11I", kind, ids[args[0]], b, *out, kh, kw, sy, sx, same) + data)
        ids[dst] = len(records)

    require(ids[output_index] == len(records))
    return struct.pack("<4s5I", b"PSEG", 2, *image_shape(input_index), len(records)) + b"".join(records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    content = args.source.read_bytes()
    if hashlib.sha256(content).hexdigest() not in PINS:
        parser.error("input does not match either pinned publisher SHA-256")
    args.destination.write_bytes(pack_model(content))


if __name__ == "__main__":
    main()
