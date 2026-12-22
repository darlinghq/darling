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

// The dynamics processor effect (kAudioUnitSubType_DynamicsProcessor): a
// feed-forward compressor and downward expander, followed by makeup gain.
//
// The level is measured in dB, with a smooth decoupled peak detector as in
// Giannoulis, Massberg and Reiss, "Digital Dynamic Range Compressor Design",
// JAES 60(6), 2012. All channels share one detector, fed by the loudest of
// them, so that the stereo image does not move.
//
// The unit has no fixed compression ratio: above the threshold the output
// approaches threshold + headroom and never exceeds it, so a smaller headroom
// compresses harder. Below the expansion threshold every dB the input loses
// takes "expansion ratio" dB off the output.

#include "AUEffectBase.h"
#include <AudioToolbox/AudioUnitParameters.h>
#include <algorithm>
#include <atomic>
#include <cmath>

namespace
{

constexpr float kFloorDB = -120;
constexpr int kParameters = 7;

struct ParameterDescription
{
	CFStringRef name;
	AudioUnitParameterUnit unit;
	float min, max, def;
	bool logarithmic;
};

// QUIRK: the names, ranges and defaults are those Apple's unit reports in
// kAudioUnitProperty_ParameterInfo, which differ from the comments of
// AudioUnitParameters.h. Evidence: black-box query on macOS 26.7.3 (tier 2).
// Test: audiounit_dynamics_processor.c
const ParameterDescription* parameterDescription(AudioUnitParameterID id)
{
	static const ParameterDescription descriptions[kParameters] = {
		{ CFSTR("Compression Threshold"), kAudioUnitParameterUnit_Decibels, -100, 20, -15, false },
		{ CFSTR("Headroom"), kAudioUnitParameterUnit_Decibels, 0.1f, 40, 5.6f, false },
		{ CFSTR("Expansion Ratio"), kAudioUnitParameterUnit_Rate, 1, 50, 1, true },
		{ CFSTR("Expansion Threshold"), kAudioUnitParameterUnit_Decibels, -120, 0, -100, false },
		{ CFSTR("Attack Time"), kAudioUnitParameterUnit_Seconds, 0.001f, 0.3f, 0.05f, true },
		{ CFSTR("Release Time"), kAudioUnitParameterUnit_Seconds, 0.01f, 3, 0.03f, true },
		{ CFSTR("Master Gain"), kAudioUnitParameterUnit_Decibels, -40, 40, 0, false },
	};
	return id < kParameters ? &descriptions[id] : nullptr;
}

bool isMeter(AudioUnitParameterID id)
{
	return id == kDynamicsProcessorParam_CompressionAmount
		|| id == kDynamicsProcessorParam_InputAmplitude
		|| id == kDynamicsProcessorParam_OutputAmplitude;
}

float decibels(float linear)
{
	return linear > 0 ? std::max(20 * std::log10(linear), kFloorDB) : kFloorDB;
}

}

class DynamicsProcessorUnit : public AUEffectBase
{
public:
	DynamicsProcessorUnit(AudioComponentInstance instance) : AUEffectBase(instance)
	{
		CreateElements();
		for (AudioUnitParameterID i = 0; i < kParameters; i++)
			Globals()->SetParameter(i, parameterDescription(i)->def);
		resetDetector();
	}

	OSStatus Initialize() override
	{
		OSStatus status = AUEffectBase::Initialize();
		if (status != noErr)
			return status;
		if (GetCommonPCMFormat() != CAStreamBasicDescription::kPCMFormatFloat32)
			return kAudioUnitErr_FormatNotSupported;
		resetDetector();
		return noErr;
	}

	OSStatus Reset(AudioUnitScope inScope, AudioUnitElement inElement) override
	{
		resetDetector();
		return AUEffectBase::Reset(inScope, inElement);
	}

	bool SupportsTail() override { return true; }
	Float64 GetTailTime() override { return value(kDynamicsProcessorParam_ReleaseTime); }
	Float64 GetLatency() override { return 0; }

	OSStatus GetParameterInfo(AudioUnitScope inScope, AudioUnitParameterID inParameterID,
		AudioUnitParameterInfo& outParameterInfo) override
	{
		if (inScope != kAudioUnitScope_Global)
			return kAudioUnitErr_InvalidScope;
		const ParameterDescription* d = parameterDescription(inParameterID);
		if (!d)
			return kAudioUnitErr_InvalidParameter;

		outParameterInfo.flags = kAudioUnitParameterFlag_IsWritable | kAudioUnitParameterFlag_IsReadable;
		if (d->logarithmic)
			outParameterInfo.flags |= kAudioUnitParameterFlag_DisplayLogarithmic;
		FillInParameterName(outParameterInfo, d->name, false);
		outParameterInfo.unit = d->unit;
		outParameterInfo.minValue = d->min;
		outParameterInfo.maxValue = d->max;
		outParameterInfo.defaultValue = d->def;
		return noErr;
	}

	using AUEffectBase::GetParameter;
	OSStatus GetParameter(AudioUnitParameterID inID, AudioUnitScope inScope, AudioUnitElement inElement,
		AudioUnitParameterValue& outValue) override
	{
		if (inScope != kAudioUnitScope_Global)
			return kAudioUnitErr_InvalidScope;
		if (inElement != 0)
			return kAudioUnitErr_InvalidElement;

		if (inID == kDynamicsProcessorParam_CompressionAmount)
			outValue = m_compression;
		else if (inID == kDynamicsProcessorParam_InputAmplitude)
			outValue = m_inputAmplitude;
		else if (inID == kDynamicsProcessorParam_OutputAmplitude)
			outValue = m_outputAmplitude;
		else if (parameterDescription(inID))
			outValue = Globals()->GetParameter(inID);
		else
			return kAudioUnitErr_InvalidParameter;
		return noErr;
	}

