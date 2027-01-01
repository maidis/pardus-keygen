#include "xmaudioplayer.hpp"
#include "xm_decoder.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QFile>
#include <QMediaDevices>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <mutex>

namespace {

constexpr int kFftSize = 512;
constexpr double kPi = 3.14159265358979323846;

void fftInPlace(std::array<std::complex<float>, kFftSize> &a)
{
    // Bit-reversal permutation
    for (int i = 1, j = 0; i < kFftSize; ++i) {
        int bit = kFftSize >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[static_cast<size_t>(i)], a[static_cast<size_t>(j)]);
        }
    }

    // Iterative Cooley-Tukey Radix-2 FFT
    for (int len = 2; len <= kFftSize; len <<= 1) {
        const float angle = static_cast<float>(-2.0 * kPi / len);
        const std::complex<float> wlen(std::cos(angle), std::sin(angle));
        const int half = len >> 1;
        for (int i = 0; i < kFftSize; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (int j = 0; j < half; ++j) {
                const auto u = a[static_cast<size_t>(i + j)];
                const auto v = a[static_cast<size_t>(i + j + half)] * w;
                a[static_cast<size_t>(i + j)] = u + v;
                a[static_cast<size_t>(i + j + half)] = u - v;
                w *= wlen;
            }
        }
    }
}

} // namespace

class XmAudioPlayer::StreamDevice : public QIODevice
{
public:
    explicit StreamDevice(XmDecoder *decoder, QObject *parent = nullptr)
        : QIODevice(parent)
        , m_decoder(decoder)
    {
        m_ring.fill(0.0f);
    }

    ~StreamDevice() override
    {
        close();
        xm_decoder_destroy(m_decoder);
    }

    bool isSequential() const override { return true; }

    qint64 bytesAvailable() const override
    {
        return 16384 + QIODevice::bytesAvailable();
    }

    std::array<float, kFftSize> latestSamples() const
    {
        std::array<float, kFftSize> out{};
        std::lock_guard<std::mutex> lock(m_mutex);
        for (int i = 0; i < kFftSize; ++i) {
            const int idx = (m_writePos + i) % kFftSize;
            out[static_cast<size_t>(i)] = m_ring[static_cast<size_t>(idx)];
        }
        return out;
    }

protected:
    qint64 readData(char *data, qint64 maxSize) override
    {
        if (!m_decoder || maxSize <= 0) {
            return 0;
        }

        constexpr qint64 kBytesPerFrame = 4;
        const qint64 alignedBytes = (maxSize / kBytesPerFrame) * kBytesPerFrame;
        if (alignedBytes <= 0) {
            return 0;
        }

        const auto frames = static_cast<size_t>(alignedBytes / kBytesPerFrame);
        auto *pcm = reinterpret_cast<int16_t *>(data);
        xm_decoder_render_i16(m_decoder, pcm, frames);

        // Push mono-mixed samples into the lock-protected ring buffer for FFT visualization.
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            const size_t startFrame = frames > static_cast<size_t>(kFftSize)
                                          ? (frames - static_cast<size_t>(kFftSize))
                                          : 0;
            for (size_t f = startFrame; f < frames; ++f) {
                const float l = static_cast<float>(pcm[f * 2]) / 32768.0f;
                const float r = static_cast<float>(pcm[f * 2 + 1]) / 32768.0f;
                m_ring[static_cast<size_t>(m_writePos)] = 0.5f * (l + r);
                m_writePos = (m_writePos + 1) % kFftSize;
            }
        }

        return alignedBytes;
    }

    qint64 writeData(const char *, qint64) override
    {
        return -1;
    }

private:
    XmDecoder *m_decoder = nullptr;
    mutable std::mutex m_mutex;
    std::array<float, kFftSize> m_ring{};
    int m_writePos = 0;
};

XmAudioPlayer::XmAudioPlayer(QObject *parent)
    : QObject(parent)
{
}

XmAudioPlayer::~XmAudioPlayer()
{
    stop();
}

bool XmAudioPlayer::loadFromResource(const QString &resourcePath)
{
    stop();

    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    m_moduleData = file.readAll();
    if (m_moduleData.isEmpty()) {
        return false;
    }

    const QAudioDevice outputDevice = QMediaDevices::defaultAudioOutput();
    if (outputDevice.isNull()) {
        if (XmDecoder *probe = xm_decoder_create(m_moduleData.constData(),
                                                 static_cast<size_t>(m_moduleData.size()),
                                                 44100)) {
            m_moduleTitle = QString::fromLatin1(xm_decoder_title(probe)).trimmed();
            xm_decoder_destroy(probe);
        }
        return false;
    }

    QAudioFormat format;
    format.setSampleRate(44100);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Int16);

    if (!outputDevice.isFormatSupported(format)) {
        const QAudioFormat preferred = outputDevice.preferredFormat();
        format.setSampleRate(std::clamp(preferred.sampleRate(), 22050, 48000));
        format.setChannelCount(2);
        format.setSampleFormat(QAudioFormat::Int16);
    }

    XmDecoder *decoder = xm_decoder_create(m_moduleData.constData(),
                                           static_cast<size_t>(m_moduleData.size()),
                                           static_cast<uint32_t>(format.sampleRate()));
    if (!decoder) {
        return false;
    }

    m_moduleTitle = QString::fromLatin1(xm_decoder_title(decoder)).trimmed();
    m_stream = std::make_unique<StreamDevice>(decoder);
    m_stream->open(QIODevice::ReadOnly);

    m_audioSink = new QAudioSink(outputDevice, format, this);
    m_audioSink->setBufferSize(16384);
    m_audioSink->setVolume(m_muted ? 0.0f : 0.75f);

    return true;
}

