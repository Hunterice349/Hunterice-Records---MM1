#include "PluginEditor.h"
#include <cmath>

MM1AudioProcessorEditor::MM1AudioProcessorEditor(MM1AudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleLabel.setText("HUNTERICE RECORDS  /  MM1", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setFont(juce::Font(juce::FontOptions(18.0f).withStyle("Bold")));
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(titleLabel);

    modeSelector.addItem("MIXING", 1);
    modeSelector.addItem("MASTERING", 2);
    addAndMakeVisible(modeSelector);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::modeParameterId, modeSelector);

    eqEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(eqEnabledButton);

    configureRotary(eqMixSlider, "%");
    eqMixSlider.setRange(0.0, 100.0, 0.1);
    eqMixLabel.setText("EQ MIX", juce::dontSendNotification);
    eqMixLabel.setJustificationType(juce::Justification::centred);
    eqMixLabel.setColour(juce::Label::textColourId, juce::Colour(0xffa8c8b4));
    addAndMakeVisible(eqMixLabel);

    const juce::StringArray filterNames { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
        bandLabels[index].setText("BAND " + juce::String(band + 1), juce::dontSendNotification);
        bandLabels[index].setJustificationType(juce::Justification::centred);
        bandLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(bandLabels[index]);
        eqBandEnabledButtons[index].setButtonText("ON");
        eqBandEnabledButtons[index].setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
        eqBandEnabledButtons[index].setTooltip("Enable or bypass this EQ band");
        addAndMakeVisible(eqBandEnabledButtons[index]);

        filterSelectors[index].addItemList(filterNames, 1);
        filterSelectors[index].setTooltip("EQ filter type");
        addAndMakeVisible(filterSelectors[index]);

        const std::array<juce::String, 3> suffixes { " Hz", " dB", "" };
        const std::array<juce::String, 3> tooltips { "Band frequency", "Band gain", "Band Q / bandwidth" };
        const std::array<juce::String, 3> ids {
            MM1AudioProcessor::eqFrequencyId(band), MM1AudioProcessor::eqGainId(band), MM1AudioProcessor::eqQId(band)
        };
        for (int control = 0; control < 3; ++control)
        {
            auto& slider = eqSliders[index][static_cast<size_t>(control)];
            configureRotary(slider, suffixes[static_cast<size_t>(control)]);
            slider.setTooltip(tooltips[static_cast<size_t>(control)]);
            addAndMakeVisible(slider);
        }
    }

    configureRotary(mixingOutputGain, " dB");
    configureRotary(masteringOutputGain, " dB");
    mixingOutputGain.setRange(-24.0, 12.0, 0.01);
    masteringOutputGain.setRange(-24.0, 12.0, 0.01);
    mixingLabel.setText("MIXING OUTPUT", juce::dontSendNotification);
    masteringLabel.setText("MASTERING OUTPUT", juce::dontSendNotification);
    for (auto* label : { &mixingLabel, &masteringLabel })
    {
        label->setJustificationType(juce::Justification::centred);
        label->setColour(juce::Label::textColourId, juce::Colour(0xffa8c8b4));
        addAndMakeVisible(*label);
    }
    mixingGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::mixingGainParameterId, mixingOutputGain);
    masteringGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::masteringGainParameterId, masteringOutputGain);

    compressorEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(compressorEnabledButton);
    compressorEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::compressorEnabledId, compressorEnabledButton);

    const juce::StringArray moduleOrders {
        "EQ > COMP > LIM > DYN", "COMP > EQ > LIM > DYN",
        "EQ > LIM > COMP > DYN", "LIM > EQ > COMP > DYN",
        "COMP > LIM > EQ > DYN", "LIM > COMP > EQ > DYN",
        "EQ > COMP > DYN > LIM", "COMP > EQ > DYN > LIM",
        "EQ > DYN > COMP > LIM", "DYN > EQ > COMP > LIM",
        "COMP > DYN > EQ > LIM", "DYN > COMP > EQ > LIM",
        "EQ > LIM > DYN > COMP", "LIM > EQ > DYN > COMP",
        "EQ > DYN > LIM > COMP", "DYN > EQ > LIM > COMP",
        "LIM > DYN > EQ > COMP", "DYN > LIM > EQ > COMP",
        "COMP > LIM > DYN > EQ", "LIM > COMP > DYN > EQ",
        "COMP > DYN > LIM > EQ", "DYN > COMP > LIM > EQ",
        "LIM > DYN > COMP > EQ", "DYN > LIM > COMP > EQ"
    };
    for (int i = 0; i < moduleOrders.size(); ++i)
        moduleOrderSelector.addItem(moduleOrders[i], i + 1);
    moduleOrderSelector.setTooltip("Choose the processing order of all four modules");
    addAndMakeVisible(moduleOrderSelector);
    moduleOrderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::moduleOrderId, moduleOrderSelector);

    const std::array<juce::String, 8> compressorNames {
        "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "KNEE", "MAKEUP", "MIX", "SC HPF"
    };
    const std::array<juce::String, 8> compressorIds {
        MM1AudioProcessor::compressorThresholdId, MM1AudioProcessor::compressorRatioId,
        MM1AudioProcessor::compressorAttackId, MM1AudioProcessor::compressorReleaseId,
        MM1AudioProcessor::compressorKneeId, MM1AudioProcessor::compressorMakeupId,
        MM1AudioProcessor::compressorMixId, MM1AudioProcessor::compressorDetectorHpfId
    };
    const std::array<juce::String, 8> compressorSuffixes { " dB", ":1", " ms", " ms", " dB", " dB", "%", " Hz" };
    for (int i = 0; i < 8; ++i)
    {
        const auto index = static_cast<size_t>(i);
        compressorLabels[index].setText(compressorNames[index], juce::dontSendNotification);
        compressorLabels[index].setJustificationType(juce::Justification::centred);
        compressorLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(compressorLabels[index]);
        configureRotary(compressorSliders[index], compressorSuffixes[index]);
        compressorSliders[index].setTooltip(compressorNames[index]);
        compressorAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, compressorIds[index], compressorSliders[index]);
    }

    limiterEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(limiterEnabledButton);
    limiterEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::limiterEnabledId, limiterEnabledButton);
    const std::array<juce::String, 3> limiterNames { "CEILING", "RELEASE", "MIX" };
    const std::array<juce::String, 3> limiterIds {
        MM1AudioProcessor::limiterCeilingId, MM1AudioProcessor::limiterReleaseId, MM1AudioProcessor::limiterMixId
    };
    const std::array<juce::String, 3> limiterSuffixes { " dB", " ms", "%" };
    for (int i = 0; i < 3; ++i)
    {
        const auto index = static_cast<size_t>(i);
        limiterLabels[index].setText(limiterNames[index], juce::dontSendNotification);
        limiterLabels[index].setJustificationType(juce::Justification::centred);
        limiterLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(limiterLabels[index]);
        configureRotary(limiterSliders[index], limiterSuffixes[index]);
        limiterAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, limiterIds[index], limiterSliders[index]);
    }

    dynamicsEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(dynamicsEnabledButton);
    dynamicsEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsEnabledId, dynamicsEnabledButton);
    const std::array<juce::String, 4> dynamicsNames { "RATE", "VOLUME DEPTH", "PAN DEPTH", "PHASE" };
    const std::array<juce::String, 4> dynamicsIds {
        MM1AudioProcessor::dynamicsRateId, MM1AudioProcessor::dynamicsDepthId,
        MM1AudioProcessor::dynamicsPanId, MM1AudioProcessor::dynamicsPhaseOffsetId
    };
    const std::array<juce::String, 4> dynamicsSuffixes { " Hz", "%", "%", " deg" };
    for (int i = 0; i < 4; ++i)
    {
        const auto index = static_cast<size_t>(i);
        dynamicsLabels[index].setText(dynamicsNames[index], juce::dontSendNotification);
        dynamicsLabels[index].setJustificationType(juce::Justification::centred);
        dynamicsLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(dynamicsLabels[index]);
        configureRotary(dynamicsSliders[index], dynamicsSuffixes[index]);
        dynamicsAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, dynamicsIds[index], dynamicsSliders[index]);
    }
    dynamicsShapeSelector.addItem("SINE", 1);
    dynamicsShapeSelector.addItem("TRIANGLE", 2);
    dynamicsShapeSelector.addItem("SQUARE", 3);
    addAndMakeVisible(dynamicsShapeSelector);
    dynamicsShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsShapeId, dynamicsShapeSelector);

    dynamicsSyncButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    dynamicsSyncButton.setTooltip("Synchronize the Dynamics LFO to the DAW transport tempo");
    addAndMakeVisible(dynamicsSyncButton);
    dynamicsSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsSyncId, dynamicsSyncButton);

    const juce::StringArray beatDivisions {
        "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/8 TRIPLET", "1/8 DOTTED"
    };
    dynamicsDivisionSelector.addItemList(beatDivisions, 1);
    dynamicsDivisionSelector.setTooltip("Tempo-synchronized LFO cycle length");
    addAndMakeVisible(dynamicsDivisionSelector);
    dynamicsDivisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsDivisionId, dynamicsDivisionSelector);

    juce::PropertiesFile::Options settingsOptions;
    settingsOptions.applicationName = "HuntericeRecords";
    settingsOptions.filenameSuffix = "settings";
    settingsOptions.folderName = "HuntericeRecords";
    settingsOptions.osxLibrarySubFolder = "Application Support";
    uiSettings = std::make_unique<juce::PropertiesFile>(settingsOptions);
    setResizable(true, true);
    setResizeLimits(800, 450, 1600, 900);
    const int storedWidth = juce::jlimit(800, 1600, uiSettings->getIntValue("MM1EditorWidth", 1100));
    restoringStoredSize = true;
    setSize(storedWidth, juce::roundToInt(storedWidth * 0.5625f));
    restoringStoredSize = false;
    lastWidth = getWidth();
    lastHeight = getHeight();
    bindEQAttachments();
    startTimerHz(30);
}

