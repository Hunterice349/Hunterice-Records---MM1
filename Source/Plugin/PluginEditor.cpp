#include "PluginEditor.h"
#include <cmath>

MM1AudioProcessorEditor::MM1AudioProcessorEditor(MM1AudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleLabel.setText("HUNTERICE RECORDS  /  MM1  —  MASTERING / MIXING STUDIO", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setFont(juce::Font(juce::FontOptions(22.0f).withStyle("Bold")));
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
    eqMixLabel.setColour(juce::Label::textColourId, juce::Colour(0xffc7bda9));
    addAndMakeVisible(eqMixLabel);

    const juce::StringArray filterNames { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
        bandLabels[index].setText("BAND " + juce::String(band + 1), juce::dontSendNotification);
        bandLabels[index].setJustificationType(juce::Justification::centred);
        bandLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xffb99a65));
        addAndMakeVisible(bandLabels[index]);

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
        label->setColour(juce::Label::textColourId, juce::Colour(0xffc7bda9));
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

    const std::array<juce::String, 7> compressorNames {
        "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "KNEE", "MAKEUP", "MIX"
    };
    const std::array<juce::String, 7> compressorIds {
        MM1AudioProcessor::compressorThresholdId, MM1AudioProcessor::compressorRatioId,
        MM1AudioProcessor::compressorAttackId, MM1AudioProcessor::compressorReleaseId,
        MM1AudioProcessor::compressorKneeId, MM1AudioProcessor::compressorMakeupId,
        MM1AudioProcessor::compressorMixId
    };
    const std::array<juce::String, 7> compressorSuffixes { " dB", ":1", " ms", " ms", " dB", " dB", "%" };
    for (int i = 0; i < 7; ++i)
    {
        const auto index = static_cast<size_t>(i);
        compressorLabels[index].setText(compressorNames[index], juce::dontSendNotification);
        compressorLabels[index].setJustificationType(juce::Justification::centred);
        compressorLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xffb99a65));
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
        limiterLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xffb99a65));
        addAndMakeVisible(limiterLabels[index]);
        configureRotary(limiterSliders[index], limiterSuffixes[index]);
        limiterAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, limiterIds[index], limiterSliders[index]);
    }

    dynamicsEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(dynamicsEnabledButton);
    dynamicsEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsEnabledId, dynamicsEnabledButton);
    const std::array<juce::String, 3> dynamicsNames { "RATE", "VOLUME DEPTH", "PAN DEPTH" };
    const std::array<juce::String, 3> dynamicsIds {
        MM1AudioProcessor::dynamicsRateId, MM1AudioProcessor::dynamicsDepthId, MM1AudioProcessor::dynamicsPanId
    };
    const std::array<juce::String, 3> dynamicsSuffixes { " Hz", "%", "%" };
    for (int i = 0; i < 3; ++i)
    {
        const auto index = static_cast<size_t>(i);
        dynamicsLabels[index].setText(dynamicsNames[index], juce::dontSendNotification);
        dynamicsLabels[index].setJustificationType(juce::Justification::centred);
        dynamicsLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xffb99a65));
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

    setResizable(true, true);
    setResizeLimits(1050, 1320, 1800, 1700);
    setSize(1400, 1400);
    bindEQAttachments();
    startTimerHz(30);
}

void MM1AudioProcessorEditor::timerCallback()
{
    const auto* mode = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int selected = mode != nullptr && mode->load() >= 0.5f ? 1 : 0;
    if (selected != boundEQMode) bindEQAttachments();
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
    const std::array<juce::String, 7> compIds {
        MM1AudioProcessor::compressorThresholdId, MM1AudioProcessor::compressorRatioId,
        MM1AudioProcessor::compressorAttackId, MM1AudioProcessor::compressorReleaseId,
        MM1AudioProcessor::compressorKneeId, MM1AudioProcessor::compressorMakeupId,
        MM1AudioProcessor::compressorMixId
    };
    for (int i = 0; i < 7; ++i)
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
    const std::array<juce::String, 3> dynIds {
        MM1AudioProcessor::dynamicsRateId, MM1AudioProcessor::dynamicsDepthId,
        MM1AudioProcessor::dynamicsPanId
    };
    for (int i = 0; i < 3; ++i)
        dynamicsAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(dynIds[static_cast<size_t>(i)]),
                dynamicsSliders[static_cast<size_t>(i)]);

    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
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
    slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffb99a65));
    slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffeee5d5));
    slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffeee5d5));
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff202326));
    addAndMakeVisible(slider);
}

