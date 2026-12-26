/**
 * COSMIC RAYS - Granular Engine
 * ---------------------------------------------------------------------
 * Granular synthesis with proper feedback path and direction logic.
 */

#include "GranularEngine.h"
#include <cmath>

GranularEngine::GranularEngine() : rng(std::random_device{}()), dist(0.0f, 1.0f) {
    grains.resize(256);
}

void GranularEngine::panic() {
    panicRequested.store(true);
}

void GranularEngine::prepare(double sampleRate, int samplesPerBlock, int numChannels, const CosmicEngineParams& initialParams) {
    fs = sampleRate;
    preparedChannels = std::max(1, numChannels);
    wetBuffer.setSize(preparedChannels, samplesPerBlock);
    wetBuffer.clear();
    
    maxDelaySamples = static_cast<int>(sampleRate * 2.0); 
    delayBuffer.setSize(numChannels, maxDelaySamples);
    loopBuffer.setSize(numChannels, static_cast<int>(sampleRate * 60.0)); // 60s stereo Phrase Looper (Microcosm parity)
    
    delayBuffer.clear(); loopBuffer.clear(); 
    holdWriteIdx = 0; mdlPhase = 0.0f; mdlPhase2 = 0.0f; mdlPhase3 = 0.0f;
    recordedSamples = 0;
    grainClock = 0.0f;
    stepCount = 0;
    envFollower = 0.0f;
    transientDetected = false;
    loopWritePos = 0; loopReadPos = 0; loopReadPosF = 0.0f; loopLength = 0; wasLooperRec = false;
    granuleSpawnTimer = 0.0f; strumCooldown = 0;
    fbLpState[0] = fbLpState[1] = 0.0f;
    fbHpState[0] = fbHpState[1] = 0.0f;
    fbHpPrevIn[0] = fbHpPrevIn[1] = 0.0f;

    juce::dsp::ProcessSpec spec{ sampleRate, (juce::uint32)samplesPerBlock, (juce::uint32)numChannels };

    // Máximo delay = modDepth máximo (50ms) + margen / Maximum delay = maximum modDepth (50ms) + margin
    const int maxMdlDelaySamples = (int)(sampleRate * 0.1); // 100ms de margen / 100ms margin
    mdlDelayL.prepare(spec);
    mdlDelayL.setMaximumDelayInSamples(maxMdlDelaySamples);
    mdlDelayR.prepare(spec);
    mdlDelayR.setMaximumDelayInSamples(maxMdlDelaySamples);
    fxChain.prepare(spec);
    
    diffusers.clear(); diffuserPhases.assign(numDiffusers, 0.0f);
    for (int i = 0; i < numDiffusers; ++i) {
        auto d = std::make_unique<juce::dsp::DelayLine<float>>(8000);
        d->prepare(spec); d->setDelay((15.0f + (float)i * 25.0f) / 1000.0f * (float)sampleRate);
        diffusers.push_back(std::move(d)); diffuserPhases[i] = dist(rng);
    }

    auto tiltCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sampleRate, 100.0f, 0.707f, 1.25f);
    tiltFilterL.coefficients = tiltFilterR.coefficients = tiltCoeffs;
    tiltFilterL.prepare(spec); tiltFilterR.prepare(spec);
    limiter.prepare(spec); limiter.setThreshold(-0.1f); limiter.setRelease(50.0f);
    
    currentFilterMode = juce::dsp::LadderFilterMode::LPF24;
    fxChain.get<1>().setMode(currentFilterMode);
    fxChain.get<2>().setMix(0.0f); 

    for (auto* s : {&smoothActivity, &smoothTime, &smoothShape, &smoothRepeats, &smoothFilter, &smoothSpace, &smoothMix, &smoothGain, &smoothLoopLevel, &smoothDrift, &smoothSnap, &smoothMasterWetVol, &smoothLoopFade, &smoothSpray, &smoothSpread, &smoothEnvFollower, &smoothPitchJitter, &smoothRevProb, &smoothModRate, &smoothModDepth, &smoothStereoWidth}) {
        s->reset(sampleRate, 0.05);
    }
    smoothEnvFollower.reset(sampleRate, 0.01);
    // Snap every smoother to its current APVTS target so playback starts at
    // the preset/editor value instead of ramping up from 0.0 on the first blocks.
    auto snap = [](juce::LinearSmoothedValue<float>& s, float v) { s.setCurrentAndTargetValue(v); };
    snap(smoothActivity, initialParams.activity);
    snap(smoothTime, initialParams.time);
    snap(smoothShape, initialParams.shape);
    snap(smoothRepeats, initialParams.repeats);
    snap(smoothFilter, initialParams.filter);
    snap(smoothSpace, initialParams.space);
    snap(smoothMix, initialParams.mix);
    snap(smoothGain, initialParams.gain);
    snap(smoothMasterWetVol, initialParams.masterWetVol);
    snap(smoothLoopLevel, initialParams.loopLevel);
    snap(smoothSpray, initialParams.spray);
    snap(smoothSpread, initialParams.spread);
    snap(smoothPitchJitter, initialParams.pitchJitter);
    snap(smoothRevProb, initialParams.revProb);
    snap(smoothModRate, initialParams.modRate);
    snap(smoothModDepth, initialParams.modDepth);
    snap(smoothStereoWidth, initialParams.stereoWidth);
    snap(smoothSnap, initialParams.snapStrength);
    snap(smoothLoopFade, initialParams.loopFade);
    snap(smoothDrift, initialParams.pitchDrift);

    visualizerState.scopeBuffer.assign(512, 0.0f);
    visualizerState.scopeWriteIdx = 0;
    visualizerState.stereoWidth = 1.0f;

    grainFilters.assign(MAX_GRAINS, std::vector<FilterState>(numChannels));
    currentActiveGrainCount = 0.0f; interruptGate = 1.0f; interruptTimer = 0;
    
    grains.resize(MAX_GRAINS);
    for (auto& g : grains) g.active = false;
    // Re-preparing (sample-rate/layout change) must not strand live grains:
    // restore every index to the free pool instead of leaking freeCount.
    helpers.reset();
}

float GranularEngine::getNextSampleCubic(int channel, float readPos) {
    if (channel >= delayBuffer.getNumChannels()) channel = 0;
    int i = (int)std::floor(readPos);
    float f = readPos - (float)i;
    auto get = [&](int idx) {
        int pos = idx % maxDelaySamples;
        if (pos < 0) pos += maxDelaySamples;
        return delayBuffer.getSample(channel, pos);
    };
    float y0 = get(i - 1), y1 = get(i), y2 = get(i + 1), y3 = get(i + 2);
    float a0 = -0.5f*y0 + 1.5f*y1 - 1.5f*y2 + 0.5f*y3, a1 = y0 - 2.5f*y1 + 2.0f*y2 - 0.5f*y3, a2 = -0.5f*y0 + 0.5f*y2, a3 = y1;
    float out = a0*f*f*f + a1*f*f + a2*f + a3;
    return std::isfinite(out) ? out : 0.0f;
}

