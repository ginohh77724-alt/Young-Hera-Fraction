#include "PluginEditor.h"

namespace yh
{
//==============================================================================
StemPanel::StemPanel(YHProcessor& p, Stem s, const juce::String& title, const juce::String& loadText,
                     const juce::String& levelParam)
    : proc(p), stem(s)
{
    titleLabel.setText(title, juce::dontSendNotification);
    titleLabel.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    addAndMakeVisible(titleLabel);

    infoLabel.setColour(juce::Label::textColourId, colours::dim);
    infoLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    addAndMakeVisible(infoLabel);

    loadButton.setButtonText(loadText);
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser>("Choose a folder with sounds", juce::File(), "");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                             [this](const juce::FileChooser& fc)
                             {
                                 const auto f = fc.getResult();
                                 if (f.isDirectory()) proc.loadFolder(stem, f);
                             });
    };
    addAndMakeVisible(loadButton);
    addAndMakeVisible(wave);

    exportBox.makeFile = [this] { return proc.exportStemToTemp(stem); };
    exportBox.onClickSave = [this]
    {
        const auto name = IndependentStemExporter::stemName(stem);
        chooser = std::make_unique<juce::FileChooser>("Export WAV",
                                                      juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                                                          .getChildFile("YH_DeepHouse_" + name + ".wav"),
                                                      "*.wav");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                 | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this](const juce::FileChooser& fc)
                             {
                                 auto f = fc.getResult();
                                 if (f != juce::File()) proc.saveStemTo(stem, f.withFileExtension("wav"));
                             });
    };
    addAndMakeVisible(exportBox);

    levelSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 18);
    addAndMakeVisible(levelSlider);
    levelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, levelParam, levelSlider);
}

void StemPanel::refresh()
{
    infoLabel.setText(proc.describeBank(stem), juce::dontSendNotification);
    wave.setBuffer(proc.renderStem(stem));
}

void StemPanel::paint(juce::Graphics& g)
{
    g.setColour(colours::panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 10.0f);
}

void StemPanel::resized()
{
    auto r = getLocalBounds().reduced(10, 8);
    auto top = r.removeFromTop(26);
    titleLabel.setBounds(top.removeFromLeft(80));
    loadButton.setBounds(top.removeFromLeft(150));
    top.removeFromLeft(10);
    infoLabel.setBounds(top);

    r.removeFromTop(6);
    auto right = r.removeFromRight(220);
    r.removeFromRight(10);
    wave.setBounds(r);
    exportBox.setBounds(right.removeFromTop(58));
    right.removeFromTop(8);
    levelSlider.setBounds(right.removeFromTop(24));
}

//==============================================================================
YHEditor::YHEditor(YHProcessor& p)
    : AudioProcessorEditor(&p), proc(p),
      drumsPanel(p, Stem::Drums, "DRUMS", "LOAD DRUM KIT", ids::drumsLevel),
      bassPanel(p, Stem::Bass, "BASS", "BASS KIT", ids::bassLevel),
      melodyPanel(p, Stem::Melody, "MELODY", "LOAD SOUNDS", ids::melodyLevel),
      fusionCard(p.apvts), eqCard(p.apvts), compCard(p.apvts)
{
    setLookAndFeel(&laf);
    addAndMakeVisible(content);

    titleLabel.setText("YH - Drill Fraction", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(juce::FontOptions(26.0f, juce::Font::bold)));
    subtitleLabel.setText("DEEP HOUSE", juce::dontSendNotification);
    subtitleLabel.setColour(juce::Label::textColourId, colours::accent);
    subtitleLabel.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    hintLabel.setText("Internal generator is muted while ON", juce::dontSendNotification);
    hintLabel.setColour(juce::Label::textColourId, colours::dim);
    hintLabel.setFont(juce::Font(juce::FontOptions(11.0f)));
    hintLabel.setJustificationType(juce::Justification::centredRight);
    chainTitle.setText("BUS CHAIN  -  drag a module's header to reorder", juce::dontSendNotification);
    chainTitle.setColour(juce::Label::textColourId, colours::dim);
    chainTitle.setFont(juce::Font(juce::FontOptions(12.0f)));

    generateButton.setColour(juce::TextButton::buttonColourId, colours::accent);
    generateButton.setColour(juce::TextButton::textColourOffId, colours::bg);
    generateButton.onClick = [this] { proc.generatePattern(); };

    midiAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::midiToPianoRoll, midiToggle);

    bpmKnob.init(content, proc.apvts, ids::bpm, "BPM (standalone)");
    swingKnob.init(content, proc.apvts, ids::swing, "SWING");
    evolveKnob.init(content, proc.apvts, ids::evolve, "AUTO GENERATE");
    masterKnob.init(content, proc.apvts, ids::master, "MASTER");

    for (auto* c : std::initializer_list<juce::Component*> { &titleLabel, &subtitleLabel, &hintLabel, &chainTitle,
                                                              &generateButton, &midiToggle, &drumsPanel, &bassPanel,
                                                              &melodyPanel, &strip })
        content.addAndMakeVisible(c);

    strip.attach({ &fusionCard, &eqCard, &compCard });
    strip.setOrder(proc.getChainOrder(), false);
    strip.onOrderChanged = [this](const std::array<int, 3>& o) { proc.setChainOrder(o); };

    content.setBounds(0, 0, baseW, baseH);
    layoutContent();

    proc.addChangeListener(this);
    startTimerHz(30);

    constrainer.setFixedAspectRatio((double) baseW / (double) baseH);
    constrainer.setSizeLimits(700, 504, 1600, 1152);
    setConstrainer(&constrainer);
    setResizable(true, true);

    const int w = juce::jlimit(700, 1600, (int) proc.apvts.state.getProperty("uiWidth", baseW));
    setSize(w, (int) std::lround(w * (double) baseH / (double) baseW));
    refreshAll();
}

YHEditor::~YHEditor()
{
    proc.removeChangeListener(this);
    stopTimer();
    setLookAndFeel(nullptr);
}

void YHEditor::layoutContent()
{
    titleLabel.setBounds(24, 8, 300, 34);
    subtitleLabel.setBounds(26, 40, 200, 16);
    generateButton.setBounds(390, 12, 220, 44);
    midiToggle.setBounds(770, 10, 210, 26);
    hintLabel.setBounds(700, 36, 280, 16);

    const int kx = 24, kw = 120;
    bpmKnob.setBounds({ kx, 66, kw, 64 });
    swingKnob.setBounds({ kx + kw + 10, 66, kw, 64 });
    evolveKnob.setBounds({ kx + 2 * (kw + 10), 66, kw + 20, 64 });
    masterKnob.setBounds({ 1000 - 24 - kw, 66, kw, 64 });

    drumsPanel.setBounds(24, 136, 952, 132);
    bassPanel.setBounds(24, 274, 952, 132);
    melodyPanel.setBounds(24, 412, 952, 132);

    chainTitle.setBounds(24, 550, 600, 16);
    strip.setBounds(24, 570, 952, 138);
}

void YHEditor::paint(juce::Graphics& g) { g.fillAll(colours::bg); }

void YHEditor::resized()
{
    content.setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseW));
    content.setBounds(0, 0, baseW, baseH);
    proc.apvts.state.setProperty("uiWidth", getWidth(), nullptr);
}

void YHEditor::timerCallback() { compCard.setGr(proc.chain.comp.grDb.load()); }

void YHEditor::refreshAll()
{
    drumsPanel.refresh();
    bassPanel.refresh();
    melodyPanel.refresh();
}
} // namespace yh
