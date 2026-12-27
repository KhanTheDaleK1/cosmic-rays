#pragma once

#include "Version.h"
#include "PresetManager.h"
#include "helpers/PhosphorPatchJack.h"
#include <juce_gui_basics/juce_gui_basics.h>

#define ENABLE_ENHANCED_VISUALIZERS 1

class CosmicRaysAudioProcessor;

class CustomLookAndFeel : public juce::LookAndFeel_V4 {
public:
    CustomLookAndFeel();
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    
    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    static float getHalogenFlicker() noexcept;
    static void drawScrew (juce::Graphics& g, float cx, float cy, float r = 5.0f);
    
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawGroupComponentOutline (juce::Graphics& g, int width, int height, const juce::String& text,
                                    const juce::Justification& position, juce::GroupComponent& group) override;
    void drawLabel (juce::Graphics& g, juce::Label& label) override;
    
    struct Colors {
        static inline const juce::Colour agedPlastic  { 0xFFC5B381 };
        static inline const juce::Colour puttyGrey     { 0xFFBDB7AB };
        static inline const juce::Colour appleGreen    { 0xFF61BB46 };
        static inline const juce::Colour appleYellow   { 0xFFFDB827 };
        static inline const juce::Colour appleOrange   { 0xFFF58220 };
        static inline const juce::Colour appleRed      { 0xFFE03A3E };
        static inline const juce::Colour applePurple   { 0xFF963D97 };
        static inline const juce::Colour appleBlue     { 0xFF009DDC };
        static inline const juce::Colour phosphorGreen { 0xFF33FF33 };
        static inline const juce::Colour scopeBg       { 0xFF000F00 };
    };
};

class FilterVisualizer : public juce::Component {
public:
    FilterVisualizer(CosmicRaysAudioProcessor& p)
        : audioProcessor(p),
          fft(fftOrder),
          hannWindow(fftSize, juce::dsp::WindowingFunction<float>::hann) {
        fftData.fill(0.0f);
        smoothedBins.fill(0.0f);
    }
    void paint(juce::Graphics& g) override;
private:
    static constexpr int fftOrder = 9; // 512-point FFT matching scopeBuffer
    static constexpr int fftSize = 1 << fftOrder;
    CosmicRaysAudioProcessor& audioProcessor;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> hannWindow;
    std::array<float, fftSize * 2> fftData;
    std::array<float, fftSize / 2> smoothedBins;
};

class PitchVisualizer : public juce::Component {
public:
    PitchVisualizer(CosmicRaysAudioProcessor& p) : audioProcessor(p) {}
    void paint(juce::Graphics& g) override;
private:
    CosmicRaysAudioProcessor& audioProcessor;
};

class DensityMeter : public juce::Component {
public:
    DensityMeter(CosmicRaysAudioProcessor& p) : audioProcessor(p) {}
    void paint(juce::Graphics& g) override;
private:
    CosmicRaysAudioProcessor& audioProcessor;
};

class WaveformVisualizer : public juce::Component {
public:
    WaveformVisualizer(CosmicRaysAudioProcessor& p) : audioProcessor(p) {}
    void paint(juce::Graphics& g) override;
private:
    CosmicRaysAudioProcessor& audioProcessor;
};

class HelpComponent : public juce::Component {
public:
    HelpComponent(const juce::String& version);
    void paint(juce::Graphics& g) override;
    void resized() override;
private:
    juce::TextEditor textEditor;
};

class UpdateOverlayComponent : public juce::Component, public juce::Thread {
public:
    UpdateOverlayComponent();
    ~UpdateOverlayComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void setLatestVersion(const juce::String& version);
    void run() override;

private:
    void archiveCurrentVersion();

    juce::Label titleLabel;
    juce::Label statusLabel;
    juce::TextButton installButton;
    juce::TextButton cancelButton;
    juce::ToggleButton keepOldButton;
    juce::String downloadUrl;
    juce::String newVersionTag;
    std::atomic<bool> archiveRequested { false };
    std::shared_ptr<std::atomic<bool>> aliveFlag = std::make_shared<std::atomic<bool>>(true);
};