void GranularEngine::updateEnvelopeFollower(const juce::AudioBuffer<float>& buffer) {
    float peak = 0.0f; 
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) 
        peak = std::max(peak, buffer.getMagnitude(ch, 0, buffer.getNumSamples()));
    float alpha = peak > envFollower ? 0.05f : 0.001f; 
    envFollower = alpha * peak + (1.0f - alpha) * envFollower;
    transientDetected = (envFollower > 0.05f && (envFollower - prevEnv) > 0.02f); 
    prevEnv = envFollower;
}

void GranularEngine::scheduleGrains(float activity, float timeMs, float shape, int algo, int currentWriteIdx, const GrainParams& gp, bool freezeActive) {
    bool globalRev = gp.globalRev;
    bool globalQuant = gp.globalQuant;
    float repeats = gp.repeats;
    float spray = gp.spray;
    float spread = gp.spread;
    float jitter = gp.jitter;
    float revProb = gp.revProb;
    int globalWin = gp.globalWin;

    float samplesPerStep = (timeMs * (float)fs / 1000.0f) * 0.25f;
    if (samplesPerStep < 256.0f) samplesPerStep = 256.0f;
    grainClock += 1.0f; bool isStep = false;
    if (grainClock >= samplesPerStep) { grainClock -= samplesPerStep; stepCount = (stepCount + 1) % 16; isStep = true; }
    if (strumCooldown > 0) strumCooldown--;

    // Avoid filling the grain pool with silence when no audio is present.
    const bool hasSignal = freezeActive || (envFollower > 0.001f && recordedSamples > 128);
    if (!hasSignal) return;

    bool trigger = false;
    int mode = (int)(shape * 3.99f);
    int spawnCount = 1;

    if (algo == 3 || algo == 4) {
        // Granules: Haze (3) & Tunnel (4) spawn lush overlapping clouds at a controlled rate
        const float cloudLen = juce::jlimit(2048.0f, (float)fs * 1.5f,
            (timeMs * (float)fs / 1000.0f) * (algo == 4 ? 1.8f : 1.2f) * (0.6f + repeats * 1.4f));
        const float targetOverlap = (algo == 3) ? (4.0f + activity * 18.0f) : (3.0f + activity * 10.0f);
        const float spawnInterval = juce::jmax(320.0f, cloudLen / targetOverlap);
        granuleSpawnTimer += 1.0f;
        if (granuleSpawnTimer >= spawnInterval) {
            granuleSpawnTimer -= spawnInterval;
            trigger = true;
        }
    } else if (algo == 5) {
        // Strum (5): Cascading rhythmic bursts on transients or step accents
        if ((transientDetected && strumCooldown == 0) || (isStep && dist(rng) < (0.15f + activity * 0.65f))) {
            trigger = true;
            strumCooldown = (int)(fs * 0.06);
            spawnCount = 2 + (int)(activity * 3.0f);
        }
    } else if (algo == 7) {
        // Interrupt (7): Transient or step-gated stutter bursts
        if ((transientDetected && dist(rng) < (0.25f + activity * 0.7f)) || (isStep && dist(rng) < activity * 0.35f)) {
            trigger = true;
            if (interruptTimer <= 0)
                interruptTimer = (int)(repeats * 0.6f * fs + 0.05f * fs);
        }
    } else {
        // Micro Loop (Mosaic 0, Seq 1, Glide 2), Glitch (Blocks 6, Arp 8), Multidelay (Pattern 9, Warp 10)
        // Trigger cleanly on musical steps (with optional sub-step density on high Activity for Mosaic)
        if (isStep) {
            const float stepProb = globalQuant ? (0.35f + activity * 0.65f) : (0.5f + activity * 0.5f);
            trigger = (dist(rng) < stepProb);
            if (algo == 0) spawnCount = 1 + (int)(activity * 2.5f); // Mosaic: 1-3 harmonic micro-loops per step
            else if (algo == 2) spawnCount = (activity > 0.45f) ? 2 : 1; // Glide: overlapping dual pitch glides
            else if (algo == 9) spawnCount = 1 + (int)(activity * 2.0f); // Pattern: multi-tap echoes
        } else if (algo == 0 && activity > 0.65f && std::abs(grainClock - samplesPerStep * 0.5f) < 1.0f) {
            trigger = (dist(rng) < (activity - 0.5f));
            spawnCount = 1;
        }
    }

    if (!trigger) return;

    for (int s = 0; s < spawnCount; ++s) {
        const int grainIndex = helpers.acquireFreeGrain();
        if (grainIndex < 0)
            break; 

        auto& g = grains[(size_t)grainIndex];
        g = Grain{};
        for (auto& st : grainFilters[(size_t)grainIndex]) st = FilterState{};
        g.active = true; g.age = 0.0f;
        g.velocity = 1.0f; g.targetVelocity = 1.0f; g.acceleration = 0.0f;
        g.startSpeed = 1.0f; g.endSpeed = 1.0f; g.currentSpeed = 1.0f;
        g.brightness = 1.0f; g.filterRes = 0.0f; g.targetPitch = 1.0f;
        g.internalPhase = dist(rng);
        g.reverse = (dist(rng) < revProb) ? !globalRev : globalRev;
        g.filterCutoff = 1.0f; g.bitCrush = 1.0f; g.isSustainer = false;

        float lenBase = timeMs * ((float)fs / 1000.0f) * (0.45f + activity * 0.45f);
        // Anchor offset near recent audio so notes blossom immediately instead of jumping 1s into stale buffer
        float offset = (0.015f + dist(rng) * (0.04f + spray * 0.25f)) * (float)fs;
        g.pan = juce::jlimit(0.0f, 1.0f, 0.5f + (dist(rng) - 0.5f) * (spread + activity * 0.2f));

        if (algo == 0) {
            // Mosaic: Microcosm A (1x/2x), B (1x/0.5x), C (2x), D (0.5x/1x/2x/4x)
            if (mode == 0)      g.velocity = (s % 2 == 0) ? 1.0f : 2.0f;
            else if (mode == 1) g.velocity = (s % 2 == 0) ? 1.0f : 0.5f;
            else if (mode == 2) g.velocity = 2.0f;
            else {
                float ss[] = { 0.5f, 1.0f, 2.0f, 4.0f };
                g.velocity = ss[juce::jmin(3, (int)(dist(rng) * 4.0f))];
            }
            g.targetVelocity = g.velocity;
            g.length = juce::jlimit(2048.0f, (float)fs * 0.65f, lenBase * (0.5f + repeats * 0.8f));
        }
        else if (algo == 1) {
            // Seq: Microcosm A (filtered random), B (1x/0.5x + sustainer), C (filter sweeps), D (bit-crushed sub)
            g.length = juce::jlimit(1024.0f, (float)fs * 0.55f, lenBase * (0.4f + repeats * 0.6f));
            if (mode == 0) {
                g.velocity = (stepCount % 2 == 0) ? 1.0f : 0.5f;
                if (dist(rng) > activity) g.velocity = 1.0f;
                g.filterCutoff = 0.25f + dist(rng) * (0.75f * (1.0f - activity * 0.4f));
            }
            else if (mode == 1) {
                g.velocity = (stepCount % 2 == 0) ? 1.0f : 0.5f;
                if (activity > 0.85f && s == 0) g.length *= 1.8f; // Sustainer layer at high Activity
            }
            else if (mode == 2) {
                g.velocity = (stepCount % 2 == 0) ? 1.5f : 1.0f;
                g.filterCutoff = 0.20f + 0.75f * (0.5f + 0.5f * std::sin((float)stepCount * 0.7f));
            }
            else {
                // Seq D: Interlocking rhythmic layers + bit-crushed sub-octave at high Activity
                float choices[] = { 0.5f, 1.0f, 1.5f, 2.0f };
                g.velocity = (activity > 0.7f && s % 2 == 1) ? 0.5f : choices[juce::jmin(3, (int)(dist(rng) * 4.0f))];
                g.bitCrush = (activity > 0.5f) ? 0.28f : 0.45f;
            }
            g.targetVelocity = g.velocity;
        }
        else if (algo == 2) {
            // Glide: Microcosm A (0.5<->1.0), B (2.0<->0.5), C (1.0<->2.0), D (dual opposite)
            g.length = juce::jlimit(2048.0f, (float)fs * 0.7f, lenBase * (0.7f + repeats * 0.9f));
            const bool alt = ((stepCount + s) % 2 == 0);
            if (mode == 0) {
                g.velocity = alt ? 0.5f : 1.0f;
                g.targetVelocity = alt ? 1.0f : 0.5f;
            } else if (mode == 1) {
                g.velocity = alt ? 2.0f : 0.5f;
                g.targetVelocity = alt ? 0.5f : 2.0f;
            } else if (mode == 2) {
                g.velocity = alt ? 1.0f : 2.0f;
                g.targetVelocity = alt ? 2.0f : 1.0f;
            } else {
                g.pan = juce::jlimit(0.15f, 0.85f, 0.5f + (alt ? -1.0f : 1.0f) * (0.15f + spread * 0.3f));
                g.velocity = 1.0f;
                g.targetVelocity = alt ? 2.0f : 0.5f;
            }
            g.acceleration = (g.targetVelocity - g.velocity) / (g.length * 0.75f);
        }
        else if (algo == 3) {
            // Haze: Atmospheric clouds
            g.length = juce::jlimit(4096.0f, (float)fs * 0.85f, lenBase * (0.8f + repeats * 0.8f));
            if (mode == 0)      g.velocity = 1.0f; 
            else if (mode == 1) g.velocity = (dist(rng) < 0.6f) ? 0.5f : 1.0f; 
            else if (mode == 2) g.velocity = (dist(rng) < 0.6f) ? 2.0f : 1.0f; 
            else {
                float ss[] = { 0.5f, 1.0f, 1.5f, 2.0f };
                g.velocity = ss[juce::jmin(3, (int)(dist(rng) * 4.0f))]; 
            }
            g.targetVelocity = g.velocity;
            g.filterCutoff = 0.5f + (1.0f - activity) * 0.4f;
        }
        else if (algo == 4) {
            // Tunnel: Microcosm A (length LFO), B (sub-octave + filter sweep), C (resonant), D (envelope length)
            g.length = juce::jlimit(6144.0f, (float)fs * 1.1f, lenBase * (1.2f + repeats * 1.0f));
            if (mode == 0) {
                g.velocity = 1.0f;
                g.length *= (0.65f + 0.65f * (0.5f + 0.5f * std::sin(grainClock * 0.08f)));
            }
            else if (mode == 1) {
                g.velocity = 0.5f;
                g.filterCutoff = 0.15f + 0.65f * (0.5f + 0.5f * std::sin(grainClock * 0.06f));
            }
            else if (mode == 2) {
                g.velocity = 1.0f;
                g.filterCutoff = 0.35f;
                g.brightness = 1.25f;
            }
            else {
                g.velocity = (s % 2 == 0) ? 0.5f : 1.0f;
                g.length *= juce::jlimit(0.45f, 1.6f, 0.5f + envFollower * 3.0f);
            }
            g.targetVelocity = g.velocity;
        }
        else if (algo == 5) {
            // Strum: Microcosm A (recent note repeat), B (phasing copies), C (cascading chains), D (cascading + 2x)
            g.length = 1800.0f + (activity * 3600.0f); 
            g.pan = juce::jlimit(0.1f, 0.9f, 0.5f + ((s % 2 == 0 ? -1.0f : 1.0f) * (0.15f + spread * 0.35f)));
            if (mode == 0) {
                offset = 0.015f * (float)fs;
                g.velocity = 1.0f;
            } else if (mode == 1) {
                offset = (0.012f + (float)s * 0.004f) * (float)fs;
                g.velocity = 1.0f;
            } else if (mode == 2) {
                offset += (float)s * 0.024f * (float)fs;
                g.velocity = (s % 2 == 0) ? 1.0f : 1.5f;
            } else {
                offset += (float)s * 0.022f * (float)fs;
                g.velocity = (s % 2 == 0) ? 1.0f : 2.0f;
            }
            g.targetVelocity = g.velocity;
        }
        else if (algo == 6) {
            // Blocks: Predictable glitches
            g.length = juce::jlimit(1024.0f, (float)fs * 0.65f, samplesPerStep * (0.5f + activity)); 
            if (mode == 0)      g.velocity = 1.0f;
            else if (mode == 1) g.velocity = 0.5f; 
            else if (mode == 2) g.velocity = 2.0f; 
            else {
                g.velocity = (dist(rng) < 0.5f) ? 1.5f : 1.0f;
                g.reverse = (dist(rng) < 0.3f); 
                g.bitCrush = 0.28f;
            }
            g.targetVelocity = g.velocity;
            g.windowType = 3; 
        }
        else if (algo == 7) {
            // Interrupt: Sparse signal replacements
            g.length = juce::jlimit(1024.0f, (float)fs * 0.45f, samplesPerStep * 0.75f);
            if (mode == 0)      { g.velocity = 1.0f; }
            else if (mode == 1) { g.velocity = 1.0f; g.filterCutoff = 0.25f; } 
            else if (mode == 2) { g.velocity = 1.0f; g.filterCutoff = 0.8f; g.brightness = 1.25f; } 
            else {
                g.velocity = (dist(rng) < 0.5f) ? 0.5f : 2.0f; 
                g.length *= 0.65f;
                g.bitCrush = 0.25f;
            }
            g.targetVelocity = g.velocity;
        }
        else if (algo == 8) {
            // Arp: Sequences recent note onsets into arpeggios (Microcosm manual A-D)
            const int numSteps = 2 + (int)(activity * 6.0f);
            g.length = juce::jlimit(2400.0f, (float)fs * 0.55f, samplesPerStep * 0.9f);
            offset = samplesPerStep * (float)(stepCount % numSteps) + (0.012f + spray * 0.04f * dist(rng)) * (float)fs;
            g.pan = juce::jlimit(0.15f, 0.85f, 0.5f + ((stepCount % 2 == 0 ? -1.0f : 1.0f) * spread * 0.3f));
            if (mode == 0) {
                // Mode A: Basic arpeggios of most recent played notes (1.0x)
                g.velocity = 1.0f;
            }
            else if (mode == 1) {
                // Mode B: Pitch-shifted playback speeds
                float seq[] = { 1.0f, 1.5f, 2.0f, 0.5f };
                g.velocity = seq[stepCount % 4];
            }
            else if (mode == 2) {
                // Mode C: Random filter value per arpeggio step
                g.velocity = (stepCount % 2 == 0) ? 1.0f : 1.5f;
                g.filterCutoff = 0.15f + dist(rng) * 0.85f;
            }
            else {
                // Mode D: Bit-crushed complex arpeggios
                float scales[] = { 0.5f, 1.0f, 1.5f, 2.0f };
                g.velocity = scales[stepCount % 4];
                g.bitCrush = 0.25f;
            }
            g.targetVelocity = g.velocity;
        }
        else if (algo == 9) {
            // Pattern: 4 distinct rhythmic multi-tap patterns with stereo ping-pong
            g.length = juce::jlimit(1024.0f, (float)fs * 0.5f, samplesPerStep * 0.85f);
            g.pan = juce::jlimit(0.1f, 0.9f, (s % 2 == 0) ? (0.5f - spread * 0.4f) : (0.5f + spread * 0.4f));
            if (mode == 0)      offset = samplesPerStep * (float)(s + 1);
            else if (mode == 1) offset = samplesPerStep * (0.75f * (float)(s + 1));
            else if (mode == 2) { static constexpr float p3[4] = {0.5f, 1.5f, 2.0f, 3.5f}; offset = samplesPerStep * p3[s & 3]; }
            else                { static constexpr float p4[4] = {0.333f, 0.666f, 1.333f, 2.0f}; offset = samplesPerStep * p4[s & 3]; }
            
            g.velocity = 1.0f; g.targetVelocity = 1.0f;
        }
        else if (algo == 10) {
            // Warp: Microcosm A (env filter), B (resonant filter), C (pitch-shifted taps), D (2x crossfade)
            g.length = juce::jlimit(2048.0f, (float)fs * 0.65f, samplesPerStep * 0.9f);
            offset = samplesPerStep * (1.0f + 0.5f * (float)s);
            g.velocity = 1.0f;
            if (mode == 0) {
                g.filterCutoff = juce::jlimit(0.15f, 1.0f, 0.25f + envFollower * 2.5f);
            } else if (mode == 1) {
                g.filterCutoff = 0.35f;
                g.brightness = 1.20f;
            } else if (mode == 2) {
                float p[] = { 1.0f, 1.5f, 2.0f, 0.5f };
                g.velocity = p[(stepCount + s) % 4];
            } else {
                g.velocity = (s % 2 == 0) ? 1.0f : 2.0f;
            }
            g.targetVelocity = g.velocity;
        }

        g.length = std::max(100.0f, std::min(g.length, (float)maxDelaySamples - 100.0f));

        // Exponential Jitter (semitones)
        if (jitter > 0.05f) {
            float jOff = (dist(rng) * 2.0f - 1.0f) * jitter * 12.0f; // Scale up to 1 octave
            if (globalQuant) jOff = std::round(jOff); // Snap to semitones if Quantize is on
            g.startSpeed *= std::pow(2.0f, jOff / 12.0f);
        }

        // Global Pitch Drift (subtle analog cents drift, max +-15 cents)
        float driftVal = smoothDrift.getNextValue();
        if (driftVal > 0.01f) {
            float driftSemi = (dist(rng) * 2.0f - 1.0f) * driftVal * 0.15f;
            if (globalQuant) driftSemi = std::round(driftSemi);
            g.startSpeed *= std::pow(2.0f, driftSemi / 12.0f);
        }

        offset += 0.0075f * (float)fs;

        const float availableHistory = (float)std::max(1, recordedSamples - 4);
        // Prevent forward fast grains (e.g. 2.0x / 4.0x) from overtaking writeIdx into stale audio
        const float maxSpeed = std::max(g.velocity, g.targetVelocity) * g.startSpeed;
        if (!g.reverse && maxSpeed > 1.0f) {
            const float neededLead = (maxSpeed - 1.0f) * g.length + 128.0f;
            if (neededLead > availableHistory && availableHistory > 256.0f) {
                g.length = std::max(100.0f, (availableHistory - 128.0f) / (maxSpeed - 1.0f));
                offset = availableHistory;
            } else {
                offset = std::max(offset, neededLead);
            }
        }
        offset = juce::jlimit(1.0f, availableHistory, offset);

        g.currentPos = (float)currentWriteIdx - offset;
        if (g.currentPos < 0.0f) g.currentPos += (float)maxDelaySamples;
        else if (g.currentPos >= (float)maxDelaySamples) g.currentPos -= (float)maxDelaySamples;
        g.startPos = g.currentPos;
        if (globalWin > 0) g.windowType = globalWin - 1;
        else if (algo == 0 || algo == 2 || algo == 3 || algo == 4 || algo == 7 || algo == 8 || algo == 9 || algo == 10) g.windowType = 5; // Click-free Hann
        else if (algo == 5) g.windowType = 2; // Soft-attack plucked envelope for Strum
        else if (algo == 6) g.windowType = 3; // Smooth trapezoid gate for Blocks
        else g.windowType = mode;
        for (auto& f : grainFilters[grainIndex]) { f.x1 = 0; f.y1 = 0; };
    }
}

