#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetManager.h"

// Platform-specific headers for memory usage reporting
#if JUCE_MAC
#include <mach/mach.h>
#elif JUCE_LINUX
#include <sys/sysinfo.h>
#include <unistd.h>
#endif

/** 
 * Returns current resident memory usage in Megabytes.
 */
static double getMemoryUsageInMB() {
#if JUCE_MAC
    struct mach_task_basic_info info;
    mach_msg_type_number_t infoCount = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &infoCount) == KERN_SUCCESS)
        return (double)info.resident_size / (1024.0 * 1024.0);
#elif JUCE_LINUX
    long rss = 0L;
    FILE* fp = NULL;
    if ( (fp = fopen( "/proc/self/statm", "r" )) == NULL ) return 0.0;
    if ( fscanf( fp, "%*s%ld", &rss ) != 1 ) { fclose( fp ); return 0.0; }
    fclose( fp );
    return (double)rss * (double)sysconf(_SC_PAGESIZE) / (1024.0 * 1024.0);
#endif
    return 0.0;
}

/**
 * Shared 1970s halogen filament shimmer (~7% subtle warm breathe in unison across all lamps).
 */
float CustomLookAndFeel::getHalogenFlicker() noexcept
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float raw = 0.965f
                    + 0.018f * static_cast<float>(std::sin(t * 5.2))
                    + 0.010f * static_cast<float>(std::sin(t * 17.3))
                    + 0.007f * static_cast<float>(std::cos(t * 31.7));
    return juce::jlimit(0.91f, 1.00f, raw);
}

void CustomLookAndFeel::drawScrew (juce::Graphics& g, float cx, float cy, float r)
{
    g.setColour (juce::Colour (0x88000000));
    g.fillEllipse (cx - r, cy - r + 0.8f, r * 2.0f + 0.6f, r * 2.0f + 0.6f);
    juce::ColourGradient sg (juce::Colour (0xffe2e8f0), cx - r, cy - r,
                             juce::Colour (0xff475569), cx + r, cy + r, false);
    g.setGradientFill (sg);
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colour (0xff1e293b));
    g.drawLine (cx - r * 0.55f, cy - r * 0.35f, cx + r * 0.55f, cy + r * 0.35f, 1.3f);
}

/**
 * Custom LookAndFeel implementation for 1970s brushed-steel & chrome hardware aesthetic.
 */
void CustomLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (8);
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centreX = bounds.getCentreX();
    auto centreY = bounds.getCentreY();
    auto toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // Outer dial tick marks
    g.setColour (juce::Colour (0xff64748b).withAlpha (0.55f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = rotaryStartAngle + (static_cast<float>(i) / 10.0f) * (rotaryEndAngle - rotaryStartAngle);
        const float r0 = radius * 0.90f;
        const float r1 = radius * (i % 5 == 0 ? 1.05f : 0.99f);
        g.drawLine (centreX + std::sin(a) * r0, centreY - std::cos(a) * r0,
                    centreX + std::sin(a) * r1, centreY - std::cos(a) * r1, i % 5 == 0 ? 1.2f : 0.8f);
    }

    // 1970s Brushed-Chrome Skirted Pot
    const float knobR = radius * 0.80f;
    g.setColour (juce::Colour (0x99000000));
    g.fillEllipse (centreX - knobR + 1.2f, centreY - knobR + 2.0f, knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient skirtGrad (juce::Colour (0xff2c3138), centreX, centreY - knobR,
                                    juce::Colour (0xff0b0d10), centreX, centreY + knobR, false);
    g.setGradientFill (skirtGrad);
    g.fillEllipse (centreX - knobR, centreY - knobR, knobR * 2.0f, knobR * 2.0f);
    g.setColour (juce::Colour (0xff475569));
    g.drawEllipse (centreX - knobR, centreY - knobR, knobR * 2.0f, knobR * 2.0f, 0.9f);

    // Brushed chrome top cap
    const float capR = knobR * 0.77f;
    juce::ColourGradient chromeGrad (juce::Colour (0xfff8fafc), centreX - capR, centreY - capR,
                                     juce::Colour (0xff475569), centreX + capR, centreY + capR, false);
    chromeGrad.addColour (0.30, juce::Colour (0xffcbd5e1));
    chromeGrad.addColour (0.52, juce::Colour (0xfff1f5f9));
    chromeGrad.addColour (0.78, juce::Colour (0xff64748b));
    g.setGradientFill (chromeGrad);
    g.fillEllipse (centreX - capR, centreY - capR, capR * 2.0f, capR * 2.0f);

    g.setColour (juce::Colour (0xbbffffff));
    g.drawEllipse (centreX - capR, centreY - capR, capR * 2.0f, capR * 2.0f, 0.9f);

    // Indicator notch
    g.setColour (juce::Colour (0xFF0f172a));
    juce::Path p;
    p.addRoundedRectangle (-1.3f, -capR + 1.5f, 2.6f, capR * 0.56f, 1.0f);
    g.fillPath (p, juce::AffineTransform::rotation (toAngle).translated (centreX, centreY));

    // Value readout centered cleanly inside the lower half of the chrome cap
    g.setColour (juce::Colour (0xFF0f172a));
    g.setFont (juce::FontOptions ("Courier", juce::jlimit (8.0f, 11.0f, capR * 0.62f), juce::Font::bold));
    juce::String text;
    if (slider.getName() == "Filter") text = "LPF";
    else text = slider.getComponentID().isEmpty() ? juce::String (juce::roundToInt (sliderPos * 100)) : slider.getComponentID();
    const juce::Rectangle<float> valRect (centreX - capR * 1.15f, centreY + capR * 0.16f, capR * 2.3f, capR * 0.68f);
    g.drawFittedText (text, valRect.toNearestInt(), juce::Justification::centred, 1);
}

juce::Font CustomLookAndFeel::getTextButtonFont (juce::TextButton&, int) {
    return juce::FontOptions ("Courier", 11.5f, juce::Font::bold);
}

void CustomLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const auto b = button.getLocalBounds().toFloat();
    const auto text = button.getButtonText();
    const bool isOn = button.getToggleState();
    const bool isPressed = shouldDrawButtonAsDown || isOn;

    // Recessed bezel socket
    g.setColour (juce::Colour (0xff07090b));
    g.fillRoundedRectangle (b, 4.0f);

    auto cap = b.reduced (1.5f);
    if (isPressed)
        cap = cap.translated (0.0f, 0.8f);

    const bool isUpdate = (text == "UPDATE!");
    const juce::Colour topCol = isUpdate ? juce::Colour (0xff5c3a14)
                              : isOn     ? juce::Colour (0xff232a32)
                              : (shouldDrawButtonAsHighlighted ? juce::Colour (0xff313842) : juce::Colour (0xff282e36));
    const juce::Colour botCol = isUpdate ? juce::Colour (0xff352008)
                              : isOn     ? juce::Colour (0xff15191e)
                              : juce::Colour (0xff191d23);

    juce::ColourGradient capGrad (topCol, cap.getX(), cap.getY(), botCol, cap.getX(), cap.getBottom(), false);
    g.setGradientFill (capGrad);
    g.fillRoundedRectangle (cap, 3.0f);

    // Specular top bevel
    g.setColour (juce::Colour (isPressed ? 0x1affffff : 0x30ffffff));
    g.drawLine (cap.getX() + 2.5f, cap.getY() + 0.8f, cap.getRight() - 2.5f, cap.getY() + 0.8f, 1.0f);

    g.setColour (isUpdate ? juce::Colour (0xffd97706) : (isOn ? juce::Colour (0xff64748b) : juce::Colour (0xff3f4752)));
    g.drawRoundedRectangle (cap, 3.0f, 1.0f);

    // Unison Halogen Jewel Lamp for toggleable/tap switches
    const bool shouldShowLed = (button.getClickingTogglesState() || text == "TAP")
                               && text != "?" && text != "BUG" && text != "UNDO" && text != "REDO" && text != "UPDATE!";
    if (shouldShowLed)
    {
        const float lx = cap.getX() + 7.5f;
        const float ly = cap.getCentreY();
        const bool isAmber = (text == "FREEZE" || text == "TAP" || text == "QUANT" || text == "REV");
        const juce::Colour onCol = isAmber ? juce::Colour (0xfff59e0b) : juce::Colour (0xff22c55e);

        g.setColour (juce::Colour (0xff090b0d));
        g.fillEllipse (lx - 3.2f, ly - 3.2f, 6.4f, 6.4f);

        if (isOn)
        {
            const float hal = getHalogenFlicker();
            g.setColour (onCol.withAlpha (0.35f * hal));
            g.fillEllipse (lx - 5.2f, ly - 5.2f, 10.4f, 10.4f);
            g.setColour (onCol.withAlpha (0.88f * hal));
            g.fillEllipse (lx - 2.4f, ly - 2.4f, 4.8f, 4.8f);
            g.setColour (juce::Colour (0xfffef3c7).withAlpha (0.85f * hal));
            g.fillEllipse (lx - 1.1f, ly - 1.1f, 2.2f, 2.0f);
        }
        else
        {
            g.setColour (onCol.darker (2.4f).withAlpha (0.55f));
            g.fillEllipse (lx - 2.2f, ly - 2.2f, 4.4f, 4.4f);
        }
    }
}

void CustomLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                        bool, bool shouldDrawButtonAsDown)
{
    const auto text = button.getButtonText();
    const bool isOn = button.getToggleState();
    const bool hasLed = (button.getClickingTogglesState() || text == "TAP")
                        && text != "?" && text != "BUG" && text != "UNDO" && text != "REDO" && text != "UPDATE!";
    const float pressY = (shouldDrawButtonAsDown || isOn) ? 0.5f : 0.0f;

    auto textArea = button.getLocalBounds().toFloat().translated (0.0f, pressY);
    if (hasLed)
        textArea = textArea.withTrimmedLeft (11.0f);

    const float fontSize = (button.getWidth() < 48) ? 9.5f : 10.5f;
    g.setFont (juce::FontOptions ("Courier", fontSize, juce::Font::bold));

    juce::Colour textCol = juce::Colour (0xffcbd5e1);
    if (hasLed)
        textCol = isOn ? juce::Colour (0xfff8fafc) : juce::Colour (0xff94a3b8);
    else if (text == "UPDATE!")
        textCol = juce::Colour (0xfffde68a);

    g.setColour (juce::Colour (0xaa000000));
    g.drawText (text, textArea.translated (0.0f, 0.8f), juce::Justification::centred, false);
    g.setColour (textCol);
    g.drawText (text, textArea, juce::Justification::centred, false);
}

void CustomLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                       bool, bool)
{
    auto bounds = button.getLocalBounds().toFloat();
    auto fontSize = juce::jmin (13.0f, bounds.getHeight() * 0.6f);
    auto tickArea = bounds.removeFromLeft (20).reduced (3);
    
    g.setColour (Colors::puttyGrey.darker (0.1f));
    g.fillRect (tickArea);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawRect (tickArea, 1.0f);
    
    if (button.getToggleState())
    {
        g.setColour (Colors::appleGreen);
        g.fillRect (tickArea.reduced (3));
    }
    
    g.setColour (button.findColour (juce::ToggleButton::textColourId));
    g.setFont (juce::FontOptions ("Courier", fontSize, juce::Font::bold));
    g.drawText (button.getButtonText(), bounds, juce::Justification::centredLeft, true);
}

