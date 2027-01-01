/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// Music players (MusicPlayer.h): the state of a player, which sequence it has, its position in
// beats, whether it is playing and its rate.
//
// A started player has a position that advances, scaled by the play rate through the tempo map,
// until the player is stopped, whether or not the sequence has run out of events. The clock is the
// host clock of CoreAudio.
//
// Each player has one scheduler thread, made by the first start. It looks for the earliest thing
// that is due after its cursor (an event of a track, or the end of a note that is sounding), waits
// for the host time of that beat and sends it. The tracks are read again for every beat, so edits
// made while playing take effect. Sent are: note messages (a note-on, and a note-off after the
// duration), channel messages and raw data, to the node or MIDI endpoint of the track; and user
// events, to the callback of the sequence. A track that has no destination plays on the first music
// device of the graph of the sequence. Extended notes, parameter events, AU presets and meta events
// are not sent.

#include <AudioToolbox/MusicPlayer.h>
#include <CarbonCore/MacErrors.h>
#include <CoreAudio/HostTime.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <new>
#include <system_error>
#include <thread>
#include "MusicSequenceImpl.h"

namespace
{

// Where a message goes: an audio unit, or else a MIDI endpoint.
struct Target
{
	AudioUnit unit = nullptr;
	MIDIEndpointRef endpoint = 0;

	bool valid() const { return unit || endpoint; }
	bool operator==(const Target& other) const { return unit == other.unit && endpoint == other.endpoint; }
};

// One thing to do, made while the lock is held and carried out without it: MIDI bytes for a
// target, or a user event for the callback.
struct Action
{
	Target target;
	std::vector<UInt8> bytes;
	UInt64 hostTime = 0;

	MusicSequenceUserCallback callback = nullptr;
	void* callbackData = nullptr;
	MusicSequence sequence = nullptr;
	MusicTrack track = nullptr;
	MusicTimeStamp beat = 0;
	MusicTimeStamp previousBeat = 0;
};

// The end of a note that is sounding.
struct NoteOff
{
	MusicTimeStamp beat;
	Target target;
	UInt8 status, note, velocity;
};

}

// A player: the sequence it plays and a position in beats. A stopped player stays at its position.
// A playing one advances from the anchor, the host time at which the position was last set: the
// position is where the sequence is after the seconds that passed since then, scaled by the rate.
struct OpaqueMusicPlayer
{
	OpaqueMusicSequence* sequence = nullptr;
	bool playing = false;
	MusicTimeStamp time = 0;
	UInt64 anchorHostTime = 0;
	Float64 rate = 1.0;

	// The scheduler. Events up to the cursor have been sent (the one at the cursor too, unless the
	// cursor is inclusive). Everything here is guarded by musicimpl::lock(), except sendLock and
	// generation.
	MusicTimeStamp cursor = 0;
	bool cursorInclusive = true;
	std::vector<NoteOff> noteOffs;
	std::vector<std::pair<Target, UInt8>> channels; // the targets and channels that were sent to
	std::thread thread;
	std::condition_variable wake;
	bool quit = false;
	bool deleteOnExit = false;

	// Held while messages are sent, so that stopping can send its note-offs after them. Never taken
	// while musicimpl::lock() is held by the same thread unless this one is held already.
	std::recursive_mutex sendLock;
	// Changes when the player is stopped or moved, which ends the sending of an earlier batch.
	std::atomic<unsigned> generation{0};
};

