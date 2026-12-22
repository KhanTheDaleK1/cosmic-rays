/*
  ==============================================================================
    PresetManager.h
    Advanced Preset Management & State Serialization Unit Tests
  ==============================================================================
*/

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

class PresetManager
{
public:
    PresetManager(juce::AudioProcessorValueTreeState& apvtsToUse)
        : apvts(apvtsToUse) {}

    void savePreset(const juce::String& presetName, const juce::File& directory)
    {
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        if (xml != nullptr)
        {
            directory.createDirectory();
            auto file = directory.getChildFile(presetName + ".xml");
            xml->writeTo(file);
        }
    }

    bool loadPreset(const juce::File& file)
    {
        if (!file.existsAsFile())
            return false;

        auto xml = juce::XmlDocument::parse(file);
        if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            return true;
        }
        return false;
    }

    juce::StringArray getPresetList(const juce::File& directory)
    {
        juce::StringArray presets;
        foreachFile(directory, "*.xml", [&](const juce::File& f) {
            presets.add(f.getFileNameWithoutExtension());
        });
        return presets;
    }

private:
    juce::AudioProcessorValueTreeState& apvts;

    template <typename Callback>
    void foreachFile(const juce::File& dir, const juce::String& pattern, Callback&& cb)
    {
        for (auto& file : dir.findChildFiles(juce::File::findFiles, false, pattern))
        {
            cb(file);
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetManager)
};