// ... other includes if they were there ...

class CosmicRaysAudioProcessorEditor  : public juce::AudioProcessorEditor,
 public juce::Timer
{
public:
    CosmicRaysAudioProcessorEditor (CosmicRaysAudioProcessor&);
    ~CosmicRaysAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    bool keyPressed (const juce::KeyPress& key) override;
    void modifierKeysChanged (const juce::ModifierKeys& modifiers) override;

private:
    juce::String currentVersion = PROJECT_VERSION_STRING;
    CustomLookAndFeel customLookAndFeel;
    CosmicRaysAudioProcessor& audioProcessor;

    FilterVisualizer filterVis;
    PitchVisualizer pitchVis;
    DensityMeter densityMeter;
    WaveformVisualizer waveformVis;
    HelpComponent helpOverlay;
    UpdateOverlayComponent updateOverlay;

    juce::Slider activitySlider, repeatsSlider, filterSlider, spaceSlider, mixSlider, loopLevelSlider, gainSlider;
    juce::Slider modRateSlider, modDepthSlider, spraySlider, spreadSlider;
    juce::Slider jitterSlider, revProbSlider, resonanceSlider;
    juce::ComboBox algoBox, looperModeBox, windowTypeBox, presetBox, categoryBox;
    juce::GroupComponent looperBox, timeBox, shapeBox, grainBox, modBox;
    juce::TextButton helpButton, shiftButton, tapButton, looperRecButton, looperOdubButton, freezeButton; 
    juce::TextButton undoButton, redoButton, feedbackButton, testRiffButton, updateButton, panicButton;
    juce::TextButton diceButton; // Added for micro-preset dice randomization
    juce::TextButton quantizeButton, reverseButton;
    juce::TextButton time1_4Button, time1_2Button, time1xButton, time2xButton, time4xButton, time8xButton;
    juce::TextButton shapeAButton, shapeBButton, shapeCButton, shapeDButton;
    juce::ToggleButton killDryButton, trailsButton;

    juce::Label activityLabel, repeatsLabel, filterLabel, spaceLabel, mixLabel, loopLevelLabel, algoLabel, gainLabel, looperModeLabel;
    juce::Label modRateLabel, modDepthLabel, killDryLabel, trailsLabel, sprayLabel, spreadLabel;
    juce::Label jitterLabel, revProbLabel, resonanceLabel;
    juce::Label resLabel, modRateLabelHeader, modDepthLabelHeader;
    juce::Label cpuLabel, ramLabel;
    juce::Label waveformVisLabel, pitchVisLabel, filterVisLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> activityAttach, repeatsAttach, filterAttach, spaceAttach, mixAttach, loopLevelAttach, gainAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> modRateAttach, modDepthAttach, sprayAttach, spreadAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> jitterAttach, revProbAttach, resonanceAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> algoAttach, looperModeAttach, windowTypeAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> quantizeAttach, reverseAttach, freezeAttach, looperRecAttach, looperOdubAttach, killDryAttach, trailsAttach;

    std::unique_ptr<PresetManager> presetManager;

    void updatePresetList();
    juce::TextEditor presetSearchBox;
    // Category Tabs
    juce::TextButton allCategoryButton, ambientCategoryButton, rhythmicCategoryButton, experimentalCategoryButton, creativeCategoryButton, utilityCategoryButton;
    juce::String currentCategoryFilter = "All";
    void setCategoryFilter(const juce::String& category);
    void filterPresetList();

    bool isFineMode = false;
    void updateLabels();

    juce::Image plasticTexture;
    juce::Image logoImage;
    void createPlasticTexture();

    // Tap Tempo State
    juce::Array<double> tapTimes;
    void handleTap();

    std::shared_ptr<std::atomic<bool>> aliveFlag_ = std::make_shared<std::atomic<bool>>(true);
    vgd_patch::PhosphorPatchJack phosphorJack_{"TO PHOSPHOR", juce::Colour(0xff00e5ff)};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CosmicRaysAudioProcessorEditor)
};