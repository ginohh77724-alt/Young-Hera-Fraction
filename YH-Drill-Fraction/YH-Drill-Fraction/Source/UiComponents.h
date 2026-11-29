#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace yh
{
namespace colours
{
    inline const juce::Colour bg       { 0xff2b2825 };   // warm charcoal
    inline const juce::Colour panel    { 0xff35312d };
    inline const juce::Colour panelHi  { 0xff433e38 };
    inline const juce::Colour text     { 0xffeee8dc };   // bone white
    inline const juce::Colour dim      { 0xff9d9488 };
    inline const juce::Colour accent   { 0xffd8b894 };   // soft sand
    inline const juce::Colour sage     { 0xff9fb8a6 };
    inline const juce::Colour line     { 0xff4d4741 };
}

//==============================================================================
class ChillLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ChillLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
        setColour(juce::Slider::textBoxTextColourId, colours::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::thumbColourId, colours::accent);
        setColour(juce::Slider::trackColourId, colours::accent);
        setColour(juce::Slider::backgroundColourId, colours::line);
        setColour(juce::Label::textColourId, colours::text);
        setColour(juce::TextButton::buttonColourId, colours::panelHi);
        setColour(juce::TextButton::buttonOnColourId, colours::accent);
        setColour(juce::TextButton::textColourOffId, colours::text);
        setColour(juce::TextButton::textColourOnId, colours::bg);
        setColour(juce::ToggleButton::textColourId, colours::text);
        setColour(juce::ToggleButton::tickColourId, colours::accent);
        setColour(juce::ToggleButton::tickDisabledColourId, colours::dim);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                          float start, float end, juce::Slider&) override
    {
        auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(5.0f);
        const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = start + pos * (end - start);

        juce::Path track;
        track.addCentredArc(c.x, c.y, r, r, 0.0f, start, end, true);
        g.setColour(colours::line);
        g.strokePath(track, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc(c.x, c.y, r, r, 0.0f, start, angle, true);
        g.setColour(colours::accent);
        g.strokePath(val, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour(colours::text);
        g.drawLine(juce::Line<float>(c.getPointOnCircumference(r * 0.35f, angle),
                                     c.getPointOnCircumference(r * 0.75f, angle)), 2.0f);
    }
};

//==============================================================================
struct LabelledKnob
{
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    void init(juce::Component& parent, juce::AudioProcessorValueTreeState& apvts,
              const juce::String& paramId, const juce::String& text)
    {
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 14);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::Font(juce::FontOptions(11.0f)));
        label.setColour(juce::Label::textColourId, colours::dim);
        parent.addAndMakeVisible(slider);
        parent.addAndMakeVisible(label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
    }

    void setBounds(juce::Rectangle<int> r)
    {
        label.setBounds(r.removeFromTop(14));
        slider.setBounds(r);
    }
};

//==============================================================================
// Waveform of the current 2-bar loop (no piano-roll grid, just beat lines)
class WaveformView : public juce::Component
{
public:
    void setBuffer(const juce::AudioBuffer<float>& b)
    {
        constexpr int cols = 600;
        peaks.assign((size_t) cols * 2, 0.0f);
        silent = true;
        const int n = b.getNumSamples();
        if (n > 0 && b.getNumChannels() >= 2)
        {
            float globalPeak = 0.0f;
            for (int c = 0; c < cols; ++c)
            {
                const int s0 = (int) ((juce::int64) n * c / cols);
                const int s1 = juce::jmax(s0 + 1, (int) ((juce::int64) n * (c + 1) / cols));
                float mn = 0.0f, mx = 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float* d = b.getReadPointer(ch);
                    for (int i = s0; i < juce::jmin(s1, n); ++i) { mn = juce::jmin(mn, d[i]); mx = juce::jmax(mx, d[i]); }
                }
                peaks[(size_t) c * 2] = mn;
                peaks[(size_t) c * 2 + 1] = mx;
                globalPeak = juce::jmax(globalPeak, -mn, mx);
            }
            if (globalPeak > 0.0005f)
            {
                silent = false;
                const float k = 1.0f / juce::jmax(globalPeak, 0.05f);
                for (auto& p : peaks) p *= k;
            }
        }
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(colours::bg.darker(0.25f));
        g.fillRoundedRectangle(r, 6.0f);