namespace
{

// The position of the player, in beats, now.
MusicTimeStamp currentTime(const OpaqueMusicPlayer* player)
{
	if (!player->playing)
		return player->time;

	const UInt64 now = AudioGetCurrentHostTime();
	const Float64 elapsed = now > player->anchorHostTime ? (now - player->anchorHostTime) / AudioGetHostClockFrequency() : 0;
	const Float64 seconds = musicimpl::secondsForBeats(player->sequence, player->time) + elapsed * player->rate;
	return musicimpl::beatsForSeconds(player->sequence, seconds);
}

// Runs f, which may allocate, and reports a failed allocation as a result code.
template <typename F>
OSStatus guarded(F f)
{
	try
	{
		return f();
	}
	catch (const std::bad_alloc&)
	{
		return kAudio_MemFullError;
	}
}

#if !defined(__ppc__) && !defined(__ppc64__)
// CoreMIDI has no PowerPC slice here, so a PowerPC player sends nothing to MIDI endpoints.
MIDIPortRef outputPort()
{
	static const MIDIPortRef port = [] {
		MIDIClientRef client = 0;
		MIDIPortRef result = 0;
		if (MIDIClientCreate(CFSTR("MusicPlayer"), nullptr, nullptr, &client) == noErr)
			MIDIOutputPortCreate(client, CFSTR("MusicPlayer"), &result);
		return result;
	}();
	return port;
}
#endif

void sendToEndpoint(const Action& action)
{
#if !defined(__ppc__) && !defined(__ppc64__)
	const size_t size = action.bytes.size();
	if (size > 0xFFFF)
		return;
	std::vector<UInt8> buffer(sizeof(MIDIPacketList) + size);
	MIDIPacketList* list = reinterpret_cast<MIDIPacketList*>(buffer.data());
	MIDIPacket* packet = MIDIPacketListInit(list);
	if (MIDIPacketListAdd(list, buffer.size(), packet, action.hostTime, size, action.bytes.data()))
		MIDISend(outputPort(), action.target.endpoint, list);
#else
	(void) action;
#endif
}

// Carries out a batch, without musicimpl::lock(), until the player is stopped or moved.
void dispatch(OpaqueMusicPlayer* player, const std::vector<Action>& actions, unsigned generation)
{
	for (const Action& action : actions)
	{
		if (player->generation != generation)
			break;
		if (action.callback)
		{
			action.callback(action.callbackData, action.sequence, action.track, action.beat,
				reinterpret_cast<const MusicEventUserData*>(action.bytes.data()), action.previousBeat, action.beat);
		}
		else if (action.target.unit)
		{
			const std::vector<UInt8>& b = action.bytes;
			if (b[0] == 0xF0 || b.size() > 3)
				MusicDeviceSysEx(action.target.unit, b.data(), static_cast<UInt32>(b.size()));
			else
				MusicDeviceMIDIEvent(action.target.unit, b[0], b.size() > 1 ? b[1] : 0, b.size() > 2 ? b[2] : 0, 0);
		}
		else
			sendToEndpoint(action);
	}
}

Action message(const Target& target, std::vector<UInt8> bytes, UInt64 hostTime)
{
	Action action;
	action.target = target;
	action.bytes = std::move(bytes);
	action.hostTime = hostTime;
	return action;
}

// The note-offs that are still to come and all-notes-off on every channel that was used, as a
// batch to send when the player is stopped or moved. Called with the lock held.
std::vector<Action> takeSilence(OpaqueMusicPlayer* player)
{
	std::vector<Action> actions;
	const UInt64 now = AudioGetCurrentHostTime();
	for (const NoteOff& off : player->noteOffs)
		actions.push_back(message(off.target, { off.status, off.note, off.velocity }, now));
	for (const std::pair<Target, UInt8>& used : player->channels)
		actions.push_back(message(used.first, { static_cast<UInt8>(0xB0 | used.second), 123, 0 }, now));
	player->noteOffs.clear();
	player->channels.clear();
	return actions;
}

// Called without the lock.
void sendSilence(OpaqueMusicPlayer* player, const std::vector<Action>& actions)
{
	std::lock_guard<std::recursive_mutex> send(player->sendLock);
	dispatch(player, actions, player->generation);
}

// The first music device of a graph, or the given node: its audio unit, if the graph is open.
AudioUnit nodeUnit(AUGraph graph, const OpaqueMusicTrack& track)
{
	AudioUnit unit = nullptr;
	if (track.destination == MusicDestination::node)
	{
		if (AUGraphNodeInfo(graph, track.destinationNode, nullptr, &unit) != noErr)
			return nullptr;
		return unit;
	}
	UInt32 count = 0;
	if (AUGraphGetNodeCount(graph, &count) != noErr)
		return nullptr;
	for (UInt32 i = 0; i < count; i++)
	{
		AUNode node = 0;
		AudioComponentDescription description = {};
		if (AUGraphGetIndNode(graph, i, &node) == noErr && AUGraphNodeInfo(graph, node, &description, &unit) == noErr
			&& description.componentType == kAudioUnitType_MusicDevice)
			return unit;
	}
	return nullptr;
}

Target targetOf(const OpaqueMusicSequence* sequence, const OpaqueMusicTrack& track)
{
	Target target;
	if (track.destination == MusicDestination::endpoint)
		target.endpoint = track.destinationEndpoint;
	else if (sequence->graph)
		target.unit = nodeUnit(sequence->graph, track);
	return target;
}

// Calls f(event, beat) for the events of a track that are due at or after the cursor, with the
// beat each one plays at next (its time plus the offset of the track, or a repetition of the looped
// section at the end of the track). Without a loop the calls are in beat order and end when f
// returns false.
template <typename F>
void forEachUpcoming(const OpaqueMusicTrack& track, MusicTimeStamp cursor, bool inclusive, F f)
{
	auto upcoming = [&](MusicTimeStamp beat) { return inclusive ? beat >= cursor : beat > cursor; };
	const MusicTimeStamp duration = track.loop.loopDuration;
	// A count of zero loops for ever; a count of one plays the section once.
	const SInt32 loops = track.loop.numberOfLoops;

	if (!(duration > 0) || loops == 1 || loops < 0)
	{
		auto it = std::partition_point(track.events.begin(), track.events.end(),
			[&](const MusicEvent& e) { return !upcoming(e.time + track.offsetTime) && !std::isnan(e.time); });
		for (; it != track.events.end() && upcoming(it->time + track.offsetTime); ++it)
		{
			if (!f(*it, it->time + track.offsetTime))
				break;
		}
		return;
	}

	const MusicTimeStamp end = musicimpl::trackLength(&track);
	const MusicTimeStamp start = std::max(0.0, end - duration);
	for (const MusicEvent& event : track.events)
	{
		const MusicTimeStamp first = event.time + track.offsetTime;
		if (upcoming(first))
		{
			f(event, first);
			continue;
		}
		if (!std::isfinite(end) || !(event.time >= start && event.time < end))
			continue;
		Float64 k = std::max(1.0, std::ceil((cursor - first) / duration));
		if (!upcoming(first + k * duration))
			k++;
		if ((loops == 0 || k < loops) && upcoming(first + k * duration))
			f(event, first + k * duration);
	}
}

// Sends nothing itself: fills actions with what is due now and moves the cursor past it. When
// nothing is due the result is false and delay is the seconds until something is. Called with the
// lock held.
bool collect(OpaqueMusicPlayer* player, std::vector<Action>& actions, Float64& delay)
{
	const OpaqueMusicSequence* sequence = player->sequence;
	const UInt64 hostNow = AudioGetCurrentHostTime();
	const Float64 frequency = AudioGetHostClockFrequency();
	const Float64 anchorSeconds = musicimpl::secondsForBeats(sequence, player->time);
	const Float64 elapsed = hostNow > player->anchorHostTime ? (hostNow - player->anchorHostTime) / frequency : 0;
	const Float64 nowSeconds = anchorSeconds + elapsed * player->rate;

	bool anySolo = false;
	for (const std::unique_ptr<OpaqueMusicTrack>& track : sequence->tracks)
		anySolo = anySolo || track->soloed;
	auto audible = [&](const OpaqueMusicTrack& track) { return !track.muted && (!anySolo || track.soloed); };

	// The earliest beat with something to do.
	bool found = false;
	MusicTimeStamp beat = 0;
	auto consider = [&](MusicTimeStamp candidate) {
		if (!std::isnan(candidate) && (!found || candidate < beat))
		{
			beat = candidate;
			found = true;
		}
	};
	auto scan = [&](const OpaqueMusicTrack& track) {
		forEachUpcoming(track, player->cursor, player->cursorInclusive, [&](const MusicEvent&, MusicTimeStamp t) {
			consider(t);
			return false;
		});
	};
	scan(sequence->tempoTrack);
	for (const std::unique_ptr<OpaqueMusicTrack>& track : sequence->tracks)
	{
		if (audible(*track))
			scan(*track);
	}
	for (const NoteOff& off : player->noteOffs)
		consider(off.beat);

	delay = 1;
	if (!found)
		return false;
	const Float64 seconds = musicimpl::secondsForBeats(sequence, beat);
	if (!(seconds <= nowSeconds))
	{
		delay = (seconds - nowSeconds) / player->rate;
		return false;
	}

	const Float64 ticks = (seconds - anchorSeconds) / player->rate * frequency;
	const UInt64 hostTime = ticks >= 0 && ticks < 9e18 ? player->anchorHostTime + static_cast<UInt64>(ticks) : hostNow;

	// The ends of notes go before whatever starts at the same beat.
	for (auto it = player->noteOffs.begin(); it != player->noteOffs.end();)
	{
		if (it->beat <= beat)
		{
			actions.push_back(message(it->target, { it->status, it->note, it->velocity }, hostTime));
			it = player->noteOffs.erase(it);
		}
		else
			++it;
	}

	const MusicTimeStamp previous = std::min(player->cursor, beat);
	bool sent = false;
	auto emit = [&](OpaqueMusicTrack& track, bool isTempoTrack) {
		Target target;
		bool resolved = false;
		forEachUpcoming(track, player->cursor, player->cursorInclusive, [&](const MusicEvent& event, MusicTimeStamp t) {
			if (t != beat)
				return t < beat;
			sent = true;
			if (event.type == kMusicEventType_User)
			{
				if (sequence->userCallback)
				{
					Action action;
					action.bytes = event.data;
					action.callback = sequence->userCallback;
					action.callbackData = sequence->userCallbackData;
					action.sequence = player->sequence;
					action.track = &track;
					action.beat = beat;
					action.previousBeat = previous;
					actions.push_back(std::move(action));
				}
				return true;
			}
			if (isTempoTrack)
				return true;
			if (!resolved)
			{
				target = targetOf(sequence, track);
				resolved = true;
			}
			if (!target.valid())
				return true;

			std::vector<UInt8> bytes;
			if (event.type == kMusicEventType_MIDINoteMessage)
			{
				MIDINoteMessage note;
				std::memcpy(&note, event.data.data(), sizeof(note));
				const UInt8 channel = note.channel & 0x0F;
				bytes = { static_cast<UInt8>(0x90 | channel), note.note, note.velocity };
				player->noteOffs.push_back({ beat + note.duration, target, static_cast<UInt8>(0x80 | channel),
					note.note, note.releaseVelocity });
			}
			else if (event.type == kMusicEventType_MIDIChannelMessage)
			{
				MIDIChannelMessage midi;
				std::memcpy(&midi, event.data.data(), sizeof(midi));
				bytes = { midi.status, midi.data1, midi.data2 };
				// Program change and channel pressure have one data byte.
				if ((midi.status & 0xE0) == 0xC0)
					bytes.pop_back();
			}
			else if (event.type == kMusicEventType_MIDIRawData)
			{
				const size_t header = offsetof(MIDIRawData, data);
				if (event.data.size() > header)
					bytes.assign(event.data.begin() + header, event.data.end());
			}
			if (bytes.empty())
				return true;

			if (bytes[0] >= 0x80 && bytes[0] < 0xF0)
			{
				const std::pair<Target, UInt8> used(target, bytes[0] & 0x0F);
				if (std::find(player->channels.begin(), player->channels.end(), used) == player->channels.end())
					player->channels.push_back(used);
			}
			actions.push_back(message(target, std::move(bytes), hostTime));
			return true;
		});
	};
	emit(player->sequence->tempoTrack, true);
	for (const std::unique_ptr<OpaqueMusicTrack>& track : sequence->tracks)
	{
		if (audible(*track))
			emit(*track, false);
	}

	// A beat that only ends notes leaves the cursor, which no event has reached.
	if (sent)
	{
		player->cursor = beat;
		player->cursorInclusive = false;
	}
	return true;
}

void run(OpaqueMusicPlayer* player)
{
	// The longest sleep, so that edits of the tracks are noticed.
	const Float64 longestWait = 0.01;

	for (;;)
	{
		std::unique_lock<std::recursive_mutex> send(player->sendLock);
		std::unique_lock<std::mutex> state(musicimpl::lock());
		if (player->quit)
			break;
		if (!player->playing)
		{
			send.unlock();
			player->wake.wait(state);
			continue;
		}

		std::vector<Action> actions;
		Float64 delay = longestWait;
		bool due = false;
		try
		{
			due = collect(player, actions, delay);
		}
		catch (const std::bad_alloc&)
		{
			// Try again after the wait.
		}
		if (due)
		{
			const unsigned generation = player->generation;
			state.unlock();
			dispatch(player, actions, generation);
			send.unlock();
			// Lets a caller that waits to stop the player in when events are due without a pause.
			std::this_thread::yield();
			continue;
		}
		send.unlock();
		delay = delay > 0 ? std::min(delay, longestWait) : longestWait;
		player->wake.wait_for(state, std::chrono::duration<Float64>(delay));
	}

	if (player->deleteOnExit)
		delete player;
}

// Makes the graph of the sequence ready to play, when a track plays through it.
OSStatus prepareGraph(OpaqueMusicPlayer* player)
{
	AUGraph graph = nullptr;
	bool owned = false;
	{
		std::lock_guard<std::mutex> guard(musicimpl::lock());
		OpaqueMusicSequence* sequence = player->sequence;
		if (!sequence)
			return kAudioToolboxErr_NoSequence;
		bool needed = false;
		for (const std::unique_ptr<OpaqueMusicTrack>& track : sequence->tracks)
			needed = needed || (!track->events.empty() && track->destination != MusicDestination::endpoint);
		if (!needed)
			return noErr;
		OSStatus status = musicimpl::graphOf(sequence, &graph);
		if (status != noErr)
			return status;
		owned = sequence->graphOwned;
	}

	AudioComponentDescription dynamics = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	Boolean open = false;
	AUGraphIsOpen(graph, &open);
	if (owned && !open && !AudioComponentFindNext(nullptr, &dynamics))
	{
		// There is no dynamics processor unit here, and a graph with a unit that is missing cannot
		// be opened: the music device of the default graph then feeds the output directly.
		AUNode synth = 0, output = 0, unused = 0;
		UInt32 count = 0;
		AUGraphGetNodeCount(graph, &count);
		for (UInt32 i = 0; i < count; i++)
		{
			AUNode node = 0;
			AudioComponentDescription description = {};
			if (AUGraphGetIndNode(graph, i, &node) != noErr || AUGraphNodeInfo(graph, node, &description, nullptr) != noErr)
				continue;
			if (description.componentType == kAudioUnitType_MusicDevice)
				synth = node;
			else if (description.componentType == kAudioUnitType_Output)
				output = node;
			else
				unused = node;
		}
		if (synth && output && unused && AUGraphRemoveNode(graph, unused) == noErr)
			AUGraphConnectNodeInput(graph, synth, 0, output, 0);
	}

	OSStatus status = AUGraphOpen(graph);
	if (status != noErr)
		return status;
	status = AUGraphInitialize(graph);
	if (status != noErr)
		return status;
	// A destination that cannot be started (no audio output) is kAudioToolboxErr_InvalidPlayerState (observed
	// on macOS 26.7.3).
	return AUGraphStart(graph) == noErr ? noErr : kAudioToolboxErr_InvalidPlayerState;
}

// Makes the current position the anchor, as a playing player must when its rate or position change.
void reanchor(OpaqueMusicPlayer* player, MusicTimeStamp time)
{
	player->time = time;
	player->anchorHostTime = AudioGetCurrentHostTime();
}

}

