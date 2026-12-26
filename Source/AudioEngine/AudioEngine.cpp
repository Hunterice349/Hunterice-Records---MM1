#include "AudioEngine.h"
#include <cmath>

void MM1AudioEngine::Biquad::setFilter(float sampleRate, float frequency, float gainDb,
                                       float q, EQFilterType type) noexcept
{
    const float sr = juce::jmax(1.0f, sampleRate);
    const float f = juce::jlimit(10.0f, sr * 0.49f, frequency);
    const float safeQ = juce::jlimit(0.1f, 18.0f, q);
    const float gain = juce::jlimit(-24.0f, 24.0f, gainDb);
    const float A = std::pow(10.0f, gain / 40.0f);
    const float w0 = juce::MathConstants<float>::twoPi * f / sr;
    const float cosine = std::cos(w0);
    const float sine = std::sin(w0);
    const float alpha = sine / (2.0f * safeQ);
    float aa0 = 1.0f, aa1 = -2.0f * cosine, aa2 = 1.0f - alpha;
    float bb0 = 1.0f, bb1 = -2.0f * cosine, bb2 = 1.0f;

    switch (type)
    {
        case EQFilterType::bell:
        {
            const float a0 = 1.0f + alpha / A;
            bb0 = (1.0f + alpha * A) / a0;
            bb1 = (-2.0f * cosine) / a0;
            bb2 = (1.0f - alpha * A) / a0;
            aa1 = (-2.0f * cosine) / a0;
            aa2 = (1.0f - alpha / A) / a0;
            b0 = bb0; b1 = bb1; b2 = bb2; a1 = aa1; a2 = aa2;
            return;
        }
        case EQFilterType::lowCut: // High-pass response
            bb0 = (1.0f + cosine) * 0.5f;
            bb1 = -(1.0f + cosine);
            bb2 = (1.0f + cosine) * 0.5f;
            break;
        case EQFilterType::highCut: // Low-pass response
            bb0 = (1.0f - cosine) * 0.5f;
            bb1 = 1.0f - cosine;
            bb2 = (1.0f - cosine) * 0.5f;
            break;
        case EQFilterType::notch:
            bb0 = 1.0f;
            bb1 = -2.0f * cosine;
            bb2 = 1.0f;
            break;
        case EQFilterType::lowShelf:
        case EQFilterType::highShelf:
        {
            const float shelfA = std::sqrt(std::pow(10.0f, gain / 20.0f));
            const float shelfAlpha = (sine * 0.5f) * std::sqrt(
                (shelfA + 1.0f / shelfA) * 0.0f + 2.0f);
            const float beta = 2.0f * std::sqrt(shelfA) * shelfAlpha;
            if (type == EQFilterType::lowShelf)
            {
                bb0 = shelfA * ((shelfA + 1.0f) - (shelfA - 1.0f) * cosine + beta);
                bb1 = 2.0f * shelfA * ((shelfA - 1.0f) - (shelfA + 1.0f) * cosine);
                bb2 = shelfA * ((shelfA + 1.0f) - (shelfA - 1.0f) * cosine - beta);
                aa0 = (shelfA + 1.0f) + (shelfA - 1.0f) * cosine + beta;
                aa1 = -2.0f * ((shelfA - 1.0f) + (shelfA + 1.0f) * cosine);
                aa2 = (shelfA + 1.0f) + (shelfA - 1.0f) * cosine - beta;
            }
            else
            {
                bb0 = shelfA * ((shelfA + 1.0f) + (shelfA - 1.0f) * cosine + beta);
                bb1 = -2.0f * shelfA * ((shelfA - 1.0f) + (shelfA + 1.0f) * cosine);
                bb2 = shelfA * ((shelfA + 1.0f) + (shelfA - 1.0f) * cosine - beta);
                aa0 = (shelfA + 1.0f) - (shelfA - 1.0f) * cosine + beta;
                aa1 = 2.0f * ((shelfA - 1.0f) - (shelfA + 1.0f) * cosine);
                aa2 = (shelfA + 1.0f) - (shelfA - 1.0f) * cosine - beta;
            }
            break;
        }
    }

    const float inverseA0 = 1.0f / juce::jmax(1.0e-12f, aa0);
    b0 = bb0 * inverseA0;
    b1 = bb1 * inverseA0;
    b2 = bb2 * inverseA0;
    a1 = aa1 * inverseA0;
    a2 = aa2 * inverseA0;
}

float MM1AudioEngine::Biquad::magnitudeDb(float sampleRate, float frequency) const noexcept
{
    const float sr = juce::jmax(1.0f, sampleRate);
    const float f = juce::jlimit(0.0f, sr * 0.499f, frequency);
    const float w = juce::MathConstants<float>::twoPi * f / sr;
    const float c1 = std::cos(w), s1 = std::sin(w);
    const float c2 = std::cos(2.0f * w), s2 = std::sin(2.0f * w);
    const float nr = b0 + b1 * c1 + b2 * c2;
    const float ni = -b1 * s1 - b2 * s2;
    const float dr = 1.0f + a1 * c1 + a2 * c2;
    const float di = -a1 * s1 - a2 * s2;
    const float numerator = nr * nr + ni * ni;
    const float denominator = juce::jmax(1.0e-20f, dr * dr + di * di);
    return juce::Decibels::gainToDecibels(std::sqrt(numerator / denominator), -120.0f);
}

float MM1AudioEngine::getBandMagnitudeDb(double sampleRate, float frequency, const EQBand& band) noexcept
{
    Biquad filter;
    filter.setFilter(static_cast<float>(sampleRate), band.frequency, band.gainDb, band.q, band.type);
    return filter.magnitudeDb(static_cast<float>(sampleRate), frequency);
}