void CustomLookAndFeel::drawGroupComponentOutline (juce::Graphics& g, int width, int height, const juce::String& text,
                                                   const juce::Justification& /*position*/, juce::GroupComponent& group)
{
    auto lgWidth  = static_cast<float> (width);
    auto lgHeight = static_cast<float> (height);

    auto outlineCol = group.findColour (juce::GroupComponent::outlineColourId);
    auto textCol    = group.findColour (juce::GroupComponent::textColourId);

    auto font = juce::Font (juce::FontOptions (11.0f, juce::Font::bold));
    g.setFont (font);

    auto textWidth = juce::GlyphArrangement::getStringWidth(font, text) + 16.0f;
    auto textHeight = 14.0f;
    auto indent = 4.0f;
    auto topOffset = 20.0f; // Increased offset

    juce::Path p;
    // Draw rounded box outline cleanly below the header text area
    p.addRoundedRectangle (indent, topOffset + textHeight * 0.5f, lgWidth - indent * 2.0f, lgHeight - topOffset - textHeight * 0.5f - indent, 6.0f);

    g.setColour (outlineCol);
    g.strokePath (p, juce::PathStrokeType (1.2f));

    // Clear background behind header text so border line doesn't cut through text
    auto headerRect = juce::Rectangle<float> ((lgWidth - textWidth) * 0.5f, topOffset - 1.0f, textWidth, textHeight);
    g.setColour (juce::Colour (0xff12161c)); // Match editor background
    g.fillRect (headerRect);

    g.setColour (textCol);
    g.drawText (text, headerRect, juce::Justification::centred, true);
}

void CustomLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    if (dynamic_cast<juce::ComboBox*>(label.getParentComponent()) != nullptr)
    {
        juce::LookAndFeel_V4::drawLabel(g, label);
        return;
    }

    const auto text = label.getText().trim();
    if (text.isEmpty())
        return;

    const auto b = label.getLocalBounds().toFloat();
    // Deterministic slight haphazard tilt per label (-0.024 .. +0.024 rad)
    const int h = text.hashCode();
    const float tilt = static_cast<float>((h % 7) - 3) * 0.008f;

    juce::Font f(juce::FontOptions(juce::jlimit(8.5f, 10.5f, b.getHeight() * 0.56f), juce::Font::bold));
    g.setFont(f);
    const float textW = juce::jmin(b.getWidth() - 2.0f, juce::GlyphArrangement::getStringWidth(f, text) + 12.0f);
    const float pillH = juce::jmin(b.getHeight() - 1.0f, 16.0f);
    const auto strip = juce::Rectangle<float>(b.getCentreX() - textW * 0.5f,
                                              b.getCentreY() - pillH * 0.5f,
                                              textW, pillH);

    g.saveState();
    g.addTransform(juce::AffineTransform::rotation(tilt, strip.getCentreX(), strip.getCentreY()));
    g.setColour(juce::Colour(0x77000000));
    g.fillRoundedRectangle(strip.translated(0.8f, 1.3f), 1.5f);
    g.setColour(juce::Colour(0xff0d0f12));
    g.fillRoundedRectangle(strip, 1.5f);
    g.setColour(juce::Colours::white.withAlpha(0.14f));
    g.drawRoundedRectangle(strip, 1.5f, 0.6f);
    g.setColour(juce::Colour(0xfff8fafc));
    g.drawText(text, strip, juce::Justification::centred, false);
    g.restoreState();
}

CustomLookAndFeel::CustomLookAndFeel() {
    setColour (juce::Slider::rotarySliderFillColourId, Colors::appleBlue);
    setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff475569));
    setColour (juce::Label::textColourId, juce::Colour (0xffcbd5e1));
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1f2937));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffffffff));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff64748b));
    setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffcbd5e1));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff182230));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffffffff));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff0284c7));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xffffffff));

    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1e293b));
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff0f172a));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff1f5f9));
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xffffffff));
}

HelpComponent::HelpComponent(const juce::String& version) {
    addAndMakeVisible(textEditor);
    textEditor.setMultiLine(true); textEditor.setReadOnly(true); textEditor.setScrollbarsShown(true);
    textEditor.setCaretVisible(false); textEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colours::black);
    textEditor.setColour(juce::TextEditor::textColourId, CustomLookAndFeel::Colors::phosphorGreen);
    textEditor.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    textEditor.setFont(juce::FontOptions ("Courier", 14.0f, juce::Font::plain));
    juce::String manual = 
        "=== COSMIC RAYS OPERATING MANUAL (" + version + ") ===\n\n"
        "1. CORE CONTROLS\n"
        "- ACTIVITY: Algorithm-specific density/complexity.\n"
        "- TIME: Grain length / repetition rate.\n"
        "- MODE (A-D): Algorithm sub-variations.\n"
        "- REPEATS: Feedback / persistence.\n"
        "- FILTER: 12dB/oct resonant LPF.\n"
        "- SPACE: Reverb + Diffusion network.\n\n"
        "2. ADVANCED GRAIN ENGINE\n"
        "- SPRAY: Randomizes grain sampling position.\n"
        "- SPREAD: Spatializes grains across field.\n"
        "- JITTER: Random pitch offsets.\n"
        "- REV PROB: Reverse grain probability.\n\n"
        "3. PANIC BUTTON\n"
        "- PANIC: Immediately resets engine state, clears looper, stops grains, and kills audio tails.\n\n"
        "=== GUMROAD / TIP JAR (SUPPORT DEVELOPMENT) ===\n"
        "Support indie audio development & future updates:\n"
        "https://beechem.dev/cosmic-rays\n"
        "https://ko-fi.com/verygooddesigns\n"
        "====================================================";
    textEditor.setText(manual);
}

void HelpComponent::paint(juce::Graphics& g) {
    g.setColour(juce::Colours::black.withAlpha(0.95f)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 10.0f);
    g.setColour(CustomLookAndFeel::Colors::phosphorGreen); g.drawRoundedRectangle(getLocalBounds().toFloat(), 10.0f, 2.0f);
    g.setColour(juce::Colours::white.withAlpha(0.03f)); for (int y = 0; y < getHeight(); y += 3) g.drawHorizontalLine(y, 0, getWidth());
}

void HelpComponent::resized() { textEditor.setBounds(getLocalBounds().reduced(20)); }

UpdateOverlayComponent::UpdateOverlayComponent() : juce::Thread("UpdaterThread") {
    addAndMakeVisible(titleLabel);
    titleLabel.setFont(juce::FontOptions("Courier", 18.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::Colors::phosphorGreen);
    titleLabel.setJustificationType(juce::Justification::centred);

    addAndMakeVisible(statusLabel);
    statusLabel.setFont(juce::FontOptions("Courier", 12.0f, juce::Font::plain));
    statusLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::Colors::phosphorGreen);
    statusLabel.setJustificationType(juce::Justification::centred);

    addAndMakeVisible(keepOldButton);
    keepOldButton.setButtonText("Archive current version to Desktop");
    keepOldButton.setColour(juce::ToggleButton::textColourId, CustomLookAndFeel::Colors::phosphorGreen);
    keepOldButton.setColour(juce::ToggleButton::tickColourId, CustomLookAndFeel::Colors::phosphorGreen);
    keepOldButton.setColour(juce::ToggleButton::tickDisabledColourId, CustomLookAndFeel::Colors::phosphorGreen.withAlpha(0.3f));
    keepOldButton.setToggleState(false, juce::dontSendNotification);

    addAndMakeVisible(installButton);
    installButton.setButtonText("DOWNLOAD & INSTALL");
    installButton.onClick = [this]() {
        installButton.setEnabled(false);
        statusLabel.setText("Downloading...", juce::dontSendNotification);
        archiveRequested.store(keepOldButton.getToggleState(), std::memory_order_relaxed);
        startThread();
    };

    addAndMakeVisible(cancelButton);
    cancelButton.setButtonText("CANCEL");
    cancelButton.onClick = [this]() { setVisible(false); };
}

UpdateOverlayComponent::~UpdateOverlayComponent() {
    aliveFlag->store(false, std::memory_order_release);
    stopThread(2000);
}

void UpdateOverlayComponent::setLatestVersion(const juce::String& version) {
    newVersionTag = version;
    titleLabel.setText("UPDATE AVAILABLE: v" + version, juce::dontSendNotification);
    statusLabel.setText("Instructions: Once the installer finishes,\nRELAUNCH YOUR DAW to see the changes.", juce::dontSendNotification);
    installButton.setEnabled(true);
    
#if JUCE_MAC
    juce::String assetName = "CosmicRays-macOS.pkg";
#elif JUCE_WINDOWS
    juce::String assetName = "CosmicRays-Windows.exe";
#else
    juce::String assetName = "CosmicRays-Linux.deb";
#endif

    downloadUrl = "https://beechem.dev/very-good/downloads/" + assetName;
}

void UpdateOverlayComponent::paint(juce::Graphics& g) {
    g.setColour(juce::Colours::black.withAlpha(0.95f));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 10.0f);
    g.setColour(CustomLookAndFeel::Colors::phosphorGreen);
    g.drawRoundedRectangle(getLocalBounds().toFloat(), 10.0f, 2.0f);
}

void UpdateOverlayComponent::resized() {
    auto bounds = getLocalBounds().reduced(20);
    titleLabel.setBounds(bounds.removeFromTop(40));
    statusLabel.setBounds(bounds.removeFromTop(60));
    bounds.removeFromTop(10);
    keepOldButton.setBounds(bounds.removeFromTop(30));
    bounds.removeFromTop(20);
    
    auto buttonRow = bounds.removeFromTop(40);
    installButton.setBounds(buttonRow.removeFromLeft(bounds.getWidth() / 2).reduced(5));
    cancelButton.setBounds(buttonRow.reduced(5));
}

void UpdateOverlayComponent::archiveCurrentVersion() {
    juce::File currentFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    while (currentFile.getParentDirectory() != currentFile) {
        if (currentFile.hasFileExtension("vst3") || currentFile.hasFileExtension("component") || currentFile.hasFileExtension("lv2")) {
            break;
        }
        currentFile = currentFile.getParentDirectory();
    }
    
    if (currentFile.exists()) {
        juce::File desktop = juce::File::getSpecialLocation(juce::File::userDesktopDirectory);
        juce::String timeStr = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M");
        juce::File archiveDir = desktop.getChildFile("CosmicRays_Archive_" + timeStr);
        archiveDir.createDirectory();
        currentFile.copyDirectoryTo(archiveDir.getChildFile(currentFile.getFileName()));
    }
}

void UpdateOverlayComponent::run() {
    if (archiveRequested.load(std::memory_order_relaxed)) {
        archiveCurrentVersion();
    }

    auto alive = aliveFlag;
    juce::URL url(downloadUrl);
    juce::File tempFile = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(url.getFileName());

    std::unique_ptr<juce::InputStream> stream(url.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                                                                                                      .withConnectionTimeoutMs(10000)));
    if (stream != nullptr) {
        juce::FileOutputStream out(tempFile);
        if (!out.openedOk()) {
            juce::MessageManager::callAsync([this, alive]() {
                if (!alive->load(std::memory_order_acquire))
                    return;
                statusLabel.setText("Failed to write installer file!", juce::dontSendNotification);
                installButton.setEnabled(true);
            });
            return;
        }
        out.setPosition(0);
        out.truncate();
        out.writeFromInputStream(*stream, -1);
        out.flush();

#if JUCE_MAC
        juce::MessageManager::callAsync([this, alive]() {
            if (!alive->load(std::memory_order_acquire))
                return;
            statusLabel.setText("Installing to /Library/Audio/Plug-Ins & /Applications...", juce::dontSendNotification);
        });

        juce::String pkgPath = tempFile.getFullPathName().replace("'", "'\\''");
        juce::String script = "do shell script \"/usr/sbin/installer -pkg '" + pkgPath + "' -target /\" with administrator privileges";
        juce::ChildProcess proc;
        bool installed = proc.start(juce::StringArray{ "/usr/bin/osascript", "-e", script })
                      && proc.waitForProcessToFinish(120000)
                      && proc.getExitCode() == 0;

        juce::MessageManager::callAsync([this, alive, tempFile, installed]() {
            if (!alive->load(std::memory_order_acquire))
                return;
            if (installed) {
                statusLabel.setText("Update installed! RELAUNCH YOUR DAW to load the new version.", juce::dontSendNotification);
            } else {
                statusLabel.setText("Opening installer... RELAUNCH DAW AFTER INSTALL!", juce::dontSendNotification);
                tempFile.startAsProcess();
                installButton.setEnabled(true);
            }
        });
#else
        juce::MessageManager::callAsync([this, alive, tempFile]() {
            if (!alive->load(std::memory_order_acquire))
                return;
            if (tempFile.hasFileExtension("zip")) {
                statusLabel.setText("Downloaded! Open CosmicRays-macOS.zip -> Install_macOS.command", juce::dontSendNotification);
                tempFile.revealToUser();
            } else {
                statusLabel.setText("Launching... RELAUNCH DAW AFTER INSTALL!", juce::dontSendNotification);
                tempFile.startAsProcess();
            }
        });
#endif
    } else {
        juce::MessageManager::callAsync([this, alive]() {
            if (!alive->load(std::memory_order_acquire))
                return;
            statusLabel.setText("Download Failed!", juce::dontSendNotification);
            installButton.setEnabled(true);
        });
    }
}