void MM1AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff111416));
    auto panel = getLocalBounds().reduced(18).toFloat();
    g.setColour(juce::Colour(0xff252a2d));
    g.fillRoundedRectangle(panel, 10.0f);
    g.setColour(juce::Colour(0xff8e744d));
    g.drawRoundedRectangle(panel, 10.0f, 1.5f);

    g.setColour(juce::Colour(0xffb99a65));
    g.drawLine(36.0f, 78.0f, static_cast<float>(getWidth() - 36), 78.0f, 1.0f);

    auto graph = juce::Rectangle<float>(42.0f, 125.0f, static_cast<float>(getWidth() - 84), 205.0f);
    g.setColour(juce::Colour(0xff171c1f));
    g.fillRoundedRectangle(graph, 7.0f);
    g.setColour(juce::Colour(0xff394145));
    g.drawRoundedRectangle(graph, 7.0f, 1.0f);

    for (int db = -18; db <= 18; db += 6)
    {
        const float y = graph.getCentreY() - (static_cast<float>(db) / 36.0f) * graph.getHeight();
        g.setColour(db == 0 ? juce::Colour(0xff697477) : juce::Colour(0xff30383b));
        g.drawHorizontalLine(static_cast<int>(y), graph.getX() + 8.0f, graph.getRight() - 8.0f);
    }
    for (int decade = 0; decade <= 3; ++decade)
    {
        const float x = graph.getX() + 8.0f + (graph.getWidth() - 16.0f) * static_cast<float>(decade) / 3.0f;
        g.setColour(juce::Colour(0xff30383b));
        g.drawVerticalLine(static_cast<int>(x), graph.getY() + 8.0f, graph.getBottom() - 8.0f);
    }

    const auto* modeValue = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int selectedMode = modeValue != nullptr && modeValue->load() >= 0.5f ? 1 : 0;
    const auto* enabled = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(selectedMode, MM1AudioProcessor::eqEnabledParameterId));
    const auto* mix = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(selectedMode, MM1AudioProcessor::eqMixParameterId));
    const bool active = enabled != nullptr && enabled->load() >= 0.5f;
    const float wet = mix != nullptr ? mix->load() * 0.01f : 1.0f;
    juce::Path response;
    const auto sampleRate = juce::jmax(22050.0, audioProcessor.getSampleRate());
    const int plotWidth = juce::jmax(1, static_cast<int>(graph.getWidth() - 16.0f));
    for (int x = 0; x < plotWidth; ++x)
    {
        const float proportion = static_cast<float>(x) / juce::jmax(1, plotWidth - 1);
        const float frequency = 20.0f * std::pow(1000.0f, proportion);
        float responseDb = 0.0f;
        for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
        {
            const auto* f = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(selectedMode, MM1AudioProcessor::eqFrequencyId(band)));
            const auto* gain = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(selectedMode, MM1AudioProcessor::eqGainId(band)));
            const auto* q = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(selectedMode, MM1AudioProcessor::eqQId(band)));
            const auto* type = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(selectedMode, MM1AudioProcessor::eqTypeId(band)));
            if (f && gain && q && type)
            {
                const int typeIndex = juce::jlimit(0, 5, static_cast<int>(std::round(type->load())));
                MM1AudioEngine::EQBand bandSettings {
                    f->load(), gain->load(), q->load(),
                    static_cast<MM1AudioEngine::EQFilterType>(typeIndex)
                };
                responseDb += MM1AudioEngine::getBandMagnitudeDb(sampleRate, frequency, bandSettings);
            }
        }
        responseDb = active ? responseDb * wet : 0.0f;
        const float y = graph.getCentreY() - (juce::jlimit(-18.0f, 18.0f, responseDb) / 36.0f) * graph.getHeight();
        const float px = graph.getX() + 8.0f + static_cast<float>(x);
        if (x == 0) response.startNewSubPath(px, y); else response.lineTo(px, y);
    }
    g.setColour(active ? juce::Colour(0xffd5b477) : juce::Colour(0xff697477));
    g.strokePath(response, juce::PathStrokeType(2.2f));

    g.setColour(juce::Colour(0xff8e9699));
    g.setFont(11.0f);
    g.drawText("20 Hz", static_cast<int>(graph.getX() + 8), static_cast<int>(graph.getBottom() - 20), 60, 14, juce::Justification::left);
    g.drawText("20 kHz", static_cast<int>(graph.getRight() - 68), static_cast<int>(graph.getBottom() - 20), 60, 14, juce::Justification::right);
    g.drawText("BUILD 07  |  EQ + COMPRESSOR + LIMITER + DYNAMICS", 36, getHeight() - 22, getWidth() - 72, 14, juce::Justification::centredLeft);
}

