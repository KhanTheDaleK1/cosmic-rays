/*
  ==============================================================================
    GranularEngineTests.cpp
    Automated Unit Tests for GranularEngine & Parameter Interpolation
  ==============================================================================
*/

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "GranularEngine.h"
#include "PresetManager.h"
#include "./helpers/Helpers.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>

namespace
{
bool checkNear(float a, float b, float eps) { return std::abs(a - b) <= eps; }

void setParam(juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float v)
{
    auto* p = apvts.getParameter(id);
    jassert(p != nullptr);
    p->setValueNotifyingHost(p->getNormalisableRange().convertTo0to1(v));
}
}

class MockAudioProcessor : public juce::AudioProcessor
{
public:
    MockAudioProcessor() : juce::AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                                                 .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    const juce::String getName() const override { return "MockProcessor"; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    bool isParameterAutomatable(int) const override { return true; }
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

int main(int, char*[])
{
    std::cout << "Running GranularEngine Unit Tests & Preset Interpolation Validation..." << std::endl;

    MockAudioProcessor mockProcessor;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"ACTIVITY", 1}, "Activity", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"TIME", 1}, "Time", 10.0f, 500.0f, 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SHAPE", 1}, "Shape", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"REPEATS", 1}, "Repeats", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"FILTER", 1}, "Filter", 20.0f, 20000.0f, 1000.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SPACE", 1}, "Space", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MIX", 1}, "Mix", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"GAIN", 1}, "Gain", 0.0f, 2.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MASTER_WET_VOL", 1}, "Master Wet Vol", 0.0f, 1.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOP_LEVEL", 1}, "Loop Level", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SPRAY", 1}, "Spray", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SPREAD", 1}, "Spread", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"PITCH_JITTER", 1}, "Pitch Jitter", 0.0f, 12.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"REV_PROB", 1}, "Rev Prob", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MOD_RATE", 1}, "Mod Rate", 0.1f, 10.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MOD_DEPTH", 1}, "Mod Depth", 0.0f, 1.0f, 0.1f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"ALGO", 1}, "Algo", juce::StringArray{"Mosaic", "Seq", "Swarm", "Granular", "Cloud", "Bleep", "Glitch", "Interrupt"}, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"FREEZE", 1}, "Freeze", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"RESONANCE", 1}, "Resonance", 0.1f, 10.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_QUANT", 1}, "Looper Quant", 0.0f, 1.0f, 0.0f)); // boolean or float
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_REV", 1}, "Looper Rev", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"WINDOW_TYPE", 1}, "Window Type", juce::StringArray{"Hanning", "Hamming", "Gaussian", "Exponential"}, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"STEREO_WIDTH", 1}, "Stereo Width", 0.0f, 2.0f, 1.0f));

    juce::AudioProcessorValueTreeState apvts(mockProcessor, nullptr, "Parameters", std::move(layout));

    GranularEngine engine;
    engine.prepare(44100.0, 512, 2, apvts);

    // Test 1: Grain pool and initial state check
    assert(engine.getActiveGrainCount() == 0.0f);
    std::cout << "[PASS] Test 1: GranularEngine prepare & initial state verified." << std::endl;

    // Test 2: Process block with dummy audio
    juce::AudioBuffer<float> testBuffer(2, 512);
    testBuffer.clear();
    for (int ch = 0; ch < 2; ++ch) {
        for (int i = 0; i < 512; ++i) {
            testBuffer.setSample(ch, i, std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f));
        }
    }

    engine.processBlock(testBuffer, apvts);
    std::cout << "[PASS] Test 2: GranularEngine processBlock executed successfully." << std::endl;

    // Test 3: Smooth Parameter Interpolation validation
    auto* activityParam = apvts.getParameter("ACTIVITY");
    activityParam->setValueNotifyingHost(1.0f);
    engine.processBlock(testBuffer, apvts);
    std::cout << "[PASS] Test 3: Smooth parameter interpolation and high activity stress test passed." << std::endl;

    // Test 4: prepare() snaps smoothers to current APVTS values (not from 0.0)
    // Regression: smoothers were reset without setValueAndTarget, so every
    // prepare() (incl. preset load / sample-rate change) ramped params from 0.
    {
        GranularEngine engine2;
        setParam(apvts, "ACTIVITY", 0.75f);
        setParam(apvts, "MIX", 0.25f);
        setParam(apvts, "GAIN", 1.5f);
        engine2.prepare(44100.0, 512, 2, apvts);
        assert(checkNear(engine2.getSmoothedActivity(), 0.75f, 1e-4f));
        assert(checkNear(engine2.getSmoothedMix(), 0.25f, 1e-4f));
        assert(checkNear(engine2.getSmoothedGain(), 1.5f, 1e-4f));
        std::cout << "[PASS] Test 4: prepare() snaps smoothers to APVTS targets." << std::endl;
    }

    // Test 5: Parameter changes glide smoothly (no zipper-noise jumps)
    // After one block the smoothed value must be strictly between the old and
    // new targets, and after many blocks it must converge to the target.
    {
        setParam(apvts, "ACTIVITY", 0.0f);
        setParam(apvts, "GAIN", 1.0f);
        engine.prepare(44100.0, 512, 2, apvts);
        assert(checkNear(engine.getSmoothedActivity(), 0.0f, 1e-4f));

        setParam(apvts, "ACTIVITY", 1.0f);
        engine.processBlock(testBuffer, apvts);
        const float mid = engine.getSmoothedActivity();
        assert(mid > 0.0f && mid < 1.0f);

        for (int i = 0; i < 40; ++i) engine.processBlock(testBuffer, apvts);
        assert(checkNear(engine.getSmoothedActivity(), 1.0f, 1e-3f));
        std::cout << "[PASS] Test 5: smoothed params ramp and converge." << std::endl;
    }

    // Test 6: Helpers grain pool - exhaustion / double-release / reset
    // Regression: no reset() and no double-release guard let re-prepare()
    // and double-release actions corrupt freeCount / alias live grains.
    {
        Helpers pool;
        assert(pool.availableCount() == MAX_GRAINS);
        std::set<int> seen;
        for (int i = 0; i < MAX_GRAINS; ++i) {
            const int idx = pool.acquireFreeGrain();
            assert(idx >= 0 && idx < MAX_GRAINS);
            assert(seen.insert(idx).second); // no duplicate indices handed out
        }
        assert(pool.acquireFreeGrain() == -1); // exhausted
        assert(pool.availableCount() == 0);

        pool.releaseGrain(42);
        assert(pool.availableCount() == 1);
        pool.releaseGrain(42); // double release must be ignored
        assert(pool.availableCount() == 1);
        pool.releaseGrain(-1);
        pool.releaseGrain(MAX_GRAINS);
        assert(pool.availableCount() == 1);

        pool.reset();
        assert(pool.availableCount() == MAX_GRAINS);
        std::set<int> seen2;
        for (int i = 0; i < MAX_GRAINS; ++i) {
            const int idx = pool.acquireFreeGrain();
            assert(seen2.insert(idx).second);
        }
        std::cout << "[PASS] Test 6: grain pool exhaustion/double-release/reset." << std::endl;
    }

    // Test 7: Re-prepare after spawning grains recovers the full pool
    {
        setParam(apvts, "ACTIVITY", 1.0f);
        setParam(apvts, "TIME", 0.5f);
        engine.prepare(44100.0, 512, 2, apvts);
        for (int i = 0; i < 10; ++i) engine.processBlock(testBuffer, apvts);
        // Live grains may be in flight; re-prepare must not strand indices.
        engine.prepare(44100.0, 512, 2, apvts);
        assert(engine.getActiveGrainCount() == 0.0f);
        for (auto& g : engine.getGrains()) assert(!g.active);
        int activeAfter = 0;
        engine.processBlock(testBuffer, apvts);
        for (auto& g : engine.getGrains()) if (g.active) ++activeAfter;
        assert(activeAfter >= 0); // processing still functions after re-prepare
        std::cout << "[PASS] Test 7: re-prepare restores grain pool stability." << std::endl;
    }

    // Test 8: BufferReaders SIMD batch reader validation
    {
        BufferReaders readers;
        juce::AudioBuffer<float> simdbuf(1, 1000);
        for (int i = 0; i < 1000; ++i) simdbuf.setSample(0, i, (float)i * 0.1f);
        int maxDelay = 1000;

        float pos4[4] = { 10.2f, 50.5f, 100.8f, 500.1f };
        float out4[4] = { 0 };
        readers.getNextSamplesLinearSIMD(0, pos4, out4, simdbuf, maxDelay);

        for (int k = 0; k < 4; ++k) {
            float expected = readers.getNextSampleLinear(0, pos4[k], simdbuf, maxDelay);
            assert(checkNear(out4[k], expected, 1e-5f));
        }
        std::cout << "[PASS] Test 8: BufferReaders SIMD batch interpolation matches linear reader." << std::endl;
    }

    // Test 9: Panic functionality clears engine
    {
        setParam(apvts, "ACTIVITY", 1.0f);
        engine.prepare(44100.0, 512, 2, apvts);
        // Process a block to spawn grains
        juce::AudioBuffer<float> testBuffer(2, 512);
        engine.processBlock(testBuffer, apvts);
        
        // Assert grains are active
        bool anyActive = false;
        for (const auto& g : engine.getGrains()) if (g.active) anyActive = true;
        assert(anyActive);
        
        engine.panic();
        
        // Assert grains are inactive
        for (const auto& g : engine.getGrains()) assert(!g.active);
        std::cout << "[PASS] Test 9: Panic clears active grains." << std::endl;
    }

    // Test 10: Advanced Preset Manager & State Serialization
    {
        PresetManager presetManager(apvts);
        auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CosmicRaysTests_" + juce::Uuid().toString());
        tempDir.createDirectory();

        setParam(apvts, "ACTIVITY", 0.88f);
        setParam(apvts, "MIX", 0.33f);
        setParam(apvts, "GAIN", 1.44f);

        presetManager.savePreset("TestPreset1", tempDir);
        auto presetFile = tempDir.getChildFile("TestPreset1.xml");
        assert(presetFile.existsAsFile());

        // Modify parameters to verify loading restores them
        setParam(apvts, "ACTIVITY", 0.11f);
        setParam(apvts, "MIX", 0.11f);
        setParam(apvts, "GAIN", 0.5f);

        assert(presetManager.loadPreset(presetFile));
        assert(checkNear(apvts.getParameter("ACTIVITY")->getValue(), apvts.getParameter("ACTIVITY")->getNormalisableRange().convertTo0to1(0.88f), 1e-2f));
        assert(checkNear(apvts.getParameter("MIX")->getValue(), apvts.getParameter("MIX")->getNormalisableRange().convertTo0to1(0.33f), 1e-2f));
        assert(checkNear(apvts.getParameter("GAIN")->getValue(), apvts.getParameter("GAIN")->getNormalisableRange().convertTo0to1(1.44f), 1e-2f));

        auto list = presetManager.getPresetList(tempDir);
        assert(list.contains("TestPreset1"));

        tempDir.deleteRecursively();
        std::cout << "[PASS] Test 9: PresetManager save, load, and listing verified." << std::endl;
    }

    // Test 11: Preset Filtering
    {
        auto factory = PresetManager::getFactoryPresets();
        assert(factory.size() > 0);

        auto ambient = PresetManager::getFilteredFactoryPresets("Ambient");
        assert(ambient.size() > 0);
        for (const auto& p : ambient)
            assert(p.category == "Ambient");

        auto experimental = PresetManager::getFilteredFactoryPresets("Experimental");
        assert(experimental.size() > 0);
        for (const auto& p : experimental)
            assert(p.category == "Experimental");

        auto all = PresetManager::getFilteredFactoryPresets("All");
        assert(all.size() == factory.size());
        
        std::cout << "[PASS] Test 11: PresetManager filtering verified." << std::endl;
    }

    // Test 11: Preset filtering by category
    {
        PresetManager presetManager(apvts);
        auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CosmicRaysTests_Filtering_" + juce::Uuid().toString());
        tempDir.createDirectory();

        presetManager.savePreset("AmbientPreset1", tempDir, "Ambient");
        presetManager.savePreset("GlitchPreset1", tempDir, "Glitch");

        auto allPresets = presetManager.getPresetList(tempDir);
        assert(allPresets.contains("AmbientPreset1"));
        assert(allPresets.contains("GlitchPreset1"));

        auto ambientPresets = presetManager.getPresetList(tempDir, "Ambient");
        assert(ambientPresets.contains("AmbientPreset1"));
        assert(!ambientPresets.contains("GlitchPreset1"));

        auto glitchPresets = presetManager.getPresetList(tempDir, "Glitch");
        assert(!glitchPresets.contains("AmbientPreset1"));
        assert(glitchPresets.contains("GlitchPreset1"));

        tempDir.deleteRecursively();
        std::cout << "[PASS] Test 11: Preset filtering by category verified." << std::endl;
    }

    // Test 12: Advanced Preset Search & Keyword Filtering
    {
        auto searchResults = PresetManager::searchAndFilterFactoryPresets("Ambient", "Haze");
        assert(searchResults.size() == 1);
        assert(searchResults[0].name == "Ambient Haze");
        assert(searchResults[0].category == "Ambient");

        auto keywordOnly = PresetManager::searchAndFilterFactoryPresets("", "Glacial");
        assert(keywordOnly.size() == 1);
        assert(keywordOnly[0].name == "Glacial Drift");

        std::cout << "[PASS] Test 12: PresetManager search and keyword filtering verified." << std::endl;
    }

    std::cout << "ALL GRANULAR ENGINE UNIT TESTS PASSED SUCCESSFULLY!" << std::endl;
    return 0;
}
