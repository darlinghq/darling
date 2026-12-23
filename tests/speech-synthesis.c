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

// Speech Synthesis Manager: voices, a channel, the callbacks and their order,
// SpeechBusy, rate and pitch, and embedded commands.
// Link with -framework ApplicationServices -framework CoreServices -framework CoreFoundation.
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

static volatile int words, textDone, speechDone, syncAtWord, errors;
static volatile OSType syncMessage;
static volatile unsigned long wordPos[8];
static volatile UInt16 wordLen[8];

static void onTextDone(SpeechChannel chan, SRefCon refCon, const void **next, unsigned long *bytes, SInt32 *flags)
{
	textDone = words == 0 && !speechDone ? 1 : -1;
	*next = NULL;
}

static void onWord(SpeechChannel chan, SRefCon refCon, unsigned long pos, UInt16 len)
{
	if (words < 8) {
		wordPos[words] = pos;
		wordLen[words] = len;
	}
	words++;
}

static void onSync(SpeechChannel chan, SRefCon refCon, OSType message)
{
	syncMessage = message;
	syncAtWord = words;
}

static void onError(SpeechChannel chan, SRefCon refCon, OSErr error, long pos)
{
	if (error == badInputText)
		errors++;
}

static void onDone(SpeechChannel chan, SRefCon refCon)
{
	speechDone++;
}

static void waitForDone(int count)
{
	int i;

	for (i = 0; i < 1000 && speechDone < count; i++)
		usleep(10000);
}

int main(void)
{
	static const char text[] = "One two. [[sync 0x1234]] three";
	SInt16 count = 0;
	VoiceSpec voice;
	VoiceDescription description;
	SpeechChannel chan = NULL;
	SpeechStatusInfo status;
	Fixed value = 0;

	CHECK(sizeof(VoiceDescription) == 362);
	CHECK(CountVoices(&count) == noErr && count >= 1);
	CHECK(GetIndVoice(0, &voice) == voiceNotFound);
	CHECK(GetIndVoice(count + 1, &voice) == voiceNotFound);
	CHECK(GetIndVoice(1, &voice) == noErr);
	CHECK(GetVoiceDescription(&voice, &description, sizeof description) == noErr && description.name[0] > 0);

	CHECK(NewSpeechChannel(&voice, &chan) == noErr && chan != NULL);
	CHECK(SetSpeechRate(chan, 300 << 16) == noErr);
	CHECK(GetSpeechRate(chan, &value) == noErr && value == 300 << 16);
	CHECK(SetSpeechPitch(chan, 50 << 16) == noErr);
	CHECK(GetSpeechPitch(chan, &value) == noErr && value == 50 << 16);

	CHECK(SetSpeechInfo(chan, soTextDoneCallBack, (const void *)NewSpeechTextDoneUPP(onTextDone)) == noErr);
	CHECK(SetSpeechInfo(chan, soWordCallBack, (const void *)NewSpeechWordUPP(onWord)) == noErr);
	CHECK(SetSpeechInfo(chan, soSyncCallBack, (const void *)NewSpeechSyncUPP(onSync)) == noErr);
	CHECK(SetSpeechInfo(chan, soErrorCallBack, (const void *)NewSpeechErrorUPP(onError)) == noErr);
	CHECK(SetSpeechInfo(chan, soSpeechDoneCallBack, (const void *)NewSpeechDoneUPP(onDone)) == noErr);
	CHECK(SetSpeechInfo(chan, 'zzzz', NULL) == siUnknownInfoType);

	CHECK(SpeechBusy() == 0);
	CHECK(SpeakText(chan, text, strlen(text)) == noErr);
	CHECK(SpeechBusy() == 1);
	waitForDone(1);
	CHECK(speechDone == 1 && textDone == 1);
	CHECK(SpeechBusy() == 0);
	CHECK(words == 3);
	CHECK(wordPos[0] == 0 && wordLen[0] == 3);
	CHECK(wordPos[1] == 4 && wordLen[1] == 3);
	CHECK(wordPos[2] == 25 && wordLen[2] == 5);
	CHECK(syncMessage == 0x1234 && syncAtWord == 2);
	CHECK(errors == 0);

	CHECK(SpeakText(chan, "[[rate fast]] four", 18) == noErr);
	waitForDone(2);
	CHECK(errors == 1);

	// pause holds the channel busy until speech is continued
	CHECK(SpeakBuffer(chan, "five six", 8, kPreflightThenPause) == noErr);
	usleep(100000);
	CHECK(GetSpeechInfo(chan, soStatus, &status) == noErr && status.outputBusy && status.outputPaused);
	CHECK(SpeechBusy() == 1 && speechDone == 2);
	CHECK(SpeakBuffer(chan, "seven", 5, kNoSpeechInterrupt) == synthNotReady);
	CHECK(ContinueSpeech(chan) == noErr);
	waitForDone(3);
	CHECK(speechDone == 3);

	CHECK(SpeakText(chan, "eight nine ten", 14) == noErr);
	CHECK(StopSpeech(chan) == noErr);
	CHECK(SpeechBusy() == 0);
	waitForDone(4);
	CHECK(speechDone == 4);

	CHECK(DisposeSpeechChannel(chan) == noErr);
	CHECK(DisposeSpeechChannel(chan) == noSynthFound);

	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
