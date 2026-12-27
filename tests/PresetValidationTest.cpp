/*
  ==============================================================================
    PresetValidationTest.cpp
    Dedicated Factory Preset Export/Import Batch Verification Test Suite
    Verifies all v1.0.0 factory presets load cleanly without clamping/blocking.
  ==============================================================================
*/

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "GranularEngine.h"
#include "PresetManager.h"
#include "./helpers/Helpers.h"
#include <cassert>
#include <iostream>

class MockProcessorForPresets : public juce::AudioProcessor
{
public:
    MockProcessorForPresets() : juce::AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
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
    const juce::String getName() const override { return "MockPresetProcessor"; }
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
    std::cout << "Running Cosmic Rays v1.0.0 Factory Preset Batch Validation Suite..." << std::endl;

    MockProcessorForPresets mockProcessor;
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
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_QUANT", 1}, "Looper Quant", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_REV", 1}, "Looper Rev", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"WINDOW_TYPE", 1}, "Window Type", juce::StringArray{"Hanning", "Hamming", "Gaussian", "Exponential"}, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"STEREO_WIDTH", 1}, "Stereo Width", 0.0f, 2.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"PITCH_DRIFT", 1}, "Pitch Drift", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SNAP_STRENGTH", 1}, "Snap Strength", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"TEMPO_MODE", 1}, "Tempo Mode", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"BPM", 1}, "BPM", 40.0f, 240.0f, 120.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SUBDIV", 1}, "Subdiv", 1.0f, 8.0f, 2.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_MODE", 1}, "Looper Mode", 0.0f, 2.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_REC", 1}, "Looper Rec", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOPER_ODUB", 1}, "Looper Odub", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"REVERB_MODE", 1}, "Reverb Mode", 0.0f, 3.0f, 2.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOP_FADE", 1}, "Loop Fade", 0.0f, 1.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"KILL_DRY", 1}, "Kill Dry", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"TRAILS", 1}, "Trails", 0.0f, 1.0f, 1.0f));

    juce::AudioProcessorValueTreeState apvts(mockProcessor, nullptr, "Parameters", std::move(layout));
    GranularEngine engine;
    engine.prepare(44100.0, 512, 2, apvts);

    auto factoryPresets = PresetManager::getFactoryPresets();
    std::cout << "Found " << factoryPresets.size() << " factory presets to validate." << std::endl;
    assert(factoryPresets.size() >= 15);

    juce::AudioBuffer<float> testBuffer(2, 512);
    testBuffer.clear();

    for (const auto& preset : factoryPresets)
    {
        std::cout << "Validating preset: " << preset.name << " (" << preset.category << ")..." << std::endl;
        auto result = PresetManager::loadFactoryPreset(apvts, preset.name);
        assert(result == PresetManager::LoadResult::Success);

        // Run engine processBlock to verify no clamping assertions or audio thread blocking / crashes occur
        engine.processBlock(testBuffer, apvts);
    }

    // Also test XML serialization roundtrip (Export / Import batch test)
    auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CosmicRaysPresetBatchTest_" + juce::Uuid().toString());
    tempDir.createDirectory();
    PresetManager presetManager(apvts);

    for (const auto& preset : factoryPresets)
    {
        PresetManager::loadFactoryPreset(apvts, preset.name);
        presetManager.savePreset(preset.name, tempDir, preset.category);
        auto xmlFile = tempDir.getChildFile(preset.name + ".xml");
        assert(xmlFile.existsAsFile());

        // Now load back from file
        auto loadRes = presetManager.loadPreset(xmlFile);
        assert(loadRes == PresetManager::LoadResult::Success);
        engine.processBlock(testBuffer, apvts);
    }

    // Test Preset Star Rating / Favorites persistence
    auto testPresetFile = tempDir.getChildFile("Ambient Haze.xml");
    assert(testPresetFile.existsAsFile());
    
    assert(presetManager.getPresetRating(testPresetFile) == 0);
    presetManager.setPresetRating(testPresetFile, 5);
    assert(presetManager.getPresetRating(testPresetFile) == 5);

    auto favs = presetManager.getFavoritePresets(tempDir);
    assert(favs.size() == 1);
    assert(favs[0] == "Ambient Haze");

    tempDir.deleteRecursively();
    std::cout << "ALL v1.0.0 FACTORY PRESETS EXPORT/IMPORT & FAVORITE RATING TESTS PASSED SUCCESSFULLY!" << std::endl;
    return 0;
}
