#pragma once

#include "PluginProcessor.h"
#include "UiComponents.h"

namespace yh
{
// One section: title + LOAD button + waveform + EXPORT box + level
class StemPanel : public juce::Component
{
public:
    StemPanel(YHProcessor& p, Stem s, const juce::String& title, const juce::String& loadText, const juce::String& levelParam);

    void refresh();
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    YHProcessor& proc;
    Stem stem;
    juce::Label titleLabel, infoLabel;
    juce::TextButton loadButton;
    WaveformView wave;
    ExportBox exportBox;
    juce::Slider levelSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAttachment;
    std::unique_ptr<juce::FileChooser> chooser;
};

class YHEditor : public juce::AudioProcessorEditor,
                 private juce::ChangeListener,
                 private juce::Timer
{
public:
    explicit YHEditor(YHProcessor&);
    ~YHEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshAll(); }
    void timerCallback() override;
    void refreshAll();
    void layoutContent();

    static constexpr int baseW = 1000, baseH = 720;

    YHProcessor& proc;
    ChillLookAndFeel laf;
    juce::ComponentBoundsConstrainer constrainer;
    juce::Component content;

    juce::Label titleLabel, subtitleLabel, hintLabel, chainTitle;
    juce::TextButton generateButton { "GENERATE" };
    juce::ToggleButton midiToggle { "MIDI TO PIANO ROLL" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAttachment;
    LabelledKnob bpmKnob, swingKnob, evolveKnob, masterKnob;

    StemPanel drumsPanel, bassPanel, melodyPanel;
    FusionCard fusionCard;
    EqCard eqCard;
    CompCard compCard;
    ChainStrip strip;
};
} // namespace yh
