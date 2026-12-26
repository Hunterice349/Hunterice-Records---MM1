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
            aa0 = 1.0f + alpha;
            aa1 = -2.0f * cosine;
            aa2 = 1.0f - alpha;
            break;
        case EQFilterType::highCut: // Low-pass response
            bb0 = (1.0f - cosine) * 0.5f;
            bb1 = 1.0f - cosine;
            bb2 = (1.0f - cosine) * 0.5f;
            aa0 = 1.0f + alpha;
            aa1 = -2.0f * cosine;
            aa2 = 1.0f - alpha;
            break;
        case EQFilterType::notch:
            bb0 = 1.0f;
            bb1 = -2.0f * cosine;
            bb2 = 1.0f;
            aa0 = 1.0f + alpha;
            aa1 = -2.0f * cosine;
            aa2 = 1.0f - alpha;
            break;
        case EQFilterType::lowShelf:
        case EQFilterType::highShelf:
        {
            const float shelfA = std::sqrt(std::pow(10.0f, gain / 20.0f));
            // RBJ shelf filter with fixed slope S = 1.
            const float shelfAlpha = (sine * 0.5f) * std::sqrt(2.0f);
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
    compressorDryBuffer.setSize(channels, maximumBlockSize, false, true, true);
    outputGain.reset(sr, 0.02);
    outputGain.setCurrentAndTargetValue(1.0f);
    eqMix.reset(sr, 0.02);
    eqMix.setCurrentAndTargetValue(1.0f);
    compThreshold.reset(sr, 0.02); compThreshold.setCurrentAndTargetValue(-18.0f);
    compRatio.reset(sr, 0.02); compRatio.setCurrentAndTargetValue(3.0f);
    compAttack.reset(sr, 0.02); compAttack.setCurrentAndTargetValue(10.0f);
    compRelease.reset(sr, 0.02); compRelease.setCurrentAndTargetValue(100.0f);
    compKnee.reset(sr, 0.02); compKnee.setCurrentAndTargetValue(6.0f);
    compMakeup.reset(sr, 0.02); compMakeup.setCurrentAndTargetValue(0.0f);
    compMix.reset(sr, 0.02); compMix.setCurrentAndTargetValue(1.0f);
    compDetectorHpf.setCurrentAndTargetValue(20.0f);
    compDetectorHpf.reset(sr, 0.02); compDetectorHpf.setCurrentAndTargetValue(20.0f);
    compressorEnvelopeDb = -120.0f;
    detectorPreviousInput.fill(0.0f);
    detectorPreviousOutput.fill(0.0f);

    for (int band = 0; band < eqBandCount; ++band)
    {
        frequency[band].reset(sr, 0.02);
        frequency[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].frequency);
        gainDb[band].reset(sr, 0.02);
        gainDb[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].gainDb);
        q[band].reset(sr, 0.02);
        q[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].q);
        bandEnabled[band].reset(sr, 0.02);
        bandEnabled[band].setCurrentAndTargetValue(defaults[static_cast<size_t>(band)].enabled ? 1.0f : 0.0f);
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

void MM1AudioEngine::Chain::processEq(juce::AudioBuffer<float>& buffer, bool enabled, float mix,
                                           const EQSettings& settings, double sampleRate) noexcept
{
    const int samples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), channels);
    eqMix.setTargetValue(enabled ? juce::jlimit(0.0f, 1.0f, mix) : 0.0f);
    for (int channel = 0; channel < numChannels; ++channel)
        dryBuffer.copyFrom(channel, 0, buffer, channel, 0, samples);

    for (int band = 0; band < eqBandCount; ++band)
        bandEnabled[static_cast<size_t>(band)].setTargetValue(settings[static_cast<size_t>(band)].enabled ? 1.0f : 0.0f);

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
            std::array<float, eqBandCount> bandBlends {};
            for (int band = 0; band < eqBandCount; ++band)
                bandBlends[static_cast<size_t>(band)] = bandEnabled[static_cast<size_t>(band)].getNextValue();
            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto* data = buffer.getWritePointer(channel);
                const float dry = dryBuffer.getSample(channel, i);
                float wet = data[i];
                for (int band = 0; band < eqBandCount; ++band)
                {
                    const auto index = static_cast<size_t>(band);
                    const float filtered = filters[index][static_cast<size_t>(channel)].process(wet);
                    wet += (filtered - wet) * bandBlends[index];
                }
                data[i] = dry + (wet - dry) * blend;
            }
        }
    }
}

