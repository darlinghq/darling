// The threads CoreAudio runs on its own can be suspended: a garbage collector suspends every thread of its process. The HAL
// watches the audio server from a thread once it has been used.
#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudio.h>

#include <mach/mach.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMaster };
	UInt32 size = 0;
	thread_act_array_t threads;
	mach_msg_type_number_t count;

	// thread_suspend() does not return when a thread cannot be suspended
	alarm(60);
	AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &address, 0, NULL, &size);
	sleep(2);

	for (int round = 0; round < 3; round++)
	{
		if (task_threads(mach_task_self(), &threads, &count) != KERN_SUCCESS)
			return 1;
		for (mach_msg_type_number_t i = 0; i < count; i++)
		{
			if (threads[i] != mach_thread_self() && thread_suspend(threads[i]) != KERN_SUCCESS)
				return 1;
		}
		for (mach_msg_type_number_t i = 0; i < count; i++)
		{
			if (threads[i] != mach_thread_self())
				thread_resume(threads[i]);
			mach_port_deallocate(mach_task_self(), threads[i]);
		}
		vm_deallocate(mach_task_self(), (vm_address_t) threads, count * sizeof(*threads));
	}
	printf("%u threads suspended and resumed\n", count - 1);
	return 0;
}