        for (int i = 1; i < 16; ++i)   // 16 beats = 4 bars
        {
            const float x = r.getX() + r.getWidth() * (float) i / 16.0f;
            g.setColour(i % 4 == 0 ? colours::line.brighter(0.35f) : colours::line.withAlpha(0.55f));
            g.drawVerticalLine((int) x, r.getY() + 4.0f, r.getBottom() - 4.0f);
        }

        if (silent)
        {
            g.setColour(colours::dim);
            g.setFont(13.0f);
            g.drawText("Load a folder and press GENERATE", getLocalBounds(), juce::Justification::centred);
            return;
        }

        const float cy = r.getCentreY(), half = r.getHeight() * 0.5f - 6.0f;
        const size_t cols = peaks.size() / 2;
        g.setColour(colours::accent);
        for (size_t c = 0; c < cols; ++c)
        {
            const float x = r.getX() + r.getWidth() * (float) c / (float) cols;
            g.drawLine(x, cy - peaks[c * 2 + 1] * half, x, cy - peaks[c * 2] * half, r.getWidth() / (float) cols + 0.4f);
        }
    }

private:
    std::vector<float> peaks;
    bool silent = true;
};

//==============================================================================
// Click = save a WAV, drag = drop the WAV straight into FL Studio's playlist / pattern
class ExportBox : public juce::Component
{
public:
    std::function<juce::File()> makeFile;
    std::function<void()> onClickSave;
    juce::String label = "EXPORT WAV OR\nDRAG TO PATTERN";
    float fontSize = 12.5f;

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(colours::panelHi.withAlpha(hover ? 1.0f : 0.6f));
        g.fillRoundedRectangle(r, 8.0f);

        juce::Path p;
        p.addRoundedRectangle(r, 8.0f);
        juce::Path dashed;
        const float dashes[2] = { 5.0f, 4.0f };
        juce::PathStrokeType(1.2f).createDashedStroke(dashed, p, dashes, 2);
        g.setColour(colours::accent);
        g.strokePath(dashed, juce::PathStrokeType(1.2f));

        g.setFont(juce::Font(juce::FontOptions(fontSize, juce::Font::bold)));
        g.drawFittedText(label, getLocalBounds().reduced(6), juce::Justification::centred, 2);
    }

    void mouseEnter(const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown(const juce::MouseEvent&) override { dragging = false; }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6 || !makeFile) return;
        dragging = true;
        const auto f = makeFile();
        if (f.existsAsFile())
        {
            juce::StringArray files;
            files.add(f.getFullPathName());
            juce::DragAndDropContainer::performExternalDragDropOfFiles(files, false, this, nullptr);
        }
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (!dragging && onClickSave) onClickSave();
        dragging = false;
    }

private:
    bool hover = false, dragging = false;
};

//==============================================================================
class GrMeter : public juce::Component
{
public:
    void setGr(float db) { if (std::abs(db - gr) > 0.05f) { gr = db; repaint(); } }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(colours::bg.darker(0.25f));
        g.fillRoundedRectangle(r, 4.0f);
        const float h = juce::jlimit(0.0f, 1.0f, gr / 20.0f) * (r.getHeight() - 4.0f);
        g.setColour(colours::sage);
        g.fillRoundedRectangle(r.getX() + 3.0f, r.getY() + 2.0f, r.getWidth() - 6.0f, h, 2.0f);   // grows downward
        g.setColour(colours::dim);
        g.setFont(10.0f);
        g.drawText("GR", getLocalBounds().removeFromBottom(14), juce::Justification::centred);
    }

private:
    float gr = 0.0f;
};

//==============================================================================
class ModuleCard : public juce::Component
{
public:
    static constexpr int headerH = 26;

