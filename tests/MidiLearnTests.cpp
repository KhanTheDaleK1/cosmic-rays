/*
  ==============================================================================
    MidiLearnTests.cpp
    Automated Unit Tests for MIDI Learn and CC Mapping Manager
  ==============================================================================
*/

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "MidiLearnManager.h"
#include <cassert>
#include <iostream>

class MockProcessorForMidi : public juce::AudioProcessor
{
public:
    MockProcessorForMidi() : juce::AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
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
    const juce::String getName() const override { return "MockMidiProcessor"; }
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
    std::cout << "Running MidiLearnTests..." << std::endl;

    MockProcessorForMidi processor;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"GRAVITY", 1}, "Gravity", 0.0f, 1.0f, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"SCATTER", 1}, "Scatter", 0.0f, 1.0f, 0.2f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"MASS", 1}, "Mass", 0.0f, 1.0f, 0.8f));

    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters", std::move(layout));
    MidiLearnManager manager;

    // Test 1: Explicit mapping set & get
    manager.mapCC(16, "GRAVITY");
    manager.mapCC(17, "SCATTER");
    manager.mapCC(18, "MASS");

    assert(manager.getParameterForCC(16) == "GRAVITY");
    assert(manager.getParameterForCC(17) == "SCATTER");
    assert(manager.getParameterForCC(18) == "MASS");
    std::cout << "[PASS] Test 1: Explicit MIDI CC mapping verified." << std::endl;

    // Test 2: MIDI CC incoming message updates parameter value
    manager.handleCC(16, 0.85f, apvts);
    auto* gravityParam = apvts.getParameter("GRAVITY");
    assert(gravityParam != nullptr);
    assert(std::abs(gravityParam->getValue() - 0.85f) < 1e-3f);
    std::cout << "[PASS] Test 2: Incoming MIDI CC updates parameter value." << std::endl;

    // Test 3: State serialization (XML save & load)
    juce::XmlElement root("ROOT");
    manager.saveState(root);

    MidiLearnManager manager2;
    manager2.loadState(root.getChildByName("MIDILearn"));
    assert(manager2.getParameterForCC(18) == "MASS");
    assert(manager2.getParameterForCC(16) == "GRAVITY");
    std::cout << "[PASS] Test 3: MIDI Learn state serialization verified." << std::endl;

    // Test 4: Unmapping CC
    manager.unmapCC(16);
    assert(manager.getParameterForCC(16).isEmpty());
    std::cout << "[PASS] Test 4: Unmapping CC verified." << std::endl;

    std::cout << "All MidiLearnTests passed successfully!" << std::endl;
    return 0;
}