MM1AudioProcessorEditor::~MM1AudioProcessorEditor()
{
    if (uiSettings != nullptr)
    {
        uiSettings->setValue("MM1EditorWidth", getWidth());
        uiSettings->saveIfNeeded();
    }
}

void MM1AudioProcessorEditor::timerCallback()
{
    const auto* mode = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int selected = mode != nullptr && mode->load() >= 0.5f ? 1 : 0;
    if (selected != boundEQMode) bindEQAttachments();
    if (pendingSizeSave && uiSettings != nullptr
        && static_cast<uint32>(juce::Time::getMillisecondCounter() - lastResizeTime) >= 500u)
    {
        uiSettings->setValue("MM1EditorWidth", getWidth());
        uiSettings->saveIfNeeded();
        pendingSizeSave = false;
    }
    repaint();
}

void MM1AudioProcessorEditor::bindEQAttachments()
{
    const auto* mode = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    boundEQMode = mode != nullptr && mode->load() >= 0.5f ? 1 : 0;
    const auto id = [this](const juce::String& base) {
        return MM1AudioProcessor::chainEQId(boundEQMode, base);
    };
    eqEnabledAttachment.reset();
    eqMixAttachment.reset();
    for (auto& a : filterAttachments) a.reset();
    for (auto& a : eqBandEnabledAttachments) a.reset();
    for (auto& row : eqAttachments) for (auto& a : row) a.reset();
    eqEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, id(MM1AudioProcessor::eqEnabledParameterId), eqEnabledButton);
    eqMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, id(MM1AudioProcessor::eqMixParameterId), eqMixSlider);
    compressorEnabledAttachment.reset();
    for (auto& a : compressorAttachments) a.reset();
    limiterEnabledAttachment.reset();
    for (auto& a : limiterAttachments) a.reset();
    dynamicsEnabledAttachment.reset();
    dynamicsSyncAttachment.reset();
    dynamicsDivisionAttachment.reset();
    dynamicsShapeAttachment.reset();
    for (auto& a : dynamicsAttachments) a.reset();
    const auto moduleId = [this](const juce::String& base) {
        return MM1AudioProcessor::chainModuleId(boundEQMode, base);
    };
    compressorEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::compressorEnabledId), compressorEnabledButton);
    const std::array<juce::String, 8> compIds {
        MM1AudioProcessor::compressorThresholdId, MM1AudioProcessor::compressorRatioId,
        MM1AudioProcessor::compressorAttackId, MM1AudioProcessor::compressorReleaseId,
        MM1AudioProcessor::compressorKneeId, MM1AudioProcessor::compressorMakeupId,
        MM1AudioProcessor::compressorMixId, MM1AudioProcessor::compressorDetectorHpfId
    };
    for (int i = 0; i < 8; ++i)
        compressorAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(compIds[static_cast<size_t>(i)]),
                compressorSliders[static_cast<size_t>(i)]);
    limiterEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::limiterEnabledId), limiterEnabledButton);
    const std::array<juce::String, 3> limIds {
        MM1AudioProcessor::limiterCeilingId, MM1AudioProcessor::limiterReleaseId,
        MM1AudioProcessor::limiterMixId
    };
    for (int i = 0; i < 3; ++i)
        limiterAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(limIds[static_cast<size_t>(i)]),
                limiterSliders[static_cast<size_t>(i)]);
    dynamicsEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsEnabledId), dynamicsEnabledButton);
    dynamicsSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsSyncId), dynamicsSyncButton);
    dynamicsShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsShapeId), dynamicsShapeSelector);
    dynamicsDivisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsDivisionId), dynamicsDivisionSelector);
    const std::array<juce::String, 4> dynIds {
        MM1AudioProcessor::dynamicsRateId, MM1AudioProcessor::dynamicsDepthId,
        MM1AudioProcessor::dynamicsPanId, MM1AudioProcessor::dynamicsPhaseOffsetId
    };
    for (int i = 0; i < 4; ++i)
        dynamicsAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(dynIds[static_cast<size_t>(i)]),
                dynamicsSliders[static_cast<size_t>(i)]);

    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
        eqBandEnabledAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, id(MM1AudioProcessor::eqBandEnabledId(band)), eqBandEnabledButtons[index]);
        filterAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.parameters, id(MM1AudioProcessor::eqTypeId(band)), filterSelectors[index]);
        const std::array<juce::String, 3> ids {
            id(MM1AudioProcessor::eqFrequencyId(band)),
            id(MM1AudioProcessor::eqGainId(band)),
            id(MM1AudioProcessor::eqQId(band))
        };
        for (int control = 0; control < 3; ++control)
            eqAttachments[index][static_cast<size_t>(control)] =
                std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    audioProcessor.parameters, ids[static_cast<size_t>(control)],
                    eqSliders[index][static_cast<size_t>(control)]);
    }
}