void GranularEngine::processBlock(juce::AudioBuffer<float>& buffer, const CosmicEngineParams& params) {
    const int numSamples = buffer.getNumSamples(); 
    const int numChannels = buffer.getNumChannels();
    
    wetBuffer.setSize(preparedChannels, numSamples, false, false, true);
    wetBuffer.clear();

    updateEnvelopeFollower(buffer);
    
    if (panicRequested.exchange(false)) {
        for (auto& g : grains) g.active = false;
        helpers.reset();
        delayBuffer.clear();
        loopBuffer.clear();
        loopWritePos = 0;
        loopLength = 0;
        loopReadPos = 0;
        loopReadPosF = 0.0f;
    }
    
    const float activityVal = params.activity;
    const float timeVal = params.time;
    const float shapeVal = params.shape;
    const float repeatsVal = params.repeats;
    const float filterVal = params.filter;
    const float spaceVal = params.space;
    const float mixVal = params.mix;
    const float gainVal = params.gain;
    const float masterWet = params.masterWetVol;
    const float loopLevelVal = params.loopLevel;
    const float sprayVal = params.spray;
    const float spreadVal = params.spread;
    const float jitterVal = params.pitchJitter;
    const float revProbVal = params.revProb;
    const float modRateVal_raw = params.modRate;
    const float modDepthVal_raw = params.modDepth;
    const float stereoWidthVal_raw = params.stereoWidth;
    const float pitchDriftVal_raw = params.pitchDrift;
    const bool tempoMode = params.tempoMode;
    const float bpmVal = juce::jlimit(30.0f, 300.0f, params.bpm);
    const int subdivIdx = juce::jlimit(0, 4, params.subdiv);
    const int reverbMode = juce::jlimit(0, 3, params.reverbMode);
    const int algo = params.algo;
    const bool freeze = params.freeze;

    static constexpr float kSubdivMult[5] = { 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
    const float syncedTimeMs = juce::jlimit(40.0f, 2000.0f, (60000.0f / bpmVal) * kSubdivMult[subdivIdx]);

    smoothActivity.setTargetValue(activityVal);
    smoothTime.setTargetValue(timeVal);
    smoothShape.setTargetValue(shapeVal);
    smoothRepeats.setTargetValue(repeatsVal);
    smoothFilter.setTargetValue(filterVal);
    smoothSpace.setTargetValue(spaceVal);
    smoothMix.setTargetValue(mixVal);
    smoothGain.setTargetValue(gainVal);
    smoothMasterWetVol.setTargetValue(masterWet);
    smoothLoopLevel.setTargetValue(loopLevelVal);
    smoothSpray.setTargetValue(sprayVal);
    smoothSpread.setTargetValue(spreadVal);
    smoothPitchJitter.setTargetValue(jitterVal);
    smoothRevProb.setTargetValue(revProbVal);
    smoothModRate.setTargetValue(modRateVal_raw);
    smoothModDepth.setTargetValue(modDepthVal_raw);
    smoothStereoWidth.setTargetValue(stereoWidthVal_raw);
    smoothDrift.setTargetValue(pitchDriftVal_raw);

    const GrainParams gp{
        params.looperRev,
        params.looperQuant,
        repeatsVal,
        sprayVal,
        spreadVal,
        jitterVal,
        revProbVal,
        params.windowType
    };

    // Smoothers were snapped to these targets in prepare(); targets below are
    // refreshed once per block and the per-sample loop consumes getNextValue()
    // so automation glides without zipper noise.
    int activeGrainsThisBlock = 0;

    for (int i = 0; i < numSamples; ++i) {
        const float activityValS = smoothActivity.getNextValue();
        const float manualTimeMs = 50.0f + (smoothTime.getNextValue() * 1950.0f);
        const float timeMsS = tempoMode ? syncedTimeMs : manualTimeMs;
        if (tempoMode) smoothTime.getNextValue(); // keep smoother advancing cleanly
        const float shapeValS = smoothShape.getNextValue();
        const float repeatsS = smoothRepeats.getNextValue();
        const float mixS = smoothMix.getNextValue();
        (void)smoothGain.getNextValue();
        const float masterWetS = smoothMasterWetVol.getNextValue();
        const float loopLevelS = smoothLoopLevel.getNextValue();
        const float sprayS = smoothSpray.getNextValue();
        const float spreadS = smoothSpread.getNextValue();
        const float jitterS = smoothPitchJitter.getNextValue();
        const float revProbS = smoothRevProb.getNextValue();
        const float modRateVal = smoothModRate.getNextValue();
        const float modDepthVal = smoothModDepth.getNextValue();
        const float stereoWidthVal = smoothStereoWidth.getNextValue();
        const GrainParams gpS{ gp.globalRev, gp.globalQuant, repeatsS, sprayS,
                                spreadS, jitterS, revProbS, gp.globalWin };

        
        float primaryRate = 0.01f + modRateVal * 1.99f;
        mdlPhase += (juce::MathConstants<float>::twoPi * primaryRate) / fs;
        mdlPhase2 += (juce::MathConstants<float>::twoPi * 0.073f) / fs; 
        if (mdlPhase >= juce::MathConstants<float>::twoPi) mdlPhase -= juce::MathConstants<float>::twoPi;
        if (mdlPhase2 >= juce::MathConstants<float>::twoPi) mdlPhase2 -= juce::MathConstants<float>::twoPi;
        
        float compoundLfo = (std::sin(mdlPhase) + 0.4f * std::sin(mdlPhase * 2.0f + 0.5f)) * (0.7f + 0.3f * std::sin(mdlPhase2));
        // Subtle lush chorus/tape vibrato (max +-2.5ms instead of +-50ms detuning)
        float depthSamples = (modDepthVal * 2.5f / 1000.0f) * fs;
        float currentMdlDelay = std::abs((depthSamples + 4.0f) + (compoundLfo * depthSamples));
 
        scheduleGrains(activityValS, timeMsS, shapeValS, algo, writeIdx, gpS, freeze);
        
        if (algo == 7) { 
            if (interruptTimer > 0) { interruptGate = juce::jmax(0.0f, interruptGate - 0.01f); interruptTimer--; } 
            else { interruptGate = juce::jmin(1.0f, interruptGate + 0.005f); } 
        } else { interruptGate = 1.0f; interruptTimer = 0; }

        int activeGrainsThisSample = 0;
        float winSumL = 0.0f, winSumR = 0.0f;
        float currentSampleL = 0.0f, currentSampleR = 0.0f;

        // Optimization: Use a local stack-allocated array for active indices to enable batching
        int activeIndices[MAX_GRAINS];
        int activeCount = 0;
        for (int idx = 0; idx < MAX_GRAINS; ++idx) {
            if (grains[idx].active) activeIndices[activeCount++] = idx;
        }

        for (int batchIdx = 0; batchIdx < activeCount; batchIdx += 4)
        {
            int batchSize = std::min(4, activeCount - batchIdx);
            
            float readPos4[4] = {0,0,0,0};
            float outL4[4] = {0,0,0,0}, outR4[4] = {0,0,0,0};
            
            for (int k = 0; k < batchSize; ++k) {
                readPos4[k] = grains[activeIndices[batchIdx + k]].currentPos;
            }

            // SIMD-accelerated reading
            bufferReaders.getNextSamplesLinearSIMD(0, readPos4, outL4, delayBuffer, maxDelaySamples);
            if (numChannels > 1) {
                bufferReaders.getNextSamplesLinearSIMD(1, readPos4, outR4, delayBuffer, maxDelaySamples);
            }

            for (int k = 0; k < batchSize; ++k)
            {
                auto& g = grains[activeIndices[batchIdx + k]];
                const float phase = juce::jlimit(0.0f, 1.0f, g.age / juce::jmax(1.0f, g.length));
                float window = 1.0f;
                switch (g.windowType) {
                    case 0: window = std::sin(juce::MathConstants<float>::pi * phase); break; // Sine
                    case 1: window = 1.0f - std::abs(2.0f * phase - 1.0f); break; // Tri
                    case 2: window = (phase < 0.04f) ? (phase / 0.04f) : (1.0f - phase) / 0.96f; break; // Soft-attack Saw
                    case 3: // Smooth trapezoid gate (click-free)
                        if (phase < 0.06f) window = phase / 0.06f;
                        else if (phase > 0.85f) window = juce::jmax(0.0f, (1.0f - phase) / 0.15f);
                        else window = 1.0f;
                        break;
                    case 6: window = 0.54f - 0.46f * std::cos(juce::MathConstants<float>::twoPi * phase); break; // Hamming
                    case 7: { const float x = (phase - 0.5f) / 0.2f; window = std::exp(-0.5f * x * x); break; } // Gaussian
                    case 8: // Fast-gate Rect with 2% micro-fade to prevent step clicks
                        if (phase < 0.02f) window = phase / 0.02f;
                        else if (phase > 0.98f) window = juce::jmax(0.0f, (1.0f - phase) / 0.02f);
                        else window = 1.0f;
                        break;
                    case 4: // Rand/Hann fallback
                    case 5:
                    default: window = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * phase)); break;
                }
                
                float gainL = window * (1.0f - g.pan), gainR = window * g.pan;
                winSumL += gainL; winSumR += gainR;

                const float inL = std::isfinite(outL4[k]) ? outL4[k] : 0.0f;
                const float inR = std::isfinite(outR4[k]) ? outR4[k] : 0.0f;
                float sL = inL * gainL;
                float sR = inR * gainR;

                auto& states = grainFilters[activeIndices[batchIdx + k]];
                float lpAlpha = g.filterCutoff;
                states[0].y1 = states[0].y1 + lpAlpha * (sL - states[0].y1);
                if (!std::isfinite(states[0].y1)) states[0].y1 = 0.0f;
                sL = states[0].y1 * g.brightness;
                if (numChannels > 1) {
                    states[1].y1 = states[1].y1 + lpAlpha * (sR - states[1].y1);
                    if (!std::isfinite(states[1].y1)) states[1].y1 = 0.0f;
                    sR = states[1].y1 * g.brightness;
                }

                if (g.bitCrush < 0.99f) {
                    const float steps = 16.0f + g.bitCrush * 112.0f;
                    const float crushMix = 0.65f * (1.0f - g.bitCrush);
                    const float crushedL = std::round(sL * steps) / steps;
                    sL = sL * (1.0f - crushMix) + crushedL * crushMix;
                    if (numChannels > 1) {
                        const float crushedR = std::round(sR * steps) / steps;
                        sR = sR * (1.0f - crushMix) + crushedR * crushMix;
                    }
                }

                currentSampleL += sL;
                if (numChannels > 1) currentSampleR += sR;

                activeGrainsThisSample++;
                
                if (g.acceleration > 0.0f)      g.velocity = std::min(g.velocity + g.acceleration, g.targetVelocity);
                else if (g.acceleration < 0.0f) g.velocity = std::max(g.velocity + g.acceleration, g.targetVelocity);
                const float jitterRatio = (g.startSpeed > 0.0f && std::isfinite(g.startSpeed)) ? g.startSpeed : 1.0f;
                const float effSpeed = g.velocity * jitterRatio;
                g.currentSpeed = effSpeed;
                g.currentPos += g.reverse ? -effSpeed : effSpeed;

                if (g.currentPos < 0.0f) g.currentPos += (float)maxDelaySamples;
                else if (g.currentPos >= (float)maxDelaySamples) g.currentPos -= (float)maxDelaySamples;
                
                g.age += 1.0f;
                if (g.age >= g.length) {
                    g.active = false;
                    helpers.releaseGrain(activeIndices[batchIdx + k]);
                }
            }
        }
        
        activeGrainsThisBlock = std::max(activeGrainsThisBlock, activeGrainsThisSample);

        const float denomL = juce::jmax(1.0f, std::sqrt(juce::jmax(1.0f, winSumL)) * 1.15f);
        const float denomR = juce::jmax(1.0f, std::sqrt(juce::jmax(1.0f, winSumR)) * 1.15f);
        float normL = 1.65f / denomL;
        float normR = 1.65f / denomR;

        int activeChannels = std::min(numChannels, preparedChannels);
        
        // Apply Stereo Width Modulation (Mid/Side processing) if stereo
        if (activeChannels >= 2) {
            float mid = (currentSampleL + currentSampleR) * 0.5f;
            float side = (currentSampleL - currentSampleR) * 0.5f * stereoWidthVal;
            currentSampleL = mid + side;
            currentSampleR = mid - side;
        }

        const bool killDry = params.killDry;
        const bool looperRec = params.looperRec;
        const bool looperOdub = params.looperOdub;
        const bool looperRev = params.looperRev;
        const int looperMode = params.looperMode;
        const float looperSpeed = juce::jlimit(0.25f, 4.0f, params.looperSpeed);
        const float loopFadeVal = smoothLoopFade.getNextValue();
        const int maxLoopSamples = loopBuffer.getNumSamples();

        if (looperRec && !wasLooperRec) {
            loopWritePos = 0;
            loopLength = 0;
            loopReadPos = 0;
            loopReadPosF = 0.0f;
        }
        if (!looperRec && wasLooperRec && loopWritePos > 0) {
            loopLength = loopWritePos;
            loopReadPos = looperRev ? (loopLength - 1) : 0;
            loopReadPosF = static_cast<float>(loopReadPos);
        }
        wasLooperRec = looperRec;

        for (int ch = 0; ch < activeChannels; ++ch) {
            float dryInput = buffer.getSample(ch, i);
            if (!std::isfinite(dryInput)) dryInput = 0.0f;
            float normalizedWet = (ch == 0 ? currentSampleL * normL : currentSampleR * normR);
            float wetRaw = std::tanh(normalizedWet); 
            
            auto& mdlDelay = (ch == 0) ? mdlDelayL : mdlDelayR;
            mdlDelay.setDelay(currentMdlDelay);
            mdlDelay.pushSample(ch, wetRaw);
            float wet = mdlDelay.popSample(ch);
            if (!std::isfinite(wet)) wet = 0.0f;

            // Phrase Looper (60s stereo loopBuffer) record / overdub / fractional-speed playback + boundary fade
            float loopSample = 0.0f;
            if (maxLoopSamples > 0 && ch < loopBuffer.getNumChannels()) {
                if (looperRec && loopWritePos < maxLoopSamples) {
                    const float recIn = (looperMode == 2) ? wet : dryInput;
                    loopBuffer.setSample(ch, loopWritePos, recIn);
                } else if (loopLength > 1) {
                    const int i0 = ((int)std::floor(loopReadPosF)) % loopLength;
                    const int i1 = (i0 + 1) % loopLength;
                    const float frac = loopReadPosF - std::floor(loopReadPosF);
                    const float s0 = loopBuffer.getSample(ch, i0);
                    const float s1 = loopBuffer.getSample(ch, i1);
                    float env = 1.0f;
                    const float fadeSamples = juce::jmax(64.0f, (1.0f - loopFadeVal) * juce::jmin((float)loopLength * 0.25f, (float)fs * 2.0f) + 64.0f);
                    if (loopReadPosF < fadeSamples) env = loopReadPosF / fadeSamples;
                    else if ((float)loopLength - loopReadPosF < fadeSamples) env = ((float)loopLength - loopReadPosF) / fadeSamples;
                    loopSample = (s0 + frac * (s1 - s0)) * loopLevelS * juce::jlimit(0.0f, 1.0f, env);
                    if (looperOdub) {
                        const int odubIdx = juce::jlimit(0, loopLength - 1, i0);
                        const float existing = loopBuffer.getSample(ch, odubIdx);
                        const float odubIn = (looperMode == 2) ? wet : dryInput;
                        loopBuffer.setSample(ch, odubIdx, std::tanh(existing * 0.92f + odubIn * 0.85f));
                    }
                }
            }

            const bool trailsActive = params.trails;
            const float wetMixGain = (looperMode == 0) ? 0.0f : mixS;
            const float dryTerm = (killDry ? 0.0f : (dryInput * (1.0f - wetMixGain))) * interruptGate;
            const float wetOutSample = (!trailsActive && mixS < 0.01f) ? 0.0f : (wet * masterWetS * wetMixGain);
            wetBuffer.setSample(ch, i, wetOutSample);
            buffer.setSample(ch, i, dryTerm + (looperMode == 3 ? 0.0f : loopSample));

            if (!freeze) {
                float fbRaw = (!trailsActive && mixS < 0.01f) ? 0.0f : std::tanh(wet * repeatsS * 0.68f);
                if (!std::isfinite(fbRaw)) fbRaw = 0.0f;
                // Warm feedback damping (~6.5 kHz LP + ~65 Hz DC/sub-mud HP)
                const int fbIdx = (ch == 0) ? 0 : 1;
                fbLpState[fbIdx] += 0.52f * (fbRaw - fbLpState[fbIdx]);
                const float hpOut = 0.992f * (fbHpState[fbIdx] + fbLpState[fbIdx] - fbHpPrevIn[fbIdx]);
                fbHpPrevIn[fbIdx] = fbLpState[fbIdx];
                fbHpState[fbIdx] = hpOut;
                const float fxIn = dryInput + (looperMode == 3 ? loopSample : 0.0f);
                delayBuffer.setSample(ch, writeIdx, std::tanh(fxIn + hpOut));
            }
        }

        if (looperRec && maxLoopSamples > 0) {
            loopWritePos = std::min(loopWritePos + 1, maxLoopSamples);
        } else if (loopLength > 1) {
            if (looperRev) {
                loopReadPosF -= looperSpeed;
                while (loopReadPosF < 0.0f) loopReadPosF += (float)loopLength;
            } else {
                loopReadPosF += looperSpeed;
                while (loopReadPosF >= (float)loopLength) loopReadPosF -= (float)loopLength;
            }
            loopReadPos = (int)loopReadPosF;
        }
        
        if (!freeze) {
            writeIdx = (writeIdx + 1) % maxDelaySamples;
            recordedSamples = std::min(recordedSamples + 1, maxDelaySamples);
        }
    }

    visualizerState.stereoWidth = stereoWidthVal_raw;
    float alphaCount = activeGrainsThisBlock > currentActiveGrainCount ? 0.1f : 0.005f; 
    currentActiveGrainCount = alphaCount * (float)activeGrainsThisBlock + (1.0f - alphaCount) * currentActiveGrainCount;
    
    // Apply FILTER and SPACE Reverb ONLY to the WET signal (matching Microcosm)
    const float resVal = params.resonance;
    smoothFilter.skip(numSamples);
    smoothSpace.skip(numSamples);
    const float filterS = smoothFilter.getCurrentValue();
    const float spaceS = smoothSpace.getCurrentValue();

    float cutoffFreq = 20.0f * std::pow(1000.0f, filterS);
    auto& filter = fxChain.get<1>();
    filter.setCutoffFrequencyHz(cutoffFreq);
    filter.setResonance(resVal * 0.9f);

    static constexpr float kRevRoomScale[4] = { 0.45f, 0.68f, 0.85f, 0.98f };
    static constexpr float kRevDamp[4]      = { 0.35f, 0.68f, 0.38f, 0.25f }; // A=Bright Room, B=Dark Medium, C=Hall, D=Ambient
    auto& reverb = fxChain.get<0>();
    juce::dsp::Reverb::Parameters reverbParams;
    reverbParams.roomSize = juce::jlimit(0.0f, 1.0f, spaceS * kRevRoomScale[reverbMode]);
    reverbParams.damping = kRevDamp[reverbMode];
    reverbParams.wetLevel = spaceS;
    reverbParams.dryLevel = 1.0f - spaceS;
    reverbParams.width = 1.0f;
    reverb.setParameters(reverbParams);

    // Pre-reverb stereo diffusion smear (uses the 4 diffusers for lush Microcosm-style space)
    if (spaceS > 0.02f && !diffusers.empty()) {
        const int activeChDiff = std::min(numChannels, preparedChannels);
        const float diffMix = juce::jlimit(0.0f, 0.55f, spaceS * 0.55f);
        for (int ch = 0; ch < activeChDiff; ++ch) {
            float* w = wetBuffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i) {
                float x = w[i];
                float acc = 0.0f;
                for (int d = 0; d < (int)diffusers.size(); ++d) {
                    const float dMs = 12.0f + (float)d * 17.0f + (ch == 1 ? 5.5f : 0.0f);
                    diffusers[d]->setDelay(dMs * 0.001f * (float)fs);
                    diffusers[d]->pushSample(ch, x);
                    acc += diffusers[d]->popSample(ch) * 0.25f;
                }
                w[i] = x * (1.0f - diffMix) + acc * diffMix;
            }
        }
    }

    juce::dsp::AudioBlock<float> wetBlock(wetBuffer);
    auto wetSubBlock = wetBlock.getSubBlock(0, (size_t)numSamples);
    fxChain.process(juce::dsp::ProcessContextReplacing<float>(wetSubBlock));

    // Hardware parity: turning FILTER fully CCW (0%) mutes the wet effect completely
    if (filterS < 0.02f) {
        const float wetMuteGain = juce::jlimit(0.0f, 1.0f, filterS / 0.02f);
        for (int ch = 0; ch < std::min(numChannels, preparedChannels); ++ch)
            wetBuffer.applyGain(ch, 0, numSamples, wetMuteGain);
    }

    // Combine dry/looper with filtered+reverb wet, apply output gain, and feed scope
    const int activeChannelsOut = std::min(numChannels, preparedChannels);
    const float blockGain = smoothGain.getCurrentValue();
    for (int ch = 0; ch < activeChannelsOut; ++ch) {
        buffer.addFrom(ch, 0, wetBuffer, ch, 0, numSamples);
        buffer.applyGain(ch, 0, numSamples, blockGain);
    }

    juce::dsp::AudioBlock<float> outputBlock(buffer);
    limiter.process(juce::dsp::ProcessContextReplacing<float>(outputBlock));

    if (!visualizerState.scopeBuffer.empty() && activeChannelsOut > 0) {
        for (int i = 0; i < numSamples; ++i) {
            visualizerState.scopeBuffer[visualizerState.scopeWriteIdx] = buffer.getSample(0, i);
            visualizerState.scopeWriteIdx = (visualizerState.scopeWriteIdx + 1) % (int)visualizerState.scopeBuffer.size();
        }
    }

    float peak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        peak = std::max(peak, buffer.getMagnitude(ch, 0, buffer.getNumSamples()));
    float alphaOut = peak > outputFollower ? 0.05f : 0.005f; 
    outputFollower = alphaOut * peak + (1.0f - alphaOut) * outputFollower;
    uiWriteIdx.store(writeIdx, std::memory_order_relaxed);
    uiOutputFollower.store(outputFollower, std::memory_order_relaxed);
    uiActiveGrainCount.store(currentActiveGrainCount, std::memory_order_relaxed);

    const int writeSnapIdx = 1 - grainSnapReadIdx.load(std::memory_order_relaxed);
    int snapCount = 0;
    for (const auto& g : grains) {
        if (g.active && snapCount < MAX_GRAINS) {
            const float ageNorm = (g.length > 0.0f) ? juce::jlimit(0.0f, 1.0f, g.age / g.length) : 0.0f;
            grainSnapBufs[static_cast<size_t>(writeSnapIdx)][static_cast<size_t>(snapCount++)] = {
                g.pan, g.currentSpeed, ageNorm, g.reverse
            };
        }
    }
    grainSnapCounts[static_cast<size_t>(writeSnapIdx)] = snapCount;
    grainSnapReadIdx.store(writeSnapIdx, std::memory_order_release);
}

