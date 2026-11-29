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
        chooser = std::make_unique<juce::FileChooser>("Export WAV",
                                                      juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                                                          .getChildFile("YH_" + proc.styleTag() + "_" + IndependentStemExporter::stemName(stem) + ".wav"),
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

    midiBox.label = "MIDI\nDRAG";
    midiBox.fontSize = 11.5f;
    midiBox.makeFile = [this] { return proc.exportMidiToTemp(stem); };
    midiBox.onClickSave = [this]
    {
        chooser = std::make_unique<juce::FileChooser>("Export MIDI",
                                                      juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                                                          .getChildFile("YH_" + proc.styleTag() + "_" + IndependentStemExporter::stemName(stem) + ".mid"),
                                                      "*.mid");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                 | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this](const juce::FileChooser& fc)
                             {
                                 auto f = fc.getResult();
                                 if (f != juce::File()) proc.saveMidiTo(stem, f.withFileExtension("mid"));
                             });
    };
    addAndMakeVisible(midiBox);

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
    auto right = r.removeFromRight(226);
    r.removeFromRight(10);
    wave.setBounds(r);
    auto boxes = right.removeFromTop(58);
    midiBox.setBounds(boxes.removeFromRight(68));
    boxes.removeFromRight(6);
    exportBox.setBounds(boxes);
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
    subtitleLabel.setText("GENERATIVE BEAT ENGINE", juce::dontSendNotification);
    subtitleLabel.setColour(juce::Label::textColourId, colours::accent);
    subtitleLabel.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    hintLabel.setText("Internal generator is muted while ON", juce::dontSendNotification);
    hintLabel.setColour(juce::Label::textColourId, colours::dim);
    hintLabel.setFont(juce::Font(juce::FontOptions(11.0f)));
    hintLabel.setJustificationType(juce::Justification::centredRight);
    chainTitle.setText("BUS CHAIN  -  drag a module's header to reorder", juce::dontSendNotification);
    chainTitle.setColour(juce::Label::textColourId, colours::dim);
    chainTitle.setFont(juce::Font(juce::FontOptions(12.0f)));

    auto caption = [this](juce::Label& l, const juce::String& text)
    {
        l.setText(text, juce::dontSendNotification);
        l.setColour(juce::Label::textColourId, colours::dim);
        l.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        content.addAndMakeVisible(l);
    };
    caption(genreCaption, "GENRE");
    caption(subCaption, "SUBGENRE");
    caption(keyCaption, "KEY");
    caption(scaleCaption, "SCALE");
    caption(styleCaption, "STYLE AI / TRAINED %");

    statusLabel.setColour(juce::Label::textColourId, colours::sage);
    statusLabel.setFont(juce::Font(juce::FontOptions(11.5f)));

    generateButton.setColour(juce::TextButton::buttonColourId, colours::accent);
    generateButton.setColour(juce::TextButton::textColourOffId, colours::bg);
    generateButton.onClick = [this] { proc.generatePattern(); };

    midiAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::midiToPianoRoll, midiToggle);

    // GENRE / SUBGENRE: the subgenre parameter is the single source of truth, genre is derived from it
    for (int g = 0; g < kNumGenres; ++g) genreBox.addItem(genreName(g), g + 1);
    subgenreAttachment = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter(ids::subgenre),
                                                                      [this](float) { syncStyleControls(); });
    genreBox.onChange = [this]
    {
        const auto subs = subgenresOf(genreBox.getSelectedId() - 1);
        if (!subs.empty() && genreOf(proc.currentSubgenre()) != genreBox.getSelectedId() - 1)
            subgenreAttachment->setValueAsCompleteGesture((float) subs.front());
    };
    subgenreBox.onChange = [this]
    {
        const int sub = subgenreBox.getSelectedId() - 1;
        if (sub >= 0 && sub != proc.currentSubgenre()) subgenreAttachment->setValueAsCompleteGesture((float) sub);
    };

    if (auto* kp = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter(ids::key))) keyBox.addItemList(kp->choices, 1);
    if (auto* sp = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter(ids::scale))) scaleBox.addItemList(sp->choices, 1);
    keyAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, ids::key, keyBox);
    scaleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, ids::scale, scaleBox);

    styleSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    styleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids::trainedMix, styleSlider);

    trainMelodyButton.onClick = [this] { chooseFolderAndTrain(true); };
    trainDrumsButton.onClick = [this] { chooseFolderAndTrain(false); };

    bpmKnob.init(content, proc.apvts, ids::bpm, "BPM (standalone)");
    swingKnob.init(content, proc.apvts, ids::swing, "SWING");
    evolveKnob.init(content, proc.apvts, ids::evolve, "AUTO GENERATE");
    masterKnob.init(content, proc.apvts, ids::master, "MASTER");

    for (auto* c : std::initializer_list<juce::Component*> { &titleLabel, &subtitleLabel, &hintLabel, &chainTitle, &statusLabel,
                                                              &generateButton, &midiToggle, &genreBox, &subgenreBox, &keyBox,
                                                              &scaleBox, &styleSlider, &trainMelodyButton, &trainDrumsButton,
                                                              &drumsPanel, &bassPanel, &melodyPanel, &strip })
        content.addAndMakeVisible(c);

    strip.attach({ &fusionCard, &eqCard, &compCard });
    strip.setOrder(proc.getChainOrder(), false);
    strip.onOrderChanged = [this](const std::array<int, 3>& o) { proc.setChainOrder(o); };

    content.setBounds(0, 0, baseW, baseH);
    layoutContent();

    proc.addChangeListener(this);
    startTimerHz(30);

    constrainer.setFixedAspectRatio((double) baseW / (double) baseH);
    constrainer.setSizeLimits(700, 553, 1600, 1264);
    setConstrainer(&constrainer);
    setResizable(true, true);

    const int w = juce::jlimit(700, 1600, (int) proc.apvts.state.getProperty("uiWidth", baseW));
    setSize(w, (int) std::lround(w * (double) baseH / (double) baseW));

    syncStyleControls();
    refreshAll();
}