    ModuleCard(const juce::String& t, juce::AudioProcessorValueTreeState& a, const juce::String& enableParam)
        : title(t), apvts(a)
    {
        enableButton.setButtonText("ON");
        addAndMakeVisible(enableButton);
        enableAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, enableParam, enableButton);
    }

    int moduleId = 0;
    std::function<void(ModuleCard&, const juce::MouseEvent&)> onDragStart, onDragMove, onDragEnd;

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(colours::panel);
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(colours::line);
        g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);

        g.setColour(colours::dim);
        g.fillEllipse(10.0f, 9.0f, 3.0f, 3.0f);  g.fillEllipse(16.0f, 9.0f, 3.0f, 3.0f);   // grip
        g.fillEllipse(10.0f, 15.0f, 3.0f, 3.0f); g.fillEllipse(16.0f, 15.0f, 3.0f, 3.0f);

        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText(title, 28, 0, getWidth() - 90, headerH, juce::Justification::centredLeft);
    }

    void resized() override
    {
        enableButton.setBounds(getWidth() - 58, 3, 52, 20);
        layoutContent();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.getPosition().y <= headerH) { dragging = true; if (onDragStart) onDragStart(*this, e); }
    }
    void mouseDrag(const juce::MouseEvent& e) override { if (dragging && onDragMove) onDragMove(*this, e); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (dragging) { dragging = false; if (onDragEnd) onDragEnd(*this, e); }
    }

protected:
    virtual void layoutContent() {}

    LabelledKnob& addKnob(const juce::String& id, const juce::String& text)
    {
        knobs.push_back(std::make_unique<LabelledKnob>());
        auto& k = *knobs.back();
        k.init(*this, apvts, id, text);
        return k;
    }

    void layoutKnobs(juce::Rectangle<int> area, int cols)
    {
        const int rows = ((int) knobs.size() + cols - 1) / cols;
        const int cw = area.getWidth() / cols, ch = area.getHeight() / juce::jmax(1, rows);
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds({ area.getX() + ((int) i % cols) * cw, area.getY() + ((int) i / cols) * ch, cw, ch });
    }

    juce::String title;
    juce::AudioProcessorValueTreeState& apvts;
    juce::ToggleButton enableButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttachment;
    std::vector<std::unique_ptr<LabelledKnob>> knobs;
    bool dragging = false;
};

//==============================================================================
class FusionCard : public ModuleCard
{
public:
    explicit FusionCard(juce::AudioProcessorValueTreeState& a) : ModuleCard("FUSION", a, "fusionOn")
    {
        static const char* names[3] = { "LIMPIO", "VINTAGE", "PUNCH" };
        for (int i = 0; i < 3; ++i)
        {
            modeButtons[i].setButtonText(names[i]);
            modeButtons[i].setClickingTogglesState(false);
            modeButtons[i].onClick = [this, i] { modeAttachment->setValueAsCompleteGesture((float) i); };
            addAndMakeVisible(modeButtons[i]);
        }
        addKnob("fusionMix", "MIX (1-100)");
        addKnob("fusionDrive", "DRIVE");
        addKnob("fusionDensity", "DENSITY");

        modeAttachment = std::make_unique<juce::ParameterAttachment>(*apvts.getParameter("fusionMode"), [this](float v)
        {
            for (int i = 0; i < 3; ++i)
                modeButtons[i].setToggleState((int) std::lround(v) == i, juce::dontSendNotification);
        });
        modeAttachment->sendInitialUpdate();
    }

private:
    void layoutContent() override
    {
        auto r = getLocalBounds().withTrimmedTop(headerH).reduced(10, 8);
        auto row = r.removeFromTop(28);
        const int bw = row.getWidth() / 3;
        for (int i = 0; i < 3; ++i) modeButtons[i].setBounds(row.removeFromLeft(bw).reduced(2, 0));
        layoutKnobs(r.withTrimmedTop(8), 3);
    }

    juce::TextButton modeButtons[3];
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
};

class EqCard : public ModuleCard
{
public:
    explicit EqCard(juce::AudioProcessorValueTreeState& a) : ModuleCard("SSL EQ", a, "eqOn")
    {
        addKnob("eqLfGain", "LF dB");   addKnob("eqLmGain", "LMF dB");
        addKnob("eqHmGain", "HMF dB");  addKnob("eqHfGain", "HF dB");
        addKnob("eqLfFreq", "LF Hz");   addKnob("eqLmFreq", "LMF Hz");
        addKnob("eqHmFreq", "HMF Hz");  addKnob("eqHfFreq", "HF Hz");
    }

private:
    void layoutContent() override { layoutKnobs(getLocalBounds().withTrimmedTop(headerH).reduced(8, 4), 4); }
};