/**
 * Creates the cached 1970s walnut woodgrain side bezels & scuffed brushed-steel faceplate.
 */
void CosmicRaysAudioProcessorEditor::createPlasticTexture()
{
    const int w = juce::jmax (1, getWidth());
    const int h = juce::jmax (1, getHeight());
    plasticTexture = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (plasticTexture);

    // 1. Real Walnut Woodgrain Side Bezels (16px each side)
    auto drawWalnut = [&](float x0, float width, int seed)
    {
        juce::ColourGradient base (juce::Colour (0xff52301a), x0, 0.0f,
                                   juce::Colour (0xff2a160a), x0 + width, 0.0f, false);
        g.setGradientFill (base);
        g.fillRect (x0, 0.0f, width, static_cast<float>(h));

        juce::Random rng (seed);
        for (int s = 0; s < 40; ++s)
        {
            const float fx = x0 + rng.nextFloat() * width;
            g.setColour ((s % 3 == 0) ? juce::Colour (0x2885512d) : juce::Colour (0x45160a04));
            juce::Path fiber;
            fiber.startNewSubPath (fx, 0.0f);
            const float freq = 0.012f + rng.nextFloat() * 0.02f;
            const float phase = rng.nextFloat() * 6.28f;
            const float amp = 0.8f + rng.nextFloat() * 1.6f;
            for (int y = 8; y <= h; y += 10)
                fiber.lineTo (juce::jlimit (x0, x0 + width, fx + std::sin (static_cast<float>(y) * freq + phase) * amp), static_cast<float>(y));
            g.strokePath (fiber, juce::PathStrokeType (0.8f + rng.nextFloat() * 1.1f));
        }
        g.setColour (juce::Colour (0x22f59e0b));
        g.drawLine (x0 + 1.0f, 0.0f, x0 + 1.0f, static_cast<float>(h), 1.0f);
        g.setColour (juce::Colour (0x99000000));
        g.drawLine (x0 + width - 0.5f, 0.0f, x0 + width - 0.5f, static_cast<float>(h), 1.5f);
    };
    drawWalnut (0.0f, 16.0f, 1971);
    drawWalnut (static_cast<float>(w) - 16.0f, 16.0f, 1976);

    // 2. Scuffed Brushed-Steel Blurple Faceplate (matching Tape Echo's tinted steel depth)
    const juce::Rectangle<float> face (16.0f, 0.0f, static_cast<float>(w) - 32.0f, static_cast<float>(h));
    juce::ColourGradient faceGrad (juce::Colour (0xff262040), face.getX(), 0.0f,
                                   juce::Colour (0xff121022), face.getRight(), static_cast<float>(h), false);
    faceGrad.addColour (0.45, juce::Colour (0xff1b1833));
    g.setGradientFill (faceGrad);
    g.fillRect (face);

    juce::Random rng (808);
    for (int y = 0; y < h; y += 2)
    {
        g.setColour ((rng.nextFloat() > 0.5f) ? juce::Colour (0x0aa5b4fc) : juce::Colour (0x0d000000));
        g.drawLine (face.getX() + rng.nextFloat() * (face.getWidth() * 0.2f), static_cast<float>(y),
                    face.getRight() - rng.nextFloat() * (face.getWidth() * 0.2f), static_cast<float>(y), 0.8f);
    }
    for (int s = 0; s < 32; ++s)
    {
        const float sx = face.getX() + 10.0f + rng.nextFloat() * (face.getWidth() - 20.0f);
        const float sy = 12.0f + rng.nextFloat() * (static_cast<float>(h) - 24.0f);
        const float len = 10.0f + rng.nextFloat() * 32.0f;
        const float ang = (rng.nextFloat() - 0.5f) * 0.6f;
        g.setColour (juce::Colour (0x12cbd5e1));
        g.drawLine (sx, sy, sx + std::cos (ang) * len, sy + std::sin (ang) * len, 0.75f);
    }

    // Subtle corner patina
    const struct { float rx; float ry; float rad; float alpha; } spots[] = {
        {face.getX() + 20.0f, 18.0f, 22.0f, 0.14f},
        {face.getRight() - 22.0f, 20.0f, 20.0f, 0.13f},
        {face.getX() + 24.0f, static_cast<float>(h) - 20.0f, 24.0f, 0.15f},
        {face.getRight() - 24.0f, static_cast<float>(h) - 18.0f, 22.0f, 0.14f}
    };
    for (const auto& sp : spots)
    {
        juce::ColourGradient rg (juce::Colour (0xff7c2d12).withAlpha (sp.alpha), sp.rx, sp.ry,
                                juce::Colours::transparentBlack, sp.rx + sp.rad, sp.ry + sp.rad, true);
        g.setGradientFill (rg);
        g.fillEllipse (sp.rx - sp.rad, sp.ry - sp.rad, sp.rad * 2.0f, sp.rad * 2.0f);
    }

    // 4 Chassis Corner Screws
    CustomLookAndFeel::drawScrew (g, face.getX() + 11.0f, 11.0f, 4.5f);
    CustomLookAndFeel::drawScrew (g, face.getRight() - 11.0f, 11.0f, 4.5f);
    CustomLookAndFeel::drawScrew (g, face.getX() + 11.0f, static_cast<float>(h) - 11.0f, 4.5f);
    CustomLookAndFeel::drawScrew (g, face.getRight() - 11.0f, static_cast<float>(h) - 11.0f, 4.5f);
}

