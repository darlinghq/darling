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
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Debugging.h>
#include <CarbonCore/MacErrors.h>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <atomic>
#include <iterator>
#include <mutex>
#include <vector>
#include "UserBreak.h"

static void defaultHandler(OSType componentSignature, UInt32 options, const char *assertionString,
	const char *exceptionLabelString, const char *errorString, const char *fileName,
	long lineNumber, void *value, ConstStr255Param outputMsg)
{
	DebugStr(outputMsg);
}

static std::atomic<DebugAssertOutputHandlerUPP> debugAssertHandler{defaultHandler};

#if !__LP64__
namespace
{
struct DebugOption
{
	SInt32 selector;
	std::vector<UInt8> name;
};

struct DebugComponent
{
	OSType signature;
	std::vector<UInt8> name;
	DebugComponentCallbackUPP callback;
	std::vector<DebugOption> options;
};

std::mutex debugLock;
std::vector<DebugComponent> debugComponents;

auto findDebugComponent(OSType signature)
{
	return std::find_if(debugComponents.begin(), debugComponents.end(),
		[&](const DebugComponent& entry) { return entry.signature == signature; });
}
}

// QUIRK (this block): the error codes, the selector 0 as the component's own option, options indexed from 1 and the result
// of DisposeDebugComponent were observed on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_classic_records.
OSStatus NewDebugComponent(OSType componentSignature, ConstStr255Param componentName, DebugComponentCallbackUPP componentCallback)
{
	if (!componentName || !componentName[0])
		return debuggingInvalidNameErr;
	if (!componentCallback)
		return paramErr;
	try
	{
		std::lock_guard<std::mutex> guard(debugLock);
		if (findDebugComponent(componentSignature) != debugComponents.end())
			return debuggingDuplicateSignatureErr;
		debugComponents.push_back({componentSignature, {componentName, componentName + componentName[0] + 1}, componentCallback, {}});
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSStatus NewDebugOption(OSType componentSignature, SInt32 optionSelectorNum, ConstStr255Param optionName)
{
	if (!optionName || !optionName[0])
		return debuggingInvalidNameErr;
	if (optionSelectorNum == kComponentDebugOption)
		return debuggingDuplicateOptionErr;
	try
	{
		std::lock_guard<std::mutex> guard(debugLock);
		auto component = findDebugComponent(componentSignature);
		if (component == debugComponents.end())
			return debuggingInvalidSignatureErr;
		for (const DebugOption& option : component->options)
			if (option.selector == optionSelectorNum)
				return debuggingDuplicateOptionErr;
		component->options.push_back({optionSelectorNum, {optionName, optionName + optionName[0] + 1}});
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSStatus DisposeDebugComponent(OSType componentSignature)
{
	std::lock_guard<std::mutex> guard(debugLock);
	auto component = findDebugComponent(componentSignature);
	if (component != debugComponents.end())
		debugComponents.erase(component);
	// also after removing the component
	return debuggingInvalidSignatureErr;
}

OSStatus GetDebugComponentInfo(UInt32 index, OSType* componentSignature, Str255 componentName)
{
	std::lock_guard<std::mutex> guard(debugLock);
	if (!index || index > debugComponents.size())
		return debuggingInvalidSignatureErr;
	const DebugComponent& component = debugComponents[index - 1];
	if (componentSignature)
		*componentSignature = component.signature;
	if (componentName)
		memcpy(componentName, component.name.data(), component.name.size());
	return noErr;
}

OSStatus GetDebugOptionInfo(UInt32 index, OSType componentSignature, SInt32* optionSelectorNum, Str255 optionName, Boolean* optionSetting)
{
	DebugComponentCallbackUPP proc;
	SInt32 selector = kComponentDebugOption;
	{
		std::lock_guard<std::mutex> guard(debugLock);
		auto component = findDebugComponent(componentSignature);
		if (component == debugComponents.end())
			return debuggingInvalidSignatureErr;
		if (!index || index > component->options.size())
			return debuggingNoMatchErr;
		const auto& name = component->options[index - 1].name;
		selector = component->options[index - 1].selector;
		if (optionName)
			memcpy(optionName, name.data(), name.size());
		proc = component->callback;
	}
	if (optionSelectorNum)
		*optionSelectorNum = selector;
	if (optionSetting)
		InvokeDebugComponentCallbackUPP(selector, kGetDebugOption, optionSetting, proc);
	return noErr;
}

OSStatus SetDebugOptionValue(OSType componentSignature, SInt32 optionSelectorNum, Boolean newOptionSetting)
{
	DebugComponentCallbackUPP proc;
	{
		std::lock_guard<std::mutex> guard(debugLock);
		auto component = findDebugComponent(componentSignature);
		if (component == debugComponents.end())
			return debuggingInvalidSignatureErr;
		if (optionSelectorNum != kComponentDebugOption &&
			std::none_of(component->options.begin(), component->options.end(),
				[&](const DebugOption& entry) { return entry.selector == optionSelectorNum; }))
			return debuggingInvalidOptionErr;
		proc = component->callback;
	}
	// the component's own option is not passed to its callback
	if (optionSelectorNum == kComponentDebugOption)
		return noErr;
	InvokeDebugComponentCallbackUPP(optionSelectorNum, kSetDebugOption, &newOptionSetting, proc);
	return noErr;
}

DebugComponentCallbackUPP NewDebugComponentCallbackUPP(DebugComponentCallbackProcPtr userRoutine) { return userRoutine; }
void DisposeDebugComponentCallbackUPP(DebugComponentCallbackUPP userUPP) { (void) userUPP; }
void InvokeDebugComponentCallbackUPP(SInt32 optionSelectorNum, UInt32 command, Boolean* optionSetting,
	DebugComponentCallbackUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(optionSelectorNum, command, optionSetting);
}

DebugAssertOutputHandlerUPP NewDebugAssertOutputHandlerUPP(DebugAssertOutputHandlerProcPtr userRoutine) { return userRoutine; }
void DisposeDebugAssertOutputHandlerUPP(DebugAssertOutputHandlerUPP userUPP) { (void) userUPP; }
void InvokeDebugAssertOutputHandlerUPP(OSType componentSignature, UInt32 options, const char* assertionString,
	const char* exceptionLabelString, const char* errorString, const char* fileName, long lineNumber, void* value,
	ConstStr255Param outputMsg, DebugAssertOutputHandlerUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(componentSignature, options, assertionString, exceptionLabelString,
		errorString, fileName, lineNumber, value, outputMsg);
}
#endif

void DebugAssert(OSType componentSignature, UInt32 options, const char *assertionString,
	const char *exceptionLabelString, const char *errorString, const char *fileName,
	long lineNumber, void *value)
{
	Str255 out;

	std::stringstream ss;
	// Any of the strings may be NULL (the assertion macros pass no file name in non-debug builds)
	auto text = [](const char* s) { return s ? s : ""; };
	ss << "DebugAssert: " << text(assertionString) << " " << text(exceptionLabelString)
		<< " " << text(errorString) << " [" << text(fileName) << ":" << lineNumber << "]\n";

	std::string str = ss.str();
	out[0] = (UInt8) std::min<size_t>(str.length(), 255);
	memcpy(&out[1], str.c_str(), out[0]);

	_MixedModeCallableProc(debugAssertHandler.load())(componentSignature, options, assertionString,
		exceptionLabelString, errorString, fileName, lineNumber, value, out);
}

void InstallDebugAssertOutputHandler(DebugAssertOutputHandlerUPP handler)
{
	if (handler == nullptr)
		debugAssertHandler = defaultHandler;
	else
		debugAssertHandler = handler;
}

UInt32 TaskLevel(void)
{
	return 0;
}

void DebugStr(ConstStr255Param msg)
{
	std::cerr.write((const char*) &msg[1], msg[0]);
	std::cerr << std::endl;
	doUserBreak();
}

void Debugger(void)
{
	doUserBreak();
}

#if !__LP64__
void SysBreak(void) { Debugger(); }
void SysBreakStr(ConstStr255Param debuggerMsg)
{
	if (debuggerMsg)
		DebugStr(debuggerMsg);
	else
		Debugger();
}
void SysBreakFunc(ConstStr255Param debuggerMsg)
{
	// The debugger receives the function name as the Pascal breakpoint message.
	SysBreakStr(debuggerMsg);
}
#endif

namespace
{
	struct MacErrorName
	{
		int code;
		const char* names;
	};

	// Sorted by code; constants sharing a code are joined by " / ".
	const MacErrorName g_macErrorNames[] = {
#include "MacErrorNames.inc"
	};
}

const char* GetMacOSStatusErrorString(OSStatus err)
{
	const MacErrorName* begin = std::begin(g_macErrorNames);
	const MacErrorName* end = std::end(g_macErrorNames);
	const MacErrorName* it = std::lower_bound(begin, end, int(err),
		[](const MacErrorName& e, int code) { return e.code < code; });

	if (it != end && it->code == int(err))
		return it->names;
	return "";
}

// No descriptive texts are available; the documented contract is the empty string
// when no text exists for a code.
const char* GetMacOSStatusCommentString(OSStatus err)
{
	return "";
}