void MM1AudioEngine::Chain::processCompressor(juce::AudioBuffer<float>& buffer,
                                               const CompressorSettings& settings,
                                               double sampleRate) noexcept
{
    const int samples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), channels);
    if (samples <= 0 || numChannels <= 0) return;

    compThreshold.setTargetValue(juce::jlimit(-60.0f, 0.0f, settings.thresholdDb));
    compRatio.setTargetValue(juce::jlimit(1.0f, 20.0f, settings.ratio));
    compAttack.setTargetValue(juce::jlimit(0.1f, 200.0f, settings.attackMs));
    compRelease.setTargetValue(juce::jlimit(5.0f, 2000.0f, settings.releaseMs));
    compKnee.setTargetValue(juce::jlimit(0.0f, 24.0f, settings.kneeDb));
    compMakeup.setTargetValue(juce::jlimit(-24.0f, 24.0f, settings.makeupDb));
    compMix.setTargetValue(settings.enabled ? juce::jlimit(0.0f, 1.0f, settings.mix * 0.01f) : 0.0f);
    compDetectorHpf.setTargetValue(juce::jlimit(20.0f, 500.0f, settings.detectorHighPassHz));

    for (int channel = 0; channel < numChannels; ++channel)
        compressorDryBuffer.copyFrom(channel, 0, buffer, channel, 0, samples);

    constexpr int updateInterval = 16;
    float blockMaximumReductionDb = 0.0f;
    const float sr = static_cast<float>(juce::jmax(1.0, sampleRate));
    for (int start = 0; start < samples; start += updateInterval)
    {
        const int count = juce::jmin(updateInterval, samples - start);
        const float threshold = compThreshold.skip(count);
        const float ratio = compRatio.skip(count);
        const float attackMs = compAttack.skip(count);
        const float releaseMs = compRelease.skip(count);
        const float knee = compKnee.skip(count);
        const float makeupGain = juce::Decibels::decibelsToGain(compMakeup.skip(count));
        const float blend = compMix.skip(count);
        const float detectorCutoff = compDetectorHpf.skip(count);
        const float detectorHpfCoefficient = std::exp(-juce::MathConstants<float>::twoPi * detectorCutoff / sr);
        const float attackCoeff = std::exp(-1.0f / (0.001f * attackMs * sr));
        const float releaseCoeff = std::exp(-1.0f / (0.001f * releaseMs * sr));

        for (int i = start; i < start + count; ++i)
        {
            float detector = 0.0f;
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto ch = static_cast<size_t>(channel);
                const float input = buffer.getSample(channel, i);
                const float highPassed = detectorHpfCoefficient
                    * (detectorPreviousOutput[ch] + input - detectorPreviousInput[ch]);
                detectorPreviousInput[ch] = input;
                detectorPreviousOutput[ch] = highPassed;
                detector = juce::jmax(detector, std::abs(highPassed));
            }
            const float detectorDb = juce::Decibels::gainToDecibels(detector, -120.0f);
            const float coefficient = detectorDb > compressorEnvelopeDb ? attackCoeff : releaseCoeff;
            compressorEnvelopeDb = coefficient * compressorEnvelopeDb + (1.0f - coefficient) * detectorDb;

            const float overDb = compressorEnvelopeDb - threshold;
            float compressedDb = compressorEnvelopeDb;
            const float halfKnee = knee * 0.5f;
            if (knee > 0.0f && overDb > -halfKnee && overDb < halfKnee)
            {
                const float x = overDb + halfKnee;
                compressedDb += (1.0f / ratio - 1.0f) * x * x / (2.0f * knee);
            }
            else if (overDb >= halfKnee)
                compressedDb = threshold + overDb / ratio;

            const float reductionGain = juce::Decibels::decibelsToGain(compressedDb - compressorEnvelopeDb);
            blockMaximumReductionDb = juce::jmax(blockMaximumReductionDb,
                juce::jmax(0.0f, compressorEnvelopeDb - compressedDb));
            const float wetGain = reductionGain * makeupGain;
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const float dry = compressorDryBuffer.getSample(channel, i);
                const float wet = buffer.getSample(channel, i) * wetGain;
                buffer.setSample(channel, i, dry + (wet - dry) * blend);
            }
        }
    }
    gainReductionMeterDb.store(settings.enabled ? blockMaximumReductionDb : 0.0f, std::memory_order_relaxed);
}

