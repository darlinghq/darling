/*
 This file is part of Darling.

 Copyright (C) 2019, 2026 Lubos Dolezel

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


#include <SpeechSynthesis/SpeechSynthesis.h>
#include <CoreServices/CoreServices.h>
#include <errno.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

/*
 * The Speech Synthesis Manager without a synthesizer: no audio is produced. An utterance is played as a
 * timed simulation on its own thread, which takes about as long as speech at the channel's rate and calls
 * the channel's callbacks in order. A backend that renders audio would replace the waits in play().
 */

#define PROPERTY(name, value) const CFStringRef name = CFSTR(value)
PROPERTY(kSpeechNoEndingProsody, "NoEndingProsody");
PROPERTY(kSpeechNoSpeechInterrupt, "NoSpeechInterrupt");
PROPERTY(kSpeechPreflightThenPause, "PreflightThenPause");
PROPERTY(kSpeechStatusProperty, "stat");
PROPERTY(kSpeechErrorsProperty, "erro");
PROPERTY(kSpeechInputModeProperty, "inpt");
PROPERTY(kSpeechCharacterModeProperty, "char");
PROPERTY(kSpeechNumberModeProperty, "nmbr");
PROPERTY(kSpeechRateProperty, "rate");
PROPERTY(kSpeechPitchBaseProperty, "pbas");
PROPERTY(kSpeechPitchModProperty, "pmod");
PROPERTY(kSpeechVolumeProperty, "volm");
PROPERTY(kSpeechSynthesizerInfoProperty, "vers");
PROPERTY(kSpeechRecentSyncProperty, "sync");
PROPERTY(kSpeechPhonemeSymbolsProperty, "phsy");
PROPERTY(kSpeechCurrentVoiceProperty, "cvox");
PROPERTY(kSpeechCommandDelimiterProperty, "dlim");
PROPERTY(kSpeechResetProperty, "rset");
PROPERTY(kSpeechOutputToFileURLProperty, "opaf");
PROPERTY(kSpeechRefConProperty, "refc");
PROPERTY(kSpeechTextDoneCallBack, "tdcb");
PROPERTY(kSpeechSpeechDoneCallBack, "sdcb");
PROPERTY(kSpeechSyncCallBack, "sycb");
PROPERTY(kSpeechPhonemeCallBack, "phcb");
PROPERTY(kSpeechErrorCFCallBack, "ercf");
PROPERTY(kSpeechWordCFCallBack, "wdcf");
PROPERTY(kSpeechModeText, "TEXT");
PROPERTY(kSpeechModePhoneme, "PHON");
PROPERTY(kSpeechModeNormal, "NORM");
PROPERTY(kSpeechModeLiteral, "LTRL");
PROPERTY(kSpeechStatusOutputBusy, "OutputBusy");
PROPERTY(kSpeechStatusOutputPaused, "OutputPaused");
PROPERTY(kSpeechStatusNumberOfCharactersLeft, "NumberOfCharactersLeft");
PROPERTY(kSpeechStatusPhonemeCode, "PhonemeCode");
PROPERTY(kSpeechErrorCount, "Count");
PROPERTY(kSpeechErrorOldest, "OldestCode");
PROPERTY(kSpeechErrorOldestCharacterOffset, "OldestCharacterOffset");
PROPERTY(kSpeechErrorNewest, "NewestCode");
PROPERTY(kSpeechErrorNewestCharacterOffset, "NewestCharacterOffset");
PROPERTY(kSpeechSynthesizerInfoIdentifier, "Identifier");
PROPERTY(kSpeechSynthesizerInfoVersion, "Version");
PROPERTY(kSpeechCommandPrefix, "Prefix");
PROPERTY(kSpeechCommandSuffix, "Suffix");
PROPERTY(kSpeechVoiceCreator, "Creator");
PROPERTY(kSpeechVoiceID, "ID");
PROPERTY(kSpeechErrorCallbackSpokenString, "SpokenString");
PROPERTY(kSpeechErrorCallbackCharacterOffset, "CharacterOffset");
// SetSpeechProperty and CopySpeechProperty refuse the new property keys, and nothing
// reads the new dictionary keys. "TUNE" is stored as an input mode but does not
// change playback. Values are those of macOS 26.7.3.
// Test: tests/src/speech_synthesis_constants.c
PROPERTY(kSpeechAudioGraphProperty, "augr");
PROPERTY(kSpeechAudioOutputFormatProperty, "asbd");
PROPERTY(kSpeechAudioUnitProperty, "aunt");
PROPERTY(kSpeechDictionaryAbbreviations, "Abbreviations");
PROPERTY(kSpeechDictionaryEntryPhonemes, "Phonemes");
PROPERTY(kSpeechDictionaryEntrySpelling, "Spelling");
PROPERTY(kSpeechDictionaryLocaleIdentifier, "LocaleIdentifier");
PROPERTY(kSpeechDictionaryModificationDate, "ModificationDate");
PROPERTY(kSpeechDictionaryPronunciations, "Pronunciations");
PROPERTY(kSpeechModeTune, "TUNE");
PROPERTY(kSpeechOutputChannelMapProperty, "chnm");
PROPERTY(kSpeechOutputToAudioDeviceProperty, "opad");
PROPERTY(kSpeechOutputToExtAudioFileProperty, "opax");
PROPERTY(kSpeechOutputToFileDescriptorProperty, "opfd");
PROPERTY(kSpeechPhonemeInfoExample, "Example");
PROPERTY(kSpeechPhonemeInfoHiliteEnd, "HiliteEnd");
PROPERTY(kSpeechPhonemeInfoHiliteStart, "HiliteStart");
PROPERTY(kSpeechPhonemeInfoOpcode, "Opcode");
PROPERTY(kSpeechPhonemeInfoSymbol, "Symbol");
PROPERTY(kSpeechPhonemeOptionsProperty, "popt");
PROPERTY(kSpeechSynthExtensionProperty, "xtnd");
PROPERTY(kSpeechSynthesizerInfoManufacturer, "Manufacturer");
#undef PROPERTY

#define SYNTH_CREATOR ((OSType)'Dsim')
#define FIXED(x) ((Fixed)((x) * 65536.0))

struct voice {
	OSType id;
	const char *name;
	const char *comment;
	SInt16 gender;
	Fixed pitch;
};

static const struct voice voices[] = {
	{ 1, "Voice One", "Timed speech simulation without audio output", kFemale, FIXED(56) },
	{ 2, "Voice Two", "Timed speech simulation without audio output", kMale, FIXED(44) },
};
#define VOICE_COUNT ((SInt16)(sizeof voices / sizeof voices[0]))
#define DEFAULT_RATE FIXED(180)

struct settings {
	Fixed rate, pitch, pitchMod, volume;
	OSType inputMode, characterMode, numberMode;
	DelimiterInfo delimiters;
};

struct callbacks {
	SpeechTextDoneProcPtr textDone;
	SpeechDoneProcPtr speechDone;
	SpeechSyncProcPtr sync;
	SpeechErrorProcPtr error;
	SpeechPhonemeProcPtr phoneme;
	SpeechWordProcPtr word;
	SpeechErrorCFProcPtr errorCF;
	SpeechWordCFProcPtr wordCF;
};

enum event_kind { EVENT_WORD, EVENT_SYNC, EVENT_SILENCE, EVENT_SETTING, EVENT_ERROR };

struct event {
	enum event_kind kind;
	long pos, length;
	bool sentenceEnd;
	OSType setting;      /* which command an EVENT_SETTING carries */
	int relative;        /* -1, 0 (absolute) or 1 */
	double number;
	OSType value;        /* sync message or mode */
	DelimiterInfo delimiters;
};

struct text {
	UniChar *chars;
	long length;
	struct event *events;
	long count, capacity;
};

struct channel;

struct utterance {
	struct channel *channel;
	struct text text;
	CFStringRef string;      /* the spoken string, made when a CF callback needs it */
	long charsLeft;
	SInt16 phonemeCode;
	bool superseded;         /* replaced or disposed: no more callbacks */
	bool stopped, stopAtWord, stopAtSentence;
	bool paused, pauseAtWord, pauseAtSentence;
};

struct channel {
	SpeechChannelRecord record;  /* first: a SpeechChannel points here */
	struct settings settings;
	struct callbacks callbacks;
	SRefCon refCon;
	const struct voice *voice;
	OSType recentSync;
	SpeechErrorInfo errors;
	CFDictionaryRef pronunciations;
	struct utterance *current;   /* what SpeechBusy counts */
	bool disposed;
	int workers;
	struct channel *next;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static struct channel *channels;
static struct channel *stringChannel;  /* SpeakString's own channel */

static const struct voice *findVoice(const VoiceSpec *spec)
{
	int i;

	if (spec == NULL || spec->creator != SYNTH_CREATOR)
		return NULL;
	for (i = 0; i < VOICE_COUNT; i++)
		if (voices[i].id == spec->id)
			return &voices[i];
	return NULL;
}

static void resetSettings(struct channel *ch)
{
	ch->settings.rate = DEFAULT_RATE;
	ch->settings.pitch = ch->voice->pitch;
	ch->settings.pitchMod = FIXED(6);
	ch->settings.volume = FIXED(1);
	ch->settings.inputMode = modeText;
	ch->settings.characterMode = modeNormal;
	ch->settings.numberMode = modeNormal;
	memcpy(ch->settings.delimiters.startDelimiter, "[[", 2);
	memcpy(ch->settings.delimiters.endDelimiter, "]]", 2);
}

/* Called with the lock held. */
static struct channel *findChannel(SpeechChannel chan)
{
	struct channel *ch;