#ifndef COSMIC_HEADLESS
void GranularEngine::prepare(double sampleRate, int samplesPerBlock, int numChannels, juce::AudioProcessorValueTreeState& apvts) {
    pActivity = apvts.getRawParameterValue("ACTIVITY");
    pTime = apvts.getRawParameterValue("TIME");
    pShape = apvts.getRawParameterValue("SHAPE");
    pRepeats = apvts.getRawParameterValue("REPEATS");
    pFilter = apvts.getRawParameterValue("FILTER");
    pSpace = apvts.getRawParameterValue("SPACE");
    pMix = apvts.getRawParameterValue("MIX");
    pGain = apvts.getRawParameterValue("GAIN");
    pMasterWet = apvts.getRawParameterValue("MASTER_WET_VOL");
    pLoopLevel = apvts.getRawParameterValue("LOOP_LEVEL");
    pSpray = apvts.getRawParameterValue("SPRAY");
    pSpread = apvts.getRawParameterValue("SPREAD");
    pPitchJitter = apvts.getRawParameterValue("PITCH_JITTER");
    pRevProb = apvts.getRawParameterValue("REV_PROB");
    pModRate = apvts.getRawParameterValue("MOD_RATE");
    pModDepth = apvts.getRawParameterValue("MOD_DEPTH");
    pAlgo = apvts.getRawParameterValue("ALGO");
    pFreeze = apvts.getRawParameterValue("FREEZE");
    pResonance = apvts.getRawParameterValue("RESONANCE");
    pLooperQuant = apvts.getRawParameterValue("LOOPER_QUANT");
    pLooperRev = apvts.getRawParameterValue("LOOPER_REV");
    pLooperWindowType = apvts.getRawParameterValue("WINDOW_TYPE");
    pStereoWidth = apvts.getRawParameterValue("STEREO_WIDTH");
    pSnap = apvts.getRawParameterValue("SNAP_STRENGTH");
    pLoopFade = apvts.getRawParameterValue("LOOP_FADE");
    pKillDry = apvts.getRawParameterValue("KILL_DRY");
    pLooperRec = apvts.getRawParameterValue("LOOPER_REC");
    pLooperOdub = apvts.getRawParameterValue("LOOPER_ODUB");
    pLooperMode = apvts.getRawParameterValue("LOOPER_MODE");
    pPitchDrift = apvts.getRawParameterValue("PITCH_DRIFT");
    pTempoMode = apvts.getRawParameterValue("TEMPO_MODE");
    pBpm = apvts.getRawParameterValue("BPM");
    pSubdiv = apvts.getRawParameterValue("SUBDIV");
    pReverbMode = apvts.getRawParameterValue("REVERB_MODE");
    pTrails = apvts.getRawParameterValue("TRAILS");
    pLooperSpeed = apvts.getRawParameterValue("LOOPER_SPEED");

    CosmicEngineParams init;
    auto ld = [](std::atomic<float>* p, float fb) { return p != nullptr ? p->load() : fb; };
    init.activity = ld(pActivity, init.activity);
    init.time = ld(pTime, init.time);
    init.shape = ld(pShape, init.shape);
    init.repeats = ld(pRepeats, init.repeats);
    init.filter = ld(pFilter, init.filter);
    init.space = ld(pSpace, init.space);
    init.mix = ld(pMix, init.mix);
    init.gain = ld(pGain, init.gain);
    init.masterWetVol = ld(pMasterWet, init.masterWetVol);
    init.loopLevel = ld(pLoopLevel, init.loopLevel);
    init.spray = ld(pSpray, init.spray);
    init.spread = ld(pSpread, init.spread);
    init.pitchJitter = ld(pPitchJitter, init.pitchJitter);
    init.revProb = ld(pRevProb, init.revProb);
    init.modRate = ld(pModRate, init.modRate);
    init.modDepth = ld(pModDepth, init.modDepth);
    init.stereoWidth = ld(pStereoWidth, init.stereoWidth);
    init.snapStrength = ld(pSnap, init.snapStrength);
    init.loopFade = ld(pLoopFade, init.loopFade);
    init.pitchDrift = ld(pPitchDrift, init.pitchDrift);

    prepare(sampleRate, samplesPerBlock, numChannels, init);
}

