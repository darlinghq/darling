/* Copyright (C) 2026 Lubos Dolezel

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

#include <FindByContent/FindByContent.h>

#if !__LP64__

#include <SearchKit/SKSummary.h>
#include <limits.h>

OSStatus FBCGetSummaryOfCFString(CFStringRef inString, FBCSummaryRef* summary)
{
	if (!summary || !inString || CFGetTypeID(inString) != CFStringGetTypeID())
		return kFBCbadParam;
	*summary = (FBCSummaryRef) SKSummaryCreateWithString(inString);
	return *summary ? noErr : kFBCsummarizationFailed;
}

static Boolean validSummary(FBCSummaryRef summary)
{
	return summary && CFGetTypeID(summary) == SKSummaryGetTypeID();
}

OSStatus FBCGetSummarySentenceCount(FBCSummaryRef summary, UInt32* numSentences)
{
	if (!validSummary(summary) || !numSentences)
		return kFBCbadParam;
	*numSentences = SKSummaryGetSentenceCount((SKSummaryRef) summary);
	return noErr;
}

OSStatus FBCGetSummarySentences(FBCSummaryRef summary, CFStringRef* outString, UInt32* numSentences, Boolean paragraphs)
{
	if (!validSummary(summary) || !outString || !numSentences)
		return kFBCbadParam;
	SKSummaryRef skSummary = (SKSummaryRef) summary;
	CFIndex available = paragraphs ? SKSummaryGetParagraphCount(skSummary) : SKSummaryGetSentenceCount(skSummary);
	CFIndex count = (UInt32) available < *numSentences ? available : (CFIndex) *numSentences;
	*outString = paragraphs ? SKSummaryCopyParagraphSummaryString(skSummary, count) :
		SKSummaryCopySentenceSummaryString(skSummary, count);
	if (!*outString)
		return kFBCsummarizationFailed;
	*numSentences = count;
	return noErr;
}

OSStatus FBCDisposeSummary(FBCSummaryRef summary)
{
	if (!validSummary(summary))
		return kFBCbadParam;
	CFRelease(summary);
	return noErr;
}

OSStatus FBCSummarizeCFString(CFStringRef inString, CFStringRef* outString, UInt32* numSentences)
{
	if (!outString || !numSentences)
		return kFBCbadParam;
	*outString = NULL;
	FBCSummaryRef summary;
	OSStatus status = FBCGetSummaryOfCFString(inString, &summary);
	if (status != noErr)
		return status;
	status = FBCGetSummarySentences(summary, outString, numSentences, false);
	FBCDisposeSummary(summary);
	return status;
}

OSErr FBCSummarize(const void* inBuf, UInt32 inLength, void* outBuf, UInt32* outLength, UInt32* numSentences)
{
	if (!inBuf || !outLength || !numSentences || inLength > LONG_MAX)
		return kFBCbadParam;
	// GUESS: The byte-oriented call uses the current system encoding.
	CFStringEncoding encoding = CFStringGetSystemEncoding();
	CFStringRef text = CFStringCreateWithBytes(NULL, inBuf, inLength, encoding, false);
	if (!text)
		return kFBCsummarizationFailed;
	CFStringRef summary;
	OSStatus status = FBCSummarizeCFString(text, &summary, numSentences);
	CFRelease(text);
	if (status != noErr)
		return status;
	CFRange range = CFRangeMake(0, CFStringGetLength(summary));
	CFIndex required = 0;
	CFIndex converted = CFStringGetBytes(summary, range, encoding, 0, false, NULL, 0, &required);
	if (converted != range.length) {
		CFRelease(summary);
		return kFBCsummarizationFailed;
	}
	UInt32 capacity = *outLength;
	*outLength = required;
	if (outBuf && capacity >= (UInt32) required)
		CFStringGetBytes(summary, range, encoding, 0, false, outBuf, required, NULL);
	else if (outBuf)
		status = kFBCbadParam;
	CFRelease(summary);
	return status;
}

#endif
