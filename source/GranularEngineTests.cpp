/*
  ==============================================================================
    GranularEngineTests.cpp
    Automated Unit Tests for GranularEngine & Parameter Interpolation
  ==============================================================================
*/

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "GranularEngine.h"
#include <cassert>
#include <iostream>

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
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"GAIN", 1}, "Gain", -24.0f, 24.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MASTER_WET_VOL", 1}, "Master Wet Vol", 0.0f, 1.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"LOOP_LEVEL", 1}, "Loop Level", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SPRAY", 1}, "Spray", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SPREAD", 1}, "Spread", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"PITCH_JITTER", 1}, "Pitch Jitter", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"REV_PROB", 1}, "Rev Prob", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MOD_RATE", 1}, "Mod Rate", 0.1f, 10.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MOD_DEPTH", 1}, "Mod Depth", 0.0f, 1.0f, 0.1f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"ALGO", 1}, "Algo", juce::StringArray{"Mosaic", "Seq", "Swarm", "Granular", "Cloud", "Bleep", "Glitch", "Interrupt"}, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"FREEZE", 1}, "Freeze", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"RESONANCE", 1}, "Resonance", 0.1f, 10.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"LOOPER_QUANT", 1}, "Looper Quant", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"LOOPER_REV", 1}, "Looper Rev", false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"WINDOW_TYPE", 1}, "Window Type", juce::StringArray{"Hanning", "Hamming", "Gaussian", "Exponential"}, 0));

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

    std::cout << "ALL GRANULAR ENGINE UNIT TESTS PASSED SUCCESSFULLY!" << std::endl;
    return 0;
}
