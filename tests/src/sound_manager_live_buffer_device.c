/* For sound_manager_live_buffer: the output unit does not start, and its render callback is handed to the test */
#include <AudioToolbox/AudioToolbox.h>
#include <mach-o/dyld-interposing.h>

AURenderCallbackStruct test_render;

static OSStatus set_property(AudioUnit unit, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement element, const void* data, UInt32 size)
{
	if (id == kAudioUnitProperty_SetRenderCallback && data && size == sizeof(test_render))
		test_render = *(const AURenderCallbackStruct*) data;
	return AudioUnitSetProperty(unit, id, scope, element, data, size);
}

static OSStatus start(AudioUnit unit)
{
	(void) unit;
	return noErr;
}

DYLD_INTERPOSE(set_property, AudioUnitSetProperty)
DYLD_INTERPOSE(start, AudioOutputUnitStart)
