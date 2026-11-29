#!/usr/bin/env python3
# Host regression test for the PipeWire audio HAL wiring. A full runtime test
# needs a real PipeWire server (see tests/guest/hal_device_list.c); this checks
# the layering that turns server nodes into CoreAudio devices:
#   pipe_client -> PWConfig -> AudioHardwareImplPW -> AudioHardwareStreamPW
# and that each device's volume and stream are bound to its own node id.
#
# usage: python3 src/libpipewire/tests/pw_audio_hal_host.py [REPO_ROOT]

import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
paths = {
    "client": root / "src/libpipewire/pipe_client.c",
    "config": root / "src/CoreAudio/CoreAudio/pipewire/PWConfig.cpp",
    "hardware": root / "src/CoreAudio/CoreAudio/pipewire/AudioHardwareImplPW.cpp",
    "stream": root / "src/CoreAudio/CoreAudio/pipewire/AudioHardwareStreamPW.cpp",
    "objects": root / "src/CoreAudio/CoreAudio/AudioHardware.cpp",
}
text = {name: path.read_text() for name, path in paths.items()}


def require(name, pattern, description):
    if not re.search(pattern, text[name], re.MULTILINE):
        raise AssertionError(f"{description} is missing from {paths[name]}")


require("client", r"int darling_pw_enumerate_audio_nodes\(", "audio node enumeration API")
require("client", r"PW_KEY_AUDIO_CHANNELS", "audio.channels property")
require("client", r"PW_KEY_AUDIO_POSITION", "audio.position property")
require("client", r"default\.audio\.sink", "default sink metadata")
require("client", r"default\.audio\.source", "default source metadata")

require("config", r"darling_pw_enumerate_audio_nodes\(", "device registry enumeration")
require("config", r"device\.nodeId = node\.id", "PipeWire node id in the device registry")
require("config", r"device\.channels = node\.channels", "real channel count in the device registry")
require("config", r"out->target_id = targetId", "stream target id from the device")
require("config", r"return device \? device->id : kPWDefaultOutputObject", "dynamic default output")
require("config", r"device\.uid == uid", "UID translation for discovered devices")

require("hardware", r"PWDeviceInfoForID\(myId\)", "role devices follow the default node")
require("hardware", r"kAudioHardwarePropertyDevices", "system device list")
require("hardware", r"devices\.push_back\(node\.id\)", "server nodes in the device list")
require("hardware", r"darling_pw_volume_open_node\(m_nodeId", "per-device volume client")
require("hardware", r"PWDefaultOutputDevice\(\)", "dynamic default output property")

require("stream", r"hw->nodeId\(\)", "stream targets the device's node")
require("objects", r"AudioHardwareImplPWDevice", "creation of a HAL object per server node")

print("pw_audio_hal: PASS")
