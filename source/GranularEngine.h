/*
  ==============================================================================
    Cosmic Rays - Granular Engine
    Copyright (C) 2026 Very Good

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.fsf.org/licenses/>.
  ==============================================================================
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <random>
#include "./helpers/Helpers.h"
#include "./dsp/BufferReaders.h"

/**
 * Grain Structure
 * Represents a single micro-loop with ballistic pitch trajectory support.
 */

struct GrainParams
{
    bool globalRev;
    bool globalQuant;
    float repeats;
    float spray;
    float spread;
    float jitter;
    float revProb;
    int globalWin;
};

class GranularEngine {
public:
    GranularEngine();
    
    /**
     * Initializes all buffers and DSP chains.
     * @param numChannels Maximum channels supported (max of input/output)
     */
    void prepare(double sampleRate, int samplesPerBlock, int numChannels, juce::AudioProcessorValueTreeState& apvts);
    
    /**
     * Main processing loop called by the AudioProcessor.
     */
    void processBlock(juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& apvts);
    
    /**
     * Panic / All-Notes-Off: immediately clear all buffers, stop all grains,
     * and reset engine state for audio safety.
     * Safe to call from any thread (audio thread or message thread).
     */
    void panic();
    
    // Visualizer API
    struct VisualizerState {
        std::vector<float> scopeBuffer;
        int scopeWriteIdx = 0;
        float stereoWidth = 1.0f;
    };
    const VisualizerState& getVisualizerState() const { return visualizerState; }

    // Getters for Visualizers (atomic readouts to avoid audio/UI data races)
    const std::vector<Grain>& getGrains() const { return grains; }
    float getActiveGrainCount() const { return uiActiveGrainCount.load(std::memory_order_relaxed); }
    // Smoothed parameter snapshots (updated per block); for editor/tests.
    float getSmoothedActivity() const { return smoothActivity.getCurrentValue(); }
    float getSmoothedMix() const { return smoothMix.getCurrentValue(); }
    float getSmoothedGain() const { return smoothGain.getCurrentValue(); }
    const juce::AudioBuffer<float>& getDelayBuffer() const { return delayBuffer; }
    int getWriteIdx() const { return uiWriteIdx.load(std::memory_order_relaxed); }
    float getEnvFollower() const { return envFollower; }
    float getOutputFollower() const { return uiOutputFollower.load(std::memory_order_relaxed); }

private:
    /**
     * Cubic interpolation for high-quality pitch shifting without aliasing.
     */
    float getNextSampleCubic(int channel, float readPos);
    
    /**
     * Analyzes input signal for transient-driven grain triggering.
     */
    void updateEnvelopeFollower(const juce::AudioBuffer<float>& buffer);
    
    /**
     * Handles the logic for spawning new grains based on selected algorithm.
     */
    void scheduleGrains(float activity, float timeMs, float shape, int algo, int currentWriteIdx, const GrainParams& gp, bool freezeActive);

    // --- Core Memory Partitions ---
    juce::AudioBuffer<float> delayBuffer; // Primary real-time ring buffer
    juce::AudioBuffer<float> holdBuffer;  // Frozen sampler partition
    juce::AudioBuffer<float> loopBuffer;  // Dedicated Phrase Looper storage
    //juce::AudioBuffer<float> mdlBuffer;   // Global Pitch Modulation buffer (8192 samples)

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> mdlDelayL;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> mdlDelayR;

    // --- State Indices ---
    int writeIdx = 0;
    int holdWriteIdx = 0;
    int preparedChannels = 2;
    int loopWritePos = 0, loopReadPos = 0, loopLength = 0;
    float loopReadPosF = 0.0f;
    bool wasLooperRec = false;
    
    // --- Physics & LFO State ---
    float mdlPhase = 0.0f, mdlPhase2 = 0.0f, mdlPhase3 = 0.0f;
    float grainClock = 0.0f;
    int stepCount = 0;
    // bool holdLocked = false;
    juce::dsp::ProcessorChain<juce::dsp::Reverb, juce::dsp::LadderFilter<float>, juce::dsp::Chorus<float>> fxChain;
    juce::dsp::LadderFilterMode currentFilterMode;
    std::vector<std::unique_ptr<juce::dsp::DelayLine<float>>> diffusers;
    std::vector<float> diffuserPhases;
    const int numDiffusers = 4;
    