OSStatus NewMusicPlayer(MusicPlayer* outPlayer)
{
	if (!outPlayer)
		return kAudio_ParamError;

	OpaqueMusicPlayer* player = new (std::nothrow) OpaqueMusicPlayer;
	if (!player)
		return kAudio_MemFullError;

	*outPlayer = player;
	return noErr;
}

OSStatus DisposeMusicPlayer(MusicPlayer inPlayer)
{
	if (!inPlayer)
		return kAudio_ParamError;

	std::vector<Action> silence;
	bool fromScheduler = false;
	std::thread thread;
	{
		std::lock_guard<std::mutex> guard(musicimpl::lock());
		if (inPlayer->sequence)
			inPlayer->sequence->playerCount--;
		inPlayer->sequence = nullptr;
		inPlayer->playing = false;
		inPlayer->quit = true;
		inPlayer->generation++;
		silence = takeSilence(inPlayer);
		thread = std::move(inPlayer->thread);
		inPlayer->wake.notify_all();
	}
	sendSilence(inPlayer, silence);

	// The callback of the sequence may dispose the player: its thread then deletes it.
	fromScheduler = thread.get_id() == std::this_thread::get_id();
	if (fromScheduler)
	{
		inPlayer->deleteOnExit = true;
		thread.detach();
		return noErr;
	}
	if (thread.joinable())
		thread.join();
	delete inPlayer;
	return noErr;
}