	using AUEffectBase::SetParameter;
	OSStatus SetParameter(AudioUnitParameterID inID, AudioUnitScope inScope, AudioUnitElement inElement,
		AudioUnitParameterValue inValue, UInt32 inBufferOffsetInFrames) override
	{
		if (inScope != kAudioUnitScope_Global)
			return kAudioUnitErr_InvalidScope;
		if (inElement != 0)
			return kAudioUnitErr_InvalidElement;
		// QUIRK: setting a read-only meter succeeds and changes nothing.
		// Evidence: black-box observation on macOS 26.7.3 (tier 2).
		// Test: audiounit_dynamics_processor.c
		if (isMeter(inID))
			return noErr;
		if (!parameterDescription(inID))
			return kAudioUnitErr_InvalidParameter;
		Globals()->SetParameter(inID, inValue);
		return noErr;
	}

	OSStatus ProcessBufferLists(AudioUnitRenderActionFlags& ioActionFlags, const AudioBufferList& inBuffer,
		AudioBufferList& outBuffer, UInt32 inFramesToProcess) override
	{
		if (ShouldBypassEffect())
			return noErr;

		const float threshold = value(kDynamicsProcessorParam_Threshold);
		const float headroom = value(kDynamicsProcessorParam_HeadRoom);
		const float ratio = value(kDynamicsProcessorParam_ExpansionRatio);
		const float expansionThreshold = value(kDynamicsProcessorParam_ExpansionThreshold);
		const float masterGain = value(kDynamicsProcessorParam_MasterGain);
		const double rate = GetSampleRate();
		const float attack = float(std::exp(-1 / (value(kDynamicsProcessorParam_AttackTime) * rate)));
		const float release = float(std::exp(-1 / (value(kDynamicsProcessorParam_ReleaseTime) * rate)));

		float reduction = 0;
		for (UInt32 frame = 0; frame < inFramesToProcess; frame++)
		{
			float peak = 0;
			for (UInt32 b = 0; b < inBuffer.mNumberBuffers; b++)
			{
				const AudioBuffer& buffer = inBuffer.mBuffers[b];
				const Float32* samples = static_cast<const Float32*>(buffer.mData) + size_t(frame) * buffer.mNumberChannels;
				for (UInt32 c = 0; c < buffer.mNumberChannels; c++)
					peak = std::max(peak, std::fabs(samples[c]));
			}

			const float input = decibels(peak);
			m_held = std::max(input, release * m_held + (1 - release) * input);
			m_level = attack * m_level + (1 - attack) * m_held;

			reduction = 0;
			if (m_level > threshold)
			{
				// Slope 1 at the threshold, levelling off at threshold + headroom
				const float over = m_level - threshold;
				reduction = over + headroom * std::expm1(-over / headroom);
			}
			if (m_level < expansionThreshold)
				reduction += (ratio - 1) * (expansionThreshold - m_level);

			const float gain = std::pow(10.0f, (masterGain - reduction) / 20);
			for (UInt32 b = 0; b < outBuffer.mNumberBuffers; b++)
			{
				const AudioBuffer& source = inBuffer.mBuffers[b];
				const Float32* in = static_cast<const Float32*>(source.mData) + size_t(frame) * source.mNumberChannels;
				Float32* out = static_cast<Float32*>(outBuffer.mBuffers[b].mData) + size_t(frame) * source.mNumberChannels;
				for (UInt32 c = 0; c < source.mNumberChannels; c++)
					out[c] = in[c] * gain;
			}
		}

		// QUIRK: CompressionAmount is the gain reduction as a positive number
		// of dB, the expander's included, and OutputAmplitude is the level
		// before the master gain. Evidence: black-box observation of rendered
		// sines on macOS 26.7.3 (tier 2). Test: audiounit_dynamics_processor.c
		m_compression = reduction;
		m_inputAmplitude = m_level;
		m_outputAmplitude = std::max(m_level - reduction, kFloorDB);

		ioActionFlags &= ~kAudioUnitRenderAction_OutputIsSilence;
		return noErr;
	}

private:
	// The current value of a settable parameter, kept within its range
	float value(AudioUnitParameterID id)
	{
		const ParameterDescription* d = parameterDescription(id);
		return std::clamp(Globals()->GetParameter(id), d->min, d->max);
	}

	void resetDetector()
	{
		m_held = m_level = kFloorDB;
		m_compression = 0;
		m_inputAmplitude = kFloorDB;
		m_outputAmplitude = kFloorDB;
	}

	float m_held = kFloorDB, m_level = kFloorDB;
	// Written by the render thread, read by whoever polls the meters
	std::atomic<float> m_compression { 0 };
	std::atomic<float> m_inputAmplitude { kFloorDB };
	std::atomic<float> m_outputAmplitude { kFloorDB };
};

#pragma GCC visibility push(default)
AUDIOCOMPONENT_ENTRY(AUBaseFactory, DynamicsProcessorUnit);
#pragma GCC visibility pop
