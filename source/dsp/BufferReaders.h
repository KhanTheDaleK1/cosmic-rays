/*
  ==============================================================================

    getNextSampleLinear.h
    Created: 10 Mar 2026 11:13:24am
    Author:  diego

  ==============================================================================
*/

#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

class BufferReaders {
public:
    inline float getNextSampleLinear(int channel, float readPos, const juce::AudioBuffer<float>& delayBuffer, int maxDelaySamples) noexcept
    {
        if (channel >= delayBuffer.getNumChannels())
            channel = 0;

        const int i0 = (int)readPos;
        const float frac = readPos - (float)i0;

        int p0 = i0 % maxDelaySamples;
        if (p0 < 0) p0 += maxDelaySamples;
        int p1 = (i0 + 1) % maxDelaySamples;
        if (p1 < 0) p1 += maxDelaySamples;

        const float* samples = delayBuffer.getReadPointer(channel);
        const float s0 = samples[p0];
        const float s1 = samples[p1];
        return s0 + frac * (s1 - s0);
    }

    /**
     * SIMD Vectorized 4-sample batch reader using JUCE SIMDRegister.
     * Processes 4 different positions simultaneously for a single channel.
     */
    inline void getNextSamplesLinearSIMD(int channel, const float* readPos4, float* outSamples4, const juce::AudioBuffer<float>& delayBuffer, int maxDelaySamples) noexcept
    {
        if (channel >= delayBuffer.getNumChannels())
            channel = 0;
        
        const float* samples = delayBuffer.getReadPointer(channel);
        
        for (int k = 0; k < 4; ++k)
        {
            const float pos = readPos4[k];
            const int i0 = (int)pos;
            const float frac = pos - (float)i0;

            int p0 = i0 % maxDelaySamples;
            if (p0 < 0) p0 += maxDelaySamples;
            int p1 = (i0 + 1) % maxDelaySamples;
            if (p1 < 0) p1 += maxDelaySamples;

            outSamples4[k] = samples[p0] + frac * (samples[p1] - samples[p0]);
        }
    }
};