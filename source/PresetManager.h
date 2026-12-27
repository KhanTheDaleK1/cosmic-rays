/*
  ==============================================================================
    PresetManager.h
    Advanced Preset Management & State Serialization with Factory Presets
  ==============================================================================
*/

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

class PresetManager
{
public:
    struct PresetInfo
    {
        juce::String name;
        juce::String category;
        juce::String description;
        bool isFactory = false;
        int starRating = 0; // 0 = unrated, 1-5 = star rating / favorite
    };

    enum class LoadResult
    {
        Success,
        FileNotFound,
        ParseError,
        VersionMismatch,
        StateReplaceError
    };

    PresetManager(juce::AudioProcessorValueTreeState& apvtsToUse)
        : apvts(apvtsToUse) {}

    void savePreset(const juce::String& presetName, const juce::File& directory, const juce::String& category = "User")
    {
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        if (xml != nullptr)
        {
            xml->setAttribute("category", category);
            if (!directory.createDirectory())
            {
                DBG("PresetManager: Failed to create directory: " + directory.getFullPathName());
                return;
            }
            auto file = directory.getChildFile(presetName + ".xml");
            if (!xml->writeTo(file))
            {
                DBG("PresetManager: Failed to write preset file: " + file.getFullPathName());
            }
        }
        else
        {
            DBG("PresetManager: Failed to create XML from state");
        }
    }

    LoadResult loadPreset(const juce::File& file)
    {
        if (!file.existsAsFile())
        {
            DBG("PresetManager: File not found: " + file.getFullPathName());
            return LoadResult::FileNotFound;
        }

        juce::XmlDocument xmlDoc(file);
        std::unique_ptr<juce::XmlElement> xml(xmlDoc.getDocumentElement());
        
        if (xml == nullptr)
        {
            DBG("PresetManager: Failed to parse XML from file: " + file.getFullPathName() + " - " + xmlDoc.getLastParseError());
            return LoadResult::ParseError;
        }

        if (!xml->hasTagName(apvts.state.getType()))
        {
            DBG("PresetManager: XML tag mismatch. Expected: " + apvts.state.getType() + ", Got: " + xml->getTagName());
            return LoadResult::VersionMismatch;
        }

        try
        {
            auto newState = juce::ValueTree::fromXml(*xml);
            if (!newState.isValid())
            {
                DBG("PresetManager: Invalid ValueTree from XML");
                return LoadResult::StateReplaceError;
            }
            
            apvts.replaceState(std::move(newState));
            return LoadResult::Success;
        }
        catch (const std::exception& e)
        {
            DBG("PresetManager: Exception during state replacement: " + juce::String(e.what()));
            return LoadResult::StateReplaceError;
        }
    }

    juce::String getPresetCategory(const juce::File& file)
    {
        juce::XmlDocument xmlDoc(file);
        std::unique_ptr<juce::XmlElement> xml(xmlDoc.getDocumentElement());
        if (xml != nullptr && xml->hasAttribute("category"))
            return xml->getStringAttribute("category");
        return "Uncategorized";
    }

    juce::StringArray getPresetList(const juce::File& directory, const juce::String& categoryFilter = "")
    {
        juce::StringArray presets;
        foreachFile(directory, "*.xml", [&](const juce::File& f) {
            if (categoryFilter.isEmpty() || getPresetCategory(f) == categoryFilter)
                presets.add(f.getFileNameWithoutExtension());
        });
        return presets;
    }

    void setPresetRating(const juce::File& file, int rating)
    {
        juce::XmlDocument xmlDoc(file);
        std::unique_ptr<juce::XmlElement> xml(xmlDoc.getDocumentElement());
        if (xml == nullptr)
        {
            // If file doesn't exist yet as xml, create a basic state element
            xml = std::make_unique<juce::XmlElement>(apvts.state.getType());
        }
        xml->setAttribute("rating", juce::jlimit(0, 5, rating));
        xml->writeTo(file);
    }