void MM1AudioProcessorEditor::resized()
{
    const int width = getWidth();
    titleLabel.setBounds(36, 28, width - 72, 38);

    modeSelector.setBounds(36, 78, 180, 30);
    eqEnabledButton.setBounds(228, 78, 110, 30);
    eqMixLabel.setBounds(350, 78, 72, 30);
    eqMixSlider.setBounds(425, 70, 125, 48);

    const int cardWidth = (width - 72) / MM1AudioEngine::eqBandCount;
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
        auto cardX = 36 + band * cardWidth;
        bandLabels[index].setBounds(cardX + 3, 345, cardWidth - 6, 22);
        filterSelectors[index].setBounds(cardX + 3, 370, cardWidth - 6, 27);
        const int controlWidth = (cardWidth - 12) / 3;
        for (int control = 0; control < 3; ++control)
            eqSliders[index][static_cast<size_t>(control)].setBounds(
                cardX + 3 + control * controlWidth, 402, controlWidth, 142);
    }

    compressorEnabledButton.setBounds(36, 565, 125, 28);
    moduleOrderSelector.setBounds(175, 565, 300, 28);
    const int compWidth = (width - 72) / 7;
    for (int i = 0; i < 7; ++i)
    {
        const auto index = static_cast<size_t>(i);
        const int x = 36 + i * compWidth;
        compressorLabels[index].setBounds(x + 2, 602, compWidth - 4, 22);
        compressorSliders[index].setBounds(x + 2, 626, compWidth - 4, 145);
    }

    limiterEnabledButton.setBounds(36, 790, 145, 28);
    const int limiterWidth = 150;
    for (int i = 0; i < 3; ++i)
    {
        const auto index = static_cast<size_t>(i);
        const int x = 195 + i * (limiterWidth + 12);
        limiterLabels[index].setBounds(x, 820, limiterWidth, 22);
        limiterSliders[index].setBounds(x, 844, limiterWidth, 112);
    }

    dynamicsEnabledButton.setBounds(36, 970, 150, 28);
    dynamicsShapeSelector.setBounds(200, 970, 150, 28);
    dynamicsSyncButton.setBounds(365, 970, 130, 28);
    dynamicsDivisionSelector.setBounds(505, 970, 165, 28);
    const int dynamicsWidth = 170;
    for (int i = 0; i < 3; ++i)
    {
        const auto index = static_cast<size_t>(i);
        const int x = 365 + i * (dynamicsWidth + 12);
        dynamicsLabels[index].setBounds(x, 1004, dynamicsWidth, 22);
        dynamicsSliders[index].setBounds(x, 1028, dynamicsWidth, 112);
    }

    mixingLabel.setBounds(36, 1160, 190, 22);
    mixingOutputGain.setBounds(36, 1182, 190, 100);
    masteringLabel.setBounds(250, 1160, 190, 22);
    masteringOutputGain.setBounds(250, 1182, 190, 100);
}