void MM1AudioProcessorEditor::configureRotary(juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff48d597));
    slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffeee5d5));
    slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffeee5d5));
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff202326));
    addAndMakeVisible(slider);
}

void MM1AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0c1011));
    const float sx = static_cast<float>(getWidth()) / 1600.0f;
    const float sy = static_cast<float>(getHeight()) / 900.0f;
    g.addTransform(juce::AffineTransform::scale(sx, sy));
    auto panel = [&g](float x, float y, float w, float h, const juce::String& name)
    {
        g.setColour(juce::Colour(0xff1a2221)); g.fillRoundedRectangle(x, y, w, h, 7.0f);
        g.setColour(juce::Colour(0xff397a5a)); g.drawRoundedRectangle(x, y, w, h, 7.0f, 1.5f);
        g.setColour(juce::Colour(0xff63dca1)); g.setFont(juce::Font(17.0f, juce::Font::bold));
        g.drawText(name, (int)x + 14, (int)y + 7, (int)w - 28, 28, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff365047)); g.drawHorizontalLine((int)y + 39, x + 12, x + w - 12);
    };
    g.setColour(juce::Colour(0xff151b1c)); g.fillRoundedRectangle(18, 12, 1564, 64, 8);
    g.setColour(juce::Colour(0xff397a5a)); g.drawRoundedRectangle(18, 12, 1564, 64, 8, 1.3f);
    g.setColour(juce::Colour(0xffe6dfd0)); g.setFont(juce::Font(23.0f, juce::Font::bold));
    g.setColour(juce::Colour(0xff8ca99a)); g.setFont(12.0f);
    g.drawText("MIXING  /  MASTERING PROCESSOR", 600, 29, 300, 22, juce::Justification::centredLeft);
    panel(24, 90, 1552, 350, "01  /  PARAMETRIC EQUALIZER");
    panel(24, 456, 660, 420, "02  /  DYNAMICS COMPRESSOR");
    panel(700, 456, 280, 420, "03  /  PEAK LIMITER");
    panel(996, 456, 354, 420, "04  /  CREATIVE DYNAMICS");
    panel(1366, 456, 210, 420, "05  /  OUTPUT");
    const juce::Rectangle<float> graph(46, 145, 1508, 126);
    g.setColour(juce::Colour(0xff0d1414)); g.fillRoundedRectangle(graph, 5);
    g.setColour(juce::Colour(0xff35443e)); g.drawRoundedRectangle(graph, 5, 1);
    for (int db=-18; db<=18; db+=6) { const float y=graph.getCentreY()-(float(db)/36.0f)*graph.getHeight(); g.setColour(db==0?juce::Colour(0xff71877c):juce::Colour(0xff283630)); g.drawHorizontalLine((int)y, graph.getX()+6, graph.getRight()-6); }
    for (int i=0;i<=4;++i) { const float x=graph.getX()+6+(graph.getWidth()-12)*float(i)/4.0f; g.setColour(juce::Colour(0xff283630)); g.drawVerticalLine((int)x,graph.getY()+5,graph.getBottom()-5); }
    const auto* mode=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int m=mode!=nullptr&&mode->load()>=0.5f?1:0;
    const auto* enabled=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqEnabledParameterId));
    const auto* mix=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqMixParameterId));
    const bool active=enabled!=nullptr&&enabled->load()>=0.5f; const float wet=mix!=nullptr?mix->load()*0.01f:1.0f;
    juce::Path curve; constexpr int points=1490; const double sr=juce::jmax(22050.0,audioProcessor.getSampleRate());
    for(int x=0;x<points;++x) { const float f=20.0f*std::pow(1000.0f,float(x)/float(points-1)); float db=0.0f;
        for(int band=0;band<MM1AudioEngine::eqBandCount;++band) { const auto* fq=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqFrequencyId(band))); const auto* gn=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqGainId(band))); const auto* q=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqQId(band))); const auto* ty=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqTypeId(band))); const auto* en=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqBandEnabledId(band)));
            if(fq&&gn&&q&&ty&&en&&en->load()>=0.5f) { MM1AudioEngine::EQBand b{fq->load(),gn->load(),q->load(),static_cast<MM1AudioEngine::EQFilterType>(juce::jlimit(0,5,(int)std::round(ty->load())))}; db+=MM1AudioEngine::getBandMagnitudeDb(sr,f,b); } }
        db=active?db*wet:0.0f; const float y=graph.getCentreY()-(juce::jlimit(-18.0f,18.0f,db)/36.0f)*graph.getHeight(); const float px=graph.getX()+9.0f+float(x); if(x==0)curve.startNewSubPath(px,y);else curve.lineTo(px,y); }
    g.setColour(active?juce::Colour(0xff5fe0a2):juce::Colour(0xff697477)); g.strokePath(curve,juce::PathStrokeType(2.4f));
    g.setColour(juce::Colour(0xffa9b5ad)); g.setFont(10.0f); g.drawText("20 Hz",48,274,55,14,juce::Justification::left); g.drawText("20 kHz",1490,274,60,14,juce::Justification::right);
    // Vintage analogue gain-reduction meter with a cream dial and moving needle.
    const juce::Rectangle<float> vu(48,535,188,170); g.setColour(juce::Colour(0xffd9c99e)); g.fillRoundedRectangle(vu,5); g.setColour(juce::Colour(0xff171816)); g.drawRoundedRectangle(vu,5,2);
    g.setColour(juce::Colour(0xff25231d)); g.setFont(juce::Font(12.0f,juce::Font::bold)); g.drawText("HUNTERICE  /  VU",56,542,172,18,juce::Justification::centred);
    const juce::Point<float> pivot(vu.getCentreX(),vu.getBottom()-23); const float radius=111.0f;
    for(int t=0;t<=10;++t) { const float angle=juce::MathConstants<float>::pi*(1.18f+0.064f*float(t)); const auto in=pivot+juce::Point<float>(std::cos(angle),std::sin(angle))*(radius-13); const auto out=pivot+juce::Point<float>(std::cos(angle),std::sin(angle))*radius; g.setColour(juce::Colour(0xff25231d)); g.drawLine(in.x,in.y,out.x,out.y,t%5==0?2.0f:1.0f); if(t%2==0){const auto p=pivot+juce::Point<float>(std::cos(angle),std::sin(angle))*(radius-28);g.setFont(9.0f);g.drawText(juce::String(t*2),p.x-9,p.y-7,18,14,juce::Justification::centred);} }
    const float gr=juce::jlimit(0.0f,20.0f,audioProcessor.getCompressorGainReductionDb()); const float a=juce::MathConstants<float>::pi*(1.18f+0.064f*(gr/2.0f)); const auto tip=pivot+juce::Point<float>(std::cos(a),std::sin(a))*(radius-18);
    g.setColour(juce::Colour(0xffa52f24)); g.drawLine(pivot.x,pivot.y,tip.x,tip.y,2.2f); g.setColour(juce::Colour(0xff28251f)); g.fillEllipse(pivot.x-5,pivot.y-5,10,10);
    g.setColour(juce::Colour(0xff25231d)); g.setFont(juce::Font(10.0f,juce::Font::bold)); g.drawText("GAIN REDUCTION  /  dB",48,711,188,16,juce::Justification::centred);
    g.setColour(juce::Colour(0xffa9b5ad)); g.setFont(11.0f); g.drawText("ANALOGUE METER",48,838,188,18,juce::Justification::centred);
}

