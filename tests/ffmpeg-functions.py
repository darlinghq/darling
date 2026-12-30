#!/usr/bin/env python3
# Runs on the host: every FFmpeg function that a framework calls is in the lists of its availability check.
# A function that is missing there would end the process if the host's FFmpeg lacks it.
import os
import re
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
audio = "CoreAudio/"
video = "frameworks/VideoToolbox/src/"
media = "frameworks/AVFoundation/src/"
# (file with the check, its name, files that rely on it)
checks = [
    (audio + "FFmpegAvailability.h", "ffmpegCodecsAvailable", [audio + "AudioToolbox/AudioConverterImpl.cpp"]),
    (audio + "FFmpegAvailability.h", "ffmpegContainersAvailable",
     [audio + "AFAVFormatComponent/AudioFileAVFormat.cpp", audio + "AFAVFormatComponent/AudioFileFormatGeneric.cpp",
      audio + "AFAVFormatComponent/AudioFileNativeFormat.cpp"]),
    (video + "VTSessions.c", "VTFFmpegAvailable", [video + "VTSessions.c", video + "VTCompressionSession.c"]),
    (video + "VTPixelTransferSession.c", "scaler_available", [video + "VTPixelTransferSession.c"]),
    (media + "AVAssetWriterMux.c", "ffmpeg_available", [media + "AVAssetWriterMux.c"]),
    (media + "AVPlaybackEngine.m", "ffmpeg_available", [media + "AVPlaybackEngine.m"]),
]
# Named in messages, called only with an FFmpeg before 2015 or in disabled code, or an inline function of a header
not_called = {"avcodec_open", "avcodec_alloc_frame", "avcodec_free_frame", "avcodec_get_frame_defaults",
              "avcodec_decode_audio4", "avcodec_encode_audio2", "avio_tell", "av_q2d"}
# In the lists on purpose, see CoreAudio/FFmpegAvailability.h
also_listed = {"av_log_set_callback"}


def read(path):
    with open(os.path.join(root, path)) as file:
        return file.read()


failed = False
for source, check, files in checks:
    body = re.search(r"bool " + check + r"\((?:void)?\)\n\{(.*?)\n\}", read(source), re.S) or \
        re.search(r"int " + check + r"\((?:void)?\)\n\{(.*?)\n\}", read(source), re.S)
    listed = set(re.findall(r'"(\w+)"', body.group(1)))
    called = set(also_listed)
    if source.endswith("FFmpegAvailability.h"):
        called.add("av_log_set_level")
    # The other checks ask for libswscale as a whole.
    prefixes = "av|avio|avcodec|avformat|swr" + ("|sws" if any(name.startswith("sws_") for name in listed) else "")
    for path in files:
        called |= set(re.findall(r"\b((?:" + prefixes + r")_[A-Za-z0-9_]+)\s*\(", read(path)))
    for name in sorted(called - not_called - listed):
        print("FAIL: %s in %s does not ask for %s" % (check, source, name))
        failed = True
    for name in sorted(listed - called):
        print("FAIL: %s in %s asks for %s, which is not called" % (check, source, name))
        failed = True
print("FAILED" if failed else "PASS")
sys.exit(failed)
