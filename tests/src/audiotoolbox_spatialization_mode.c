// CFLAGS: -framework AudioToolbox
// AudioSetSpatializationMode is private: macOS programs import it, its parameters are unknown.
// On Darling there is no spatializer, so it must report failure rather than success.
#include <CoreAudio/CoreAudioTypes.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void) {
    void *mode = dlsym(RTLD_DEFAULT, "AudioSetSpatializationMode");
    if (!mode) {
        fprintf(stderr, "FAIL: AudioSetSpatializationMode is not exported\n");
        return 1;
    }
#ifdef DARLING
    OSStatus status = ((OSStatus (*)(void))mode)();
    if (status != kAudio_UnimplementedError) {
        fprintf(stderr, "FAIL: AudioSetSpatializationMode returned %d\n", (int)status);
        return 1;
    }
#endif
    puts("PASS");
    return 0;
}