    juce::dsp::IIR::Filter<float> tiltFilterL, tiltFilterR;
    juce::dsp::Limiter<float> limiter;
    
    // --- Internal Modulation ---
    float envFollower = 0.0f;
    float outputFollower = 0.0f;
    std::atomic<int> uiWriteIdx { 0 };
    std::atomic<float> uiOutputFollower { 0.0f };
    std::atomic<float> uiActiveGrainCount { 0.0f };
    bool transientDetected = false;
    // float noiseMod = 0.0f, noiseTarget = 0.0f;
    float currentActiveGrainCount = 0.0f;
    float interruptGate = 1.0f;
    int interruptTimer = 0;
    std::atomic<bool> panicRequested { false };

    // --- Parameter Smoothing ---
    juce::LinearSmoothedValue<float> smoothActivity, smoothTime, smoothShape, smoothRepeats, 
                                     smoothFilter, smoothSpace, smoothMix, smoothGain, 
                                     smoothLoopLevel, smoothDrift, smoothSnap, 
                                     smoothMasterWetVol, smoothLoopFade, smoothSpray, 
                                     smoothSpread, smoothEnvFollower, smoothPitchJitter, 
                                     smoothRevProb, smoothModRate, smoothModDepth,
                                     smoothStereoWidth;

    // --- DC Offset Prevention ---
    
    struct FilterState { float x1 = 0, y1 = 0; };
    std::vector<std::vector<FilterState>> grainFilters;

    std::vector<Grain> grains;
    std::mt19937 rng;
    std::uniform_real_distribution<float> dist;
    double fs = 44100.0;
    int maxDelaySamples = 0, maxHoldSamples = 0;
    // --- Audio Thread Safe Parameter Caching ---
    std::atomic<float>* pActivity = nullptr;
    std::atomic<float>* pTime = nullptr;
    std::atomic<float>* pShape = nullptr;
    std::atomic<float>* pRepeats = nullptr;
    std::atomic<float>* pFilter = nullptr;
    std::atomic<float>* pSpace = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pGain = nullptr;
    std::atomic<float>* pMasterWet = nullptr;
    std::atomic<float>* pLoopLevel = nullptr;
    std::atomic<float>* pSpray = nullptr;
    std::atomic<float>* pSpread = nullptr;
    std::atomic<float>* pPitchJitter = nullptr;
    std::atomic<float>* pRevProb = nullptr;
    std::atomic<float>* pModRate = nullptr;
    std::atomic<float>* pModDepth = nullptr;
    std::atomic<float>* pAlgo = nullptr;
    std::atomic<float>* pFreeze = nullptr;
    std::atomic<float>* pResonance = nullptr;
    std::atomic<float>* pLooperQuant = nullptr;
    std::atomic<float>* pLooperRev = nullptr;
    std::atomic<float>* pLooperWindowType = nullptr;
    std::atomic<float>* pStereoWidth = nullptr;
    std::atomic<float>* pSnap = nullptr;
    std::atomic<float>* pLoopFade = nullptr;
    std::atomic<float>* pKillDry = nullptr;
    std::atomic<float>* pLooperRec = nullptr;
    std::atomic<float>* pLooperOdub = nullptr;
    std::atomic<float>* pLooperMode = nullptr;
    std::atomic<float>* pPitchDrift = nullptr;
    std::atomic<float>* pTempoMode = nullptr;
    std::atomic<float>* pBpm = nullptr;
    std::atomic<float>* pSubdiv = nullptr;
    std::atomic<float>* pReverbMode = nullptr;
    std::atomic<float>* pTrails = nullptr;
    std::atomic<float>* pLooperSpeed = nullptr;

    float granuleSpawnTimer = 0.0f;
    int strumCooldown = 0;
    float fbLpState[2] = { 0.0f, 0.0f };
    float fbHpState[2] = { 0.0f, 0.0f };
    float fbHpPrevIn[2] = { 0.0f, 0.0f };


    juce::AudioBuffer<float> wetBuffer;
    
    Helpers helpers;
    int recordedSamples = 0;
    float prevEnv = 0.0f;
    int lastStep = 0;
    BufferReaders bufferReaders;
    VisualizerState visualizerState;
};