CosmicRaysAudioProcessorEditor::CosmicRaysAudioProcessorEditor (CosmicRaysAudioProcessor& p)
    : AudioProcessorEditor (&p), currentVersion(PROJECT_VERSION_STRING), audioProcessor (p), filterVis(p), pitchVis(p), densityMeter(p), waveformVis(p), helpOverlay(currentVersion), presetManager(std::make_unique<PresetManager>(p.apvts))
{
    addAndMakeVisible(audioProcessor.visualiser);
    audioProcessor.visualiser.setColours(CustomLookAndFeel::Colors::scopeBg, CustomLookAndFeel::Colors::phosphorGreen.withAlpha(0.7f));
    addAndMakeVisible(filterVis); addAndMakeVisible(pitchVis); addAndMakeVisible(densityMeter); addAndMakeVisible(waveformVis); addAndMakeVisible(phosphorJack_); addChildComponent(helpOverlay); addChildComponent(updateOverlay);
    addAndMakeVisible(presetBox);
    presetBox.setLookAndFeel(&customLookAndFeel);
    addAndMakeVisible(presetSearchBox);
    presetSearchBox.setLookAndFeel(&customLookAndFeel);
    
    // Initialize Category Filter Tabs
    auto setupCategoryTab = [this](juce::TextButton& btn, const juce::String& name) {
        addAndMakeVisible(btn);
        btn.setButtonText(name);
        btn.setLookAndFeel(&customLookAndFeel);
        btn.onClick = [this, name]() { setCategoryFilter(name); };
    };
    setupCategoryTab(allCategoryButton, "All");
    setupCategoryTab(ambientCategoryButton, "Ambient");
    setupCategoryTab(rhythmicCategoryButton, "Rhythmic");
    setupCategoryTab(experimentalCategoryButton, "Experimental");
    setupCategoryTab(creativeCategoryButton, "Creative");
    setupCategoryTab(utilityCategoryButton, "Utility");

    addChildComponent(categoryBox); // Hidden; categories are grouped directly inside presetBox

    updatePresetList();

    presetBox.onChange = [this]() {
        auto presetName = presetBox.getText();
        if (presetName.isNotEmpty())
            PresetManager::loadFactoryPreset(audioProcessor.apvts, presetName);
    };

    // ... (rest of the constructor)

    auto setupVisLabel = [&](juce::Label& l, const juce::String& text) {
        addAndMakeVisible(l);
        l.setLookAndFeel(&customLookAndFeel);
        l.setText(text.toUpperCase(), juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, juce::Colour(0xFFF8FAFC));
    };

    setupVisLabel(filterVisLabel, "Spectrum");
    setupVisLabel(pitchVisLabel, "Pitch Cloud");
    setupVisLabel(waveformVisLabel, "Buffer");

    auto setupKnob = [&](juce::Slider& s, juce::Label& l, const juce::String& name) {
        addAndMakeVisible (s); s.setName (name); s.setLookAndFeel (&customLookAndFeel);
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (l); l.setLookAndFeel (&customLookAndFeel);
        l.setText (name.toUpperCase(), juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred); 
        l.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, juce::Colour(0xFFF8FAFC));
    };

    setupKnob (activitySlider, activityLabel, "Activity");
    setupKnob (repeatsSlider, repeatsLabel, "Repeats");
    setupKnob (filterSlider, filterLabel, "Filter");
    setupKnob (spaceSlider, spaceLabel, "Space");
    setupKnob (mixSlider, mixLabel, "Mix");
    setupKnob (loopLevelSlider, loopLevelLabel, "Loop Lvl");
    setupKnob (gainSlider, gainLabel, "Gain");
    setupKnob (modRateSlider, modRateLabel, "Rate");
    setupKnob (modDepthSlider, modDepthLabel, "Depth");
    setupKnob (spraySlider, sprayLabel, "Spray");
    setupKnob (spreadSlider, spreadLabel, "Spread");
    setupKnob (jitterSlider, jitterLabel, "Jitter");
    setupKnob (revProbSlider, revProbLabel, "RevProb");
    setupKnob (resonanceSlider, resonanceLabel, "Res");

    addAndMakeVisible (windowTypeBox); windowTypeBox.addItemList ({"SINE", "TRI", "SAW", "SQUARE", "RAND", "HANN", "HAMMING", "GAUSS", "RECT"}, 1);
    windowTypeBox.setLookAndFeel(&customLookAndFeel);

    addAndMakeVisible (timeBox); timeBox.setText ("TIME / SUBDIV");
    timeBox.setColour (juce::GroupComponent::textColourId, juce::Colour (0xFFCBD5E1));
    timeBox.setColour (juce::GroupComponent::outlineColourId, juce::Colour (0xFF475569));

    auto setupTimeBtn = [&](juce::TextButton& b, const juce::String& text, float val, int subdivIdx) {
        addAndMakeVisible(b); b.setButtonText(text); b.setClickingTogglesState(true);
        b.setRadioGroupId(100); b.setLookAndFeel(&customLookAndFeel);
        b.onClick = [this, val, subdivIdx]() {
            audioProcessor.apvts.getParameter("TIME")->setValueNotifyingHost(val);
            if (auto* sub = audioProcessor.apvts.getParameter("SUBDIV"))
                sub->setValueNotifyingHost(sub->getNormalisableRange().convertTo0to1((float)subdivIdx));
        };
    };
    setupTimeBtn(time1_4Button, "1/4", 0.0f, 0); setupTimeBtn(time1_2Button, "1/2", 0.2f, 1); setupTimeBtn(time1xButton,  "1x",  0.4f, 2);
    setupTimeBtn(time2xButton,  "2x",  0.6f, 3); setupTimeBtn(time4xButton,  "4x",  0.8f, 4); setupTimeBtn(time8xButton,  "8x",  1.0f, 4);
    time1xButton.setToggleState(true, juce::dontSendNotification);

    addAndMakeVisible (shapeBox); shapeBox.setText ("MODIFIER / MODE");
    shapeBox.setColour (juce::GroupComponent::textColourId, juce::Colour (0xFFCBD5E1));
    shapeBox.setColour (juce::GroupComponent::outlineColourId, juce::Colour (0xFF475569));

    auto setupShapeBtn = [&](juce::TextButton& b, const juce::String& text, float val) {
        addAndMakeVisible(b); b.setButtonText(text); b.setClickingTogglesState(true);
        b.setRadioGroupId(200); b.setLookAndFeel(&customLookAndFeel);
        b.onClick = [this, val]() { audioProcessor.apvts.getParameter("SHAPE")->setValueNotifyingHost(val); };
    };
    setupShapeBtn(shapeAButton, "A", 0.0f); setupShapeBtn(shapeBButton, "B", 0.33f);
    setupShapeBtn(shapeCButton, "C", 0.66f); setupShapeBtn(shapeDButton, "D", 1.0f);
    shapeAButton.setToggleState(true, juce::dontSendNotification);

    addAndMakeVisible (algoBox); algoBox.addItemList ({"MOSAIC", "SEQ", "GLIDE", "HAZE", "TUNNEL", "STRUM", "BLOCKS", "INTERRUPT", "ARP", "PATTERN", "WARP"}, 1);
    algoBox.setLookAndFeel(&customLookAndFeel);
    addAndMakeVisible (undoButton); undoButton.setButtonText ("UNDO");
    undoButton.setLookAndFeel(&customLookAndFeel);
    undoButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xfff8fafc));
    undoButton.setColour(juce::TextButton::textColourOnId, juce::Colour(0xfff8fafc));
    undoButton.onClick = [this]() { audioProcessor.undoManager.undo(); };
    addAndMakeVisible (redoButton); redoButton.setButtonText ("REDO");
    redoButton.setLookAndFeel(&customLookAndFeel);
    redoButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xfff8fafc));
    redoButton.setColour(juce::TextButton::textColourOnId, juce::Colour(0xfff8fafc));
    redoButton.onClick = [this]() { audioProcessor.undoManager.redo(); };
    addAndMakeVisible (looperBox); looperBox.setText ("PHRASE LOOPER");
    looperBox.setColour (juce::GroupComponent::textColourId, juce::Colour (0xFFCBD5E1));
    looperBox.setColour (juce::GroupComponent::outlineColourId, juce::Colour (0xFF475569));
    addAndMakeVisible (grainBox); grainBox.setText ("GRAIN ENGINE");
    grainBox.setColour (juce::GroupComponent::textColourId, juce::Colour (0xFFCBD5E1));
    grainBox.setColour (juce::GroupComponent::outlineColourId, juce::Colour (0xFF475569));
    addAndMakeVisible (modBox); modBox.setText ("MODULATION");
    modBox.setColour (juce::GroupComponent::textColourId, juce::Colour (0xFFCBD5E1));
    modBox.setColour (juce::GroupComponent::outlineColourId, juce::Colour (0xFF475569));

    addAndMakeVisible (looperModeBox); looperModeBox.addItemList ({"ONLY", "PARA", "FX->LP", "LP->FX"}, 1);
    looperModeBox.setLookAndFeel(&customLookAndFeel);
    addAndMakeVisible (helpButton); helpButton.setButtonText ("?");
    helpButton.setLookAndFeel(&customLookAndFeel);
    helpButton.onClick = [this]() { helpOverlay.setVisible(!helpOverlay.isVisible()); if (helpOverlay.isVisible()) helpOverlay.toFront(false); };
    
    addAndMakeVisible (feedbackButton); feedbackButton.setButtonText ("BUG");
    feedbackButton.setLookAndFeel(&customLookAndFeel);
    feedbackButton.onClick = []() { 
        juce::URL("https://github.com/KhanTheDaleK1/cosmic-rays/issues").launchInDefaultBrowser(); 
    };

    addAndMakeVisible (testRiffButton); testRiffButton.setButtonText ("TEST");
    testRiffButton.setClickingTogglesState(true);
    testRiffButton.setLookAndFeel(&customLookAndFeel);
    testRiffButton.setTooltip("Built-in Test Riff: generates a clean arpeggio so scopes and grains react without an interface");
    testRiffButton.onClick = [this]() { audioProcessor.setTestRiffEnabled(testRiffButton.getToggleState()); };

    addAndMakeVisible(diceButton); diceButton.setButtonText("RAND");
    diceButton.setLookAndFeel(&customLookAndFeel);
    diceButton.setTooltip("Randomize: scatters grain spray, spread, and activity within safe musical ranges");
    diceButton.onClick = [this]() {
        auto presets = PresetManager::getFactoryPresets();
        if (presets.size() > 0) {
            juce::Random rng;
            auto randomPreset = presets[rng.nextInt(presets.size())];
            PresetManager::loadFactoryPreset(audioProcessor.apvts, randomPreset.name);
            presetBox.setText(randomPreset.name, juce::sendNotification);
        }
        audioProcessor.randomizeParameters();
    };

    addAndMakeVisible (panicButton); panicButton.setButtonText ("PANIC");
    panicButton.setLookAndFeel(&customLookAndFeel);
    panicButton.setTooltip("Clear Phrase Looper, Freeze buffer, and lingering tails");
    panicButton.onClick = [this]() { audioProcessor.getGranularEngine().panic(); };

    addChildComponent (updateButton); updateButton.setButtonText ("UPDATE!");
    updateButton.setLookAndFeel(&customLookAndFeel);
    
    const auto alive = aliveFlag_;
    CosmicRaysAudioProcessorEditor* rawThis = this;
    juce::Thread::launch([alive, rawThis, ver = currentVersion]() {
        juce::URL url("https://beechem.dev/very-good/updates/cosmic-rays.json");
        auto jsonString = url.readEntireTextStream();
        if (!alive->load(std::memory_order_acquire))
            return;
        auto json = juce::JSON::parse (jsonString);
        
        if (json.isObject()) {
            auto latestTag = json["version"].toString();
            auto cleanTag = latestTag.startsWith("v") ? latestTag.substring(1) : latestTag;
            
            auto parseVersion = [](const juce::String& v) -> int64_t {
                auto parts = juce::StringArray::fromTokens(v.replace("-", "."), ".", "");
                if (parts.size() < 4) return 0;
                juce::String linear = parts[2] + parts[1] + parts[0] + parts[3];
                return linear.getLargeIntValue();
            };

            if (cleanTag.isNotEmpty() && parseVersion(cleanTag) > parseVersion(ver)) {
                juce::MessageManager::callAsync([alive, rawThis, cleanTag]() {
                    if (!alive->load(std::memory_order_acquire))
                        return;
                    rawThis->updateButton.setVisible(true); 
                    rawThis->updateButton.onClick = [rawThis, cleanTag]() {
                        rawThis->updateOverlay.setLatestVersion(cleanTag);
                        rawThis->updateOverlay.setVisible(true);
                        rawThis->updateOverlay.toFront(true);
                    };
                });
            }
        }
    });

    addAndMakeVisible (shiftButton); shiftButton.setButtonText ("SYNC");
    shiftButton.setLookAndFeel(&customLookAndFeel);
    shiftButton.setClickingTogglesState(true);
    shiftButton.onClick = [this]() {
        auto* param = audioProcessor.apvts.getParameter("TEMPO_MODE");
        param->setValueNotifyingHost(shiftButton.getToggleState() ? 1.0f : 0.0f);
        updateLabels();
    };
    addAndMakeVisible (tapButton); tapButton.setButtonText ("TAP");
    tapButton.setLookAndFeel(&customLookAndFeel);
    tapButton.onClick = [this]() { handleTap(); };
    addAndMakeVisible (looperRecButton); looperRecButton.setButtonText ("REC");
    looperRecButton.setLookAndFeel(&customLookAndFeel);
    looperRecButton.setClickingTogglesState(true); 
    addAndMakeVisible (looperOdubButton); looperOdubButton.setButtonText ("DUB");
    looperOdubButton.setLookAndFeel(&customLookAndFeel);
    looperOdubButton.setClickingTogglesState(true); 
    
    addAndMakeVisible (quantizeButton); quantizeButton.setButtonText ("QUANT");
    quantizeButton.setLookAndFeel(&customLookAndFeel);
    quantizeButton.setClickingTogglesState(true); 
    
    addAndMakeVisible (reverseButton); reverseButton.setButtonText ("REV");
    reverseButton.setLookAndFeel(&customLookAndFeel);
    reverseButton.setClickingTogglesState(true); 
    
    addAndMakeVisible (killDryButton); killDryButton.setButtonText ("KILL DRY");
    killDryButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xFFF8FAFC));
    killDryButton.setColour(juce::ToggleButton::tickColourId, CustomLookAndFeel::Colors::phosphorGreen);
    addAndMakeVisible (trailsButton); trailsButton.setButtonText ("TRAILS");
    trailsButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xFFF8FAFC));
    trailsButton.setColour(juce::ToggleButton::tickColourId, CustomLookAndFeel::Colors::phosphorGreen);
    addAndMakeVisible (freezeButton); freezeButton.setButtonText ("FREEZE");
    freezeButton.setLookAndFeel(&customLookAndFeel);
    freezeButton.setClickingTogglesState(true); 

    addAndMakeVisible (cpuLabel); cpuLabel.setFont (juce::FontOptions ("Courier", 10.0f, juce::Font::bold));
    cpuLabel.setColour (juce::Label::textColourId, juce::Colour (0xFFB8C2CE));
    addAndMakeVisible (ramLabel); ramLabel.setFont (juce::FontOptions ("Courier", 10.0f, juce::Font::bold));
    ramLabel.setColour (juce::Label::textColourId, juce::Colour (0xFFB8C2CE));

    activityAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "ACTIVITY", activitySlider);
    repeatsAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "REPEATS", repeatsSlider);
    filterAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "FILTER", filterSlider);
    spaceAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SPACE", spaceSlider);
    mixAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "MIX", mixSlider);
    loopLevelAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "LOOP_LEVEL", loopLevelSlider);
    gainAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "GAIN", gainSlider);
    modRateAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "MOD_RATE", modRateSlider);
    modDepthAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "MOD_DEPTH", modDepthSlider);
    sprayAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SPRAY", spraySlider);
    spreadAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SPREAD", spreadSlider);
    jitterAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "PITCH_JITTER", jitterSlider);
    revProbAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "REV_PROB", revProbSlider);
    resonanceAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "RESONANCE", resonanceSlider);
    windowTypeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "WINDOW_TYPE", windowTypeBox);
    algoAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "ALGO", algoBox);
    looperModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "LOOPER_MODE", looperModeBox);
    quantizeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "LOOPER_QUANT", quantizeButton);
    reverseAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "LOOPER_REV", reverseButton);
    freezeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "FREEZE", freezeButton);
    looperRecAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "LOOPER_REC", looperRecButton);
    looperOdubAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "LOOPER_ODUB", looperOdubButton);
    killDryAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "KILL_DRY", killDryButton);
    trailsAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "TRAILS", trailsButton);

    startTimerHz(30); 
    setSize (800, 600); 
    createPlasticTexture();
// Removed logo loading

    updateLabels();
    setWantsKeyboardFocus(true);
}