    int getPresetRating(const juce::File& file)
    {
        juce::XmlDocument xmlDoc(file);
        std::unique_ptr<juce::XmlElement> xml(xmlDoc.getDocumentElement());
        if (xml != nullptr && xml->hasAttribute("rating"))
            return xml->getIntAttribute("rating");
        return 0;
    }

    juce::StringArray getFavoritePresets(const juce::File& directory)
    {
        juce::StringArray favs;
        foreachFile(directory, "*.xml", [&](const juce::File& f) {
            if (getPresetRating(f) > 0)
                favs.add(f.getFileNameWithoutExtension());
        });
        return favs;
    }

    static juce::Array<PresetInfo> searchAndFilterFactoryPresets(const juce::String& categoryFilter = "", const juce::String& searchQuery = "")
    {
        auto all = getFactoryPresets();
        juce::Array<PresetInfo> filtered;
        for (const auto& p : all)
        {
            bool matchesCategory = categoryFilter.isEmpty() || categoryFilter == "All" || p.category.equalsIgnoreCase(categoryFilter);
            bool matchesQuery = searchQuery.isEmpty() || p.name.containsIgnoreCase(searchQuery) || p.description.containsIgnoreCase(searchQuery);
            if (matchesCategory && matchesQuery)
                filtered.add(p);
        }
        return filtered;
    }

    static juce::Array<PresetInfo> getFilteredFactoryPresets(const juce::String& categoryFilter = "")
    {
        auto all = getFactoryPresets();
        if (categoryFilter.isEmpty() || categoryFilter == "All")
            return all;
        
        juce::Array<PresetInfo> filtered;
        for (const auto& p : all)
        {
            if (p.category == categoryFilter)
                filtered.add(p);
        }
        return filtered;
    }

    static juce::Array<PresetInfo> getFactoryPresets()
    {
        juce::Array<PresetInfo> presets;

        // 1. Init / Clean Slate
        presets.add({"Init", "Utility", "Clean starting point", true, 0});

        // 2. Ambient Textures
        presets.add({"Ambient Haze", "Ambient", "Slow evolving pads with heavy diffusion", true, 0});
        presets.add({"Glacial Drift", "Ambient", "Ice-cold granular clouds", true, 0});
        presets.add({"Cathedral Shimmer", "Ambient", "Massive reverb tails with pitch-shifted grains", true, 0});
        presets.add({"Dark Matter", "Ambient", "Deep, ominous atmospheric bed", true, 0});

        // 3. Rhythmic / Sequenced
        presets.add({"Mosaic Sequence", "Rhythmic", "Tight 16th-note granular patterns", true, 0});
        presets.add({"Arp Weaver", "Rhythmic", "Arpeggiated grain clouds", true, 0});
        presets.add({"Grid Lock", "Rhythmic", "Quantized sync to host tempo", true, 0});
        presets.add({"Stutter Edit", "Rhythmic", "Glitchy rhythmic chopping", true, 0});

        // 4. Experimental / Sound Design
        presets.add({"Tunnel Vision", "Experimental", "Deep recursive feedback tunnels", true, 0});
        presets.add({"Glitch Storm", "Experimental", "Chaotic spray with high jitter", true, 0});
        presets.add({"Spectral Smear", "Experimental", "Frozen spectral blur", true, 0});
        presets.add({"Strum Field", "Experimental", "Strummed grain clusters", true, 0});

        // 5. Creative Effects
        presets.add({"Reverse Cosmos", "Creative", "Backwards grain probability maxed", true, 0});
        presets.add({"Space Guitar", "Creative", "Ambient guitar-style swells", true, 0});
        presets.add({"Vinyl Dust", "Creative", "Lo-fi texture with wow/flutter", true, 0});

        return presets;
    }