OSStatus MusicPlayerSetSequence(MusicPlayer inPlayer, MusicSequence inSequence)
{
	if (!inPlayer)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	// A sequence cannot be set while the player is playing: kAudioToolboxErr_InvalidPlayerState (observed on
	// macOS 26.7.3). A NULL sequence removes the sequence (the header allows it).
	if (inPlayer->playing)
		return kAudioToolboxErr_InvalidPlayerState;

	if (inPlayer->sequence)
		inPlayer->sequence->playerCount--;
	inPlayer->sequence = inSequence;
	if (inSequence)
		inSequence->playerCount++;
	// QUIRK: setting a sequence, or none, puts the time back to zero. Evidence: black-box observation on
	// macOS 26.7.3, tier 2. Test: tests/src/audiotoolbox_music_player.c, "setting a sequence".
	inPlayer->time = 0;
	return noErr;
}

OSStatus MusicPlayerGetSequence(MusicPlayer inPlayer, MusicSequence* outSequence)
{
	if (!inPlayer || !outSequence)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	*outSequence = inPlayer->sequence;
	if (!inPlayer->sequence)
		return kAudioToolboxErr_NoSequence;
	return noErr;
}

OSStatus MusicPlayerSetTime(MusicPlayer inPlayer, MusicTimeStamp inTime)
{
	// The time is not range checked: a time below zero or not a number is accepted (observed on macOS 26.7.3).
	if (!inPlayer)
		return kAudio_ParamError;

	std::vector<Action> silence;
	{
		std::lock_guard<std::mutex> guard(musicimpl::lock());

		// A playing player continues from the new time.
		reanchor(inPlayer, inTime);
		inPlayer->cursor = inTime;
		inPlayer->cursorInclusive = true;
		if (inPlayer->playing)
		{
			inPlayer->generation++;
			silence = takeSilence(inPlayer);
			inPlayer->wake.notify_all();
		}
	}
	sendSilence(inPlayer, silence);
	return noErr;
}