CosmicRaysAudioProcessorEditor::~CosmicRaysAudioProcessorEditor() {
    if (aliveFlag_)
        aliveFlag_->store(false, std::memory_order_release);
    stopTimer();
    for (auto* c : getChildren())
        c->setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

bool CosmicRaysAudioProcessorEditor::keyPressed (const juce::KeyPress& key) {
    auto& apvts = audioProcessor.apvts;
    auto* algoParam = apvts.getParameter("ALGO");
    if (key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown()) {
        if (key.getKeyCode() == 'Z') {
            if (key.getModifiers().isShiftDown()) audioProcessor.undoManager.redo();
            else audioProcessor.undoManager.undo();
            return true;
        }
    }
    auto keyCode = key.getKeyCode();
    if (keyCode >= '0' && keyCode <= '9') {
        int index = (keyCode - '0');
        if (index == 0) index = 10; else index -= 1;
        if (index < 11) {
            algoParam->setValueNotifyingHost(algoParam->getNormalisableRange().convertTo0to1((float)index));
            return true;
        }
    }
    if (key.getKeyCode() == juce::KeyPress::upKey) {
        float val = algoParam->getValue() - (1.0f / 10.0f);
        algoParam->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, val));
        return true;
    }
    if (key.getKeyCode() == juce::KeyPress::downKey) {
        float val = algoParam->getValue() + (1.0f / 10.0f);
        algoParam->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, val));
        return true;
    }
    return false;
}

void CosmicRaysAudioProcessorEditor::modifierKeysChanged (const juce::ModifierKeys& modifiers) {
    isFineMode = modifiers.isShiftDown();
    for (auto* s : {&activitySlider, &repeatsSlider, &filterSlider, &spaceSlider, &mixSlider, &loopLevelSlider, &gainSlider,
                    &modRateSlider, &modDepthSlider, &spraySlider, &spreadSlider, &jitterSlider, &revProbSlider, &resonanceSlider}) {
        s->setMouseDragSensitivity(isFineMode ? 600 : 250);
    }
    updateLabels();
    repaint();
}

/**
 * Helper to draw the round chassis with a silver ring around a black screen.
 */
static void drawRoundScope(juce::Graphics& g, juce::Rectangle<float> bounds) {
    using C = CustomLookAndFeel::Colors;
    auto centre = bounds.getCentre();
    auto fullRadius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f;
    auto circleBounds = juce::Rectangle<float>(centre.x - fullRadius, centre.y - fullRadius, fullRadius * 2.0f, fullRadius * 2.0f);
    
    // 1. Chrome Bezel (Simulating top-left light source)
    float bezelThickness = 6.0f;
    juce::ColourGradient chrome(juce::Colours::white.withAlpha(0.8f), circleBounds.getX(), circleBounds.getY(),
                                 juce::Colours::black.withAlpha(0.5f), circleBounds.getRight(), circleBounds.getBottom(), false);
    chrome.addColour(0.3, C::puttyGrey.brighter(0.3f));
    chrome.addColour(0.5, C::puttyGrey);
    chrome.addColour(0.7, C::puttyGrey.darker(0.4f));

    g.setGradientFill(chrome);
    g.drawEllipse(circleBounds.reduced(bezelThickness/2.0f), bezelThickness);
                  
    // Top-left shiny highlight
    g.setColour(juce::Colours::white.withAlpha(0.4f));
    g.drawEllipse(circleBounds.reduced(0.5f), 1.0f);
    
    // Bottom-right deep shadow (inner ring)
    g.setColour(juce::Colours::black.withAlpha(0.3f));
    g.drawEllipse(circleBounds.reduced(bezelThickness - 0.5f), 1.0f);

    // 2. Inner Black Screen
    float screenRadius = fullRadius - bezelThickness;
    g.setColour(C::scopeBg.brighter(0.05f)); // Slightly lighter for contrast
    g.fillEllipse(centre.x - screenRadius, centre.y - screenRadius, screenRadius * 2.0f, screenRadius * 2.0f);
    
    // 3. Softer inner shadow for a natural glass edge
    g.setColour(juce::Colours::white.withAlpha(0.1f)); // Add slight highlight
    g.drawEllipse(centre.x - screenRadius, centre.y - screenRadius, screenRadius * 2.0f, screenRadius * 2.0f, 1.0f);
}

void FilterVisualizer::paint(juce::Graphics& g) {
    using C = CustomLookAndFeel::Colors; 
    auto bounds = getLocalBounds().toFloat();
    drawRoundScope(g, bounds);
    
    // Define clipping path to strictly stay inside the silver ring
    float bezelThickness = 6.0f;
    auto centre = bounds.getCentre();
    float screenRadius = (juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f) - bezelThickness;
    auto inner = juce::Rectangle<float>(centre.x - screenRadius, centre.y - screenRadius, screenRadius * 2.0f, screenRadius * 2.0f);
    
    juce::Path clipPath; clipPath.addEllipse(inner);
    g.saveState();
    g.reduceClipRegion(clipPath);
    
    g.setColour(C::phosphorGreen.withAlpha(0.12f));
    for (float x = inner.getX(); x < inner.getRight(); x += inner.getWidth()/8.0f) g.drawVerticalLine((int)x, inner.getY(), inner.getBottom());
    for (float y = inner.getY(); y < inner.getBottom(); y += inner.getHeight()/8.0f) g.drawHorizontalLine((int)y, inner.getX(), inner.getRight());
    
    float filterKnob = audioProcessor.apvts.getRawParameterValue("FILTER")->load();
    float resonance = audioProcessor.apvts.getRawParameterValue("RESONANCE")->load();

#if ENABLE_ENHANCED_VISUALIZERS
    // 1. Live 512-pt Hann-windowed FFT Spectrum Analyzer from real output audio
    const auto& vs = audioProcessor.getGranularEngine().getVisualizerState();
    const int bufSize = static_cast<int>(vs.scopeBuffer.size());
    if (bufSize >= fftSize) {
        const int startIdx = vs.scopeWriteIdx;
        fftData.fill(0.0f);
        for (int i = 0; i < fftSize; ++i) {
            const float s = vs.scopeBuffer[static_cast<size_t>((startIdx + i) % bufSize)];
            fftData[static_cast<size_t>(i)] = std::isfinite(s) ? s : 0.0f;
        }
        hannWindow.multiplyWithWindowingTable(fftData.data(), fftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        const double sr = audioProcessor.getSampleRate() > 1000.0 ? audioProcessor.getSampleRate() : 44100.0;
        const int numBins = fftSize / 2;
        constexpr float minDb = -72.0f;
        constexpr float maxDb = 0.0f;

        for (int b = 1; b < numBins; ++b) {
            const float mag = fftData[static_cast<size_t>(b)] / (static_cast<float>(fftSize) * 0.25f);
            const float db = juce::Decibels::gainToDecibels(mag, minDb);
            const float norm = juce::jlimit(0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
            const float prev = smoothedBins[static_cast<size_t>(b)];
            const float coeff = (norm > prev) ? 0.45f : 0.15f;
            smoothedBins[static_cast<size_t>(b)] = prev + coeff * (norm - prev);
        }

        juce::Path spectrum;
        spectrum.startNewSubPath(inner.getX(), inner.getBottom());
        for (float x = 0.0f; x <= inner.getWidth(); x += 2.0f) {
            const float normX = x / inner.getWidth();
            const float freqHz = 20.0f * std::pow(1000.0f, normX); // 20 Hz .. 20 kHz log scale matching FILTER
            const float binF = static_cast<float>(freqHz * fftSize / sr);
            const int b0 = juce::jlimit(1, numBins - 2, static_cast<int>(binF));
            const float frac = juce::jlimit(0.0f, 1.0f, binF - static_cast<float>(b0));
            const float level = smoothedBins[static_cast<size_t>(b0)] * (1.0f - frac)
                              + smoothedBins[static_cast<size_t>(b0 + 1)] * frac;
            const float y = inner.getBottom() - level * inner.getHeight();
            spectrum.lineTo(inner.getX() + x, juce::jlimit(inner.getY(), inner.getBottom(), y));
        }
        spectrum.lineTo(inner.getRight(), inner.getBottom());
        spectrum.closeSubPath();

        g.setColour(C::phosphorGreen.withAlpha(0.22f));
        g.fillPath(spectrum);
        g.setColour(C::phosphorGreen.withAlpha(0.55f));
        g.strokePath(spectrum, juce::PathStrokeType(1.0f));
    }
#endif

    juce::Path p; p.startNewSubPath(inner.getX(), inner.getCentreY());
    for (float x = 0; x < inner.getWidth(); x += 1.0f) {
        float freq = x / inner.getWidth(), y = inner.getCentreY();
        if (freq > filterKnob) y += (freq - filterKnob) * inner.getHeight() * 2.5f;
        if (std::abs(freq - filterKnob) < 0.04f) y -= (resonance * 0.8f) * 40.0f;
        p.lineTo(inner.getX() + x, juce::jlimit(inner.getY(), inner.getBottom(), y));
    }
    g.setColour(C::phosphorGreen.withAlpha(0.35f)); g.strokePath(p, juce::PathStrokeType(4.0f));
    g.setColour(C::phosphorGreen); g.strokePath(p, juce::PathStrokeType(1.5f));

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions ("Courier", 11.0f, juce::Font::bold));
#if !ENABLE_ENHANCED_VISUALIZERS
    g.drawText(juce::String(juce::roundToInt(filterKnob * 100)) + "%", inner.withTrimmedBottom(12), juce::Justification::centredBottom);
#else
    g.drawText("FILTER: " + juce::String(juce::roundToInt(filterKnob * 100)) + "%", inner.withTrimmedBottom(12), juce::Justification::centredBottom);
#endif
    g.restoreState();
}

void PitchVisualizer::paint(juce::Graphics& g) {
    using C = CustomLookAndFeel::Colors;
    auto bounds = getLocalBounds().toFloat();
    drawRoundScope(g, bounds);
    
    float bezelThickness = 6.0f;
    auto centre = bounds.getCentre();
    float screenRadius = (juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f) - bezelThickness;
    auto inner = juce::Rectangle<float>(centre.x - screenRadius, centre.y - screenRadius, screenRadius * 2.0f, screenRadius * 2.0f);
    
    juce::Path clipPath; clipPath.addEllipse(inner);
    g.saveState();
    g.reduceClipRegion(clipPath);

    g.setColour(C::phosphorGreen.withAlpha(0.12f));
    for (float x = inner.getX(); x < inner.getRight(); x += inner.getWidth()/8.0f) g.drawVerticalLine((int)x, inner.getY(), inner.getBottom());
    for (float y = inner.getY(); y < inner.getBottom(); y += inner.getHeight()/8.0f) g.drawHorizontalLine((int)y, inner.getX(), inner.getRight());
    
#if ENABLE_ENHANCED_VISUALIZERS
    // Octave markers (+2 / 0 / -2 octaves at +/- 0.35 * H -> 0.175 * H per octave)
    g.setColour(C::phosphorGreen.withAlpha(0.2f));
    g.setFont(juce::FontOptions ("Courier", 9.0f, juce::Font::plain));
    float octHeights[] = { 0.15f, 0.5f, 0.85f };
    juce::String octLabels[] = { "+2", "0", "-2" };
    float octLabelX[] = { 24.0f, 10.0f, 24.0f };
    for (int i = 0; i < 3; ++i) {
        float y = inner.getY() + (inner.getHeight() * octHeights[i]);
        g.drawHorizontalLine((int)y, inner.getX(), inner.getRight());
        g.drawText(octLabels[i], inner.getX() + octLabelX[i], (int)y - 10, 22, 10, juce::Justification::left);
    }
    g.setColour(C::phosphorGreen.withAlpha(0.14f));
    g.drawVerticalLine((int)inner.getCentreX(), inner.getY(), inner.getBottom());
#endif

    float midY = inner.getCentreY();
    auto& engine = audioProcessor.getGranularEngine();
    std::array<GranularEngine::GrainSnapshot, MAX_GRAINS> snaps {};
    const int activeCount = engine.getGrainSnapshots(snaps);

    for (int i = 0; i < activeCount; ++i) {
        const auto& s = snaps[static_cast<size_t>(i)];
        const float octave = std::log2(juce::jmax(0.01f, s.speed));
        // X = Stereo Pan (0.0 L .. 1.0 R), Y = Pitch (-2..+2 octaves aligned to 0.175 * H/oct)
        const float x = inner.getX() + juce::jlimit(0.0f, 1.0f, s.pan) * inner.getWidth();
        const float y = juce::jlimit(inner.getY() + 4.0f, inner.getBottom() - 4.0f,
                                     midY - (octave * inner.getHeight() * 0.175f));
        const float env = std::sin(s.ageNorm * juce::MathConstants<float>::pi);
        const float alpha = 0.28f + 0.72f * env;
        const float rad = 2.4f + 2.0f * env;
        const juce::Colour col = s.reverse ? juce::Colour(0xfff59e0b) : C::phosphorGreen;

        g.setColour(col.withAlpha(alpha * 0.28f));
        g.fillEllipse(x - rad * 1.7f, y - rad * 1.7f, rad * 3.4f, rad * 3.4f);
        g.setColour(col.withAlpha(alpha));
        g.fillEllipse(x - rad, y - rad, rad * 2.0f, rad * 2.0f);
    }

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions ("Courier", 11.0f, juce::Font::bold));
#if !ENABLE_ENHANCED_VISUALIZERS
    g.drawText(juce::String(activeCount), inner.withTrimmedBottom(12), juce::Justification::centredBottom);
#else
    g.drawText("GRAINS: " + juce::String(activeCount), inner.withTrimmedBottom(12), juce::Justification::centredBottom);
#endif
    g.restoreState();
}

