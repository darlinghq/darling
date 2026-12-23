#!/usr/bin/env python3
"""Host test of src/unxip/xip_extract_cpio.c on generated pbzx streams.

Usage: tests/xip-extract-cpio.py [HOST_CC]
CC_FOR_BUILD overrides HOST_CC and cc; CFLAGS_FOR_BUILD adds host flags, such as
-fsanitize=address,undefined. Needs liblzma headers; xar is replaced by the
header in tests/xip-extract-cpio.

The layout is the one darling-installer's PbzxReader reads: "pbzx", a 64-bit
chunk size, then chunks of (unpacked size, stored size, data), all big endian.
A chunk whose two sizes are equal is stored as it is.
"""

import lzma
import os
import random
import shlex
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SOURCE = Path(__file__).resolve().parent.parent
FULL = 0x1000000
cc = "cc"


def number(value):
    return struct.pack(">Q", value)


def pbzx(*chunks):
    return b"pbzx" + number(FULL) + b"".join(chunks)


def compressed(data):
    packed = lzma.compress(data)
    return number(len(data)) + number(len(packed)) + packed


def stored(data):
    return number(len(data)) + number(len(data)) + data


class XipExtractCpio(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        cls.work = Path(cls.directory.name)
        cls.program = cls.work / "xip_extract_cpio"
        subprocess.check_call(
            shlex.split(os.environ.get("CC_FOR_BUILD", cc))
            + ["-std=gnu11"]
            + shlex.split(os.environ.get("CFLAGS_FOR_BUILD", ""))
            + ["-I", str(SOURCE / "tests/xip-extract-cpio"),
               str(SOURCE / "src/unxip/xip_extract_cpio.c"),
               "-llzma", "-o", str(cls.program)])

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def run_on(self, stream, declared=None, stdout=subprocess.PIPE, call_limit=None):
        path = self.work / "Content"
        path.write_bytes(stream)
        env = dict(os.environ)
        if declared is not None:
            env["XAR_STUB_SIZE"] = str(declared)
        if call_limit is not None:
            env["XAR_STUB_CALL_LIMIT"] = str(call_limit)
        return subprocess.run([self.program, path], stdout=stdout,
                              stderr=subprocess.PIPE, env=env, timeout=60)

    def assert_extracts(self, stream, expected):
        result = self.run_on(stream)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(result.stdout == expected,
                        f"{len(result.stdout)} bytes out, {len(expected)} expected")

    def assert_fails(self, stream, message, declared=None):
        result = self.run_on(stream, declared)
        self.assertGreater(result.returncode, 0, result.stderr)
        self.assertIn(message, result.stderr)
        return result

    def test_compressed_chunks(self):
        first, second = bytes(FULL), b"second" * 1000
        self.assert_extracts(pbzx(compressed(first), compressed(second)), first + second)

    def test_short_stored_chunk(self):
        first, second = bytes(FULL), random.Random(1).randbytes(10000)
        self.assert_extracts(pbzx(compressed(first), stored(second)), first + second)

    def test_full_compressed_last_chunk(self):
        data = bytes(FULL)
        self.assert_extracts(pbzx(compressed(data)), data)

    def test_full_stored_last_chunk(self):
        data = random.Random(2).randbytes(FULL)
        self.assert_extracts(pbzx(stored(data)), data)

    def test_header_only(self):
        self.assert_fails(pbzx(), b"No chunks")

    def test_first_size_without_bit_24(self):
        self.assert_fails(b"pbzx" + number(100) + stored(b"data"), b"No chunks")

    def test_empty_compressed_chunk(self):
        self.assert_fails(pbzx(compressed(bytes(FULL)), number(100), number(0)),
                          b"Incomplete chunk")

    def test_cut_xz_stream_ending_in_footer_magic(self):
        data = random.Random(4).randbytes(3000)
        packed = lzma.compress(data)
        cut = packed[:2000] + b"YZ"
        self.assert_fails(pbzx(number(len(data)), number(len(cut)), cut), b"LZMA failure")

    def test_wrong_unpacked_size(self):
        packed = lzma.compress(b"data" * 100)
        for size in (399, 401):
            self.assert_fails(pbzx(number(size), number(len(packed)), packed),
                              b"wrong size")

    def test_equal_sizes_mean_stored(self):
        # Ambiguous in the format: this XZ stream is as long as what it unpacks to
        packed = lzma.compress(bytes(68))
        self.assertEqual(len(packed), 68)
        self.assert_extracts(pbzx(number(68), number(68), packed), packed)

    def test_ends_after_a_full_chunk_but_short_of_the_declared_size(self):
        stream = pbzx(compressed(bytes(FULL)))
        self.assert_fails(stream, b"Payload size mismatch", declared=len(stream) + 100)

    def test_data_after_the_last_chunk_is_ignored(self):
        self.assert_extracts(pbzx(stored(b"data"), b"more"), b"data")

    def test_data_after_the_last_chunk_is_drained_in_blocks(self):
        # libxar moves all it has pending on every call, so calls must not be small.
        # The stub gives at most 1000 bytes a call and fails after the limit.
        stream = pbzx(stored(b"data"), bytes(1 << 20))
        result = self.run_on(stream, call_limit=2000)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, b"data")

    def test_error_after_the_last_chunk(self):
        result = self.run_on(pbzx(stored(b"data"), bytes(1 << 20)), call_limit=50)
        self.assertGreater(result.returncode, 0)
        self.assertIn(b"XAR extraction failure", result.stderr)

    def test_declared_size_without_a_value(self):
        self.assert_fails(pbzx(stored(b"data")), b"Payload size mismatch", declared="")

    @unittest.skipUnless(os.path.exists("/dev/full"), "needs /dev/full")
    def test_write_errors(self):
        # one that only the final flush sees, and one that must stop the run at once,
        # before it reaches the broken chunk header
        for stream in (pbzx(stored(b"data")),
                       pbzx(compressed(bytes(FULL)), number(1)[:3])):
            with open("/dev/full", "wb") as full:
                result = self.run_on(stream, stdout=full)
            self.assertGreater(result.returncode, 0)
            self.assertIn(b"Write failure", result.stderr)

    def test_truncated_chunk_header(self):
        self.assert_fails(pbzx(compressed(bytes(FULL)), number(FULL)[:3]),
                          b"XAR extraction failure")

    def test_missing_stored_size(self):
        self.assert_fails(pbzx(compressed(bytes(FULL)), number(10)),
                          b"XAR extraction failure")

    def test_size_above_32_bits(self):
        # Truncated to 32 bits this size is 5, the length of the data present
        size = number((1 << 32) + 5)
        result = self.assert_fails(pbzx(size, size, b"12345"), b"XAR extraction failure")
        self.assertEqual(result.stdout, b"")

    def test_byte_after_the_xz_stream(self):
        # Zero padding after an XZ stream of 4096 bytes: the last read is one byte long
        source = random.Random(3).randbytes(5000)
        for size in range(3800, 4096):
            packed = lzma.compress(source[:size])
            if len(packed) == 4096:
                break
        self.assertEqual(len(packed), 4096)
        self.assert_fails(pbzx(number(size), number(4097), packed, b"\0"),
                          b"LZMA failure")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        cc = sys.argv.pop(1) or cc
    unittest.main()