	for (ch = channels; ch != NULL; ch = ch->next)
		if (&ch->record == chan)
			return ch;
	return NULL;
}

/* Locks, and returns the channel; unlocks again and returns NULL for an invalid one. */
static struct channel *lockChannel(SpeechChannel chan)
{
	struct channel *ch;

	pthread_mutex_lock(&lock);
	ch = findChannel(chan);
	if (ch == NULL)
		pthread_mutex_unlock(&lock);
	return ch;
}

/* ------------------------------------------------------------------ */
/* Parsing text and embedded commands                                  */

static bool isSpace(UniChar c)
{
	return c == ' ' || (c >= '\t' && c <= '\r') || c == 0x3000 || c == 0x2028 || c == 0x2029;
}

static bool isWordChar(UniChar c)
{
	if (c < 0x80)
		return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
	return !isSpace(c) && !(c >= 0x2010 && c <= 0x206f);
}

static long delimiterLength(const Byte delimiter[2])
{
	return delimiter[0] == 0 ? 0 : (delimiter[1] == 0 ? 1 : 2);
}

static bool matches(const UniChar *chars, long length, long at, const Byte delimiter[2])
{
	long i, n = delimiterLength(delimiter);

	if (n == 0 || at + n > length)
		return false;
	for (i = 0; i < n; i++)
		if (chars[at + i] != delimiter[i])
			return false;
	return true;
}

static struct event *addEvent(struct text *t, enum event_kind kind, long pos)
{
	struct event *e;

