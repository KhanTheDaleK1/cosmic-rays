#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include <unordered_map>

class MidiLearnManager
{
public:
    MidiLearnManager() = default;

    void mapCC (int ccNumber, const juce::String& parameterId)
    {
        ccToParamMap[ccNumber] = parameterId;
    }

    void unmapCC (int ccNumber)
    {
        ccToParamMap.erase(ccNumber);
    }

    juce::String getParameterForCC (int ccNumber) const
    {
        auto it = ccToParamMap.find(ccNumber);
        if (it != ccToParamMap.end())
            return it->second;
        return {};
    }

    void handleCC (int ccNumber, float normalizedValue, juce::AudioProcessorValueTreeState& apvts)
    {
        auto it = ccToParamMap.find(ccNumber);
        if (it != ccToParamMap.end())
        {
            if (auto* param = apvts.getParameter(it->second))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost(normalizedValue);
                param->endChangeGesture();
            }
        }
    }

    void saveState (juce::XmlElement& xml) const
    {
        auto* midiLearnNode = xml.createNewChildElement("MIDILearn");
        for (const auto& pair : ccToParamMap)
        {
            auto* mapNode = midiLearnNode->createNewChildElement("Mapping");
            mapNode->setAttribute("cc", pair.first);
            mapNode->setAttribute("param", pair.second);
        }
    }

    void loadState (const juce::XmlElement* xml)
    {
        ccToParamMap.clear();
        if (xml == nullptr) return;
        
        auto* midiLearnNode = xml->getChildByName("MIDILearn");
        if (midiLearnNode != nullptr)
        {
            for (int i = 0; i < midiLearnNode->getNumChildElements(); ++i)
            {
                auto* mapNode = midiLearnNode->getChildElement(i);
                if (mapNode != nullptr && mapNode->hasTagName("Mapping"))
                {
                    int cc = mapNode->getIntAttribute("cc", -1);
                    juce::String paramId = mapNode->getStringAttribute("param");
                    if (cc >= 0 && paramId.isNotEmpty())
                    {
                        ccToParamMap[cc] = paramId;
                    }
                }
            }
        }
    }

    const std::unordered_map<int, juce::String>& getMappings() const { return ccToParamMap; }

private:
    std::unordered_map<int, juce::String> ccToParamMap;
};
