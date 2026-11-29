#!/usr/bin/env python3
# Host tests for the PipeWire audio property helpers. These helpers are the
# contract between the server's published node properties and CoreAudio's
# device format / default-device properties, and they deliberately do not
# depend on libpipewire so they can be tested without a running server.
#
# usage: python3 src/libpipewire/tests/pipe_audio_info_host.py [REPO_ROOT]

import ctypes
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
source = root / "src/libpipewire/pipe_audio_info.c"
header = root / "src/libpipewire/include/pipe_audio_info.h"
assert source.is_file() and header.is_file(), "PipeWire audio helpers not found"

with tempfile.TemporaryDirectory(prefix="darling-pw-audio-") as tmp:
    library = pathlib.Path(tmp) / "libpwaudio.so"
    subprocess.run(["cc", "-std=c11", "-fPIC", "-shared", "-Wall", "-Wextra",
                    "-Werror", "-I", str(source.parent / "include"),
                    str(source), "-o", str(library)], check=True)
    api = ctypes.CDLL(str(library))
    api.darling_pw_channels_from_position.argtypes = [ctypes.c_char_p]
    api.darling_pw_channels_from_position.restype = ctypes.c_uint32
    api.darling_pw_audio_channels.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
    api.darling_pw_audio_channels.restype = ctypes.c_uint32
    api.darling_pw_audio_rate.argtypes = [ctypes.c_char_p]
    api.darling_pw_audio_rate.restype = ctypes.c_uint32
    api.darling_pw_default_name.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t]
    api.darling_pw_default_name.restype = None

    # PipeWire publishes the same channel layout in two spellings: a comma
    # separated list and a spa_pod array. Both must produce a real channel
    # count, including for surround layouts.
    assert api.darling_pw_channels_from_position(b"FL,FR") == 2
    assert api.darling_pw_channels_from_position(b"[ FL FR ]") == 2
    assert api.darling_pw_channels_from_position(b"[ FL FR FC LFE RL RR ]") == 6
    assert api.darling_pw_channels_from_position(b"MONO") == 1
    assert api.darling_pw_channels_from_position(b"") == 0
    assert api.darling_pw_channels_from_position(None) == 0

    # audio.channels wins, but a missing or invalid value falls back to the
    # position list and finally to stereo, never to zero channels.
    assert api.darling_pw_audio_channels(b"6", b"FL,FR") == 6
    assert api.darling_pw_audio_channels(None, b"[ FL FR ]") == 2
    assert api.darling_pw_audio_channels(b"", b"FL,FR,FC") == 3
    assert api.darling_pw_audio_channels(b"bogus", None) == 2
    assert api.darling_pw_audio_channels(b"0", b"MONO") == 1
    assert api.darling_pw_audio_channels(None, None) == 2

    # Unusual but valid rates are passed through; absent or nonsense rates use
    # PipeWire's usual clock rate rather than the backend's old 44.1 kHz.
    assert api.darling_pw_audio_rate(b"44100") == 44100
    assert api.darling_pw_audio_rate(b"96000") == 96000
    assert api.darling_pw_audio_rate(b"123") == 48000
    assert api.darling_pw_audio_rate(None) == 48000

    for value, expected in [
        (b'{ "name": "pwt-test-sink" }', b"pwt-test-sink"),
        (b'{"name":"auto_null", "action": "copy"}', b"auto_null"),
        (b'{"action":"copy"}', b""),
        (None, b""),
    ]:
        out = ctypes.create_string_buffer(128)
        api.darling_pw_default_name(value, out, len(out))
        assert out.value == expected, (value, out.value, expected)

print("pipe_audio_info: PASS")