	if (t->count == t->capacity) {
		long capacity = t->capacity ? t->capacity * 2 : 16;
		struct event *events = realloc(t->events, capacity * sizeof *events);

		if (events == NULL)
			return NULL;
		t->events = events;
		t->capacity = capacity;
	}
	e = &t->events[t->count++];
	memset(e, 0, sizeof *e);
	e->kind = kind;
	e->pos = pos;
	return e;
}

/* The next white-space separated token of a command, as ASCII. */
static bool nextToken(const UniChar *chars, long *at, long end, char *token, size_t size)
{
	size_t n = 0;

	while (*at < end && isSpace(chars[*at]))
		(*at)++;
	while (*at < end && !isSpace(chars[*at])) {
		if (chars[*at] >= 0x80 || n + 1 >= size)
			return false;
		token[n++] = (char)chars[(*at)++];
	}
	token[n] = 0;
	return n != 0;
}

static bool parseNumber(const char *token, struct event *e)
{
	char *end;

	e->relative = token[0] == '+' ? 1 : token[0] == '-' ? -1 : 0;
	if (e->relative != 0)
		token++;
	if ((token[0] < '0' || token[0] > '9') && token[0] != '.')
		return false;
	e->number = strtod(token, &end);
	return *end == 0;
}

/* A 32-bit message: hexadecimal (0x or $), decimal, or four characters that may be quoted. */
static bool parseOSType(const char *token, OSType *value)
{
	char *end;
	size_t n = strlen(token);

	if (token[0] == '$' || (token[0] == '0' && (token[1] == 'x' || token[1] == 'X'))) {
		const char *digits = token + (token[0] == '$' ? 1 : 2);

		*value = (OSType)strtoul(digits, &end, 16);
		return *digits != 0 && *end == 0;
	}
	if (token[0] >= '0' && token[0] <= '9') {
		*value = (OSType)strtoul(token, &end, 10);
		if (*end == 0)
			return true;
	}
	if (n == 6 && (token[0] == '\'' || token[0] == '"') && token[5] == token[0]) {
		token++;
		n = 4;
	}
	if (n != 4)
		return false;
	*value = (OSType)(UInt8)token[0] << 24 | (OSType)(UInt8)token[1] << 16
		| (OSType)(UInt8)token[2] << 8 | (UInt8)token[3];
	return true;
}

static bool parseDelimiter(const char *token, Byte delimiter[2])
{
	OSType value;
	size_t n = strlen(token);

	if ((token[0] == '$' || (token[0] == '0' && token[1] == 'x')) && parseOSType(token, &value)) {
		delimiter[0] = value > 0xff ? (Byte)(value >> 8) : (Byte)value;
		delimiter[1] = value > 0xff ? (Byte)value : 0;
		return true;
	}
	if (n < 1 || n > 2)
		return false;
	delimiter[0] = token[0];
	delimiter[1] = n == 2 ? token[1] : 0;
	return true;
}

/* One command, between separators. Returns false on a syntax error. */
static bool parseCommand(struct text *t, long at, long end, DelimiterInfo *delimiters)
{
	char name[8], argument[32], second[32];
	struct event e, *added;
	long start = at;

	while (at < end && isSpace(t->chars[at]))
		at++;
	if (at == end)
		return true;
	if (!nextToken(t->chars, &at, end, name, sizeof name))
		return false;
	if (strcmp(name, "cmnt") == 0 || strcmp(name, "ctxt") == 0 || strcmp(name, "xtnd") == 0)
		return true;

	memset(&e, 0, sizeof e);
	e.kind = EVENT_SETTING;
	e.pos = start;
	if (strlen(name) != 4)
		return false;
	e.setting = (OSType)(UInt8)name[0] << 24 | (OSType)(UInt8)name[1] << 16
		| (OSType)(UInt8)name[2] << 8 | (UInt8)name[3];
	if (!nextToken(t->chars, &at, end, argument, sizeof argument)) {
		if (e.setting != soReset)
			return false;
		argument[0] = 0;
	}

	switch (e.setting) {
	case soRate:
	case soPitchBase:
	case soPitchMod:
	case soVolume:
		if (!parseNumber(argument, &e))
			return false;
		break;
	case 'slnc':
		if (!parseNumber(argument, &e) || e.relative != 0)
			return false;
		e.kind = EVENT_SILENCE;
		break;
	case soRecentSync:
		if (!parseOSType(argument, &e.value))
			return false;
		e.kind = EVENT_SYNC;
		break;
	case soReset:
		if (argument[0] != 0 && !parseNumber(argument, &e))
			return false;
		break;
	case 'emph':
		return strcmp(argument, "+") == 0 || strcmp(argument, "-") == 0;
	case soInputMode:
		if (strcmp(argument, "TEXT") != 0 && strcmp(argument, "PHON") != 0 && strcmp(argument, "TUNE") != 0)
			return false;
		parseOSType(argument, &e.value);
		break;
	case soCharacterMode:
	case soNumberMode:
		if (strcmp(argument, "NORM") != 0 && strcmp(argument, "LTRL") != 0)
			return false;
		parseOSType(argument, &e.value);
		break;
	case soCommandDelimiter:
		if (!nextToken(t->chars, &at, end, second, sizeof second)
				|| !parseDelimiter(argument, e.delimiters.startDelimiter)
				|| !parseDelimiter(second, e.delimiters.endDelimiter))
			return false;
		*delimiters = e.delimiters;
		break;
	case soSynthType:
	case 'mode':
		return true;
	default:
		return false;
	}
	if (nextToken(t->chars, &at, end, second, sizeof second))
		return false;
	added = addEvent(t, e.kind, e.pos);
	if (added != NULL)
		*added = e;
	return true;
}

static void parseText(struct text *t, DelimiterInfo delimiters)
{
	long at = 0, lastWord = -1;

	while (at < t->length) {
		if (matches(t->chars, t->length, at, delimiters.startDelimiter)) {
			Byte endDelimiter[2] = { delimiters.endDelimiter[0], delimiters.endDelimiter[1] };
			long start = at + delimiterLength(delimiters.startDelimiter), end = start, command, i;

			while (end < t->length && !matches(t->chars, t->length, end, endDelimiter))
				end++;
			if (end == t->length) {
				addEvent(t, EVENT_ERROR, at);
				return;
			}
			for (command = i = start; i <= end; i++) {
				if (i == end || t->chars[i] == ';') {
					if (!parseCommand(t, command, i, &delimiters))
						addEvent(t, EVENT_ERROR, command);
					command = i + 1;
				}
			}
			at = end + delimiterLength(endDelimiter);
		} else if (isSpace(t->chars[at])) {
			at++;
		} else {
			long start = at, end, first, last, i;
			bool sentenceEnd = false;

			for (end = at + 1; end < t->length && !isSpace(t->chars[end])
					&& !matches(t->chars, t->length, end, delimiters.startDelimiter); end++)
				;
			for (first = start; first < end && !isWordChar(t->chars[first]); first++)
				;
			for (last = end; last > first && !isWordChar(t->chars[last - 1]); last--)
				;
			for (i = first < end ? last : start; i < end; i++)
				if (t->chars[i] == '.' || t->chars[i] == '!' || t->chars[i] == '?')
					sentenceEnd = true;
			if (first < end) {
				struct event *e = addEvent(t, EVENT_WORD, first);

				if (e != NULL) {
					e->length = last - first;
					e->sentenceEnd = sentenceEnd;
					lastWord = t->count - 1;
				}
			} else if (sentenceEnd && lastWord >= 0) {
				t->events[lastWord].sentenceEnd = true;
			}
			at = end;
		}
	}
}

static void freeText(struct text *t)
{
	free(t->chars);
	free(t->events);
	memset(t, 0, sizeof *t);
}

/* Copies bytes, one character each, so that positions are byte offsets. */
static bool loadBytes(struct text *t, const void *buffer, unsigned long bytes)
{
	const UInt8 *p = buffer;
	unsigned long i;

	memset(t, 0, sizeof *t);
	if (bytes > 0x10000000)
		return false;
	t->chars = malloc((bytes ? bytes : 1) * sizeof *t->chars);
	if (t->chars == NULL)
		return false;
	t->length = bytes;
	for (i = 0; i < bytes; i++)
		t->chars[i] = p[i];
	return true;
}

static bool loadString(struct text *t, CFStringRef string)
{
	CFIndex length = CFStringGetLength(string);

	memset(t, 0, sizeof *t);
	t->chars = malloc((length ? length : 1) * sizeof *t->chars);
	if (t->chars == NULL)
		return false;
	t->length = length;
	CFStringGetCharacters(string, CFRangeMake(0, length), t->chars);
	return true;
}

/* ------------------------------------------------------------------ */
/* Playback                                                            */

static UInt64 nanoseconds(void)
{
	mach_timebase_info_data_t timebase;

	mach_timebase_info(&timebase);
	return mach_absolute_time() * timebase.numer / timebase.denom;
}

static bool finished(const struct utterance *u)
{
	return u->superseded || u->stopped || u->channel->disposed;
}

/* Waits for the given time of unpaused output. Called and returns with the lock held. */
static void waitFor(struct utterance *u, UInt64 remaining)
{
	while (!finished(u)) {
		struct timespec ts;
		UInt64 before, spent;

		if (u->paused) {
			pthread_cond_wait(&changed, &lock);
			continue;
		}
		if (remaining == 0)
			return;
		ts.tv_sec = remaining / 1000000000u;
		ts.tv_nsec = remaining % 1000000000u;
		before = nanoseconds();
		pthread_cond_timedwait_relative_np(&changed, &lock, &ts);
		spent = nanoseconds() - before;
		remaining = spent < remaining ? remaining - spent : 0;
	}
}

static double clamp(double value, double low, double high)
{
	return value < low ? low : value > high ? high : value;
}

static Fixed adjust(Fixed value, const struct event *e, double low, double high)
{
	double current = value / 65536.0;
	double result = e->relative ? current + e->relative * e->number : e->number;

	return FIXED(clamp(result, low, high));
}

static void applySetting(struct channel *ch, const struct event *e)
{
	struct settings *s = &ch->settings;

	switch (e->setting) {
	case soRate: s->rate = adjust(s->rate, e, 1, 32767); break;
	case soPitchBase: s->pitch = adjust(s->pitch, e, 0, 127); break;
	case soPitchMod: s->pitchMod = adjust(s->pitchMod, e, 0, 127); break;
	case soVolume: s->volume = adjust(s->volume, e, 0, 1); break;
	case soInputMode: s->inputMode = e->value; break;
	case soCharacterMode: s->characterMode = e->value; break;
	case soNumberMode: s->numberMode = e->value; break;
	case soCommandDelimiter: s->delimiters = e->delimiters; break;
	case soReset: resetSettings(ch); break;
	}
}

static CFStringRef spokenString(struct utterance *u)
{
	if (u->string == NULL)
		u->string = CFStringCreateWithCharacters(NULL, u->text.chars, u->text.length);
	return u->string;
}

static CFNumberRef number(long value)
{
	return CFNumberCreate(NULL, kCFNumberLongType, &value);
}

static void setNumber(CFMutableDictionaryRef dictionary, CFStringRef key, long value)
{
	CFNumberRef n = number(value);

	CFDictionarySetValue(dictionary, key, n);
	CFRelease(n);
}

static CFMutableDictionaryRef newDictionary(void)
{
	return CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

/* The callbacks below are entered with the lock held and call the client without it. */

static void reportError(struct utterance *u, OSErr error, long pos)
{
	struct channel *ch = u->channel;
	struct callbacks cb = ch->callbacks;
	SRefCon refCon = ch->refCon;
	CFErrorRef cfError = NULL;

	if (ch->errors.count == 0) {
		ch->errors.oldest = error;
		ch->errors.oldPos = pos;
	}
	ch->errors.newest = error;
	ch->errors.newPos = pos;
	if (ch->errors.count < 0x7fff)
		ch->errors.count++;
	if (cb.errorCF != NULL) {
		CFMutableDictionaryRef info = newDictionary();

		setNumber(info, kSpeechErrorCallbackCharacterOffset, pos);
		if (spokenString(u) != NULL)
			CFDictionarySetValue(info, kSpeechErrorCallbackSpokenString, u->string);
		cfError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, error, info);
		CFRelease(info);
	}
	pthread_mutex_unlock(&lock);
	if (cb.error != NULL)
		cb.error(&ch->record, refCon, error, pos);
	if (cfError != NULL) {
		cb.errorCF(&ch->record, refCon, cfError);
		CFRelease(cfError);
	}
	pthread_mutex_lock(&lock);
}

static void reportWord(struct utterance *u, long pos, long length)
{
	struct channel *ch = u->channel;
	struct callbacks cb = ch->callbacks;
	SRefCon refCon = ch->refCon;
	CFStringRef string = cb.wordCF != NULL ? spokenString(u) : NULL;

	pthread_mutex_unlock(&lock);
	if (cb.word != NULL)
		cb.word(&ch->record, refCon, pos, length > 0xffff ? 0xffff : length);
	if (string != NULL)
		cb.wordCF(&ch->record, refCon, string, CFRangeMake(pos, length));
	pthread_mutex_lock(&lock);
}

static void reportPhonemes(struct utterance *u, long pos, long length);
static CFStringRef copyPhonemes(const struct text *t, CFDictionaryRef dictionary);

static void play(struct utterance *u)
{
	struct channel *ch = u->channel;

	while (!finished(u)) {
		const void *next = NULL;
		unsigned long nextBytes = 0;
		SInt32 flags = 0;
		long i;

		u->charsLeft = u->text.length;
		/* The text has been taken in: the client may queue the buffer that follows it. */
		if (ch->callbacks.textDone != NULL) {
			SpeechTextDoneProcPtr textDone = ch->callbacks.textDone;
			SRefCon refCon = ch->refCon;

			pthread_mutex_unlock(&lock);
			textDone(&ch->record, refCon, &next, &nextBytes, &flags);
			pthread_mutex_lock(&lock);
		}

		for (i = 0; i < u->text.count; i++) {
			const struct event *e = &u->text.events[i];

			waitFor(u, 0);
			if (finished(u))
				return;
			switch (e->kind) {
			case EVENT_WORD:
				u->charsLeft = u->text.length - e->pos;
				reportWord(u, e->pos, e->length);
				reportPhonemes(u, e->pos, e->length);
				/* one word takes 1/rate minutes, the rate being words per minute */
				waitFor(u, (UInt64)(60e9 * 65536.0 / (ch->settings.rate > 0 ? ch->settings.rate : DEFAULT_RATE)));
				if (u->stopAtWord || (u->stopAtSentence && e->sentenceEnd)) {
					u->stopped = true;
					return;
				}
				if (u->pauseAtWord || (u->pauseAtSentence && e->sentenceEnd)) {
					u->pauseAtWord = u->pauseAtSentence = false;
					u->paused = true;
				}
				break;
			case EVENT_SYNC: {
				SpeechSyncProcPtr sync = ch->callbacks.sync;
				SRefCon refCon = ch->refCon;

				ch->recentSync = e->value;
				if (sync != NULL) {
					pthread_mutex_unlock(&lock);
					sync(&ch->record, refCon, e->value);
					pthread_mutex_lock(&lock);
				}
				break;
			}
			case EVENT_SILENCE:
				waitFor(u, (UInt64)(clamp(e->number, 0, 3600000) * 1e6));
				break;
			case EVENT_SETTING:
				applySetting(ch, e);
				break;
			case EVENT_ERROR:
				reportError(u, badInputText, e->pos);
				break;
			}
		}
		u->charsLeft = 0;

		if (next == NULL || nextBytes == 0 || finished(u))
			return;
		freeText(&u->text);
		if (u->string != NULL) {
			CFRelease(u->string);
			u->string = NULL;
		}
		if (!loadBytes(&u->text, next, nextBytes))
			return;
		parseText(&u->text, ch->settings.delimiters);
	}
}

static void freeUtterance(struct utterance *u)
{
	freeText(&u->text);
	if (u->string != NULL)
		CFRelease(u->string);
	free(u);
}

static void freeChannel(struct channel *ch)
{
    if (ch->pronunciations != NULL)
        CFRelease(ch->pronunciations);
    free(ch);
}

static void *worker(void *context)
{
	struct utterance *u = context;
	struct channel *ch = u->channel;

	pthread_mutex_lock(&lock);
	play(u);
	if (ch->current == u)
		ch->current = NULL;
	if (!u->superseded && !ch->disposed && ch->callbacks.speechDone != NULL) {
		SpeechDoneProcPtr done = ch->callbacks.speechDone;
		SRefCon refCon = ch->refCon;

		pthread_mutex_unlock(&lock);
		done(&ch->record, refCon);
		pthread_mutex_lock(&lock);
	}
	freeUtterance(u);
	if (--ch->workers == 0 && ch->disposed)
		freeChannel(ch);
	pthread_mutex_unlock(&lock);
	return NULL;
}

/* Replaces what the channel is saying. Takes over the text. Called with the lock held. */
static OSErr speak(struct channel *ch, struct text *text, CFStringRef string, SInt32 flags)
{
	struct utterance *u;
	pthread_attr_t attributes;
	pthread_t thread;
	int error;

	if ((flags & kNoSpeechInterrupt) && ch->current != NULL) {
		freeText(text);
		return synthNotReady;
	}
	if (ch->current != NULL) {
		ch->current->superseded = true;
		ch->current = NULL;
		pthread_cond_broadcast(&changed);
	}
	if (text->length == 0) {
		freeText(text);
		return noErr;
	}
	u = calloc(1, sizeof *u);
	if (u == NULL) {
		freeText(text);
		return memFullErr;
	}
	u->channel = ch;
	u->text = *text;
	u->string = string != NULL ? CFStringCreateCopy(NULL, string) : NULL;
	u->charsLeft = text->length;
	u->paused = (flags & kPreflightThenPause) != 0;
	parseText(&u->text, ch->settings.delimiters);

	pthread_attr_init(&attributes);
	pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
	error = pthread_create(&thread, &attributes, worker, u);
	pthread_attr_destroy(&attributes);
	if (error != 0) {
		freeUtterance(u);
		return memFullErr;
	}
	ch->workers++;
	ch->current = u;
	return noErr;
}

/* Called with the lock held. */
static struct channel *newChannel(const struct voice *voice)
{
	struct channel *ch = calloc(1, sizeof *ch);