void XmAudioPlayer::start()
{
    if (!m_audioSink || !m_stream) {
        return;
    }
    if (!m_playing) {
        m_audioSink->start(m_stream.get());
        m_playing = true;
        if (m_muted) {
            m_audioSink->suspend();
        }
    }
}

void XmAudioPlayer::stop()
{
    if (m_audioSink) {
        m_audioSink->stop();
        m_audioSink->deleteLater();
        m_audioSink = nullptr;
    }
    m_stream.reset();
    m_playing = false;
}

bool XmAudioPlayer::isPlaying() const
{
    return m_playing && !m_muted;
}

bool XmAudioPlayer::isMuted() const
{
    return m_muted;
}

QString XmAudioPlayer::moduleTitle() const
{
    return m_moduleTitle;
}

std::array<float, XmAudioPlayer::kSpectrumBands> XmAudioPlayer::spectrumBands() const
{
    std::array<float, kSpectrumBands> bands{};
    bands.fill(0.0f);

    if (!m_stream || !m_playing || m_muted) {
        return bands;
    }

    const auto samples = m_stream->latestSamples();
    std::array<std::complex<float>, kFftSize> fftBuf{};

    // Apply Hann window to suppress spectral leakage
    for (int i = 0; i < kFftSize; ++i) {
        const float hann = 0.5f * (1.0f - std::cos(static_cast<float>(2.0 * kPi * i / (kFftSize - 1))));
        fftBuf[static_cast<size_t>(i)] = std::complex<float>(samples[static_cast<size_t>(i)] * hann, 0.0f);
    }

    fftInPlace(fftBuf);

    // Map bins 1..160 logarithmically into half-ring bands, then mirror seamlessly around 360°
    constexpr int kHalfBands = kSpectrumBands / 2;
    constexpr float kMinBin = 1.0f;
    constexpr float kMaxBin = 160.0f;
    std::array<float, kHalfBands> half{};

    for (int b = 0; b < kHalfBands; ++b) {
        const float t0 = static_cast<float>(b) / static_cast<float>(kHalfBands);
        const float t1 = static_cast<float>(b + 1) / static_cast<float>(kHalfBands);
        int binStart = std::max(1, static_cast<int>(std::floor(kMinBin * std::pow(kMaxBin / kMinBin, t0))));
        int binEnd = std::max(binStart + 1, static_cast<int>(std::ceil(kMinBin * std::pow(kMaxBin / kMinBin, t1))));
        binEnd = std::min(binEnd, kFftSize / 2 - 1);

        float peak = 0.0f;
        for (int k = binStart; k <= binEnd; ++k) {
            const float mag = std::abs(fftBuf[static_cast<size_t>(k)]) / (kFftSize * 0.20f);
            if (mag > peak) {
                peak = mag;
            }
        }

        // Treble compensation + punchy contrast curve so bass kicks & chiptune melodies pop clearly
        const float trebleWeight = 0.90f + 1.15f * t0;
        const float scaled = std::log1p(peak * trebleWeight * 16.0f) / std::log1p(16.0f);
        // Apply gentle noise floor & contrast expansion so valleys stay low and peaks punch inward
        const float contrasted = std::pow(std::clamp((scaled - 0.04f) / 0.96f, 0.0f, 1.0f), 1.35f);
        half[static_cast<size_t>(b)] = std::clamp(contrasted * 1.18f, 0.0f, 1.0f);
    }

    // Symmetrical mirror around the circle (bass at top, mids on sides, highs at bottom)
    for (int b = 0; b < kHalfBands; ++b) {
        bands[static_cast<size_t>(b)] = half[static_cast<size_t>(b)];
        bands[static_cast<size_t>(kSpectrumBands - 1 - b)] = half[static_cast<size_t>(b)];
    }

    return bands;
}

void XmAudioPlayer::setMuted(bool muted)
{
    if (m_muted == muted) {
        return;
    }
    m_muted = muted;

    if (m_audioSink) {
        m_audioSink->setVolume(m_muted ? 0.0f : 0.75f);
        if (m_playing) {
            if (m_muted) {
                m_audioSink->suspend();
            } else {
                m_audioSink->resume();
            }
        }
    }

    emit mutedChanged(m_muted);
}

void XmAudioPlayer::toggleMuted()
{
    setMuted(!m_muted);
}