void MM1AudioEngine::Chain::process(juce::AudioBuffer<float>& buffer, float outputDb, bool enabled,

                                    float mix, const EQSettings& settings,
                                    const CompressorSettings& compressor, ModuleOrder order,
                                    double sampleRate) noexcept
{
    const int samples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), channels);
    if (samples <= 0 || numChannels <= 0 || samples > maximumBlockSize) return;

    outputGain.setTargetValue(juce::Decibels::decibelsToGain(outputDb));
    if (order == ModuleOrder::compressorThenEq)
    {
        processCompressor(buffer, compressor, sampleRate);
        processEq(buffer, enabled, mix, settings, sampleRate);
    }
    else
    {
        processEq(buffer, enabled, mix, settings, sampleRate);
        processCompressor(buffer, compressor, sampleRate);
    }

    for (int i = 0; i < samples; ++i)
    {
        const float gain = outputGain.getNextValue();
        for (int channel = 0; channel < numChannels; ++channel)
            buffer.setSample(channel, i, buffer.getSample(channel, i) * gain);
    }
}

void MM1AudioEngine::Chain::reset() noexcept
{
    outputGain.setCurrentAndTargetValue(1.0f);
    eqMix.setCurrentAndTargetValue(1.0f);
    for (auto& enabled : bandEnabled) enabled.setCurrentAndTargetValue(1.0f);
    compThreshold.setCurrentAndTargetValue(-18.0f); compRatio.setCurrentAndTargetValue(3.0f);
    compAttack.setCurrentAndTargetValue(10.0f); compRelease.setCurrentAndTargetValue(100.0f);
    compKnee.setCurrentAndTargetValue(6.0f); compMakeup.setCurrentAndTargetValue(0.0f);
    compMix.setCurrentAndTargetValue(1.0f);
    compressorEnvelopeDb = -120.0f;
    detectorPreviousInput.fill(0.0f);
    detectorPreviousOutput.fill(0.0f);
    gainReductionMeterDb.store(0.0f, std::memory_order_relaxed);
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
                             const EQSettings& eqSettings, const CompressorSettings& compressor,
                             ModuleOrder order) noexcept
{
    if (!isPrepared || buffer.getNumChannels() > preparedChannels)
        return;

    if (mode == Mode::mastering)
        masteringChain.process(buffer, masteringOutputDb, eqEnabled, eqMixValue, eqSettings, compressor, order, currentSampleRate);
    else
        mixingChain.process(buffer, mixingOutputDb, eqEnabled, eqMixValue, eqSettings, compressor, order, currentSampleRate);
}

void MM1AudioEngine::processEQ(juce::AudioBuffer<float>& buffer, Mode mode, bool enabled,
                               float mix, const EQSettings& settings) noexcept
{
    if (!isPrepared || buffer.getNumChannels() > preparedChannels) return;
    auto& chain = mode == Mode::mastering ? masteringChain : mixingChain;
    chain.processEq(buffer, enabled, mix, settings, currentSampleRate);
}

void MM1AudioEngine::processCompressor(juce::AudioBuffer<float>& buffer, Mode mode,
                                       const CompressorSettings& compressor) noexcept
{
    if (!isPrepared || buffer.getNumChannels() > preparedChannels) return;
    auto& chain = mode == Mode::mastering ? masteringChain : mixingChain;
    chain.processCompressor(buffer, compressor, currentSampleRate);
}

float MM1AudioEngine::getCompressorGainReductionDb(Mode mode) const noexcept
{
    const auto& chain = mode == Mode::mastering ? masteringChain : mixingChain;
    return chain.gainReductionMeterDb.load(std::memory_order_relaxed);
}

void MM1AudioEngine::applyOutputGain(juce::AudioBuffer<float>& buffer, Mode mode,
                                     float mixingOutputDb, float masteringOutputDb) noexcept
{
    if (!isPrepared || buffer.getNumChannels() > preparedChannels) return;
    auto& chain = mode == Mode::mastering ? masteringChain : mixingChain;
    const float outputDb = mode == Mode::mastering ? masteringOutputDb : mixingOutputDb;
    chain.outputGain.setTargetValue(juce::Decibels::decibelsToGain(outputDb));
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float gain = chain.outputGain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, buffer.getSample(channel, sample) * gain);
    }
}