void DensityMeter::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();

    // 0. Protrusion Shadow
    for (int i = 1; i <= 4; ++i) {
        g.setColour(juce::Colours::black.withAlpha(0.14f / (float)i));
        g.fillRoundedRectangle(bounds.translated(0.0f, (float)i).expanded((float)i * 0.4f), 5.0f);
    }

    // 1. Machined Dark Gunmetal Bezel + 4 Corner Screws
    juce::ColourGradient bezelGrad(juce::Colour(0xff2d333b), 0, 0, juce::Colour(0xff14171c), 0, bounds.getHeight(), false);
    g.setGradientFill(bezelGrad);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(juce::Colours::white.withAlpha(0.28f));
    g.drawRoundedRectangle(bounds.reduced(0.6f), 5.0f, 1.0f);

    for (auto pt : { juce::Point<float>(bounds.getX() + 6.0f, bounds.getY() + 6.0f),
                     juce::Point<float>(bounds.getRight() - 6.0f, bounds.getY() + 6.0f),
                     juce::Point<float>(bounds.getX() + 6.0f, bounds.getBottom() - 6.0f),
                     juce::Point<float>(bounds.getRight() - 6.0f, bounds.getBottom() - 6.0f) }) {
        g.setColour(juce::Colour(0xff6b7280));
        g.fillEllipse(pt.x - 2.3f, pt.y - 2.3f, 4.6f, 4.6f);
        g.setColour(juce::Colour(0xff111827));
        g.drawLine(pt.x - 1.5f, pt.y, pt.x + 1.5f, pt.y, 0.9f);
    }

    // 2. Warm Amber Backlit VU Meter Face
    auto inner = bounds.reduced(9.0f);
    juce::ColourGradient bulbGrad(juce::Colour(0xfffff3c4), inner.getCentreX(), inner.getBottom(),
                                  juce::Colour(0xffe5c98b), inner.getCentreX(), inner.getY(), true);
    g.setGradientFill(bulbGrad);
    g.fillRoundedRectangle(inner, 3.0f);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.drawRoundedRectangle(inner, 3.0f, 1.2f);

    auto arcBounds = inner.reduced(14.0f, 10.0f);
    const float centerX = arcBounds.getCentreX();
    const float centerY = inner.getBottom() - 14.0f;
    const float outerRad = juce::jmin(inner.getWidth() * 0.43f, inner.getHeight() * 0.72f);
    const float startAng = -juce::MathConstants<float>::pi * 0.34f;
    const float endAng   =  juce::MathConstants<float>::pi * 0.34f;
    const float redSplit = startAng + 0.75f * (endAng - startAng);

    g.saveState();
    g.reduceClipRegion(inner.toNearestInt());

    // 3. Scale Arc (black normal + red overload zone)
    juce::Path normalArc, redArc;
    normalArc.addCentredArc(centerX, centerY, outerRad, outerRad, 0.0f, startAng, redSplit, true);
    redArc.addCentredArc(centerX, centerY, outerRad, outerRad, 0.0f, redSplit, endAng, true);
    g.setColour(juce::Colour(0xff1f2937));
    g.strokePath(normalArc, juce::PathStrokeType(1.6f));
    g.setColour(juce::Colour(0xffdc2626));
    g.strokePath(redArc, juce::PathStrokeType(2.8f));

    // Major/minor ticks + numeric labels (0, 25, 50, 75, 100)
    const juce::Point<float> pivot(centerX, centerY);
    g.setFont(juce::FontOptions(8.0f, juce::Font::bold));
    for (int i = 0; i <= 20; ++i) {
        const float u = static_cast<float>(i) / 20.0f;
        const float angle = startAng + u * (endAng - startAng);
        const bool major = (i % 5 == 0);
        const auto p1 = pivot.getPointOnCircumference(outerRad, angle);
        const auto p2 = pivot.getPointOnCircumference(outerRad + (major ? 6.5f : 3.5f), angle);
        g.setColour(u >= 0.75f ? juce::Colour(0xffdc2626) : juce::Colour(0xff1f2937));
        g.drawLine(p1.x, p1.y, p2.x, p2.y, major ? 1.5f : 0.9f);
        if (major) {
            const auto ptTxt = pivot.getPointOnCircumference(outerRad - 11.0f, angle);
            g.drawText(juce::String(i * 5),
                       juce::Rectangle<float>(ptTxt.x - 11.0f, ptTxt.y - 6.0f, 22.0f, 12.0f),
                       juce::Justification::centred, false);
        }
    }

    // Meter Title
    g.setColour(juce::Colour(0xff374151));
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText("GRAIN DENSITY %", inner.withTrimmedBottom(22.0f).removeFromBottom(14.0f), juce::Justification::centred);

    // 4. Needle — calibrated to the musical grain engine (0 grains = 0%, 5-10 grains = 35-65%, 16+ grains = red)
    const auto& eng = audioProcessor.getGranularEngine();
    const float poolRatio = juce::jlimit(0.0f, 1.0f, eng.getActiveGrainCount() / 16.0f);
    const float activity = juce::jlimit(0.0f, 1.0f, eng.getSmoothedActivity());
    const float signal = juce::jlimit(0.0f, 1.0f, eng.getOutputFollower() * 1.4f);
    const float density = juce::jlimit(0.0f, 1.0f, poolRatio * (0.65f + 0.25f * activity + 0.15f * signal));
    const float norm = juce::jlimit(0.0f, 0.98f, std::pow(density, 0.90f));
    const float needleAngle = startAng + norm * (endAng - startAng);
    const auto needleTip = pivot.getPointOnCircumference(outerRad * 0.96f, needleAngle);

    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.drawLine(pivot.x + 1.5f, pivot.y + 1.5f, needleTip.x + 1.5f, needleTip.y + 1.5f, 2.2f);
    g.setColour(juce::Colour(0xffdc2626));
    g.drawLine(pivot.x, pivot.y, needleTip.x, needleTip.y, 2.0f);

    // Jewelled Pivot Hub (fully inside amber face)
    g.setColour(juce::Colour(0xff111827));
    g.fillEllipse(pivot.x - 5.5f, pivot.y - 5.5f, 11.0f, 11.0f);
    g.setColour(juce::Colour(0xffd4af37));
    g.fillEllipse(pivot.x - 2.3f, pivot.y - 2.3f, 4.6f, 4.6f);

    g.restoreState();

    // 5. Glass Lens Reflection
    juce::Path glassPath;
    glassPath.addRoundedRectangle(inner, 3.0f);
    g.saveState();
    g.reduceClipRegion(glassPath);
    
    juce::ColourGradient glassGrad(juce::Colours::white.withAlpha(0.2f), inner.getX(), inner.getY(),
                                   juce::Colours::transparentWhite, inner.getRight(), inner.getBottom(), false);
    glassGrad.addColour(0.4, juce::Colours::white.withAlpha(0.08f));
    glassGrad.addColour(0.5, juce::Colours::transparentWhite);
    g.setGradientFill(glassGrad);
    g.fillAll();
    
    g.restoreState();
}

void WaveformVisualizer::paint(juce::Graphics& g) {
    using C = CustomLookAndFeel::Colors; 
    auto bounds = getLocalBounds().toFloat();
    drawRoundScope(g, bounds);
    
    float bezelThickness = 6.0f;
    auto centre = bounds.getCentre();
    float screenRadius = (juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f) - bezelThickness;
    auto inner = juce::Rectangle<float>(centre.x - screenRadius, centre.y - screenRadius, screenRadius * 2.0f, screenRadius * 2.0f);
    
    juce::Path clipPath; clipPath.addEllipse(inner);
    g.saveState();
    g.reduceClipRegion(clipPath);

    g.setColour(C::phosphorGreen.withAlpha(0.12f));
    for (float x = inner.getX(); x < inner.getRight(); x += inner.getWidth()/8.0f) g.drawVerticalLine((int)x, inner.getY(), inner.getBottom());
    for (float y = inner.getY(); y < inner.getBottom(); y += inner.getHeight()/8.0f) g.drawHorizontalLine((int)y, inner.getX(), inner.getRight());

#if ENABLE_ENHANCED_VISUALIZERS
#endif

    auto& engine = audioProcessor.getGranularEngine(); auto& buffer = engine.getDelayBuffer();
    if (buffer.getNumSamples() > 0) {
        int writeIdx = engine.getWriteIdx();
        juce::Path wavePath; wavePath.startNewSubPath(inner.getX(), inner.getCentreY());
        int numSamples = buffer.getNumSamples(); float step = (float)numSamples / inner.getWidth();
        
#if ENABLE_ENHANCED_VISUALIZERS
        // Dynamic Normalization: find max peak to scale waveform
        float maxPeak = 0.01f;
        for (float x = 0; x < inner.getWidth(); x += 4.0f) {
             int sampleIdx = (writeIdx + (int)(x * step)) % numSamples;
             maxPeak = juce::jmax(maxPeak, std::abs(buffer.getSample(0, sampleIdx)));
        }
        float scaler = 0.45f / juce::jmax(0.1f, maxPeak);
#else
        float scaler = 0.45f;
#endif

        for (float x = 0; x < inner.getWidth(); x += 1.0f) {
            int sampleIdx = (writeIdx + (int)(x * step)) % numSamples;
            float val = buffer.getSample(0, sampleIdx);
            wavePath.lineTo(inner.getX() + x, inner.getCentreY() - val * inner.getHeight() * scaler);
        }
        
#if ENABLE_ENHANCED_VISUALIZERS
        // Glow effect
        g.setColour(C::phosphorGreen.withAlpha(0.2f));
        g.strokePath(wavePath, juce::PathStrokeType(4.0f));
#endif
        g.setColour(C::phosphorGreen.withAlpha(0.6f)); g.strokePath(wavePath, juce::PathStrokeType(1.5f));
    }

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions ("Courier", 11.0f, juce::Font::bold));
#if !ENABLE_ENHANCED_VISUALIZERS
    g.drawText("BUFFER", inner.withTrimmedBottom(12), juce::Justification::centredBottom);
#else
    g.drawText("BUFFER", inner.withTrimmedBottom(12), juce::Justification::centredBottom);
#endif
    g.restoreState();
}