OSStatus MusicPlayerGetTime(MusicPlayer inPlayer, MusicTimeStamp* outTime)
{
	if (!inPlayer || !outTime)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	return guarded([&] { *outTime = currentTime(inPlayer); return noErr; });
}

OSStatus MusicPlayerPreroll(MusicPlayer inPlayer)
{
	if (!inPlayer)
		return kAudio_ParamError;

	// Opens, initializes and starts the graph the sequence plays through. A player with no sequence is
	// kAudioToolboxErr_NoSequence (observed on macOS 26.7.3 and 10.14.4).
	return guarded([&] { return prepareGraph(inPlayer); });
}

OSStatus MusicPlayerStart(MusicPlayer inPlayer)
{
	if (!inPlayer)
		return kAudio_ParamError;

	// A player with no sequence is kAudioToolboxErr_NoSequence (observed on macOS 26.7.3 and 10.14.4); starting a
	// player that is already playing is noErr and changes nothing (observed on 26.7.3).
	{
		std::lock_guard<std::mutex> guard(musicimpl::lock());
		if (!inPlayer->sequence)
			return kAudioToolboxErr_NoSequence;
		if (inPlayer->playing)
			return noErr;
	}
	const OSStatus status = guarded([&] { return prepareGraph(inPlayer); });
	if (status != noErr)
		return status;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	if (!inPlayer->sequence)
		return kAudioToolboxErr_NoSequence;
	if (inPlayer->playing)
		return noErr;

	if (!inPlayer->thread.joinable())
	{
		try
		{
			inPlayer->thread = std::thread(run, inPlayer);
		}
		catch (const std::system_error&)
		{
			return kAudio_MemFullError;
		}
	}
	inPlayer->cursor = inPlayer->time;
	inPlayer->cursorInclusive = true;
	inPlayer->playing = true;
	reanchor(inPlayer, inPlayer->time);
	inPlayer->wake.notify_all();
	return noErr;
}

