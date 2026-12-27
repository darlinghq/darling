#!/usr/bin/env python3
# Runs on the host: every FFmpeg function that CoreAudio calls is in the lists of FFmpegAvailability.h.
# A function that is missing there would end the process if the host's FFmpeg lacks it.
import os
import re
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "CoreAudio")
users = {
    "ffmpegCodecsAvailable": ["AudioToolbox/AudioConverterImpl.cpp"],
    "ffmpegContainersAvailable": ["AFAVFormatComponent/AudioFileAVFormat.cpp",
                                  "AFAVFormatComponent/AudioFileFormatGeneric.cpp",
                                  "AFAVFormatComponent/AudioFileNativeFormat.cpp"],
}
# Named in messages, called only with an FFmpeg before 2015 or in disabled code, or an inline function of a header
not_called = {"avcodec_open", "avcodec_alloc_frame", "avcodec_free_frame", "avcodec_get_frame_defaults",
              "avcodec_decode_audio4", "avcodec_encode_audio2", "avio_tell"}


def read(path):
    with open(os.path.join(root, path)) as file:
        return file.read()


header = read("FFmpegAvailability.h")
failed = False
for check, files in users.items():
    body = header.split("bool " + check + "()", 1)[1].split("\n}", 1)[0]
    listed = set(re.findall(r'"(\w+)"', body))
    called = {"av_log_set_level", "av_log_set_callback"}  # the header calls the first and says why it asks for the second
    for path in files:
        called |= set(re.findall(r"\b((?:av|avio|avcodec|avformat|swr)_[a-z0-9_]+)\s*\(", read(path)))
    for name in sorted(called - not_called - listed):
        print("FAIL: %s does not ask for %s" % (check, name))
        failed = True
    for name in sorted(listed - called):
        print("FAIL: %s asks for %s, which is not called" % (check, name))
        failed = True
print("FAILED" if failed else "PASS")
sys.exit(failed)