	if (ch == NULL)
		return NULL;
	ch->voice = voice;
	resetSettings(ch);
	ch->next = channels;
	channels = ch;
	return ch;
}

/* ------------------------------------------------------------------ */
/* Voices                                                              */

NumVersion SpeechManagerVersion(void)
{
	NumVersion version = { 0 };

	version.majorRev = 3;
	version.stage = finalStage;
	return version;
}

OSErr MakeVoiceSpec(OSType creator, OSType id, VoiceSpec *voice)
{
	if (voice == NULL)
		return paramErr;
	voice->creator = creator;
	voice->id = id;
	return noErr;
}

OSErr CountVoices(SInt16 *numVoices)
{
	if (numVoices == NULL)
		return paramErr;
	*numVoices = VOICE_COUNT;
	return noErr;
}

OSErr GetIndVoice(SInt16 index, VoiceSpec *voice)
{
	if (voice == NULL)
		return paramErr;
	if (index < 1 || index > VOICE_COUNT)
		return voiceNotFound;
	return MakeVoiceSpec(SYNTH_CREATOR, voices[index - 1].id, voice);
}

static void pascalString(unsigned char *to, size_t capacity, const char *from)
{
	size_t n = strlen(from);

	if (n > capacity)
		n = capacity;
	to[0] = n;
	memcpy(to + 1, from, n);
}

OSErr GetVoiceDescription(const VoiceSpec *voice, VoiceDescription *info, long infoLength)
{
	const struct voice *v = findVoice(voice);
	VoiceDescription description;

	if (v == NULL)
		return voiceNotFound;
	if (info == NULL)
		return noErr;
	if (infoLength < 0)
		return paramErr;
	memset(&description, 0, sizeof description);
	description.length = sizeof description;
	description.voice = *voice;
	description.version = 1;
	pascalString(description.name, 63, v->name);
	pascalString(description.comment, 255, v->comment);
	description.gender = v->gender;
	description.age = 30;
	/* script, language and region 0: Roman, English, US */
	memcpy(info, &description, (size_t)infoLength < sizeof description ? (size_t)infoLength : sizeof description);
	return noErr;
}

OSErr GetVoiceInfo(const VoiceSpec *voice, OSType selector, void *voiceInfo)
{
	if (voiceInfo == NULL)
		return paramErr;
	if (findVoice(voice) == NULL)
		return voiceNotFound;
	if (selector != soVoiceDescription)
		return siUnknownInfoType;  /* these voices have no file for soVoiceFile */
	return GetVoiceDescription(voice, voiceInfo, sizeof(VoiceDescription));
}

/* ------------------------------------------------------------------ */
/* Channels and speaking                                               */

OSErr NewSpeechChannel(VoiceSpec *voice, SpeechChannel *chan)
{
	const struct voice *v = &voices[0];
	struct channel *ch;

	if (chan == NULL)
		return paramErr;
	*chan = NULL;
	if (voice != NULL && (v = findVoice(voice)) == NULL)
		return voiceNotFound;
	pthread_mutex_lock(&lock);
	ch = newChannel(v);
	pthread_mutex_unlock(&lock);
	if (ch == NULL)
		return memFullErr;
	*chan = &ch->record;
	return noErr;
}

OSErr DisposeSpeechChannel(SpeechChannel chan)
{
	struct channel *ch = lockChannel(chan), **link;

	if (ch == NULL)
		return noSynthFound;
	for (link = &channels; *link != ch; link = &(*link)->next)
		;
	*link = ch->next;
	if (ch == stringChannel)
		stringChannel = NULL;
	ch->disposed = true;
	ch->current = NULL;
	pthread_cond_broadcast(&changed);
	if (ch->workers == 0)
		freeChannel(ch);
	pthread_mutex_unlock(&lock);
	return noErr;
}

OSErr SpeakString(ConstStr255Param textToBeSpoken)
{
	struct text text;
	OSErr result;

	if (!loadBytes(&text, textToBeSpoken != NULL ? textToBeSpoken + 1 : NULL,
			textToBeSpoken != NULL ? textToBeSpoken[0] : 0))
		return memFullErr;
	pthread_mutex_lock(&lock);
	if (stringChannel == NULL)
		stringChannel = newChannel(&voices[0]);
	if (stringChannel == NULL) {
		freeText(&text);
		result = memFullErr;
	} else {
		result = speak(stringChannel, &text, NULL, 0);
	}
	pthread_mutex_unlock(&lock);
	return result;
}

OSErr SpeakBuffer(SpeechChannel chan, const void *textBuf, unsigned long textBytes, SInt32 controlFlags)
{
	struct channel *ch;
	struct text text;
	OSErr result;

	if (textBuf == NULL && textBytes != 0)
		return paramErr;
	if (!loadBytes(&text, textBuf, textBytes))
		return memFullErr;
	ch = lockChannel(chan);
	if (ch == NULL) {
		freeText(&text);
		return noSynthFound;
	}
	result = speak(ch, &text, NULL, controlFlags);
	pthread_mutex_unlock(&lock);
	return result;
}

OSErr SpeakText(SpeechChannel chan, const void *textBuf, unsigned long textBytes)
{
	return SpeakBuffer(chan, textBuf, textBytes, 0);
}

static bool optionSet(CFDictionaryRef options, CFStringRef key)
{
	CFTypeRef value = options != NULL ? CFDictionaryGetValue(options, key) : NULL;

	return value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID() && CFBooleanGetValue(value);
}

OSErr SpeakCFString(SpeechChannel chan, CFStringRef aString, CFDictionaryRef options)
{
	struct channel *ch;
	struct text text;
	SInt32 flags = 0;
	OSErr result;

	if (aString == NULL)
		return paramErr;
	if (optionSet(options, kSpeechNoSpeechInterrupt))
		flags |= kNoSpeechInterrupt;
	if (optionSet(options, kSpeechPreflightThenPause))
		flags |= kPreflightThenPause;
	if (!loadString(&text, aString))
		return memFullErr;
	ch = lockChannel(chan);
	if (ch == NULL) {
		freeText(&text);
		return noSynthFound;
	}
	result = speak(ch, &text, aString, flags);
	pthread_mutex_unlock(&lock);
	return result;
}

OSErr StopSpeechAt(SpeechChannel chan, SInt32 whereToStop)
{
	struct channel *ch;

	if (whereToStop < kImmediate || whereToStop > kEndOfSentence)
		return paramErr;
	ch = lockChannel(chan);
	if (ch == NULL)
		return noSynthFound;
	if (ch->current != NULL) {
		/* a paused channel reaches no boundary, so it stops at once */
		if (whereToStop == kImmediate || ch->current->paused) {
			ch->current->stopped = true;
			ch->current = NULL;
		} else if (whereToStop == kEndOfWord) {
			ch->current->stopAtWord = true;
		} else {
			ch->current->stopAtSentence = true;
		}
		pthread_cond_broadcast(&changed);
	}
	pthread_mutex_unlock(&lock);
	return noErr;
}

OSErr StopSpeech(SpeechChannel chan)
{
	return StopSpeechAt(chan, kImmediate);
}

OSErr PauseSpeechAt(SpeechChannel chan, SInt32 whereToPause)
{
	struct channel *ch;

	if (whereToPause < kImmediate || whereToPause > kEndOfSentence)
		return paramErr;
	ch = lockChannel(chan);
	if (ch == NULL)
		return noSynthFound;
	if (ch->current != NULL) {
		if (whereToPause == kImmediate)
			ch->current->paused = true;
		else if (whereToPause == kEndOfWord)
			ch->current->pauseAtWord = true;
		else
			ch->current->pauseAtSentence = true;
		pthread_cond_broadcast(&changed);
	}
	pthread_mutex_unlock(&lock);
	return noErr;
}

OSErr ContinueSpeech(SpeechChannel chan)
{
	struct channel *ch = lockChannel(chan);

	if (ch == NULL)
		return noSynthFound;
	if (ch->current != NULL) {
		ch->current->paused = ch->current->pauseAtWord = ch->current->pauseAtSentence = false;
		pthread_cond_broadcast(&changed);
	}
	pthread_mutex_unlock(&lock);
	return noErr;
}

SInt16 SpeechBusy(void)
{
	struct channel *ch;
	SInt16 busy = 0;

	pthread_mutex_lock(&lock);
	for (ch = channels; ch != NULL; ch = ch->next)
		if (ch->current != NULL)  /* paused channels included */
			busy++;
	pthread_mutex_unlock(&lock);
	return busy;
}

/* Only the channels of this process are known. */
SInt16 SpeechBusySystemWide(void)
{
	return SpeechBusy();
}

/* ------------------------------------------------------------------ */
/* Channel information                                                 */

static OSErr setVoice(struct channel *ch, const VoiceSpec *spec)
{
	const struct voice *v = findVoice(spec);

	if (v == NULL)
		return spec->creator != SYNTH_CREATOR ? incompatibleVoice : voiceNotFound;
	ch->voice = v;
	ch->settings.pitch = v->pitch;
	return noErr;
}

/* Called with the lock held. */
static OSErr setInfo(struct channel *ch, OSType selector, const void *info)
{
	struct settings *s = &ch->settings;

	/* these take the value itself in the pointer */
	switch (selector) {
	case soRefCon: ch->refCon = (SRefCon)(uintptr_t)info; return noErr;
	case soCurrentA5: return noErr;
	case soTextDoneCallBack: ch->callbacks.textDone = (SpeechTextDoneProcPtr)info; return noErr;
	case soSpeechDoneCallBack: ch->callbacks.speechDone = (SpeechDoneProcPtr)info; return noErr;
	case soSyncCallBack: ch->callbacks.sync = (SpeechSyncProcPtr)info; return noErr;
	case soErrorCallBack: ch->callbacks.error = (SpeechErrorProcPtr)info; return noErr;
	case soPhonemeCallBack: ch->callbacks.phoneme = (SpeechPhonemeProcPtr)info; return noErr;
	case soWordCallBack: ch->callbacks.word = (SpeechWordProcPtr)info; return noErr;
	case soReset: resetSettings(ch); return noErr;
	case soRate:
	case soPitchBase:
	case soPitchMod:
	case soVolume:
	case soInputMode:
	case soCharacterMode:
	case soNumberMode:
	case soCommandDelimiter:
	case soCurrentVoice:
		break;
	default:
		return siUnknownInfoType;
	}

	if (info == NULL)
		return paramErr;
	switch (selector) {
	case soRate: {
		Fixed rate = *(const Fixed *)info;

		if (rate <= 0)
			return paramErr;
		s->rate = rate;
		break;
	}
	case soPitchBase:
		s->pitch = *(const Fixed *)info;
		break;
	case soPitchMod:
		s->pitchMod = *(const Fixed *)info;
		break;
	case soVolume: {
		Fixed volume = *(const Fixed *)info;

		if (volume < 0 || volume > FIXED(1))
			return paramErr;
		s->volume = volume;
		break;
	}
	case soInputMode: {
		OSType mode = *(const OSType *)info;

		if (mode != modeText && mode != modePhonemes && mode != modeTune)
			return paramErr;
		s->inputMode = mode;
		break;
	}
	case soCharacterMode:
	case soNumberMode: {
		OSType mode = *(const OSType *)info;

		if (mode != modeNormal && mode != modeLiteral)
			return paramErr;
		*(selector == soCharacterMode ? &s->characterMode : &s->numberMode) = mode;
		break;
	}
	case soCommandDelimiter:
		/* two empty delimiters turn embedded commands off */
		s->delimiters = *(const DelimiterInfo *)info;
		break;
	case soCurrentVoice:
		return setVoice(ch, info);
	}
	return noErr;
}

OSErr SetSpeechInfo(SpeechChannel chan, OSType selector, const void *speechInfo)
{
	struct channel *ch = lockChannel(chan);
	OSErr result;

	if (ch == NULL)
		return noSynthFound;
	result = setInfo(ch, selector, speechInfo);
	pthread_mutex_unlock(&lock);
	return result;
}

/* Called with the lock held. */
static OSErr getInfo(struct channel *ch, OSType selector, void *info)
{
	const struct settings *s = &ch->settings;

	if (info == NULL)
		return paramErr;
	switch (selector) {
	case soStatus: {
		SpeechStatusInfo *status = info;

		status->outputBusy = ch->current != NULL;
		status->outputPaused = ch->current != NULL && ch->current->paused;
		status->inputBytesLeft = ch->current != NULL ? ch->current->charsLeft : 0;
		status->phonemeCode = ch->current != NULL ? ch->current->phonemeCode : 0;
		break;
	}
	case soErrors:
		/* reading the errors clears them */
		*(SpeechErrorInfo *)info = ch->errors;
		memset(&ch->errors, 0, sizeof ch->errors);
		break;
	case soSynthType: {
		SpeechVersionInfo *version = info;

		version->synthType = kTextToSpeechSynthType;
		version->synthSubType = SYNTH_CREATOR;
		version->synthManufacturer = SYNTH_CREATOR;
		version->synthFlags = 0;
		version->synthVersion = SpeechManagerVersion();
		break;
	}
	case soRate: *(Fixed *)info = s->rate; break;
	case soPitchBase: *(Fixed *)info = s->pitch; break;
	case soPitchMod: *(Fixed *)info = s->pitchMod; break;
	case soVolume: *(Fixed *)info = s->volume; break;
	case soInputMode: *(OSType *)info = s->inputMode; break;
	case soCharacterMode: *(OSType *)info = s->characterMode; break;
	case soNumberMode: *(OSType *)info = s->numberMode; break;
	case soRecentSync: *(OSType *)info = ch->recentSync; break;
	case soCommandDelimiter: *(DelimiterInfo *)info = s->delimiters; break;
	case soRefCon: *(SRefCon *)info = ch->refCon; break;
	case soCurrentVoice:
		return MakeVoiceSpec(SYNTH_CREATOR, ch->voice->id, info);
	default:
		return siUnknownInfoType;
	}
	return noErr;
}

OSErr GetSpeechInfo(SpeechChannel chan, OSType selector, void *speechInfo)
{
	struct channel *ch = lockChannel(chan);
	OSErr result;

	if (ch == NULL)
		return noSynthFound;
	result = getInfo(ch, selector, speechInfo);
	pthread_mutex_unlock(&lock);
	return result;
}

OSErr SetSpeechRate(SpeechChannel chan, Fixed rate)
{
	return SetSpeechInfo(chan, soRate, &rate);
}

OSErr GetSpeechRate(SpeechChannel chan, Fixed *rate)
{
	return GetSpeechInfo(chan, soRate, rate);
}

OSErr SetSpeechPitch(SpeechChannel chan, Fixed pitch)
{
	return SetSpeechInfo(chan, soPitchBase, &pitch);
}

OSErr GetSpeechPitch(SpeechChannel chan, Fixed *pitch)
{
	return GetSpeechInfo(chan, soPitchBase, pitch);
}

/* ------------------------------------------------------------------ */
/* Phonemes and dictionaries                                           */

/* The phonemes of US English as the Speech Synthesis Programming Guide lists them: the index is the opcode a program gets,
   and the range is that of the letters to highlight in the example. Compared with macOS 10.14.4 and 26.7.3. */
static const struct {
    char symbol[3];
    char example[9];
    unsigned char start, end;
} phonemeTable[] = {
    { "%", "", 0, 0 }, { "@", "", 0, 0 }, { "AE", "bat", 1, 2 }, { "EY", "bait", 1, 3 }, { "AO", "caught", 1, 3 },
    { "AX", "about", 0, 1 }, { "IY", "beet", 1, 3 }, { "EH", "bet", 1, 2 }, { "IH", "bit", 1, 2 }, { "AY", "bite", 1, 2 },
    { "IX", "roses", 3, 4 }, { "AA", "hot", 1, 2 }, { "UW", "boot", 1, 3 }, { "UH", "book", 1, 3 }, { "UX", "bud", 1, 2 },
    { "OW", "boat", 1, 3 }, { "AW", "bout", 1, 3 }, { "OY", "boy", 1, 3 }, { "b", "bin", 0, 1 }, { "C", "chin", 0, 2 },
    { "d", "din", 0, 1 }, { "D", "them", 0, 2 }, { "f", "fin", 0, 1 }, { "g", "gain", 0, 1 }, { "h", "hat", 0, 1 },
    { "J", "joy", 0, 1 }, { "k", "kin", 0, 1 }, { "l", "limb", 0, 1 }, { "m", "mat", 0, 1 }, { "n", "nat", 0, 1 },
    { "N", "tang", 2, 4 }, { "p", "pin", 0, 1 }, { "r", "ran", 0, 1 }, { "s", "sin", 0, 1 }, { "S", "shin", 0, 2 },
    { "t", "tin", 0, 1 }, { "T", "thin", 0, 2 }, { "v", "van", 0, 1 }, { "w", "wet", 0, 1 }, { "y", "yet", 0, 1 },
    { "z", "zoo", 0, 1 }, { "Z", "pleasure", 4, 5 },
};
enum { PHONEME_COUNT = sizeof phonemeTable / sizeof phonemeTable[0] };

/* The opcode of the longest symbol at this place, or -1. */
static SInt16 phonemeWithSymbol(CFStringRef string, CFIndex at, CFIndex length, CFIndex *size)
{
    SInt16 opcode = -1;

    *size = 0;
    for (SInt16 i = 0; i < PHONEME_COUNT; i++) {
        CFIndex n = strlen(phonemeTable[i].symbol);

        if (n > *size && n <= length - at && CFStringGetCharacterAtIndex(string, at) == (UInt8)phonemeTable[i].symbol[0]
                && (n == 1 || CFStringGetCharacterAtIndex(string, at + 1) == (UInt8)phonemeTable[i].symbol[1])) {
            opcode = i;
            *size = n;
        }
    }
    return opcode;
}

/* A spelling-based approximation, one or two letters to one or two phonemes: there is no pronunciation lexicon. Gives the
   symbols for the letters at the index, which is moved to the last of them, and NULL for anything else. */
static const char *phonemesAt(const UniChar *chars, long length, long *index)
{
    static const char letters[26][4] = { "AE", "b", "k", "d", "EH", "f", "g", "h", "IH", "J", "k", "l", "m",
        "n", "AA", "p", "k", "r", "s", "t", "AX", "v", "w", "ks", "y", "z" };
    static const struct { char spelling[3], phonemes[3]; } pairs[] = { { "ch", "C" }, { "sh", "S" },
        { "th", "T" }, { "ng", "N" }, { "ph", "f" }, { "ee", "IY" }, { "oo", "UW" }, { "ai", "EY" },
        { "ay", "EY" }, { "oy", "OY" }, { "ou", "AW" }, { "ow", "OW" } };
    UniChar c = chars[*index] | 0x20, d = *index + 1 < length ? chars[*index + 1] | 0x20 : 0;

    if (c < 'a' || c > 'z')
        return NULL;
    for (size_t pair = 0; pair < sizeof pairs / sizeof pairs[0]; pair++)
        if (c == pairs[pair].spelling[0] && d == pairs[pair].spelling[1]) {
            (*index)++;
            return pairs[pair].phonemes;
        }
    return letters[c - 'a'];
}

static CFStringRef dictionaryPhonemes(CFDictionaryRef dictionary, const UniChar *chars, long count)
{
    if (dictionary == NULL || count == 0)
        return NULL;
    CFStringRef spelling = CFStringCreateWithCharacters(NULL, chars, count);
    CFMutableStringRef folded = spelling != NULL ? CFStringCreateMutableCopy(NULL, 0, spelling) : NULL;
    if (spelling != NULL)
        CFRelease(spelling);
    if (folded == NULL)
        return NULL;
    CFStringLowercase(folded, NULL);
    CFStringRef phonemes = CFDictionaryGetValue(dictionary, folded);
    if (phonemes != NULL)
        CFRetain(phonemes);
    CFRelease(folded);
    return phonemes;
}

static void reportPhoneme(struct utterance *u, SInt16 opcode)
{
    struct channel *ch = u->channel;
    SpeechPhonemeProcPtr callback = ch->callbacks.phoneme;
    SRefCon refCon = ch->refCon;

    if (callback == NULL || finished(u))
        return;
    u->phonemeCode = opcode;
    pthread_mutex_unlock(&lock);
    callback(&ch->record, refCon, opcode);
    pthread_mutex_lock(&lock);
}

/* Reports the phonemes of one word, all at its beginning. */
static void reportPhonemes(struct utterance *u, long pos, long length)
{
    struct channel *ch = u->channel;

    if (ch->callbacks.phoneme == NULL || finished(u))
        return;
    CFStringRef phonemes = dictionaryPhonemes(ch->pronunciations, u->text.chars + pos, length);
    if (phonemes == NULL) {
        struct text word = { .chars = u->text.chars + pos, .length = length };

        phonemes = copyPhonemes(&word, NULL);
    }
    if (phonemes == NULL)
        return;
    CFIndex count = CFStringGetLength(phonemes), size;
    for (CFIndex i = 0; i < count && !finished(u); i += size > 0 ? size : 1) {
        SInt16 opcode = phonemeWithSymbol(phonemes, i, count, &size);

        if (opcode >= 0)
            reportPhoneme(u, opcode);
    }
    CFRelease(phonemes);
    u->phonemeCode = 0;
}

static CFStringRef copyPhonemes(const struct text *t, CFDictionaryRef dictionary)
{
    CFMutableStringRef result = CFStringCreateMutable(NULL, 0);
    bool gap = false;

    if (result == NULL)
        return NULL;
    for (long i = 0; i < t->length; i++) {
        if (dictionary != NULL && isWordChar(t->chars[i]) && (i == 0 || !isWordChar(t->chars[i - 1]))) {
            long end = i + 1;
            while (end < t->length && isWordChar(t->chars[end]))
                end++;
            CFStringRef replacement = dictionaryPhonemes(dictionary, t->chars + i, end - i);
            if (replacement != NULL) {
                if (gap && CFStringGetLength(result) != 0)
                    CFStringAppendCString(result, " ", kCFStringEncodingASCII);
                CFStringAppend(result, replacement);
                CFRelease(replacement);
                i = end - 1;
                gap = false;
                continue;
            }
        }
        const char *phonemes = phonemesAt(t->chars, t->length, &i);
        if (phonemes == NULL) {
            gap = gap || isSpace(t->chars[i]);
            continue;
        }
        if (gap && CFStringGetLength(result) != 0)
            CFStringAppendCString(result, " ", kCFStringEncodingASCII);
        gap = false;
        CFStringAppendCString(result, phonemes, kCFStringEncodingASCII);
    }
    return result;
}

static OSErr copyChannelPhonemes(SpeechChannel chan, const struct text *text, CFStringRef *phonemes)
{
    struct channel *ch = lockChannel(chan);
    if (ch == NULL)
        return noSynthFound;
    CFDictionaryRef dictionary = ch->pronunciations;
    if (dictionary != NULL)
        CFRetain(dictionary);
    pthread_mutex_unlock(&lock);
    *phonemes = copyPhonemes(text, dictionary);
    if (dictionary != NULL)
        CFRelease(dictionary);
    return *phonemes != NULL ? noErr : memFullErr;
}

static bool validChannel(SpeechChannel chan)
{
	if (lockChannel(chan) == NULL)
		return false;
	pthread_mutex_unlock(&lock);
	return true;
}

OSErr CopyPhonemesFromText(SpeechChannel chan, CFStringRef text, CFStringRef *phonemes)
{
	struct text t;

	if (text == NULL || phonemes == NULL)
		return paramErr;
	*phonemes = NULL;
	if (!loadString(&t, text))
		return memFullErr;
	OSErr result = copyChannelPhonemes(chan, &t, phonemes);
	freeText(&t);
	return result;
}

OSErr TextToPhonemes(SpeechChannel chan, const void *textBuf, unsigned long textBytes, Handle phonemeBuf,
	long *phonemeBytes)
{
	struct text t;
	CFStringRef phonemes;
	CFIndex length;

	if ((textBuf == NULL && textBytes != 0) || phonemeBytes == NULL)
		return paramErr;
	if (phonemeBuf == NULL)
		return nilHandleErr;
	*phonemeBytes = 0;
	if (!loadBytes(&t, textBuf, textBytes))
		return memFullErr;
	OSErr result = copyChannelPhonemes(chan, &t, &phonemes);
	freeText(&t);
	if (result != noErr)
		return result;
	length = CFStringGetLength(phonemes);
	SetHandleSize(phonemeBuf, length);
	if (MemError() != noErr) {
		CFRelease(phonemes);
		return MemError();
	}
	CFStringGetBytes(phonemes, CFRangeMake(0, length), kCFStringEncodingASCII, '?', false,
		(UInt8 *)*phonemeBuf, length, NULL);
	*phonemeBytes = length;
	CFRelease(phonemes);
	return noErr;
}

/* Classic dictionary handles are checked, but their binary entries are unavailable to the CF converter. */
OSErr UseDictionary(SpeechChannel chan, Handle dictionary)
{
	if (dictionary == NULL)
		return nilHandleErr;
	if (!validChannel(chan))
		return noSynthFound;
	return GetHandleSize(dictionary) > 0 ? noErr : badDictFormat;
}

static OSErr addDictionaryEntries(CFMutableDictionaryRef output, CFTypeRef entries)
{
    if (entries == NULL)
        return noErr;
    if (CFGetTypeID(entries) != CFArrayGetTypeID())
        return badDictFormat;
    for (CFIndex i = 0; i < CFArrayGetCount(entries); i++) {
        CFDictionaryRef entry = CFArrayGetValueAtIndex(entries, i);
        if (entry == NULL || CFGetTypeID(entry) != CFDictionaryGetTypeID())
            return badDictFormat;
        CFStringRef spelling = CFDictionaryGetValue(entry, kSpeechDictionaryEntrySpelling);
        CFStringRef phonemes = CFDictionaryGetValue(entry, kSpeechDictionaryEntryPhonemes);
        if (spelling == NULL || CFGetTypeID(spelling) != CFStringGetTypeID() || CFStringGetLength(spelling) == 0 ||
            phonemes == NULL || CFGetTypeID(phonemes) != CFStringGetTypeID())
            return badDictFormat;
        CFMutableStringRef key = CFStringCreateMutableCopy(NULL, 0, spelling);
        CFStringRef value = CFStringCreateCopy(NULL, phonemes);
        if (key == NULL || value == NULL) {
            if (key != NULL)
                CFRelease(key);
            if (value != NULL)
                CFRelease(value);
            return memFullErr;
        }
        CFStringLowercase(key, NULL);
        CFDictionarySetValue(output, key, value);
        CFRelease(key);
        CFRelease(value);
    }
    return noErr;
}

OSErr UseSpeechDictionary(SpeechChannel chan, CFDictionaryRef speechDictionary)
{
    if (speechDictionary == NULL)
        return paramErr;
    if (CFGetTypeID(speechDictionary) != CFDictionaryGetTypeID())
        return badDictFormat;

    struct channel *ch = lockChannel(chan);
    if (ch == NULL)
        return noSynthFound;
    CFMutableDictionaryRef updated = ch->pronunciations != NULL ?
        CFDictionaryCreateMutableCopy(NULL, 0, ch->pronunciations) :
        CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    OSErr result = memFullErr;
    if (updated != NULL) {
        result = addDictionaryEntries(updated, CFDictionaryGetValue(speechDictionary, kSpeechDictionaryAbbreviations));
        if (result == noErr)
            result = addDictionaryEntries(updated, CFDictionaryGetValue(speechDictionary, kSpeechDictionaryPronunciations));
        if (result == noErr) {
            if (ch->pronunciations != NULL)
                CFRelease(ch->pronunciations);
            ch->pronunciations = updated;
        } else {
            CFRelease(updated);
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

/* ------------------------------------------------------------------ */
/* CF properties                                                       */

static const struct {
	const CFStringRef *property;
	OSType selector;
} fixedProperties[] = {
	{ &kSpeechRateProperty, soRate }, { &kSpeechPitchBaseProperty, soPitchBase },
	{ &kSpeechPitchModProperty, soPitchMod }, { &kSpeechVolumeProperty, soVolume },
}, modeProperties[] = {
	{ &kSpeechInputModeProperty, soInputMode }, { &kSpeechCharacterModeProperty, soCharacterMode },
	{ &kSpeechNumberModeProperty, soNumberMode },
}, pointerProperties[] = {
	{ &kSpeechRefConProperty, soRefCon }, { &kSpeechTextDoneCallBack, soTextDoneCallBack },
	{ &kSpeechSpeechDoneCallBack, soSpeechDoneCallBack }, { &kSpeechSyncCallBack, soSyncCallBack },
	{ &kSpeechPhonemeCallBack, soPhonemeCallBack },
};

#define FIND(table, found) do { \
	size_t i; \
	for (i = 0; i < sizeof table / sizeof table[0]; i++) \
		if (CFEqual(property, *table[i].property)) \
			found = table[i].selector; \
} while (0)

static bool numberValue(CFTypeRef object, CFNumberType type, void *value)
{
	return object != NULL && CFGetTypeID(object) == CFNumberGetTypeID() && CFNumberGetValue(object, type, value);
}

static bool fourCharacters(CFTypeRef object, OSType *value)
{
	char text[8];

	if (object == NULL || CFGetTypeID(object) != CFStringGetTypeID()
			|| !CFStringGetCString(object, text, sizeof text, kCFStringEncodingASCII) || strlen(text) != 4)
		return false;
	return parseOSType(text, value);
}

static bool dictionaryDelimiter(CFDictionaryRef dictionary, CFStringRef key, Byte delimiter[2])
{
	CFTypeRef value = CFDictionaryGetValue(dictionary, key);
	char text[4];

	delimiter[0] = delimiter[1] = 0;
	if (value == NULL || CFGetTypeID(value) != CFStringGetTypeID()
			|| !CFStringGetCString(value, text, sizeof text, kCFStringEncodingMacRoman) || strlen(text) > 2)
		return false;
	memcpy(delimiter, text, strlen(text));
	return true;
}

/* Called with the lock held. */
static OSErr setProperty(struct channel *ch, CFStringRef property, CFTypeRef object)
{
	OSType selector = 0;

	FIND(fixedProperties, selector);
	if (selector != 0) {
		double value;
		Fixed fixed;

		if (!numberValue(object, kCFNumberDoubleType, &value) || !(value >= -32767 && value <= 32767))
			return paramErr;
		fixed = FIXED(value);
		return setInfo(ch, selector, &fixed);
	}
	FIND(modeProperties, selector);
	if (selector != 0) {
		OSType mode;

		return fourCharacters(object, &mode) ? setInfo(ch, selector, &mode) : paramErr;
	}
	FIND(pointerProperties, selector);
	if (selector != 0 || CFEqual(property, kSpeechErrorCFCallBack) || CFEqual(property, kSpeechWordCFCallBack)) {
		/* the pointer is the value of a CFNumber; NULL clears it */
		long value = 0;

		if (object != NULL && !numberValue(object, kCFNumberLongType, &value))
			return paramErr;
		if (selector != 0)
			return setInfo(ch, selector, (const void *)value);
		if (CFEqual(property, kSpeechErrorCFCallBack))
			ch->callbacks.errorCF = (SpeechErrorCFProcPtr)value;
		else
			ch->callbacks.wordCF = (SpeechWordCFProcPtr)value;
		return noErr;
	}
	if (CFEqual(property, kSpeechResetProperty))
		return setInfo(ch, soReset, NULL);
	if (CFEqual(property, kSpeechCurrentVoiceProperty) || CFEqual(property, kSpeechCommandDelimiterProperty)) {
		if (object == NULL || CFGetTypeID(object) != CFDictionaryGetTypeID())
			return paramErr;
		if (CFEqual(property, kSpeechCurrentVoiceProperty)) {
			VoiceSpec spec;

			if (!numberValue(CFDictionaryGetValue(object, kSpeechVoiceCreator), kCFNumberSInt32Type, &spec.creator)
					|| !numberValue(CFDictionaryGetValue(object, kSpeechVoiceID), kCFNumberSInt32Type, &spec.id))
				return paramErr;
			return setVoice(ch, &spec);
		} else {
			DelimiterInfo delimiters;

			if (!dictionaryDelimiter(object, kSpeechCommandPrefix, delimiters.startDelimiter)
					|| !dictionaryDelimiter(object, kSpeechCommandSuffix, delimiters.endDelimiter))
				return paramErr;
			return setInfo(ch, soCommandDelimiter, &delimiters);
		}
	}
	return siUnknownInfoType;
}

/* Called with the lock held. */
static OSErr copyProperty(struct channel *ch, CFStringRef property, CFTypeRef *object)
{
	OSType selector = 0, mode = 0;

	FIND(fixedProperties, selector);
	FIND(modeProperties, mode);
	if (selector != 0) {
		Fixed fixed;
		float value;

		getInfo(ch, selector, &fixed);
		value = fixed / 65536.0f;
		*object = CFNumberCreate(NULL, kCFNumberFloatType, &value);
	} else if (mode != 0) {
		char text[4];
		int i;

		getInfo(ch, mode, &mode);
		for (i = 0; i < 4; i++)
			text[i] = (char)(mode >> (24 - 8 * i));
		*object = CFStringCreateWithBytes(NULL, (const UInt8 *)text, 4, kCFStringEncodingASCII, false);
	} else if (CFEqual(property, kSpeechStatusProperty)) {
		SpeechStatusInfo status;
		CFMutableDictionaryRef d = newDictionary();

		getInfo(ch, soStatus, &status);
		setNumber(d, kSpeechStatusOutputBusy, status.outputBusy);
		setNumber(d, kSpeechStatusOutputPaused, status.outputPaused);
		setNumber(d, kSpeechStatusNumberOfCharactersLeft, status.inputBytesLeft);
		setNumber(d, kSpeechStatusPhonemeCode, status.phonemeCode);
		*object = d;
	} else if (CFEqual(property, kSpeechErrorsProperty)) {
		SpeechErrorInfo errors;
		CFMutableDictionaryRef d = newDictionary();

		getInfo(ch, soErrors, &errors);
		setNumber(d, kSpeechErrorCount, errors.count);
		setNumber(d, kSpeechErrorOldest, errors.oldest);
		setNumber(d, kSpeechErrorOldestCharacterOffset, errors.oldPos);
		setNumber(d, kSpeechErrorNewest, errors.newest);
		setNumber(d, kSpeechErrorNewestCharacterOffset, errors.newPos);
		*object = d;
	} else if (CFEqual(property, kSpeechSynthesizerInfoProperty)) {
		CFMutableDictionaryRef d = newDictionary();

		CFDictionarySetValue(d, kSpeechSynthesizerInfoIdentifier, CFSTR("org.darlinghq.speech.simulated"));
		CFDictionarySetValue(d, kSpeechSynthesizerInfoVersion, CFSTR("1.0"));
		*object = d;
	} else if (CFEqual(property, kSpeechCurrentVoiceProperty)) {
		CFMutableDictionaryRef d = newDictionary();

		setNumber(d, kSpeechVoiceCreator, SYNTH_CREATOR);
		setNumber(d, kSpeechVoiceID, ch->voice->id);
		*object = d;
	} else if (CFEqual(property, kSpeechCommandDelimiterProperty)) {
		const DelimiterInfo *delimiters = &ch->settings.delimiters;
		CFMutableDictionaryRef d = newDictionary();
		CFStringRef prefix = CFStringCreateWithBytes(NULL, delimiters->startDelimiter,
			delimiterLength(delimiters->startDelimiter), kCFStringEncodingMacRoman, false);
		CFStringRef suffix = CFStringCreateWithBytes(NULL, delimiters->endDelimiter,
			delimiterLength(delimiters->endDelimiter), kCFStringEncodingMacRoman, false);

		CFDictionarySetValue(d, kSpeechCommandPrefix, prefix);
		CFDictionarySetValue(d, kSpeechCommandSuffix, suffix);
		CFRelease(prefix);
		CFRelease(suffix);
		*object = d;
	} else if (CFEqual(property, kSpeechPhonemeSymbolsProperty)) {
        CFMutableArrayRef symbols = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        if (symbols == NULL)
            return memFullErr;
        for (long i = 0; i < PHONEME_COUNT; i++) {
            CFMutableDictionaryRef entry = newDictionary();
            CFStringRef symbol = CFStringCreateWithCString(NULL, phonemeTable[i].symbol, kCFStringEncodingASCII);
            CFStringRef example = CFStringCreateWithCString(NULL, phonemeTable[i].example, kCFStringEncodingASCII);

            setNumber(entry, kSpeechPhonemeInfoOpcode, i);
            setNumber(entry, kSpeechPhonemeInfoHiliteStart, phonemeTable[i].start);
            setNumber(entry, kSpeechPhonemeInfoHiliteEnd, phonemeTable[i].end);
            CFDictionarySetValue(entry, kSpeechPhonemeInfoSymbol, symbol);
            CFDictionarySetValue(entry, kSpeechPhonemeInfoExample, example);
            CFArrayAppendValue(symbols, entry);
            CFRelease(example);
            CFRelease(symbol);
            CFRelease(entry);
        }
        *object = symbols;
	} else if (CFEqual(property, kSpeechRecentSyncProperty)) {
		*object = number(ch->recentSync);
	} else if (CFEqual(property, kSpeechRefConProperty)) {
		*object = number((long)ch->refCon);
	} else {
		return siUnknownInfoType;
	}
	return noErr;
}

OSErr SetSpeechProperty(SpeechChannel chan, CFStringRef property, CFTypeRef object)
{
	struct channel *ch;
	OSErr result;

	if (property == NULL)
		return paramErr;
	ch = lockChannel(chan);
	if (ch == NULL)
		return noSynthFound;
	result = setProperty(ch, property, object);
	pthread_mutex_unlock(&lock);
	return result;
}

OSErr CopySpeechProperty(SpeechChannel chan, CFStringRef property, CFTypeRef *object)
{
	struct channel *ch;
	OSErr result;

	if (property == NULL || object == NULL)
		return paramErr;
	*object = NULL;
	ch = lockChannel(chan);
	if (ch == NULL)
		return noSynthFound;
	result = copyProperty(ch, property, object);
	pthread_mutex_unlock(&lock);
	return result;
}

/* ------------------------------------------------------------------ */
/* Universal procedure pointers: the procedure pointers themselves     */

#define UPP(name) \
	name##UPP New##name##UPP(name##ProcPtr userRoutine) { return userRoutine; } \
	void Dispose##name##UPP(name##UPP userUPP) { (void)userUPP; }
UPP(SpeechTextDone)
UPP(SpeechDone)
UPP(SpeechSync)
UPP(SpeechError)
UPP(SpeechPhoneme)
UPP(SpeechWord)
#undef UPP

void InvokeSpeechTextDoneUPP(SpeechChannel chan, SRefCon refCon, const void **nextBuf,
	unsigned long *byteLen, SInt32 *controlFlags, SpeechTextDoneUPP userUPP)
{
	userUPP(chan, refCon, nextBuf, byteLen, controlFlags);
}

void InvokeSpeechDoneUPP(SpeechChannel chan, SRefCon refCon, SpeechDoneUPP userUPP)
{
	userUPP(chan, refCon);
}

void InvokeSpeechSyncUPP(SpeechChannel chan, SRefCon refCon, OSType syncMessage, SpeechSyncUPP userUPP)
{
	userUPP(chan, refCon, syncMessage);
}

void InvokeSpeechErrorUPP(SpeechChannel chan, SRefCon refCon, OSErr theError, long bytePos, SpeechErrorUPP userUPP)
{
	userUPP(chan, refCon, theError, bytePos);
}

void InvokeSpeechPhonemeUPP(SpeechChannel chan, SRefCon refCon, SInt16 phonemeOpcode, SpeechPhonemeUPP userUPP)
{
	userUPP(chan, refCon, phonemeOpcode);
}

void InvokeSpeechWordUPP(SpeechChannel chan, SRefCon refCon, unsigned long wordPos, UInt16 wordLen,
	SpeechWordUPP userUPP)
{
	userUPP(chan, refCon, wordPos, wordLen);
}

/* Entry points outside the public Speech Synthesis Manager. */

void* CancelSpokenNotification(void)
{
    if (verbose) puts("STUB: CancelSpokenNotification called");
    return NULL;
}

void* CancelSpokenNotificationForProcess(void)
{
    if (verbose) puts("STUB: CancelSpokenNotificationForProcess called");
    return NULL;
}

void* CancelTalkingAlert(void)
{
    if (verbose) puts("STUB: CancelTalkingAlert called");
    return NULL;
}

void* CopyAvailableIntervals(void)
{
    if (verbose) puts("STUB: CopyAvailableIntervals called");
    return NULL;
}

void* CopyAvailablePhrases(void)
{
    if (verbose) puts("STUB: CopyAvailablePhrases called");
    return NULL;
}

void* CopyIdentifierStringForVoiceSpec(void)
{
    if (verbose) puts("STUB: CopyIdentifierStringForVoiceSpec called");
    return NULL;
}

void* CopySpeechSynthesisVoicesForMode(void)
{
    if (verbose) puts("STUB: CopySpeechSynthesisVoicesForMode called");
    return NULL;
}

void* CopyTimeAnnouncementsPreferences(void)
{
    if (verbose) puts("STUB: CopyTimeAnnouncementsPreferences called");
    return NULL;
}

void* CreateSpeechLanguageLocale(void)
{
    if (verbose) puts("STUB: CreateSpeechLanguageLocale called");
    return NULL;
}

void* GetIdentifierStringForPreferredVoiceInListWithLocale(void)
{
    if (verbose) puts("STUB: GetIdentifierStringForPreferredVoiceInListWithLocale called");
    return NULL;
}

void* GetIdentifierStringForPreferredVoiceWithLocale(void)
{
    if (verbose) puts("STUB: GetIdentifierStringForPreferredVoiceWithLocale called");
    return NULL;
}

void* MakeVoiceSpecForIdentifierString(void)
{
    if (verbose) puts("STUB: MakeVoiceSpecForIdentifierString called");
    return NULL;
}

void* RegisterSpokenNotificationForProcess(void)
{
    if (verbose) puts("STUB: RegisterSpokenNotificationForProcess called");
    return NULL;
}

void* RegisterTalkingAlertWithProperties(void)
{
    if (verbose) puts("STUB: RegisterTalkingAlertWithProperties called");
    return NULL;
}

void* SRSetSecurityFlags(void)
{
    if (verbose) puts("STUB: SRSetSecurityFlags called");
    return NULL;
}

void* SUAddAppPathToLoginStartupList(void)
{
    if (verbose) puts("STUB: SUAddAppPathToLoginStartupList called");
    return NULL;
}

void* SUCopyAXUIElementExceptionsDictionary(void)
{
    if (verbose) puts("STUB: SUCopyAXUIElementExceptionsDictionary called");
    return NULL;
}

void* SUCopyKeyNamesPropertyList(void)
{
    if (verbose) puts("STUB: SUCopyKeyNamesPropertyList called");
    return NULL;
}

void* SUCopyPhraseArrayFromDisk(void)
{
    if (verbose) puts("STUB: SUCopyPhraseArrayFromDisk called");
    return NULL;
}

void* SUIsMainBundleUsingEnglishLocalization(void)
{
    if (verbose) puts("STUB: SUIsMainBundleUsingEnglishLocalization called");
    return NULL;
}

void* SUIsProcessUsingEnglishLocalization(void)
{
    if (verbose) puts("STUB: SUIsProcessUsingEnglishLocalization called");
    return NULL;
}

void* SUPostKeyCodeWithModifiers(void)
{
    if (verbose) puts("STUB: SUPostKeyCodeWithModifiers called");
    return NULL;
}

void* SURemoveAppPathFromLoginStartupList(void)
{
    if (verbose) puts("STUB: SURemoveAppPathFromLoginStartupList called");
    return NULL;
}

void* SendMessageToSpeechSynthesisServer(void)
{
    if (verbose) puts("STUB: SendMessageToSpeechSynthesisServer called");
    return NULL;
}

void* SetTimeAnnouncementsPreferences(void)
{
    if (verbose) puts("STUB: SetTimeAnnouncementsPreferences called");
    return NULL;
}

void* SpeechDaemonEnvironment(void)
{
    if (verbose) puts("STUB: SpeechDaemonEnvironment called");
    return NULL;
}

void* SpeechDaemonSetLogging(void)
{
    if (verbose) puts("STUB: SpeechDaemonSetLogging called");
    return NULL;
}

void* SpeechDaemonShutdown(void)
{
    if (verbose) puts("STUB: SpeechDaemonShutdown called");
    return NULL;
}

void* SpeechSynthesisConsoleLogCFString(void)
{
    if (verbose) puts("STUB: SpeechSynthesisConsoleLogCFString called");
    return NULL;
}

void* SpeechSynthesisConsoleLogTextBuffer(void)
{
    if (verbose) puts("STUB: SpeechSynthesisConsoleLogTextBuffer called");
    return NULL;
}

void* SpeechSynthesisRegisterModuleURL(void)
{
    if (verbose) puts("STUB: SpeechSynthesisRegisterModuleURL called");
    return NULL;
}

void* SpeechSynthesisUnregisterModuleURL(void)
{
    if (verbose) puts("STUB: SpeechSynthesisUnregisterModuleURL called");
    return NULL;
}

void* SpokenNotificationsEnabled(void)
{
    if (verbose) puts("STUB: SpokenNotificationsEnabled called");
    return NULL;
}

void* SpokenNotificationsEnabledForProcess(void)
{
    if (verbose) puts("STUB: SpokenNotificationsEnabledForProcess called");
    return NULL;
}

void* TTSIsSpeakingSelection(void)
{
    if (verbose) puts("STUB: TTSIsSpeakingSelection called");
    return NULL;
}

void* TTSStartSpeakingSelection(void)
{
    if (verbose) puts("STUB: TTSStartSpeakingSelection called");
    return NULL;
}

void* TTSStopSpeakingSelection(void)
{
    if (verbose) puts("STUB: TTSStopSpeakingSelection called");
    return NULL;
}

void* TalkingAlertsEnabled(void)
{
    if (verbose) puts("STUB: TalkingAlertsEnabled called");
    return NULL;
}