OSStatus MusicPlayerStop(MusicPlayer inPlayer)
{
	if (!inPlayer)
		return kAudio_ParamError;

	std::vector<Action> silence;
	const OSStatus status = guarded([&]() -> OSStatus {
		std::lock_guard<std::mutex> guard(musicimpl::lock());
		// A player with no sequence is kAudioToolboxErr_NoSequence here too (observed on macOS 26.7.3 and 10.14.4).
		if (!inPlayer->sequence)
			return kAudioToolboxErr_NoSequence;
		if (!inPlayer->playing)
			return noErr;

		// The player stays where it got to.
		inPlayer->time = currentTime(inPlayer);
		inPlayer->playing = false;
		inPlayer->generation++;
		silence = takeSilence(inPlayer);
		inPlayer->wake.notify_all();
		return noErr;
	});
	sendSilence(inPlayer, silence);
	return status;
}

OSStatus MusicPlayerIsPlaying(MusicPlayer inPlayer, Boolean* outIsPlaying)
{
	if (!inPlayer || !outIsPlaying)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	*outIsPlaying = inPlayer->playing;
	return noErr;
}

OSStatus MusicPlayerSetPlayRateScalar(MusicPlayer inPlayer, Float64 inScaleRate)
{
	// The rate must be greater than zero (not zero, not negative, not a number): kAudio_ParamError otherwise
	// (observed on macOS 26.7.3); an infinite rate is accepted there.
	if (!inPlayer || !(inScaleRate > 0))
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	// A playing player keeps its position and goes on at the new rate.
	return guarded([&] {
		reanchor(inPlayer, currentTime(inPlayer));
		inPlayer->rate = inScaleRate;
		inPlayer->wake.notify_all();
		return noErr;
	});
}

