#pragma once

#include "PluginProcessor.h"
#include "UiComponents.h"

namespace yh
{
// One section: title + LOAD button + waveform + EXPORT (WAV) + MIDI drag box + level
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
    ExportBox exportBox, midiBox;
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
    void syncStyleControls();
    void chooseFolderAndTrain(bool melody);

    static constexpr int baseW = 1000, baseH = 790;

    YHProcessor& proc;
    ChillLookAndFeel laf;
    juce::ComponentBoundsConstrainer constrainer;
    juce::Component content;

    juce::Label titleLabel, subtitleLabel, hintLabel, chainTitle, statusLabel;
    juce::Label genreCaption, subCaption, keyCaption, scaleCaption, styleCaption;
    juce::TextButton generateButton { "GENERATE" };
    juce::TextButton trainMelodyButton { "TRAIN MELODY MIDIs" }, trainDrumsButton { "TRAIN DRUMS MIDIs" };
    juce::ToggleButton midiToggle { "MIDI TO PIANO ROLL" };
    juce::ComboBox genreBox, subgenreBox, keyBox, scaleBox;
    juce::Slider styleSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttachment, scaleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> styleAttachment;
    std::unique_ptr<juce::ParameterAttachment> subgenreAttachment;
    std::unique_ptr<juce::FileChooser> chooser;
    LabelledKnob bpmKnob, swingKnob, evolveKnob, masterKnob;

    StemPanel drumsPanel, bassPanel, melodyPanel;
    FusionCard fusionCard;
    EqCard eqCard;
    CompCard compCard;
    ChainStrip strip;
};
} // namespace yh
