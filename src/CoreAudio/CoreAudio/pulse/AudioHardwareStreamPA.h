/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef AUDIOHARDWARESTREAMPA_H
#define AUDIOHARDWARESTREAMPA_H
#include "../AudioHardwareStream.h"
#include <pulse/pulseaudio.h>
#include <CoreAudio/CoreAudioTypes.h>
#include <CoreAudio/AudioHardware.h>
#include "AudioHardwareImplPA.h"
#include "PASupport.h"
#include <atomic>
#include <functional>
#include <memory>

// The server's answer to the creation of a stream, waited for by AudioDeviceStart().
struct PAStreamStartState
{
	PASemaphore answered;
	std::atomic<bool> ready{false};
};

class AudioHardwareStreamPA : public AudioHardwareStream
{
public:
	AudioHardwareStreamPA(AudioHardwareImplPA* hw, AudioDeviceIOProc callback, void* clientData);
	~AudioHardwareStreamPA();

	void stop(/*void(^cbDone)()*/) override;
	// Whether the connection request could be made
	bool isValid() const { return m_stream && m_connected; }
	// A number no other stream of the process has
	uint32_t serial() const { return m_serial; }
	// For a caller that waits for the answer; without one, a refused stream counts as lost.
	std::shared_ptr<PAStreamStartState> startState() { m_waited = true; return m_startState; }
protected:
	void initialize();
	virtual void start();
	// Requests the buffering again, after the server moved the stream to another device.
	pa_buffer_attr m_bufferAttr = {};
	bool m_connected = false;
	void transformSignedUnsigned(AudioBufferList* abl) const;
protected:
	AudioDeviceIOProc m_callback;
	void* m_clientData;
	pa_stream* m_stream = nullptr;
	std::function<void()> m_cbDone = nullptr;
	bool m_convertSignedUnsigned = false;

	bool m_running = false;
private:
	static void stateCB(pa_stream* stream, void* self);
	static void movedCB(pa_stream* stream, void* self);
	static void underflowCB(pa_stream* stream, void* self);
	std::shared_ptr<PAStreamStartState> m_startState = std::make_shared<PAStreamStartState>();
	const uint32_t m_serial;
	bool m_waited = false;
};

#endif /* AUDIOHARDWARESTREAMPA_H */