void GranularEngine::processBlock(juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& apvts) {
    juce::ignoreUnused(apvts);
    CosmicEngineParams p;
    auto ld = [](std::atomic<float>* ptr, float fb) { return ptr != nullptr ? ptr->load() : fb; };
    p.activity = ld(pActivity, p.activity);
    p.time = ld(pTime, p.time);
    p.shape = ld(pShape, p.shape);
    p.repeats = ld(pRepeats, p.repeats);
    p.filter = ld(pFilter, p.filter);
    p.space = ld(pSpace, p.space);
    p.mix = ld(pMix, p.mix);
    p.gain = ld(pGain, p.gain);
    p.masterWetVol = ld(pMasterWet, p.masterWetVol);
    p.loopLevel = ld(pLoopLevel, p.loopLevel);
    p.spray = ld(pSpray, p.spray);
    p.spread = ld(pSpread, p.spread);
    p.pitchJitter = ld(pPitchJitter, p.pitchJitter);
    p.revProb = ld(pRevProb, p.revProb);
    p.modRate = ld(pModRate, p.modRate);
    p.modDepth = ld(pModDepth, p.modDepth);
    p.resonance = ld(pResonance, p.resonance);
    p.stereoWidth = ld(pStereoWidth, p.stereoWidth);
    p.snapStrength = ld(pSnap, p.snapStrength);
    p.loopFade = ld(pLoopFade, p.loopFade);
    p.pitchDrift = ld(pPitchDrift, p.pitchDrift);
    p.bpm = ld(pBpm, p.bpm);
    p.looperSpeed = ld(pLooperSpeed, p.looperSpeed);
    p.algo = static_cast<int>(ld(pAlgo, static_cast<float>(p.algo)));
    p.windowType = static_cast<int>(ld(pLooperWindowType, static_cast<float>(p.windowType)));
    p.looperMode = static_cast<int>(ld(pLooperMode, static_cast<float>(p.looperMode)));
    p.subdiv = static_cast<int>(ld(pSubdiv, static_cast<float>(p.subdiv)));
    p.reverbMode = static_cast<int>(ld(pReverbMode, static_cast<float>(p.reverbMode)));
    p.freeze = ld(pFreeze, 0.0f) > 0.5f;
    p.looperQuant = ld(pLooperQuant, 0.0f) > 0.5f;
    p.looperRev = ld(pLooperRev, 0.0f) > 0.5f;
    p.killDry = ld(pKillDry, 0.0f) > 0.5f;
    p.looperRec = ld(pLooperRec, 0.0f) > 0.5f;
    p.looperOdub = ld(pLooperOdub, 0.0f) > 0.5f;
    p.tempoMode = ld(pTempoMode, 0.0f) > 0.5f;
    p.trails = (pTrails == nullptr || pTrails->load() > 0.5f);

    processBlock(buffer, p);
}
#endif
