#ifndef XMAUDIOPLAYER_HPP
#define XMAUDIOPLAYER_HPP

#include <QByteArray>
#include <QIODevice>
#include <QObject>
#include <QString>

#include <array>
#include <memory>

class QAudioSink;
struct XmDecoder;

class XmAudioPlayer : public QObject
{
    Q_OBJECT

public:
    static constexpr int kSpectrumBands = 56;

    explicit XmAudioPlayer(QObject *parent = nullptr);
    ~XmAudioPlayer() override;

    bool loadFromResource(const QString &resourcePath);
    void start();
    void stop();

    bool isPlaying() const;
    bool isMuted() const;
    QString moduleTitle() const;

    // Returns normalized [0.0, 1.0] frequency magnitudes around the visualizer ring.
    std::array<float, kSpectrumBands> spectrumBands() const;

public slots:
    void setMuted(bool muted);
    void toggleMuted();

signals:
    void mutedChanged(bool muted);

private:
    class StreamDevice;

    QByteArray m_moduleData;
    QString m_moduleTitle;
    std::unique_ptr<StreamDevice> m_stream;
    QAudioSink *m_audioSink = nullptr;
    bool m_muted = false;
    bool m_playing = false;
};

#endif // XMAUDIOPLAYER_HPP