float MM1AudioEngine::Biquad::process(float input) noexcept
{
    const float output = b0 * input + z1;
    z1 = b1 * input - a1 * output + z2;
    z2 = b2 * input - a2 * output;
    return std::isfinite(output) ? output : 0.0f;
}

void MM1AudioEngine::Chain::prepare(double sampleRate, int maxBlock, int numChannels,
                                    const EQSettings& defaults)
{
    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    maximumBlockSize = juce::jmax(1, maxBlock);
    channels = juce::jlimit(1, 2, numChannels);
    dryBuffer.setSize(channels, maximumBlockSize, false, true, true);
    outputGain.reset(sr, 0.02);
    outputGain.setCurrentAndTargetValue(1.0f);
    eqMix.reset(sr, 0.02);
    eqMix.setCurrentAndTargetValue(1.0f);

    for (int band = 0; band < eqBandCount; ++band)
    {
        frequency[band].reset(sr, 0.02);
        frequency[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].frequency);
        gainDb[band].reset(sr, 0.02);
        gainDb[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].gainDb);
        q[band].reset(sr, 0.02);
        q[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].q);
        for (int channel = 0; channel < 2; ++channel)
        {
            auto& filter = filters[static_cast<size_t>(band)][static_cast<size_t>(channel)];
            filter.reset();
            filter.setFilter(static_cast<float>(sr), defaults[static_cast<size_t>(band)].frequency,
                             defaults[static_cast<size_t>(band)].gainDb, defaults[static_cast<size_t>(band)].q,
                             defaults[static_cast<size_t>(band)].type);
        }
    }
}

void MM1AudioEngine::Chain::process(juce::AudioBuffer<float>& buffer, float outputDb,
                                    bool enabled, float mix, const EQSettings& settings,
                                    double sampleRate) noexcept
{
    const int samples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), channels);
    if (samples <= 0 || numChannels <= 0 || samples > maximumBlockSize)
        return;

    outputGain.setTargetValue(juce::Decibels::decibelsToGain(outputDb));
    eqMix.setTargetValue(enabled ? juce::jlimit(0.0f, 1.0f, mix) : 0.0f);

    for (int channel = 0; channel < numChannels; ++channel)
        dryBuffer.copyFrom(channel, 0, buffer, channel, 0, samples);

    constexpr int updateInterval = 16;
    for (int start = 0; start < samples; start += updateInterval)
    {
        const int count = juce::jmin(updateInterval, samples - start);
        for (int band = 0; band < eqBandCount; ++band)
        {
            const auto index = static_cast<size_t>(band);
            frequency[index].setTargetValue(juce::jlimit(20.0f, 20000.0f, settings[index].frequency));
            gainDb[index].setTargetValue(juce::jlimit(-24.0f, 24.0f, settings[index].gainDb));
            q[index].setTargetValue(juce::jlimit(0.1f, 18.0f, settings[index].q));
            const float f = frequency[index].skip(count);
            const float g = gainDb[index].skip(count);
            const float bandwidth = q[index].skip(count);
            const auto type = settings[index].type;
            for (int channel = 0; channel < numChannels; ++channel)
                filters[index][static_cast<size_t>(channel)].setFilter(
                    static_cast<float>(sampleRate), f, g, bandwidth, type);
        }

        for (int i = start; i < start + count; ++i)
        {
            const float blend = eqMix.getNextValue();
            const float gain = outputGain.getNextValue();
            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto* data = buffer.getWritePointer(channel);
                const float dry = dryBuffer.getSample(channel, i);
                float wet = data[i];
                for (int band = 0; band < eqBandCount; ++band)
                    wet = filters[static_cast<size_t>(band)][static_cast<size_t>(channel)].process(wet);
                data[i] = (dry + (wet - dry) * blend) * gain;
            }
        }
    }
}

void MM1AudioEngine::Chain::reset() noexcept
{
    outputGain.setCurrentAndTargetValue(1.0f);
    eqMix.setCurrentAndTargetValue(1.0f);
    for (auto& band : filters)
        for (auto& filter : band)
            filter.reset();
}

void MM1AudioEngine::prepare(double sampleRate, int maximumBlockSize, int channels)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    preparedChannels = juce::jlimit(1, 2, channels);
    EQSettings defaults {};
    constexpr std::array<float, eqBandCount> defaultFrequencies { 80.0f, 200.0f, 500.0f, 1500.0f, 5000.0f, 12000.0f };
    for (int i = 0; i < eqBandCount; ++i)
        defaults[static_cast<size_t>(i)] = { defaultFrequencies[static_cast<size_t>(i)], 0.0f, 1.0f, EQFilterType::bell };
    mixingChain.prepare(currentSampleRate, maximumBlockSize, preparedChannels, defaults);
    masteringChain.prepare(currentSampleRate, maximumBlockSize, preparedChannels, defaults);
    isPrepared = true;
}

void MM1AudioEngine::release() noexcept
{
    isPrepared = false;
    preparedChannels = 0;
}

void MM1AudioEngine::reset() noexcept
{
    mixingChain.reset();
    masteringChain.reset();
}

void MM1AudioEngine::process(juce::AudioBuffer<float>& buffer, Mode mode,
                             float mixingOutputDb, float masteringOutputDb,
                             bool eqEnabled, float eqMixValue,
                             const EQSettings& eqSettings) noexcept
{
    if (!isPrepared || buffer.getNumChannels() > preparedChannels)
        return;

    if (mode == Mode::mastering)
        masteringChain.process(buffer, masteringOutputDb, eqEnabled, eqMixValue, eqSettings, currentSampleRate);
    else
        mixingChain.process(buffer, mixingOutputDb, eqEnabled, eqMixValue, eqSettings, currentSampleRate);
}
