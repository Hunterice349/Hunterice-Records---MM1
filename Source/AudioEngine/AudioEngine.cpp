#include "AudioEngine.h"
#include <cmath>

void MM1AudioEngine::Biquad::setPeak(float sampleRate, float frequency, float gainDb, float q) noexcept
{
    const float sr = juce::jmax(1.0f, sampleRate);
    const float f = juce::jlimit(10.0f, sr * 0.49f, frequency);
    const float safeQ = juce::jlimit(0.1f, 18.0f, q);
    const float A = std::pow(10.0f, juce::jlimit(-24.0f, 24.0f, gainDb) / 40.0f);
    const float w0 = juce::MathConstants<float>::twoPi * f / sr;
    const float cosine = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * safeQ);
    const float a0 = 1.0f + alpha / A;

    b0 = (1.0f + alpha * A) / a0;
    b1 = (-2.0f * cosine) / a0;
    b2 = (1.0f - alpha * A) / a0;
    a1 = (-2.0f * cosine) / a0;
    a2 = (1.0f - alpha / A) / a0;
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
            filters[static_cast<size_t>(band)][static_cast<size_t>(channel)].reset();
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
            for (int channel = 0; channel < numChannels; ++channel)
                filters[index][static_cast<size_t>(channel)].setPeak(
                    static_cast<float>(sampleRate), f, g, bandwidth);
        }

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            const auto* dry = dryBuffer.getReadPointer(channel);
            for (int i = start; i < start + count; ++i)
            {
                float wet = data[i];
                for (int band = 0; band < eqBandCount; ++band)
                    wet = filters[static_cast<size_t>(band)][static_cast<size_t>(channel)].process(wet);
                const float blend = eqMix.getNextValue();
                const float output = dry[i] + (wet - dry[i]) * blend;
                data[i] = output * outputGain.getNextValue();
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
        defaults[static_cast<size_t>(i)] = { defaultFrequencies[static_cast<size_t>(i)], 0.0f, 1.0f };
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