OSStatus MusicPlayerGetPlayRateScalar(MusicPlayer inPlayer, Float64* outScaleRate)
{
	if (!inPlayer || !outScaleRate)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	*outScaleRate = inPlayer->rate;
	return noErr;
}

OSStatus MusicPlayerGetHostTimeForBeats(MusicPlayer inPlayer, MusicTimeStamp inBeats, UInt64* outHostTime)
{
	if (!inPlayer || !outHostTime)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	// Only a playing player has a host time for a beat, and none for a beat before the beat it started
	// at: kAudioToolboxErr_InvalidPlayerState for a player that is not playing and kAudio_ParamError for a beat
	// before the start (observed on macOS 26.7.3, which moves the start when the time or the rate of a playing
	// player is set).
	if (!inPlayer->playing)
		return kAudioToolboxErr_InvalidPlayerState;
	if (inBeats < inPlayer->time)
		return kAudio_ParamError;

	return guarded([&]() -> OSStatus {
		const Float64 seconds = (musicimpl::secondsForBeats(inPlayer->sequence, inBeats)
			- musicimpl::secondsForBeats(inPlayer->sequence, inPlayer->time)) / inPlayer->rate;
		// QUIRK: a beat whose host time is not a number or does not fit in 64 bits (infinity, NaN, 1e15 beats) is
		// not refused: the number of ticks since the start is then -2^63 as an x86 conversion gives it, and the
		// host time is the start plus that. Evidence: black-box observation on macOS 26.7.3 x86_64, tier 2.
		// Test: tests/src/audiotoolbox_music_player_host_time.c, "beats that do not fit".
		const Float64 ticks = seconds * AudioGetHostClockFrequency();
		const UInt64 offset = (ticks >= -9223372036854775808.0 && ticks < 9223372036854775808.0)
			? static_cast<UInt64>(static_cast<SInt64>(ticks)) : 0x8000000000000000ull;
		*outHostTime = inPlayer->anchorHostTime + offset;
		return noErr;
	});
}

OSStatus MusicPlayerGetBeatsForHostTime(MusicPlayer inPlayer, UInt64 inHostTime, MusicTimeStamp* outBeats)
{
	if (!inPlayer || !outBeats)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	// As for the host time of a beat, with kAudio_ParamError for a host time before the start.
	if (!inPlayer->playing)
		return kAudioToolboxErr_InvalidPlayerState;
	if (inHostTime < inPlayer->anchorHostTime)
		return kAudio_ParamError;

	return guarded([&] {
		const Float64 elapsed = (inHostTime - inPlayer->anchorHostTime) / AudioGetHostClockFrequency();
		*outBeats = musicimpl::beatsForSeconds(inPlayer->sequence,
			musicimpl::secondsForBeats(inPlayer->sequence, inPlayer->time) + elapsed * inPlayer->rate);
		return noErr;
	});
}