class CompCard : public ModuleCard
{
public:
    explicit CompCard(juce::AudioProcessorValueTreeState& a) : ModuleCard("SSL BUS COMPRESSOR", a, "compOn")
    {
        addKnob("compThresh", "THRESH");  addKnob("compRatio", "RATIO");  addKnob("compAttack", "ATTACK ms");
        addKnob("compRelease", "RELEASE s");  addKnob("compMakeup", "MAKEUP");
        addAndMakeVisible(meter);
    }

    void setGr(float db) { meter.setGr(db); }

private:
    void layoutContent() override
    {
        auto r = getLocalBounds().withTrimmedTop(headerH).reduced(8, 6);
        meter.setBounds(r.removeFromRight(34).reduced(0, 4));
        layoutKnobs(r, 3);
    }

    GrMeter meter;
};

//==============================================================================
// Holds the three cards. Drag a card by its header to change the signal order.
class ChainStrip : public juce::Component
{
public:
    std::function<void(const std::array<int, 3>&)> onOrderChanged;

    void attach(std::array<ModuleCard*, 3> c)
    {
        cards = c;
        for (int i = 0; i < 3; ++i)
        {
            auto* card = cards[(size_t) i];
            card->moduleId = i;
            addAndMakeVisible(card);
            card->onDragStart = [this](ModuleCard& m, const juce::MouseEvent& e)
            {
                grabX = e.getEventRelativeTo(this).x - m.getX();
                m.toFront(false);
                animator.cancelAnimation(&m, false);
            };
            card->onDragMove = [this](ModuleCard& m, const juce::MouseEvent& e)
            {
                m.setTopLeftPosition(juce::jlimit(0, getWidth() - m.getWidth(), e.getEventRelativeTo(this).x - grabX), m.getY());
            };
            card->onDragEnd = [this](ModuleCard& m, const juce::MouseEvent&) { dropCard(m); };
        }
    }

    void setOrder(const std::array<int, 3>& o, bool animate)
    {
        order = o;
        layoutCards(animate);
    }

    void resized() override { layoutCards(false); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(colours::dim);
        for (int s = 0; s < 2; ++s)   // little arrows showing signal flow
        {
            const float cx = (float) (slotW() * (s + 1) + gap * s) + gap * 0.5f, cy = (float) getHeight() * 0.5f;
            juce::Path p;
            p.addTriangle(cx - 3.0f, cy - 5.0f, cx - 3.0f, cy + 5.0f, cx + 4.0f, cy);
            g.fillPath(p);
        }
    }

private:
    static constexpr int gap = 18;
    int slotW() const { return (getWidth() - 2 * gap) / 3; }

    void layoutCards(bool animate)
    {
        if (cards[0] == nullptr || getWidth() <= 0) return;
        for (int s = 0; s < 3; ++s)
        {
            auto* card = cards[(size_t) order[(size_t) s]];
            const juce::Rectangle<int> b(s * (slotW() + gap), 0, slotW(), getHeight());
            if (animate) animator.animateComponent(card, b, 1.0f, 180, false, 1.0, 1.0);
            else card->setBounds(b);
        }
    }

    void dropCard(ModuleCard& m)
    {
        const int target = juce::jlimit(0, 2, (int) std::lround((float) m.getX() / (float) (slotW() + gap)));
        std::vector<int> v(order.begin(), order.end());
        v.erase(std::find(v.begin(), v.end(), m.moduleId));
        v.insert(v.begin() + target, m.moduleId);
        order = { v[0], v[1], v[2] };
        layoutCards(true);
        if (onOrderChanged) onOrderChanged(order);
    }

    std::array<ModuleCard*, 3> cards { nullptr, nullptr, nullptr };
    std::array<int, 3> order { 0, 1, 2 };
    int grabX = 0;
    juce::ComponentAnimator animator;
};
} // namespace yh
