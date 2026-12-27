/*
  ==============================================================================
    EnginePanicTest.cpp
    Verify granular engine state clearing on panic.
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
    std::cout << "Running EnginePanicTest..." << std::endl;

    MockAudioProcessor mockProcessor;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"ACTIVITY", 1}, "Activity", 0.0f, 1.0f, 0.5f));
    juce::AudioProcessorValueTreeState apvts(mockProcessor, nullptr, "Parameters", std::move(layout));

    GranularEngine engine;
    engine.prepare(44100.0, 512, 2, apvts);

    // Set activity high to spawn grains
    auto* activityParam = apvts.getParameter("ACTIVITY");
    activityParam->setValueNotifyingHost(1.0f);
    
    juce::AudioBuffer<float> testBuffer(2, 512);
    
    // Process a block to spawn grains
    engine.processBlock(testBuffer, apvts);
    
    // Assert grains are active
    bool anyActive = false;
    for (const auto& g : engine.getGrains()) if (g.active) anyActive = true;
    assert(anyActive);
    std::cout << "[PASS] Grains were active before panic." << std::endl;
    
    // Call panic
    engine.panic();
    
    // Process block again to apply the panic
    engine.processBlock(testBuffer, apvts);
    
    // Assert grains are inactive
    for (const auto& g : engine.getGrains()) assert(!g.active);
    std::cout << "[PASS] All grains cleared after panic." << std::endl;

    std::cout << "EnginePanicTest PASSED SUCCESSFULLY!" << std::endl;
    return 0;
}
