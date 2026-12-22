#pragma once

#include <cmath>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace vgd_patch {

// Self-contained 1/4" TRS Chrome Patch-Out Jack + 1970s Dymo label + UDP telemetry sender to Phosphor Drift (:9000)
class PhosphorPatchJack : public juce::Component {
public:
    PhosphorPatchJack(juce::String dymoText, juce::Colour cableColour)
        : labelText_(std::move(dymoText)), cableCol_(cableColour)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        socket_.bindToPort(0);
    }

    bool isPlugged() const noexcept { return plugged_; }

    void sendTelemetry(const juce::String& payload) {
        if (!plugged_)
            return;
        socket_.write("127.0.0.1", 9000, payload.toRawUTF8(), static_cast<int>(payload.getNumBytesAsUTF8()));
    }

    void mouseDown(const juce::MouseEvent&) override {
        plugged_ = !plugged_;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto b = getLocalBounds().toFloat();
        const float cx = b.getCentreX();
        const float cy = b.getY() + 18.0f;

        // Shadow + Chrome Hex Nut
        g.setColour(juce::Colour(0x88000000));
        g.fillEllipse(cx - 14.0f, cy - 12.5f, 28.0f, 28.0f);

        juce::Path hex;
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * 3.14159265f / 3.0f;
            const float px = cx + std::cos(a) * 13.5f;
            const float py = cy + std::sin(a) * 13.5f;
            if (i == 0) hex.startNewSubPath(px, py);
            else        hex.lineTo(px, py);
        }
        hex.closeSubPath();
        juce::ColourGradient nut(juce::Colour(0xffcbd5e1), cx - 9.0f, cy - 9.0f, juce::Colour(0xff475569), cx + 9.0f, cy + 9.0f, false);
        g.setGradientFill(nut);
        g.fillPath(hex);
        g.setColour(juce::Colour(0xff1e293b));
        g.strokePath(hex, juce::PathStrokeType(1.0f));

        // Knurled washer + bore
        g.setColour(juce::Colour(0xff94a3b8));
        g.fillEllipse(cx - 9.5f, cy - 9.5f, 19.0f, 19.0f);
        g.setColour(juce::Colour(0xff090b0e));
        g.fillEllipse(cx - 6.2f, cy - 6.2f, 12.4f, 12.4f);

        if (plugged_) {
            juce::ColourGradient barrel(juce::Colour(0xffe2e8f0), cx - 4.0f, cy - 4.0f, juce::Colour(0xff334155), cx + 4.0f, cy + 4.0f, false);
            g.setGradientFill(barrel);
            g.fillEllipse(cx - 7.0f, cy - 7.0f, 14.0f, 14.0f);
            g.setColour(cableCol_);
            g.fillEllipse(cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
        }

        // Haphazard 1970s Dymo label
        auto lbl = juce::Rectangle<float>(2.0f, b.getBottom() - 18.0f, b.getWidth() - 4.0f, 15.0f);
        g.saveState();
        g.addTransform(juce::AffineTransform::rotation(-0.025f, lbl.getCentreX(), lbl.getCentreY()));
        g.setColour(juce::Colour(0x88000000));
        g.fillRoundedRectangle(lbl.translated(0.8f, 1.4f), 1.5f);
        g.setColour(juce::Colour(0xff0d0f12));
        g.fillRoundedRectangle(lbl, 1.5f);
        g.setColour(juce::Colour(0xfff8fafc));
        g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
        g.drawText(labelText_, lbl, juce::Justification::centred, false);
        g.restoreState();
    }

private:
    juce::String labelText_;
    juce::Colour cableCol_;
    bool plugged_ = true;
    juce::DatagramSocket socket_{false};
};

} // namespace vgd_patch