void MM1AudioProcessorEditor::resized()
{
    int w=getWidth(), h=getHeight();
    if(!correctingAspectRatio && std::abs(w*9-h*16)>16) { const int dw=std::abs(w-lastWidth), dh=std::abs(h-lastHeight); const int tw=juce::jlimit(800,1600,dw>=dh?w:juce::roundToInt(h*(16.0f/9.0f))); correctingAspectRatio=true; setSize(tw,juce::roundToInt(tw*0.5625f)); correctingAspectRatio=false; return; }
    w=getWidth(); h=getHeight(); lastWidth=w; lastHeight=h;
    if(!restoringStoredSize){pendingSizeSave=true;lastResizeTime=juce::Time::getMillisecondCounter();}
    const float sx=float(w)/1600.0f, sy=float(h)/900.0f;
    const auto px=[sx](int v){return juce::roundToInt(float(v)*sx);}; const auto py=[sy](int v){return juce::roundToInt(float(v)*sy);};
    const auto b=[&px,&py](int x,int y,int ww,int hh){return juce::Rectangle<int>(px(x),py(y),juce::jmax(1,px(ww)),juce::jmax(1,py(hh)));};
    const int vw=juce::jmax(28,px(58)), vh=juce::jmax(12,py(17)); const auto scaleBox=[vw,vh](juce::Slider& s){s.setTextBoxStyle(juce::Slider::TextBoxBelow,false,vw,vh);};
    scaleBox(eqMixSlider);scaleBox(mixingOutputGain);scaleBox(masteringOutputGain);for(auto& row:eqSliders)for(auto& s:row)scaleBox(s);for(auto& s:compressorSliders)scaleBox(s);for(auto& s:limiterSliders)scaleBox(s);for(auto& s:dynamicsSliders)scaleBox(s);
    titleLabel.setBounds(b(38,20,550,36)); titleLabel.setFont(juce::Font(juce::FontOptions(22.0f*sx).withStyle("Bold")));
    modeSelector.setBounds(b(1030,27,150,30)); moduleOrderSelector.setBounds(b(1195,27,355,30));
    eqEnabledButton.setBounds(b(42,105,112,28)); eqMixLabel.setBounds(b(166,105,70,28)); eqMixSlider.setBounds(b(236,99,110,42));
    for(int band=0;band<MM1AudioEngine::eqBandCount;++band){const auto i=(size_t)band;const int x=42+band*252;eqBandEnabledButtons[i].setBounds(b(x+3,289,58,24));bandLabels[i].setBounds(b(x+66,291,174,20));filterSelectors[i].setBounds(b(x+7,315,232,25));for(int k=0;k<3;++k)eqSliders[i][(size_t)k].setBounds(b(x+4+k*80,340,76,92));}
    compressorEnabledButton.setBounds(b(250,500,120,27)); const int cx[]={248,299,350,401,452,503,554,605};
    for(int i=0;i<8;++i){const auto k=(size_t)i;compressorLabels[k].setBounds(b(cx[i],540,48,20));compressorSliders[k].setBounds(b(cx[i],562,48,230));}
    limiterEnabledButton.setBounds(b(716,500,140,27));for(int i=0;i<3;++i){const int x=716+i*82;limiterLabels[(size_t)i].setBounds(b(x,555,78,20));limiterSliders[(size_t)i].setBounds(b(x,578,78,220));}
    dynamicsEnabledButton.setBounds(b(1012,500,145,27));dynamicsShapeSelector.setBounds(b(1165,500,165,27));const int dx[]={1004,1089,1174,1259};
    for(int i=0;i<4;++i){dynamicsLabels[(size_t)i].setBounds(b(dx[i],555,78,20));dynamicsSliders[(size_t)i].setBounds(b(dx[i],578,78,180));}
    dynamicsSyncButton.setBounds(b(1012,795,132,28));dynamicsDivisionSelector.setBounds(b(1152,795,178,28));
    mixingLabel.setBounds(b(1380,510,180,22));mixingOutputGain.setBounds(b(1380,535,180,130));masteringLabel.setBounds(b(1380,690,180,22));masteringOutputGain.setBounds(b(1380,715,180,130));
}