YHEditor::~YHEditor()
{
    proc.removeChangeListener(this);
    stopTimer();
    setLookAndFeel(nullptr);
}

void YHEditor::syncStyleControls()
{
    const int sub = proc.currentSubgenre();
    const int g = genreOf(sub);
    genreBox.setSelectedId(g + 1, juce::dontSendNotification);
    subgenreBox.clear(juce::dontSendNotification);
    for (int s : subgenresOf(g)) subgenreBox.addItem(getProfile(s).name, s + 1);
    subgenreBox.setSelectedId(sub + 1, juce::dontSendNotification);
    statusLabel.setText(proc.trainerStatus(), juce::dontSendNotification);
}

void YHEditor::chooseFolderAndTrain(bool melody)
{
    chooser = std::make_unique<juce::FileChooser>(melody ? "Folder with melody .mid files" : "Folder with drum .mid files", juce::File(), "");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [safe = juce::Component::SafePointer<YHEditor>(this), melody](const juce::FileChooser& fc)
                         {
                             const auto folder = fc.getResult();
                             if (safe == nullptr || !folder.isDirectory()) return;
                             safe->statusLabel.setText("Training from " + folder.getFileName() + " ...", juce::dontSendNotification);
                             auto done = [safe](bool ok, const juce::String& msg)
                             {
                                 if (safe == nullptr) return;
                                 safe->statusLabel.setText(msg, juce::dontSendNotification);
                                 safe->statusLabel.setColour(juce::Label::textColourId, ok ? colours::sage : colours::accent);
                             };
                             if (melody) safe->proc.trainMelody(folder, done);
                             else safe->proc.trainDrums(folder, done);
                         });
}

void YHEditor::layoutContent()
{
    titleLabel.setBounds(24, 8, 300, 34);
    subtitleLabel.setBounds(26, 40, 240, 16);
    generateButton.setBounds(390, 12, 220, 44);
    midiToggle.setBounds(770, 10, 210, 26);
    hintLabel.setBounds(700, 36, 280, 16);

    const int kx = 24, kw = 120;
    bpmKnob.setBounds({ kx, 66, kw, 64 });
    swingKnob.setBounds({ kx + kw + 10, 66, kw, 64 });
    evolveKnob.setBounds({ kx + 2 * (kw + 10), 66, kw + 20, 64 });
    masterKnob.setBounds({ 1000 - 24 - kw, 66, kw, 64 });

    // style row
    const int y = 136, h = 26;
    genreCaption.setBounds(24, y, 50, h);      genreBox.setBounds(72, y, 150, h);
    subCaption.setBounds(234, y, 68, h);       subgenreBox.setBounds(302, y, 200, h);
    keyCaption.setBounds(516, y, 32, h);       keyBox.setBounds(548, y, 80, h);
    scaleCaption.setBounds(642, y, 46, h);     scaleBox.setBounds(688, y, 150, h);

    // training row
    const int y2 = 172;
    trainMelodyButton.setBounds(24, y2, 160, h);
    trainDrumsButton.setBounds(192, y2, 160, h);
    statusLabel.setBounds(362, y2, 330, h);
    styleCaption.setBounds(700, y2, 150, h);
    styleSlider.setBounds(838, y2, 138, h);

    drumsPanel.setBounds(24, 208, 952, 132);
    bassPanel.setBounds(24, 344, 952, 132);
    melodyPanel.setBounds(24, 480, 952, 132);

    chainTitle.setBounds(24, 620, 600, 16);
    strip.setBounds(24, 640, 952, 138);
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
