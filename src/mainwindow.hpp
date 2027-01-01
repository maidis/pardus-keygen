/* This program is free software. It comes without any warranty, to
 * the extent permitted by applicable law. You can redistribute it
 * and/or modify it under the terms of the Do What The Fuck You Want
 * To Public License, Version 2, as published by Sam Hocevar. See
 * http://sam.zoy.org/wtfpl/COPYING for more details. */

#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include "distroregistry.hpp"
#include "xmaudioplayer.hpp"

#include <QIcon>
#include <QList>
#include <QMainWindow>
#include <QPixmap>
#include <QPoint>
#include <QRectF>
#include <QStringList>

#include <array>

class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPainter;
class QPainterPath;
class QPushButton;
class QTimer;
class QWidget;
class XmAudioPlayer;

enum class WindowShape {
    Capsule = 0,     // Klasik oval kapsül (pardus-keygen orijinal formu)
    RoundedCard = 1, // Modern yuvarlatılmış kart
    Octagon = 2,     // 45° pahlı demoscene / keygen çerçevesi
    Ticket = 3       // Çentikli lisans bileti / kartuş
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void setWindowShape(WindowShape shape);
    WindowShape windowShape() const { return m_windowShape; }

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onDistroChanged(int index);
    void onGenerateClicked();
    void onResetClicked();
    void onCopyClicked();
    void onAnimationTick();
    void onVisualizerTick();
    void onMuteToggled();
    void onCycleShapeClicked();

private:
    void setupUi();
    void setupShortcuts();
    void applyShapeLayout();
    void rebuildKeyFields(const DistroProfile &profile);
    void applyDistroTheme(const DistroProfile &profile);
    void startSequenceAnimation(const QStringList &targetValues);
    void cancelAnimation();
    void showTransientStatus(const QString &message);
    void updateMusicStatus();
    void updateMuteIcon();
    QString currentFormattedKey() const;
    QString shapeDisplayName(WindowShape shape) const;
    QPixmap renderLogoPixmap(const QString &resourcePath, int logicalSize, qreal dpr) const;
    QIcon createComboIcon(const QString &resourcePath) const;

    QPainterPath buildShapePath(const QRectF &rect, WindowShape shape, qreal inset) const;
    void paintLogoBay(QPainter &p, const QRectF &outerRect, const QColor &accent) const;
    void paintCircularInwardVisualizer(QPainter &p,
                                       const QPointF &center,
                                       qreal outerRadius,
                                       const QColor &accent) const;
    void paintPathInwardVisualizer(QPainter &p,
                                   const QPainterPath &borderPath,
                                   const QPointF &center,
                                   qreal maxBarLength,
                                   const QColor &accent) const;

    const DistroProfile *m_currentProfile = nullptr;
    XmAudioPlayer *m_audioPlayer = nullptr;
    WindowShape m_windowShape = WindowShape::Capsule;

    QHBoxLayout *m_rootLayout = nullptr;
    QComboBox *m_distroCombo = nullptr;
    QLabel *m_taglineLabel = nullptr;
    QLabel *m_formatLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QWidget *m_keyContainer = nullptr;
    QHBoxLayout *m_keyLayout = nullptr;
    QList<QLineEdit *> m_keyEdits;

    QPushButton *m_shapeButton = nullptr;
    QPushButton *m_muteButton = nullptr;
    QPushButton *m_exitButton = nullptr;
    QPushButton *m_copyButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_generateButton = nullptr;

    QTimer *m_stepTimer = nullptr;
    QTimer *m_statusTimer = nullptr;
    QTimer *m_visTimer = nullptr;
    std::array<float, XmAudioPlayer::kSpectrumBands> m_visLevels{};
    QStringList m_pendingValues;
    int m_animStep = 0;

    bool m_dragging = false;
    QPoint m_dragOffset;
};

#endif // MAINWINDOW_HPP