    static LoadResult loadFactoryPreset(juce::AudioProcessorValueTreeState& apvts, const juce::String& presetName)
    {
        // This creates the parameter values programmatically for factory presets
        // No file I/O needed - just sets APVTS values directly
        
        if (presetName == "Init")
        {
            return applyPresetValues(apvts, getInitValues());
        }
        else if (presetName == "Ambient Haze")
        {
            return applyPresetValues(apvts, getAmbientHazeValues());
        }
        else if (presetName == "Glacial Drift")
        {
            return applyPresetValues(apvts, getGlacialDriftValues());
        }
        else if (presetName == "Cathedral Shimmer")
        {
            return applyPresetValues(apvts, getCathedralShimmerValues());
        }
        else if (presetName == "Dark Matter")
        {
            return applyPresetValues(apvts, getDarkMatterValues());
        }
        else if (presetName == "Mosaic Sequence")
        {
            return applyPresetValues(apvts, getMosaicSequenceValues());
        }
        else if (presetName == "Arp Weaver")
        {
            return applyPresetValues(apvts, getArpWeaverValues());
        }
        else if (presetName == "Grid Lock")
        {
            return applyPresetValues(apvts, getGridLockValues());
        }
        else if (presetName == "Stutter Edit")
        {
            return applyPresetValues(apvts, getStutterEditValues());
        }
        else if (presetName == "Tunnel Vision")
        {
            return applyPresetValues(apvts, getTunnelVisionValues());
        }
        else if (presetName == "Glitch Storm")
        {
            return applyPresetValues(apvts, getGlitchStormValues());
        }
        else if (presetName == "Spectral Smear")
        {
            return applyPresetValues(apvts, getSpectralSmearValues());
        }
        else if (presetName == "Strum Field")
        {
            return applyPresetValues(apvts, getStrumFieldValues());
        }
        else if (presetName == "Reverse Cosmos")
        {
            return applyPresetValues(apvts, getReverseCosmosValues());
        }
        else if (presetName == "Space Guitar")
        {
            return applyPresetValues(apvts, getSpaceGuitarValues());
        }
        else if (presetName == "Vinyl Dust")
        {
            return applyPresetValues(apvts, getVinylDustValues());
        }

        return LoadResult::FileNotFound;
    }

