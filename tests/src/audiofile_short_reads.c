/*
 * AudioFileReadPacketData should return only complete variable-size packets
 * when a read callback supplies fewer bytes than requested. Run with
 * tests/avplayer-fixtures/tones-aac.m4a. Exit status 77 means the file type
 * cannot be read at all (the host's FFmpeg is missing).
 */
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    FILE *file;
    SInt64 length;
    UInt32 limit;
} Source;

static OSStatus readBytes(void *opaque, SInt64 position, UInt32 request,
                          void *buffer, UInt32 *actual)
{
    Source *source = opaque;
    *actual = 0;
    if (fseeko(source->file, position, SEEK_SET) != 0)
        return kAudioFilePositionError;
    if (request > source->limit)
        request = source->limit;
    *actual = (UInt32)fread(buffer, 1, request, source->file);
    return ferror(source->file) ? kAudioFileUnspecifiedError : noErr;
}

static SInt64 fileSize(void *opaque)
{
    return ((Source *)opaque)->length;
}

static int checkRead(AudioFileID file, const unsigned char *reference, UInt32 expectedBytes,
                     UInt32 expectedPackets, const AudioStreamPacketDescription *expected)
{
    unsigned char data[8192];
    AudioStreamPacketDescription descriptions[3];
    UInt32 size = sizeof(data), packets = 3;
    OSStatus status = AudioFileReadPacketData(file, false, &size, descriptions, 2, &packets, data);
    if ((status != noErr && status != kAudioFileEndOfFileError) || size != expectedBytes ||
        packets != expectedPackets || memcmp(data, reference, expectedBytes) != 0) {
        printf("FAIL requested 3 packets, expected %u packets and %u bytes, got %u and %u (status %d)\n",
               (unsigned)expectedPackets, (unsigned)expectedBytes, (unsigned)packets, (unsigned)size, (int)status);
        return 1;
    }
    for (UInt32 i = 0; i < packets; i++) {
        if (descriptions[i].mStartOffset != expected[i].mStartOffset ||
            descriptions[i].mDataByteSize != expected[i].mDataByteSize) {
            printf("FAIL description of packet %u\n", (unsigned)i);
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    Source source = { .file = fopen(argv[1], "rb"), .limit = UINT32_MAX };
    if (!source.file || fseeko(source.file, 0, SEEK_END) != 0)
        return 2;
    source.length = ftello(source.file);
    AudioFileID file = NULL;
    OSStatus status = AudioFileOpenWithCallbacks(&source, readBytes, NULL, fileSize, NULL,
                                                 kAudioFileM4AType, &file);
    if (status) {
        fclose(source.file);
        if (status == kAudioFileUnsupportedFileTypeError) {
            // No reader for the MPEG-4 file type, as when the host's FFmpeg is missing
            printf("SKIP cannot open the AAC fixture: unsupported file type\n");
            return 77;
        }
        printf("Cannot open AAC fixture: %d\n", (int)status);
        return 1;
    }

    unsigned char reference[8192];
    AudioStreamPacketDescription expected[3];
    UInt32 size = sizeof(reference), packets = 3;
    int result = 1;
    status = AudioFileReadPacketData(file, false, &size, expected, 2, &packets, reference);
    if (status || packets != 3 || expected[0].mStartOffset != 0 ||
        expected[0].mDataByteSize < 2 || expected[2].mDataByteSize < 2) {
        printf("FAIL reading reference packets\n");
    } else {
        UInt32 completeBytes = (UInt32)(expected[1].mStartOffset + expected[1].mDataByteSize);
        source.limit = (UInt32)expected[2].mStartOffset + expected[2].mDataByteSize / 2;
        result = checkRead(file, reference, completeBytes, 2, expected);
        source.limit = expected[0].mDataByteSize / 2;
        result |= checkRead(file, reference, 0, 0, expected);
        source.limit = UINT32_MAX;
        result |= checkRead(file, reference, size, 3, expected);
    }
    AudioFileClose(file);
    fclose(source.file);
    if (!result)
        puts("PASS complete packets on short reads");
    return result;
}