void CosmicRaysAudioProcessorEditor::handleTap() {
    // If Host Sync is active, ignore manual taps entirely
    bool isSyncOn = audioProcessor.apvts.getRawParameterValue("TEMPO_MODE")->load() > 0.5f;
    if (isSyncOn) return;

    double now = juce::Time::getMillisecondCounterHiRes();
    
    // Clear taps if it's been more than 2 seconds since the last one
    if (tapTimes.size() > 0 && (now - tapTimes.getLast()) > 2000.0) 
        tapTimes.clear();
        
    tapTimes.add(now); 
    
    // Keep only the last 4 taps for moving average
    if (tapTimes.size() > 4) 
        tapTimes.remove(0);

    if (tapTimes.size() >= 2) {
        double totalInterval = 0;
        for (int i = 1; i < tapTimes.size(); ++i)
            totalInterval += (tapTimes[i] - tapTimes[i-1]);
            
        double avgInterval = totalInterval / (double)(tapTimes.size() - 1);
        float bpm = (float)(60000.0 / avgInterval);
        
        auto* bpmParam = audioProcessor.apvts.getParameter("BPM");
        bpmParam->setValueNotifyingHost(bpmParam->getNormalisableRange().convertTo0to1(juce::jlimit(30.0f, 300.0f, bpm)));
        
        // Also enable Manual Tempo Mode (Tempo Sync Off)
        audioProcessor.apvts.getParameter("TEMPO_MODE")->setValueNotifyingHost(0.0f);
        updateLabels();
    }
}

void CosmicRaysAudioProcessorEditor::timerCallback() {
    float shapeVal = audioProcessor.apvts.getRawParameterValue("SHAPE")->load();
    phosphorJack_.sendTelemetry("cosmic:" + juce::String(audioProcessor.apvts.getRawParameterValue("ACTIVITY")->load(), 3));
    shapeAButton.setToggleState(shapeVal < 0.25f, juce::dontSendNotification);
    shapeBButton.setToggleState(shapeVal >= 0.25f && shapeVal < 0.5f, juce::dontSendNotification);
    shapeCButton.setToggleState(shapeVal >= 0.5f && shapeVal < 0.75f, juce::dontSendNotification);
    shapeDButton.setToggleState(shapeVal >= 0.75f, juce::dontSendNotification);
    float timeVal = audioProcessor.apvts.getRawParameterValue("TIME")->load();
    time1_4Button.setToggleState(timeVal < 0.1f, juce::dontSendNotification);
    time1_2Button.setToggleState(timeVal >= 0.1f && timeVal < 0.3f, juce::dontSendNotification);
    time1xButton.setToggleState(timeVal >= 0.3f && timeVal < 0.5f, juce::dontSendNotification);
    time2xButton.setToggleState(timeVal >= 0.5f && timeVal < 0.7f, juce::dontSendNotification);
    time4xButton.setToggleState(timeVal >= 0.7f && timeVal < 0.9f, juce::dontSendNotification);
    time8xButton.setToggleState(timeVal >= 0.9f, juce::dontSendNotification);

    // --- Tap Button LED Pulse ---
    float bpm = audioProcessor.apvts.getRawParameterValue("BPM")->load();
    bool isSyncOn = audioProcessor.apvts.getRawParameterValue("TEMPO_MODE")->load() > 0.5f;
    
    if (!isSyncOn) {
        double msPerBeat = 60000.0 / bpm;
        double now = juce::Time::getMillisecondCounterHiRes();
        double phase = std::fmod(now, msPerBeat);
        
        // 100ms flash at start of each beat
        tapButton.setToggleState(phase < 100.0, juce::dontSendNotification);
    } else {
        tapButton.setToggleState(false, juce::dontSendNotification);
    }

    float tempoMode = audioProcessor.apvts.getRawParameterValue("TEMPO_MODE")->load();
    shiftButton.setToggleState(tempoMode > 0.5f, juce::dontSendNotification);

    cpuLabel.setText ("CPU: " + juce::String (audioProcessor.getCPUUsage(), 1) + "%", juce::dontSendNotification);
    ramLabel.setText ("RAM: " + juce::String (juce::roundToInt(getMemoryUsageInMB())) + "MB", juce::dontSendNotification);
    filterVis.repaint(); pitchVis.repaint(); densityMeter.repaint(); waveformVis.repaint(); repaint();
}

void CosmicRaysAudioProcessorEditor::updateLabels() {
    filterLabel.setText("FILTER", juce::dontSendNotification); 
    repeatsLabel.setText("REPEATS", juce::dontSendNotification); 
    spaceLabel.setText("SPACE", juce::dontSendNotification);
    algoLabel.setText("ALGO", juce::dontSendNotification);
}


void CosmicRaysAudioProcessorEditor::updatePresetList()
{
    addAndMakeVisible(presetSearchBox);
    presetSearchBox.setTextToShowWhenEmpty("Search presets...", juce::Colours::grey);
    presetSearchBox.onTextChange = [this]() { filterPresetList(); };

    setCategoryFilter("All");
}

void CosmicRaysAudioProcessorEditor::setCategoryFilter(const juce::String& category)
{
    currentCategoryFilter = category;
    
    auto updateBtnState = [&](juce::TextButton& btn, const juce::String& catName) {
        bool active = (currentCategoryFilter == catName);
        btn.setToggleState(active, juce::dontSendNotification);
        btn.setColour(juce::TextButton::buttonColourId, active ? juce::Colour(0xff963D97) : juce::Colour(0xff2b2840));
    };
    
    updateBtnState(allCategoryButton, "All");
    updateBtnState(ambientCategoryButton, "Ambient");
    updateBtnState(rhythmicCategoryButton, "Rhythmic");
    updateBtnState(experimentalCategoryButton, "Experimental");
    updateBtnState(creativeCategoryButton, "Creative");
    updateBtnState(utilityCategoryButton, "Utility");

    filterPresetList();
}

void CosmicRaysAudioProcessorEditor::filterPresetList()
{
    presetBox.clear(juce::dontSendNotification);
    auto* menu = presetBox.getRootMenu();
    
    juce::String catFilter = currentCategoryFilter;
    if (catFilter == "All") catFilter = "";

    juce::String searchQuery = presetSearchBox.getText().trim();
    auto presets = PresetManager::searchAndFilterFactoryPresets(catFilter, searchQuery);

    juce::String lastCategory;
    for (int i = 0; i < presets.size(); ++i) {
        if (presets[i].category != lastCategory) {
            lastCategory = presets[i].category;
            menu->addSectionHeader(lastCategory.toUpperCase());
        }
        menu->addItem(i + 1, presets[i].name);
    }
    if (presets.size() > 0) presetBox.setSelectedId(1, juce::dontSendNotification);
}

void CosmicRaysAudioProcessorEditor::paint (juce::Graphics& g) {
    using C = CustomLookAndFeel::Colors;
    g.fillAll (juce::Colour (0xff17142b));
    auto bounds = getLocalBounds().toFloat();
    if (plasticTexture.isValid()) {
        g.setOpacity (1.0f);
        g.drawImageAt (plasticTexture, 0, 0);
    }

    auto headerArea = bounds.removeFromTop (70.0f);
    // Subtle recessed header divider with signature 6-color lab trim
    const float stripeY = headerArea.getBottom() - 4.0f;
    const float stripeX = 16.0f;
    const float stripeW = bounds.getWidth() - 32.0f;
    juce::Colour colors[] = { C::appleGreen, C::appleYellow, C::appleOrange, C::appleRed, C::applePurple, C::appleBlue };
    float rectW = stripeW / 6.0f;
    for (int i = 0; i < 6; ++i) {
        g.setColour (colors[i].withAlpha (0.78f));
        g.fillRect (stripeX + i * rectW, stripeY, rectW, 3.0f);
    }

    // Tape-Echo-inspired 1970s Illuminated Very Good Crest + "VERY GOOD - COSMIC RAYS"
    {
        const float halogen = CustomLookAndFeel::getHalogenFlicker();
        const float logoCx = 56.0f;
        const float logoCy = 38.0f;
        const float hexR = 26.0f;

        auto makeHex = [&](float r) {
            juce::Path hp;
            for (int k = 0; k < 6; ++k) {
                const float a = -juce::MathConstants<float>::halfPi + static_cast<float>(k) * (juce::MathConstants<float>::pi / 3.0f);
                const float px = logoCx + std::cos(a) * r;
                const float py = logoCy + std::sin(a) * r;
                if (k == 0) hp.startNewSubPath(px, py);
                else        hp.lineTo(px, py);
            }
            hp.closeSubPath();
            return hp;
        };

        const auto outerHex = makeHex(hexR);
        const auto innerHex = makeHex(hexR - 3.2f);

        g.setColour(juce::Colour(0xff0b0d12));
        g.fillPath(outerHex);
        g.setColour(juce::Colour(0x77000000));
        g.strokePath(outerHex, juce::PathStrokeType(2.2f), juce::AffineTransform::translation(0.8f, 1.0f));
        g.setColour(juce::Colour(0x5594a3b8));
        g.strokePath(outerHex, juce::PathStrokeType(1.4f));
        g.setColour(juce::Colour(0x3064748b));
        g.strokePath(innerHex, juce::PathStrokeType(0.9f));

        // Warm halogen glow behind plastic filter windows
        juce::ColourGradient halo(juce::Colour(0xfff59e0b).withAlpha(0.18f * halogen), logoCx, logoCy - 4.0f,
                                  juce::Colours::transparentBlack, logoCx + hexR * 0.9f, logoCy + hexR * 0.9f, true);
        g.setGradientFill(halo);
        g.fillEllipse(logoCx - hexR * 0.85f, logoCy - hexR * 0.85f, hexR * 1.7f, hexR * 1.5f);

        // Orange plastic-filter VU arc + ticks + needle
        const float arcCx = logoCx;
        const float arcCy = logoCy + 3.0f;
        const float arcR = 16.5f;
        juce::Path vuArc;
        vuArc.addCentredArc(arcCx, arcCy, arcR, arcR, 0.0f, -0.92f, 0.92f, true);
        vuArc.addCentredArc(arcCx, arcCy, arcR - 6.0f, arcR - 6.0f, 0.0f, 0.92f, -0.92f, false);
        vuArc.closeSubPath();

        g.setColour(juce::Colour(0xfff97316).withAlpha(0.28f * halogen));
        g.strokePath(vuArc, juce::PathStrokeType(2.6f));
        g.setColour(juce::Colour(0xfff59e0b).withAlpha(0.84f * halogen));
        g.strokePath(vuArc, juce::PathStrokeType(1.1f));

        for (int t = 0; t <= 6; ++t) {
            const float a = -0.82f + (static_cast<float>(t) / 6.0f) * 1.64f;
            const float r1 = arcR - 4.8f;
            const float r2 = arcR - (t % 2 == 0 ? 1.2f : 2.8f);
            g.drawLine(arcCx + std::sin(a) * r1, arcCy - std::cos(a) * r1,
                       arcCx + std::sin(a) * r2, arcCy - std::cos(a) * r2, t % 2 == 0 ? 1.1f : 0.7f);
        }
        const float needleAng = -0.34f;
        g.drawLine(arcCx, arcCy - 3.5f,
                   arcCx + std::sin(needleAng) * (arcR - 0.8f), arcCy - std::cos(needleAng) * (arcR - 0.8f), 1.3f);

        // Green plastic-filter waveform trace across middle
        juce::Path wave;
        const float waveW = hexR * 1.40f;
        const float waveY = logoCy + 4.0f;
        for (int s = 0; s <= 40; ++s) {
            const float u = (static_cast<float>(s) / 40.0f) * 2.0f - 1.0f;
            const float env = std::exp(-u * u * 3.8f);
            const float yOff = -std::cos(u * 12.0f) * 6.5f * env;
            const float wx = logoCx + u * (waveW * 0.5f);
            const float wy = waveY + yOff;
            if (s == 0) wave.startNewSubPath(wx, wy);
            else        wave.lineTo(wx, wy);
        }
        g.setColour(juce::Colour(0xff22c55e).withAlpha(0.32f * halogen));
        g.strokePath(wave, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xff34d399).withAlpha(0.90f * halogen));
        g.strokePath(wave, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Illuminated nameplate: "VERY GOOD - COSMIC RAYS"
        const float tx = 94.0f;
        g.setColour(juce::Colour(0x55f59e0b).withMultipliedAlpha(halogen));
        g.setFont(juce::FontOptions("Helvetica", 18.5f, juce::Font::bold));
        g.drawText("VERY GOOD - COSMIC RAYS", (int)tx + 1, 16, 290, 24, juce::Justification::centredLeft, false);
        g.setColour(juce::Colour(0xfffef3c7).withMultipliedAlpha(0.88f + 0.12f * halogen));
        g.drawText("VERY GOOD - COSMIC RAYS", (int)tx, 15, 290, 24, juce::Justification::centredLeft, false);

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions("Courier", 10.0f, juce::Font::bold));
        g.drawText("ACOUSTIC LABS // 256-GRAIN LAB", (int)tx, 41, 290, 16, juce::Justification::centredLeft, false);
    }

    g.setColour (juce::Colour (0xFF94A3B8));
    g.setFont (juce::FontOptions ("Courier", 11.5f, juce::Font::plain));
    g.drawFittedText (currentVersion, headerArea.withTrimmedRight(26).withTrimmedBottom(25).toNearestInt(), juce::Justification::centredRight, 1);

    // High-contrast silver silkscreen labels on dark brushed steel
    g.setColour (juce::Colour (0xFFB8C2CE));
    g.setFont (juce::FontOptions ("Courier", 10.0f, juce::Font::bold));
    g.drawText("PRESET", presetBox.getX(), presetBox.getY() - 10, presetBox.getWidth(), 9, juce::Justification::centred);
    g.drawText("ALGO",   algoBox.getX(),   algoBox.getY() - 10,   algoBox.getWidth(),   9, juce::Justification::centred);
    g.drawText("ENV",    windowTypeBox.getX(), windowTypeBox.getY() - 10, windowTypeBox.getWidth(), 9, juce::Justification::centred);
    g.drawText("SYNC", shiftButton.getX(), shiftButton.getY() - 10, shiftButton.getWidth(), 9, juce::Justification::centred);
    g.drawText("BEAT", tapButton.getX(), tapButton.getY() - 10, tapButton.getWidth(), 9, juce::Justification::centred);

    auto recBounds = looperRecButton.getBounds();
    g.drawText("OUT", recBounds.getX(), recBounds.getBottom() + 2, recBounds.getWidth(), 10, juce::Justification::centred);
    g.drawText("IN", recBounds.getX(), recBounds.getY() - 10, recBounds.getWidth(), 10, juce::Justification::centred);

    if (isFineMode) {
        g.setColour(C::appleBlue); g.setFont(juce::FontOptions ("Courier", 13.0f, juce::Font::bold));
        g.drawText("FINE", getWidth() - 78, 10, 50, 20, juce::Justification::centredRight);
    }
}

void CosmicRaysAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced (22, 14); 
    auto header = area.removeFromTop (70); 
    auto footer = area.removeFromBottom (120);
    
    // 1. Header Buttons
    helpButton.setBounds(header.removeFromRight(30).removeFromTop(25).translated(0, 35));
    header.removeFromRight(5);
    feedbackButton.setBounds(header.removeFromRight(40).removeFromTop(25).translated(0, 35));
    header.removeFromRight(5);
    testRiffButton.setBounds(header.removeFromRight(44).removeFromTop(25).translated(0, 35));
    diceButton.setBounds(header.removeFromRight(44).removeFromTop(25).translated(0, 35));
    header.removeFromRight(5);
    updateButton.setBounds(header.removeFromRight(70).removeFromTop(25).translated(0, 35));
    
    auto statsArea = header.removeFromRight(110).reduced(5, 10);
    cpuLabel.setBounds(statsArea.removeFromTop(20));
    ramLabel.setBounds(statsArea.removeFromTop(20));
    header.removeFromRight(8);
    phosphorJack_.setBounds(header.removeFromRight(86).withY(11).withHeight(54));

    // 2. Utility Row (Sequential subtraction from 'area' to prevent overlap)
    area.removeFromTop(6); // Room for PRESET / ALGO / ENV / SYNC / BEAT silkscreen labels
    auto utilityRow = area.removeFromTop(36);
    
    undoButton.setBounds (utilityRow.removeFromLeft (52).reduced (2, 4));
    redoButton.setBounds (utilityRow.removeFromLeft (52).reduced (2, 4));
    utilityRow.removeFromLeft(4);
    presetSearchBox.setBounds (utilityRow.removeFromLeft (100).reduced (2, 4));
    
    // Category Tab Bar inside utilityRow
    allCategoryButton.setBounds (utilityRow.removeFromLeft (32).reduced (1, 4));
    ambientCategoryButton.setBounds (utilityRow.removeFromLeft (52).reduced (1, 4));
    rhythmicCategoryButton.setBounds (utilityRow.removeFromLeft (56).reduced (1, 4));
    experimentalCategoryButton.setBounds (utilityRow.removeFromLeft (78).reduced (1, 4));
    creativeCategoryButton.setBounds (utilityRow.removeFromLeft (54).reduced (1, 4));
    utilityCategoryButton.setBounds (utilityRow.removeFromLeft (46).reduced (1, 4));
    
    presetBox.setBounds     (utilityRow.removeFromLeft (110).reduced (2, 4));
    algoBox.setBounds       (utilityRow.removeFromLeft (134).reduced (2, 4));
    windowTypeBox.setBounds (utilityRow.removeFromLeft (90).reduced (2, 4));
    freezeButton.setBounds  (utilityRow.removeFromLeft (72).reduced (2, 4));
    
    tapButton.setBounds   (utilityRow.removeFromRight (56).reduced (2, 4));
    shiftButton.setBounds (utilityRow.removeFromRight (60).reduced (2, 4));

    int colW = area.getWidth() / 4;

    // 3. Clear space between utility buttons and scopes
    area.removeFromTop(14); 
    auto mainArea = area; // Remaining space is exclusively for the channel strips

    auto setColComponent = [&](juce::Component& c, juce::Label& l, juce::Rectangle<int>& col, int height) {
        auto area = col.removeFromTop(height);
        l.setBounds(area.removeFromTop(20));
        c.setBounds(area.reduced(5));
    };
    
    auto setupSliderInCol = [&](juce::Slider& s, juce::Label& l, juce::Rectangle<int> rect) {
        s.setBounds (rect.withTrimmedBottom (32)); 
        l.setBounds (rect.withTop (rect.getBottom() - 32));
    };


    // Column 1: TIME / BUFFER
    auto col1 = mainArea.removeFromLeft(colW);
    setColComponent(waveformVis, waveformVisLabel, col1, 150);
    auto tBoxRect = col1.removeFromTop(90).reduced(5);
    timeBox.setBounds(tBoxRect);
    auto tb = tBoxRect.reduced(10, 15);
    int bh = tb.getHeight() / 2, bw = tb.getWidth() / 3;
    auto t_row1 = tb.removeFromTop(bh);
    time1_4Button.setBounds(t_row1.removeFromLeft(bw).reduced(2));
    time1_2Button.setBounds(t_row1.removeFromLeft(bw).reduced(2));
    time1xButton.setBounds(t_row1.reduced(2));
    auto t_row2 = tb;
    time2xButton.setBounds(t_row2.removeFromLeft(bw).reduced(2));
    time4xButton.setBounds(t_row2.removeFromLeft(bw).reduced(2));
    time8xButton.setBounds(t_row2.reduced(2));
    setupSliderInCol(activitySlider, activityLabel, col1.removeFromTop(90));

    // Column 2: ALGO / GRAINS
    auto col2 = mainArea.removeFromLeft(colW);
    setColComponent(pitchVis, pitchVisLabel, col2, 150);
    auto sBoxRect = col2.removeFromTop(90).reduced(5);
    shapeBox.setBounds(sBoxRect);
    auto sb = sBoxRect.reduced(10, 15);
    int sbh = sb.getHeight() / 2, sbw = sb.getWidth() / 2;
    auto s_row1 = sb.removeFromTop(sbh);
    shapeAButton.setBounds(s_row1.removeFromLeft(sbw).reduced(2));
    shapeBButton.setBounds(s_row1.reduced(2));
    auto s_row2 = sb;
    shapeCButton.setBounds(s_row2.removeFromLeft(sbw).reduced(2));
    shapeDButton.setBounds(s_row2.reduced(2));
    setupSliderInCol(loopLevelSlider, loopLevelLabel, col2.removeFromTop(90));

    // Column 3: FILTER / FEEDBACK
    auto col3 = mainArea.removeFromLeft(colW);
    setColComponent(filterVis, filterVisLabel, col3, 150);
    setupSliderInCol(filterSlider, filterLabel, col3.removeFromTop(90));
    setupSliderInCol(repeatsSlider, repeatsLabel, col3.removeFromTop(90));

    // Column 4: OUTPUT / DENSITY
    auto col4 = mainArea;
    setColComponent(densityMeter, resLabel, col4, 150); // Using resLabel as placeholder for Density title if needed
    setupSliderInCol(spaceSlider, spaceLabel, col4.removeFromTop(90));
    setupSliderInCol(mixSlider, mixLabel, col4.removeFromTop(90));

    // 4. Footer Area
    auto footerLeft = footer.removeFromLeft(290); 
    looperBox.setBounds(footerLeft.reduced(5, 5));
    auto looperArea = looperBox.getBounds().reduced(8, 20);
    looperModeBox.setBounds (looperArea.removeFromLeft(70).reduced(0, 6));
    looperRecButton.setBounds (looperArea.removeFromLeft(50).reduced(3, 10));
    looperOdubButton.setBounds (looperArea.removeFromLeft(50).reduced(3, 10)); 
    
    // Stack Quant and Rev buttons to ensure readability
    auto toggleArea = looperArea;
    toggleArea.removeFromTop(10);
    quantizeButton.setBounds (toggleArea.removeFromTop(toggleArea.getHeight()/2).reduced(2));
    reverseButton.setBounds (toggleArea.reduced(2));
    
    auto footerRight = footer;
    setupSliderInCol(gainSlider, gainLabel, footerRight.removeFromRight(64).reduced(2, 2));
    
    // Global controls section (Kill Dry, Trails, Panic)
    auto globalControlArea = footerRight.removeFromRight(80).reduced(4, 6);
    const int rowH = globalControlArea.getHeight() / 3;
    killDryButton.setBounds (globalControlArea.removeFromTop(rowH).reduced(1));
    trailsButton.setBounds  (globalControlArea.removeFromTop(rowH).reduced(1));
    panicButton.setBounds   (globalControlArea.reduced(2, 3));

    // Resonance slider (un-grouped but polished)
    const int smallKnobW = 44;
    setupSliderInCol(resonanceSlider, resonanceLabel, footerRight.removeFromRight(smallKnobW).reduced(1, 8));

    // Modulation Group
    auto modArea = footerRight.removeFromRight(smallKnobW * 2 + 30).reduced(2, 2);
    modBox.setBounds(modArea);
    auto modInner = modArea.reduced(6, 12).withTrimmedTop(12);
    setupSliderInCol(modRateSlider, modRateLabel, modInner.removeFromLeft(smallKnobW + 6).reduced(1, 2));
    setupSliderInCol(modDepthSlider, modDepthLabel, modInner.removeFromLeft(smallKnobW + 6).reduced(1, 2));

    // Grain Engine Group
    auto grainArea = footerRight.reduced(2, 2);
    grainBox.setBounds(grainArea);
    auto grainInner = grainArea.reduced(6, 12).withTrimmedTop(12);
    int gkWidth = grainInner.getWidth() / 4;
    setupSliderInCol(jitterSlider, jitterLabel, grainInner.removeFromLeft(gkWidth).reduced(1, 2));
    setupSliderInCol(revProbSlider, revProbLabel, grainInner.removeFromLeft(gkWidth).reduced(1, 2));
    setupSliderInCol(spraySlider, sprayLabel, grainInner.removeFromLeft(gkWidth).reduced(1, 2));
    setupSliderInCol(spreadSlider, spreadLabel, grainInner.reduced(0, 2));
}