    bool isFactoryPreset(const juce::String& name)
    {
        for (auto& p : getFactoryPresets())
        {
            if (p.name == name) return true;
        }
        return false;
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

    struct ParamValue { juce::String id; float value; };

    static LoadResult applyPresetValues(juce::AudioProcessorValueTreeState& apvts, const juce::Array<ParamValue>& values)
    {
        for (auto& pv : values)
        {
            auto* param = apvts.getParameter(pv.id);
            if (param != nullptr)
            {
                param->setValueNotifyingHost(param->getNormalisableRange().convertTo0to1(pv.value));
            }
        }
        return LoadResult::Success;
    }

    // Factory preset value definitions - using helper to avoid brace init issues
    static juce::Array<ParamValue> createArray(std::initializer_list<ParamValue> list)
    {
        juce::Array<ParamValue> arr;
        arr.addArray(list);
        return arr;
    }

    static juce::Array<ParamValue> getInitValues()
    {
        return createArray({
            {"ACTIVITY", 0.5f}, {"TIME", 0.5f}, {"SHAPE", 0.5f}, {"REPEATS", 0.5f},
            {"FILTER", 0.5f}, {"SPACE", 0.3f}, {"MIX", 0.5f}, {"LOOP_LEVEL", 0.8f},
            {"MOD_RATE", 0.5f}, {"MOD_DEPTH", 0.2f}, {"RESONANCE", 0.1f}, {"PITCH_DRIFT", 0.2f},
            {"SNAP_STRENGTH", 0.5f}, {"TEMPO_MODE", 0.0f}, {"BPM", 120.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 1.0f}, {"SPRAY", 0.2f}, {"SPREAD", 0.5f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 0.0f}, {"REV_PROB", 0.0f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 1.0f},
            {"REVERB_MODE", 2.0f}, {"LOOP_FADE", 1.0f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 0.0f}
        });
    }

    static juce::Array<ParamValue> getAmbientHazeValues()
    {
        return createArray({
            {"ACTIVITY", 0.35f}, {"TIME", 0.75f}, {"SHAPE", 0.3f}, {"REPEATS", 0.65f},
            {"FILTER", 0.4f}, {"SPACE", 0.85f}, {"MIX", 0.6f}, {"LOOP_LEVEL", 0.7f},
            {"MOD_RATE", 0.15f}, {"MOD_DEPTH", 0.3f}, {"RESONANCE", 0.2f}, {"PITCH_DRIFT", 0.4f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 120.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.8f}, {"SPRAY", 0.6f}, {"SPREAD", 0.8f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 5.0f}, {"REV_PROB", 0.1f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.9f},
            {"REVERB_MODE", 3.0f}, {"LOOP_FADE", 0.8f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 3.0f} // Haze
        });
    }


    static juce::Array<ParamValue> getGlacialDriftValues()
    {
        return createArray({
            {"ACTIVITY", 0.25f}, {"TIME", 0.9f}, {"SHAPE", 0.15f}, {"REPEATS", 0.75f},
            {"FILTER", 0.3f}, {"SPACE", 0.9f}, {"MIX", 0.7f}, {"LOOP_LEVEL", 0.6f},
            {"MOD_RATE", 0.08f}, {"MOD_DEPTH", 0.4f}, {"RESONANCE", 0.15f}, {"PITCH_DRIFT", 0.5f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 60.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.7f}, {"SPRAY", 0.4f}, {"SPREAD", 0.9f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 6.0f}, {"REV_PROB", 0.05f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.85f},
            {"REVERB_MODE", 3.0f}, {"LOOP_FADE", 0.9f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 3.0f} // Haze
        });
    }


    static juce::Array<ParamValue> getCathedralShimmerValues()
    {
        return createArray({
            {"ACTIVITY", 0.45f}, {"TIME", 0.6f}, {"SHAPE", 0.65f}, {"REPEATS", 0.8f},
            {"FILTER", 0.6f}, {"SPACE", 1.0f}, {"MIX", 0.65f}, {"LOOP_LEVEL", 0.8f},
            {"MOD_RATE", 0.2f}, {"MOD_DEPTH", 0.5f}, {"RESONANCE", 0.4f}, {"PITCH_DRIFT", 0.6f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 120.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.75f}, {"SPRAY", 0.7f}, {"SPREAD", 1.0f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 7.0f}, {"REV_PROB", 0.2f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 1.0f},
            {"REVERB_MODE", 3.0f}, {"LOOP_FADE", 0.7f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 4.0f}
        });
    }

    static juce::Array<ParamValue> getDarkMatterValues()
    {
        return createArray({
            {"ACTIVITY", 0.6f}, {"TIME", 0.4f}, {"SHAPE", 0.8f}, {"REPEATS", 0.9f},
            {"FILTER", 0.2f}, {"SPACE", 0.7f}, {"MIX", 0.8f}, {"LOOP_LEVEL", 0.9f},
            {"MOD_RATE", 0.1f}, {"MOD_DEPTH", 0.2f}, {"RESONANCE", 0.6f}, {"PITCH_DRIFT", 0.3f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 80.0f}, {"FREEZE", 1.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.6f}, {"SPRAY", 0.3f}, {"SPREAD", 0.4f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 8.0f}, {"REV_PROB", 0.0f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.7f},
            {"REVERB_MODE", 1.0f}, {"LOOP_FADE", 1.0f}, {"KILL_DRY", 1.0f}, {"TRAILS", 1.0f},
            {"ALGO", 4.0f}
        });
    }

    static juce::Array<ParamValue> getMosaicSequenceValues()
    {
        return createArray({
            {"ACTIVITY", 0.8f}, {"TIME", 0.3f}, {"SHAPE", 0.0f}, {"REPEATS", 0.4f},
            {"FILTER", 0.7f}, {"SPACE", 0.2f}, {"MIX", 0.5f}, {"LOOP_LEVEL", 0.8f},
            {"MOD_RATE", 0.0f}, {"MOD_DEPTH", 0.0f}, {"RESONANCE", 0.3f}, {"PITCH_DRIFT", 0.0f},
            {"SNAP_STRENGTH", 1.0f}, {"TEMPO_MODE", 1.0f}, {"BPM", 120.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 3.0f}, {"GAIN", 0.9f}, {"SPRAY", 0.1f}, {"SPREAD", 0.3f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 0.0f}, {"REV_PROB", 0.0f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 1.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.8f},
            {"REVERB_MODE", 0.0f}, {"LOOP_FADE", 0.5f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 0.0f}
        });
    }

    static juce::Array<ParamValue> getArpWeaverValues()
    {
        return createArray({
            {"ACTIVITY", 0.7f}, {"TIME", 0.25f}, {"SHAPE", 0.85f}, {"REPEATS", 0.35f},
            {"FILTER", 0.65f}, {"SPACE", 0.3f}, {"MIX", 0.6f}, {"LOOP_LEVEL", 0.7f},
            {"MOD_RATE", 4.0f}, {"MOD_DEPTH", 0.6f}, {"RESONANCE", 0.4f}, {"PITCH_DRIFT", 0.3f},
            {"SNAP_STRENGTH", 0.8f}, {"TEMPO_MODE", 1.0f}, {"BPM", 140.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 3.0f}, {"GAIN", 0.85f}, {"SPRAY", 0.5f}, {"SPREAD", 0.6f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 0.0f}, {"REV_PROB", 0.3f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 1.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.9f},
            {"REVERB_MODE", 1.0f}, {"LOOP_FADE", 0.6f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 8.0f}
        });
    }

    static juce::Array<ParamValue> getGridLockValues()
    {
        return createArray({
            {"ACTIVITY", 0.9f}, {"TIME", 0.2f}, {"SHAPE", 0.0f}, {"REPEATS", 0.5f},
            {"FILTER", 0.8f}, {"SPACE", 0.1f}, {"MIX", 0.4f}, {"LOOP_LEVEL", 0.9f},
            {"MOD_RATE", 0.0f}, {"MOD_DEPTH", 0.0f}, {"RESONANCE", 0.5f}, {"PITCH_DRIFT", 0.0f},
            {"SNAP_STRENGTH", 1.0f}, {"TEMPO_MODE", 1.0f}, {"BPM", 128.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 4.0f}, {"GAIN", 1.0f}, {"SPRAY", 0.0f}, {"SPREAD", 0.2f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 1.0f}, {"REV_PROB", 0.0f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 1.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.7f},
            {"REVERB_MODE", 0.0f}, {"LOOP_FADE", 0.3f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 1.0f}
        });
    }

    static juce::Array<ParamValue> getStutterEditValues()
    {
        return createArray({
            {"ACTIVITY", 1.0f}, {"TIME", 0.1f}, {"SHAPE", 0.5f}, {"REPEATS", 0.2f},
            {"FILTER", 0.5f}, {"SPACE", 0.05f}, {"MIX", 0.8f}, {"LOOP_LEVEL", 0.5f},
            {"MOD_RATE", 20.0f}, {"MOD_DEPTH", 0.8f}, {"RESONANCE", 0.7f}, {"PITCH_DRIFT", 0.5f},
            {"SNAP_STRENGTH", 0.3f}, {"TEMPO_MODE", 0.0f}, {"BPM", 160.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 4.0f}, {"GAIN", 1.0f}, {"SPRAY", 0.8f}, {"SPREAD", 0.4f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 9.0f}, {"REV_PROB", 0.5f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.9f},
            {"REVERB_MODE", 0.0f}, {"LOOP_FADE", 0.1f}, {"KILL_DRY", 0.0f}, {"TRAILS", 0.0f},
            {"ALGO", 7.0f}
        });
    }

    static juce::Array<ParamValue> getTunnelVisionValues()
    {
        return createArray({
            {"ACTIVITY", 0.5f}, {"TIME", 0.8f}, {"SHAPE", 0.9f}, {"REPEATS", 0.95f},
            {"FILTER", 0.4f}, {"SPACE", 0.6f}, {"MIX", 0.7f}, {"LOOP_LEVEL", 0.95f},
            {"MOD_RATE", 0.3f}, {"MOD_DEPTH", 0.4f}, {"RESONANCE", 0.8f}, {"PITCH_DRIFT", 0.2f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 100.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.7f}, {"SPRAY", 0.3f}, {"SPREAD", 0.7f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 4.0f}, {"REV_PROB", 0.15f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.95f},
            {"REVERB_MODE", 2.0f}, {"LOOP_FADE", 0.95f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 4.0f}
        });
    }

    static juce::Array<ParamValue> getGlitchStormValues()
    {
        return createArray({
            {"ACTIVITY", 1.0f}, {"TIME", 0.15f}, {"SHAPE", 0.7f}, {"REPEATS", 0.3f},
            {"FILTER", 0.3f}, {"SPACE", 0.2f}, {"MIX", 0.9f}, {"LOOP_LEVEL", 0.4f},
            {"MOD_RATE", 15.0f}, {"MOD_DEPTH", 1.0f}, {"RESONANCE", 0.9f}, {"PITCH_DRIFT", 0.8f},
            {"SNAP_STRENGTH", 0.1f}, {"TEMPO_MODE", 0.0f}, {"BPM", 180.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 4.0f}, {"GAIN", 0.8f}, {"SPRAY", 1.0f}, {"SPREAD", 0.8f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 9.0f}, {"REV_PROB", 0.8f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 1.0f},
            {"REVERB_MODE", 0.0f}, {"LOOP_FADE", 0.2f}, {"KILL_DRY", 0.0f}, {"TRAILS", 0.0f},
            {"ALGO", 7.0f}
        });
    }

    static juce::Array<ParamValue> getSpectralSmearValues()
    {
        return createArray({
            {"ACTIVITY", 0.4f}, {"TIME", 0.95f}, {"SHAPE", 0.5f}, {"REPEATS", 0.85f},
            {"FILTER", 0.5f}, {"SPACE", 0.5f}, {"MIX", 0.6f}, {"LOOP_LEVEL", 0.8f},
            {"MOD_RATE", 0.2f}, {"MOD_DEPTH", 0.3f}, {"RESONANCE", 0.2f}, {"PITCH_DRIFT", 0.7f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 70.0f}, {"FREEZE", 1.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.6f}, {"SPRAY", 0.5f}, {"SPREAD", 0.5f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 7.0f}, {"REV_PROB", 0.1f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.8f},
            {"REVERB_MODE", 2.0f}, {"LOOP_FADE", 0.9f}, {"KILL_DRY", 1.0f}, {"TRAILS", 1.0f},
            {"ALGO", 4.0f}
        });
    }

    static juce::Array<ParamValue> getStrumFieldValues()
    {
        return createArray({
            {"ACTIVITY", 0.65f}, {"TIME", 0.4f}, {"SHAPE", 0.3f}, {"REPEATS", 0.5f},
            {"FILTER", 0.7f}, {"SPACE", 0.4f}, {"MIX", 0.55f}, {"LOOP_LEVEL", 0.7f},
            {"MOD_RATE", 2.5f}, {"MOD_DEPTH", 0.5f}, {"RESONANCE", 0.3f}, {"PITCH_DRIFT", 0.2f},
            {"SNAP_STRENGTH", 0.6f}, {"TEMPO_MODE", 1.0f}, {"BPM", 110.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 3.0f}, {"GAIN", 0.85f}, {"SPRAY", 0.4f}, {"SPREAD", 0.7f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 0.0f}, {"REV_PROB", 0.0f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 1.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.8f},
            {"REVERB_MODE", 1.0f}, {"LOOP_FADE", 0.7f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 5.0f}
        });
    }

    static juce::Array<ParamValue> getReverseCosmosValues()
    {
        return createArray({
            {"ACTIVITY", 0.5f}, {"TIME", 0.6f}, {"SHAPE", 0.5f}, {"REPEATS", 0.7f},
            {"FILTER", 0.5f}, {"SPACE", 0.6f}, {"MIX", 0.6f}, {"LOOP_LEVEL", 0.8f},
            {"MOD_RATE", 0.5f}, {"MOD_DEPTH", 0.4f}, {"RESONANCE", 0.3f}, {"PITCH_DRIFT", 0.4f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 120.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.8f}, {"SPRAY", 0.5f}, {"SPREAD", 0.6f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 5.0f}, {"REV_PROB", 1.0f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 1.0f}, {"MASTER_WET_VOL", 0.9f},
            {"REVERB_MODE", 2.0f}, {"LOOP_FADE", 0.8f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 3.0f}
        });
    }

    static juce::Array<ParamValue> getSpaceGuitarValues()
    {
        return createArray({
            {"ACTIVITY", 0.3f}, {"TIME", 0.7f}, {"SHAPE", 0.2f}, {"REPEATS", 0.8f},
            {"FILTER", 0.45f}, {"SPACE", 0.8f}, {"MIX", 0.5f}, {"LOOP_LEVEL", 0.6f},
            {"MOD_RATE", 0.1f}, {"MOD_DEPTH", 0.2f}, {"RESONANCE", 0.15f}, {"PITCH_DRIFT", 0.3f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 90.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.75f}, {"SPRAY", 0.3f}, {"SPREAD", 0.7f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 5.0f}, {"REV_PROB", 0.05f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.85f},
            {"REVERB_MODE", 3.0f}, {"LOOP_FADE", 0.85f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 3.0f}
        });
    }

    static juce::Array<ParamValue> getVinylDustValues()
    {
        return createArray({
            {"ACTIVITY", 0.55f}, {"TIME", 0.45f}, {"SHAPE", 0.4f}, {"REPEATS", 0.55f},
            {"FILTER", 0.35f}, {"SPACE", 0.25f}, {"MIX", 0.65f}, {"LOOP_LEVEL", 0.5f},
            {"MOD_RATE", 0.8f}, {"MOD_DEPTH", 0.6f}, {"RESONANCE", 0.25f}, {"PITCH_DRIFT", 0.5f},
            {"SNAP_STRENGTH", 0.0f}, {"TEMPO_MODE", 0.0f}, {"BPM", 100.0f}, {"FREEZE", 0.0f},
            {"SUBDIV", 2.0f}, {"GAIN", 0.7f}, {"SPRAY", 0.6f}, {"SPREAD", 0.4f},
            {"PITCH_JITTER", 0.0f}, {"WINDOW_TYPE", 8.0f}, {"REV_PROB", 0.1f},
            {"LOOPER_MODE", 1.0f}, {"LOOPER_REC", 0.0f}, {"LOOPER_ODUB", 0.0f},
            {"LOOPER_QUANT", 0.0f}, {"LOOPER_REV", 0.0f}, {"MASTER_WET_VOL", 0.7f},
            {"REVERB_MODE", 0.0f}, {"LOOP_FADE", 0.6f}, {"KILL_DRY", 0.0f}, {"TRAILS", 1.0f},
            {"ALGO", 2.0f}
        });
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetManager)
};