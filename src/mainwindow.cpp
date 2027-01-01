/* This program is free software. It comes without any warranty, to
 * the extent permitted by applicable law. You can redistribute it
 * and/or modify it under the terms of the Do What The Fuck You Want
 * To Public License, Version 2, as published by Sam Hocevar. See
 * http://sam.zoy.org/wtfpl/COPYING for more details. */

#include "mainwindow.hpp"
#include "xmaudioplayer.hpp"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QEvent>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QPushButton>
#include <QRadialGradient>
#include <QShortcut>
#include <QSizePolicy>
#include <QSvgRenderer>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kWindowWidth = 836;
constexpr int kWindowHeight = 246;
constexpr int kShadowMargin = 14;
constexpr int kAnimIntervalMs = 150;
constexpr int kVisualizerIntervalMs = 22;
constexpr int kShapeCount = 4;
constexpr double kPi = 3.14159265358979323846;

QColor contrastTextColor(const QColor &bg)
{
    const double luma = 0.299 * bg.redF() + 0.587 * bg.greenF() + 0.114 * bg.blueF();
    return luma > 0.60 ? QColor(QStringLiteral("#1A1D21")) : QColor(QStringLiteral("#FFFFFF"));
}

QPainterPath makeOctagonPath(const QRectF &r, qreal chamfer)
{
    const qreal c = std::min({chamfer, r.width() * 0.25, r.height() * 0.45});
    QPolygonF poly;
    poly << QPointF(r.left() + c, r.top())
         << QPointF(r.right() - c, r.top())
         << QPointF(r.right(), r.top() + c)
         << QPointF(r.right(), r.bottom() - c)
         << QPointF(r.right() - c, r.bottom())
         << QPointF(r.left() + c, r.bottom())
         << QPointF(r.left(), r.bottom() - c)
         << QPointF(r.left(), r.top() + c);
    QPainterPath path;
    path.addPolygon(poly);
    path.closeSubpath();
    return path;
}

QPainterPath makeTicketPath(const QRectF &r, qreal cornerR, qreal notchX, qreal notchR)
{
    QPainterPath base;
    base.addRoundedRect(r, cornerR, cornerR);

    QPainterPath cutouts;
    cutouts.addEllipse(QPointF(notchX, r.top()), notchR, notchR);
    cutouts.addEllipse(QPointF(notchX, r.bottom()), notchR, notchR);
    cutouts.addEllipse(QPointF(r.right(), r.center().y()), notchR * 0.9, notchR * 0.9);

    return base.subtracted(cutouts);
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_audioPlayer(new XmAudioPlayer(this))
    , m_stepTimer(new QTimer(this))
    , m_statusTimer(new QTimer(this))
    , m_visTimer(new QTimer(this))
{
    m_visLevels.fill(0.0f);

    // Şeffaflık saflıktır — modern Qt 6'da kenarlıksız + şeffaf arka plan
    setWindowTitle(QStringLiteral("Linux Keygen — Pardus & Friends"));
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(kWindowWidth, kWindowHeight);

    m_stepTimer->setInterval(kAnimIntervalMs);
    connect(m_stepTimer, &QTimer::timeout, this, &MainWindow::onAnimationTick);

    m_statusTimer->setSingleShot(true);
    m_statusTimer->setInterval(2200);
    connect(m_statusTimer, &QTimer::timeout, this, &MainWindow::updateMusicStatus);

    m_visTimer->setInterval(kVisualizerIntervalMs);
    connect(m_visTimer, &QTimer::timeout, this, &MainWindow::onVisualizerTick);

    setupUi();
    setupShortcuts();
    applyShapeLayout();

    // Gömülü XM chiptune müziğini (hede.xm) bellekten sonsuz döngüde çal
    if (m_audioPlayer->loadFromResource(QStringLiteral(":/music/hede.xm"))) {
        m_audioPlayer->start();
        m_visTimer->start();
    }
    updateMuteIcon();
    updateMusicStatus();

    // Varsayılan dağıtım: Pardus (indeks 0)
    onDistroChanged(0);
}

MainWindow::~MainWindow() = default;

void MainWindow::setWindowShape(WindowShape shape)
{
    if (m_windowShape == shape) {
        return;
    }
    m_windowShape = shape;
    applyShapeLayout();
    update();
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    central->setAttribute(Qt::WA_TranslucentBackground);
    setCentralWidget(central);

    m_rootLayout = new QHBoxLayout(central);
    m_rootLayout->setSpacing(0);

    auto *rightColumn = new QVBoxLayout();
    rightColumn->setContentsMargins(0, 0, 0, 0);
    rightColumn->setSpacing(8);
    m_rootLayout->addLayout(rightColumn);

    // 1. Üst satır: Dağıtım seçici + Şekil değiştir + Ses + Modern Kapatma
    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(7);

    m_distroCombo = new QComboBox(central);
    m_distroCombo->setIconSize(QSize(20, 20));
    m_distroCombo->setMaxVisibleItems(12);
    m_distroCombo->setCursor(Qt::PointingHandCursor);
    m_distroCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_distroCombo->setMinimumHeight(32);

    const auto &distros = DistroRegistry::all();
    for (const auto &distro : distros) {
        m_distroCombo->addItem(createComboIcon(distro.logoPath), distro.name);
    }
    connect(m_distroCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onDistroChanged);
    topRow->addWidget(m_distroCombo, 1);

    m_shapeButton = new QPushButton(central);
    m_shapeButton->setFixedSize(32, 32);
    m_shapeButton->setCursor(Qt::PointingHandCursor);
    m_shapeButton->setIcon(QIcon(QStringLiteral(":/icons/shape.svg")));
    m_shapeButton->setIconSize(QSize(16, 16));
    m_shapeButton->setToolTip(QStringLiteral("Pencere Şeklini Değiştir (Ctrl+T)"));
    connect(m_shapeButton, &QPushButton::clicked, this, &MainWindow::onCycleShapeClicked);
    topRow->addWidget(m_shapeButton);

    m_muteButton = new QPushButton(central);
    m_muteButton->setFixedSize(32, 32);
    m_muteButton->setCursor(Qt::PointingHandCursor);
    m_muteButton->setIconSize(QSize(16, 16));
    m_muteButton->setToolTip(QStringLiteral("Müziği Aç / Kapat (Ctrl+M)"));
    connect(m_muteButton, &QPushButton::clicked, this, &MainWindow::onMuteToggled);
    topRow->addWidget(m_muteButton);

    m_exitButton = new QPushButton(central);
    m_exitButton->setFixedSize(32, 32);
    m_exitButton->setCursor(Qt::PointingHandCursor);
    m_exitButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    m_exitButton->setIconSize(QSize(14, 14));
    m_exitButton->setToolTip(QStringLiteral("Kapat (Esc)"));
    m_exitButton->installEventFilter(this);
    connect(m_exitButton, &QPushButton::clicked, this, &QWidget::close);
    topRow->addWidget(m_exitButton);

    rightColumn->addLayout(topRow);

    // 2. Bilgi satırı: Dağıtım sloganı + anahtar biçimi
    auto *metaRow = new QHBoxLayout();
    metaRow->setSpacing(8);

    m_taglineLabel = new QLabel(central);
    m_taglineLabel->setStyleSheet(QStringLiteral("color: #5C6670; font-size: 11px;"));
    m_taglineLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    metaRow->addWidget(m_taglineLabel, 1);

    m_formatLabel = new QLabel(central);
    m_formatLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_formatLabel->setStyleSheet(QStringLiteral(
        "color: #495057; font-size: 10px; font-family: monospace; "
        "background: rgba(0, 0, 0, 0.05); border-radius: 6px; padding: 2px 7px;"));
    metaRow->addWidget(m_formatLabel, 0);

    rightColumn->addLayout(metaRow);

    // 3. Orta satır: Dinamik ürün anahtarı kutuları
    rightColumn->addStretch(1);

    m_keyContainer = new QWidget(central);
    m_keyContainer->setAttribute(Qt::WA_TranslucentBackground);
    m_keyLayout = new QHBoxLayout(m_keyContainer);
    m_keyLayout->setContentsMargins(0, 2, 0, 2);
    m_keyLayout->setSpacing(4);
    rightColumn->addWidget(m_keyContainer);

    rightColumn->addStretch(1);

    // 4. Alt satır: Müzik/durum etiketi + Copy / Reset / Generate butonları
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(8);

    m_statusLabel = new QLabel(central);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #6C757D; font-size: 11px;"));
    m_statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    bottomRow->addWidget(m_statusLabel, 1);

    m_copyButton = new QPushButton(QStringLiteral("Copy"), central);
    m_copyButton->setCursor(Qt::PointingHandCursor);
    m_copyButton->setMinimumSize(70, 30);
    m_copyButton->setToolTip(QStringLiteral("Anahtarı panoya kopyala (Ctrl+C)"));
    connect(m_copyButton, &QPushButton::clicked, this, &MainWindow::onCopyClicked);
    bottomRow->addWidget(m_copyButton);

    m_resetButton = new QPushButton(QStringLiteral("Reset"), central);
    m_resetButton->setCursor(Qt::PointingHandCursor);
    m_resetButton->setMinimumSize(72, 30);
    m_resetButton->setToolTip(QStringLiteral("Dağıtım varsayılan şakasını göster (Ctrl+R)"));
    connect(m_resetButton, &QPushButton::clicked, this, &MainWindow::onResetClicked);
    bottomRow->addWidget(m_resetButton);

    m_generateButton = new QPushButton(QStringLiteral("Generate"), central);
    m_generateButton->setCursor(Qt::PointingHandCursor);
    m_generateButton->setMinimumSize(94, 30);
    m_generateButton->setToolTip(QStringLiteral("Yeni lisans anahtarı üret (Enter / Ctrl+G)"));
    connect(m_generateButton, &QPushButton::clicked, this, &MainWindow::onGenerateClicked);
    bottomRow->addWidget(m_generateButton);

    rightColumn->addLayout(bottomRow);
}

void MainWindow::applyShapeLayout()
{
    // Her pencere şeklinin iç beyaz yüzey geometrisine göre güvenli kenar boşlukları:
    // Hiçbir düğme (Kapat / Generate) dış çerçeveye taşmaz.
    switch (m_windowShape) {
    case WindowShape::Capsule:
        // Sağ yarım daire yayı y=38..208 aralığında x≈762'ye kadar girer;
        // right=98 (x=738) ile tüm düğmeler beyaz alan içinde ferah kalır.
        m_rootLayout->setContentsMargins(244, 36, 98, 36);
        break;
    case WindowShape::RoundedCard:
        m_rootLayout->setContentsMargins(238, 36, 46, 36);
        break;
    case WindowShape::Octagon:
        m_rootLayout->setContentsMargins(238, 36, 62, 36);
        break;
    case WindowShape::Ticket:
        m_rootLayout->setContentsMargins(252, 36, 56, 36);
        break;
    }
}

void MainWindow::setupShortcuts()
{
    connect(new QShortcut(QKeySequence(Qt::Key_Escape), this),
            &QShortcut::activated, this, &QWidget::close);
    connect(new QShortcut(QKeySequence(QStringLiteral("Ctrl+G")), this),
            &QShortcut::activated, this, &MainWindow::onGenerateClicked);
    connect(new QShortcut(QKeySequence(Qt::Key_Return), this),
            &QShortcut::activated, this, &MainWindow::onGenerateClicked);
    connect(new QShortcut(QKeySequence(QStringLiteral("Ctrl+R")), this),
            &QShortcut::activated, this, &MainWindow::onResetClicked);
    connect(new QShortcut(QKeySequence(QStringLiteral("Ctrl+C")), this),
            &QShortcut::activated, this, &MainWindow::onCopyClicked);
    connect(new QShortcut(QKeySequence(QStringLiteral("Ctrl+M")), this),
            &QShortcut::activated, this, &MainWindow::onMuteToggled);
    connect(new QShortcut(QKeySequence(QStringLiteral("Ctrl+T")), this),
            &QShortcut::activated, this, &MainWindow::onCycleShapeClicked);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_exitButton) {
        if (event->type() == QEvent::Enter) {
            m_exitButton->setIcon(QIcon(QStringLiteral(":/icons/close-white.svg")));
        } else if (event->type() == QEvent::Leave) {
            m_exitButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::onDistroChanged(int index)
{
    cancelAnimation();

    const DistroProfile &profile = DistroRegistry::byIndex(index);
    m_currentProfile = &profile;

    m_taglineLabel->setText(profile.tagline);
    m_formatLabel->setText(profile.formatPattern());

    rebuildKeyFields(profile);
    applyDistroTheme(profile);

    const QStringList initial = profile.generateAllSegments();
    for (int i = 0; i < m_keyEdits.size() && i < initial.size(); ++i) {
        m_keyEdits.at(i)->setText(initial.at(i));
    }

    update();
}

void MainWindow::rebuildKeyFields(const DistroProfile &profile)
{
    m_keyEdits.clear();

    while (QLayoutItem *item = m_keyLayout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->setParent(nullptr);
            widget->deleteLater();
        }
        delete item;
    }

    int totalChars = 0;
    for (const auto &spec : profile.segments) {
        totalChars += std::max(spec.length, 3);
    }

    QFont monoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    monoFont.setBold(true);
    monoFont.setPointSize(totalChars >= 24 ? 11 : 13);

    for (int i = 0; i < profile.segments.size(); ++i) {
        if (i > 0) {
            auto *sep = new QLabel(profile.separator, m_keyContainer);
            sep->setAlignment(Qt::AlignCenter);
            sep->setFixedWidth(12);
            sep->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 16px; font-weight: 700;"));
            m_keyLayout->addWidget(sep);
        }

        const auto &spec = profile.segments.at(i);
        auto *edit = new QLineEdit(m_keyContainer);
        edit->setFont(monoFont);
        edit->setAlignment(Qt::AlignCenter);
        edit->setReadOnly(true);
        edit->setFixedHeight(36);
        edit->setProperty("isFixedPrefix", spec.kind == SegmentKind::Fixed);
        edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        const int stretchWeight = std::max(spec.length + 1, 4);
        m_keyLayout->addWidget(edit, stretchWeight);
        m_keyEdits.append(edit);
    }
}

void MainWindow::applyDistroTheme(const DistroProfile &profile)
{
    const QColor accent = profile.accentColor;
    const QColor accentDark = accent.darker(115);
    const QColor accentHover = accent.lighter(110);
    const QColor btnText = contrastTextColor(accent);
    const QColor softBg(accent.red(), accent.green(), accent.blue(), 26);
    const QColor softBorder(accent.red(), accent.green(), accent.blue(), 110);

    const QString comboStyle = QStringLiteral(
        "QComboBox {"
        "  background: #FFFFFF; color: #1F2429; border: 1.5px solid #C8D0D8;"
        "  border-radius: 9px; padding: 3px 28px 3px 8px; font-size: 13px; font-weight: 600;"
        "}"
        "QComboBox:hover, QComboBox:focus { border-color: %1; }"
        "QComboBox::drop-down {"
        "  subcontrol-origin: padding; subcontrol-position: center right;"
        "  width: 24px; border: none;"
        "}"
        "QComboBox::down-arrow {"
        "  image: url(:/icons/chevron-down.svg);"
        "  width: 12px; height: 12px;"
        "}"
        "QComboBox QAbstractItemView {"
        "  background: #FFFFFF; color: #1F2429; border: 1px solid #C8D0D8;"
        "  selection-background-color: %1; selection-color: %2; outline: none; padding: 4px;"
        "}"
    ).arg(accent.name(), btnText.name());
    m_distroCombo->setStyleSheet(comboStyle);

    const QString secondaryBtn = QStringLiteral(
        "QPushButton {"
        "  background: #F4F6F8; color: #2B3035; border: 1px solid #D5DCE2;"
        "  border-radius: 9px; padding: 4px 12px; font-size: 12px; font-weight: 600;"
        "}"
        "QPushButton:hover { background: #EAEFF4; border-color: #B6C0CA; }"
        "QPushButton:pressed { background: #DFE6EC; }"
    );
    m_copyButton->setStyleSheet(secondaryBtn);
    m_resetButton->setStyleSheet(secondaryBtn);

    const QString toolIconBtn = QStringLiteral(
        "QPushButton {"
        "  background: #F4F6F8; border: 1px solid #D5DCE2; border-radius: 16px;"
        "}"
        "QPushButton:hover { background: #EAEFF4; border-color: %1; }"
        "QPushButton:pressed { background: #DFE6EC; }"
    ).arg(accent.name());
    m_shapeButton->setStyleSheet(toolIconBtn);
    m_muteButton->setStyleSheet(toolIconBtn);

    const QString modernCloseBtn = QStringLiteral(
        "QPushButton {"
        "  background: #F4F6F8; border: 1px solid #D5DCE2; border-radius: 16px;"
        "}"
        "QPushButton:hover { background: #E5484D; border-color: #D9383E; }"
        "QPushButton:pressed { background: #C92A30; border-color: #B82329; }"
    );
    m_exitButton->setStyleSheet(modernCloseBtn);

    const QString primaryBtn = QStringLiteral(
        "QPushButton {"
        "  background: %1; color: %2; border: 1px solid %3;"
        "  border-radius: 9px; padding: 4px 14px; font-size: 12px; font-weight: 700;"
        "}"
        "QPushButton:hover { background: %4; }"
        "QPushButton:pressed { background: %3; }"
    ).arg(accent.name(), btnText.name(), accentDark.name(), accentHover.name());
    m_generateButton->setStyleSheet(primaryBtn);

    const QString regularEditStyle = QStringLiteral(
        "QLineEdit {"
        "  background: #FFFFFF; color: #181C20; border: 1.5px solid #CFD6DE;"
        "  border-radius: 8px; padding: 2px 4px; selection-background-color: %1; selection-color: %2;"
        "}"
        "QLineEdit:focus { border-color: %1; }"
    ).arg(accent.name(), btnText.name());

    const QString prefixEditStyle = QStringLiteral(
        "QLineEdit {"
        "  background: rgba(%1, %2, %3, %4); color: %5; border: 1.5px solid rgba(%6, %7, %8, %9);"
        "  border-radius: 8px; padding: 2px 4px; selection-background-color: %10; selection-color: %11;"
        "}"
    )
        .arg(softBg.red())
        .arg(softBg.green())
        .arg(softBg.blue())
        .arg(softBg.alpha())
        .arg(accentDark.darker(120).name())
        .arg(softBorder.red())
        .arg(softBorder.green())
        .arg(softBorder.blue())
        .arg(softBorder.alpha())
        .arg(accent.name(), btnText.name());

    for (QLineEdit *edit : m_keyEdits) {
        const bool isPrefix = edit->property("isFixedPrefix").toBool();
        edit->setStyleSheet(isPrefix ? prefixEditStyle : regularEditStyle);
    }
}

void MainWindow::onGenerateClicked()
{
    if (!m_currentProfile) {
        return;
    }
    startSequenceAnimation(m_currentProfile->generateAllSegments());
}

void MainWindow::onResetClicked()
{
    if (!m_currentProfile) {
        return;
    }
    startSequenceAnimation(m_currentProfile->resetSegments);
}

void MainWindow::onCopyClicked()
{
    const QString key = currentFormattedKey();
    if (key.isEmpty()) {
        return;
    }
    if (QClipboard *clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(key);
        showTransientStatus(QStringLiteral("✓ Panoya kopyalandı!"));
    }
}

void MainWindow::onCycleShapeClicked()
{
    const int next = (static_cast<int>(m_windowShape) + 1) % kShapeCount;
    setWindowShape(static_cast<WindowShape>(next));
    showTransientStatus(QStringLiteral("◆ Pencere: %1").arg(shapeDisplayName(m_windowShape)));
}

void MainWindow::startSequenceAnimation(const QStringList &targetValues)
{
    cancelAnimation();

    m_pendingValues = targetValues;
    m_animStep = 0;

    for (QLineEdit *edit : m_keyEdits) {
        edit->clear();
    }

    onAnimationTick();
    if (m_animStep < m_keyEdits.size()) {
        m_stepTimer->start();
    }
}

void MainWindow::onAnimationTick()
{
    if (m_animStep >= m_keyEdits.size() || m_animStep >= m_pendingValues.size()) {
        cancelAnimation();
        return;
    }

    m_keyEdits.at(m_animStep)->setText(m_pendingValues.at(m_animStep));
    ++m_animStep;

    if (m_animStep >= m_keyEdits.size()) {
        cancelAnimation();
    }
}

void MainWindow::cancelAnimation()
{
    if (m_stepTimer->isActive()) {
        m_stepTimer->stop();
    }
    m_pendingValues.clear();
    m_animStep = 0;
}

void MainWindow::onVisualizerTick()
{
    const auto target = m_audioPlayer->spectrumBands();
    bool anyActive = false;

    for (size_t i = 0; i < m_visLevels.size(); ++i) {
        const float cur = m_visLevels[i];
        const float tgt = target[i];
        const float rate = (tgt > cur) ? 0.58f : 0.19f;
        float next = cur + (tgt - cur) * rate;
        if (next < 0.004f) {
            next = 0.0f;
        }
        m_visLevels[i] = next;
        if (next > 0.0f) {
            anyActive = true;
        }
    }

    // Yalnızca sol logo/visualizer bölgesini yeniden çiz (düşük CPU kullanımı)
    update(0, 0, 240, height());

    if (!anyActive && !m_audioPlayer->isPlaying()) {
        m_visTimer->stop();
    }
}

void MainWindow::onMuteToggled()
{
    m_audioPlayer->toggleMuted();
    if (!m_audioPlayer->isMuted() && m_audioPlayer->isPlaying() && !m_visTimer->isActive()) {
        m_visTimer->start();
    }
    updateMuteIcon();
    updateMusicStatus();
}

void MainWindow::updateMuteIcon()
{
    m_muteButton->setIcon(QIcon(m_audioPlayer->isMuted()
                                    ? QStringLiteral(":/icons/volume-off.svg")
                                    : QStringLiteral(":/icons/volume-on.svg")));
}

void MainWindow::showTransientStatus(const QString &message)
{
    m_statusLabel->setText(message);
    m_statusTimer->start();
}

void MainWindow::updateMusicStatus()
{
    const QString title = m_audioPlayer->moduleTitle().isEmpty()
                              ? QStringLiteral("hede.xm")
                              : m_audioPlayer->moduleTitle();
    if (m_audioPlayer->isMuted()) {
        m_statusLabel->setText(QStringLiteral("♪ Sessiz (%1)").arg(title));
    } else if (m_audioPlayer->isPlaying()) {
        m_statusLabel->setText(QStringLiteral("♪ %1  ∞").arg(title));
    } else {
        m_statusLabel->setText(QStringLiteral("♪ %1 (ses aygıtı yok)").arg(title));
    }
}

QString MainWindow::currentFormattedKey() const
{
    if (!m_currentProfile) {
        return {};
    }
    QStringList parts;
    parts.reserve(m_keyEdits.size());
    for (const QLineEdit *edit : m_keyEdits) {
        parts.append(edit->text());
    }
    return parts.join(m_currentProfile->separator);
}

QString MainWindow::shapeDisplayName(WindowShape shape) const
{
    switch (shape) {
    case WindowShape::Capsule:
        return QStringLiteral("Klasik Kapsül");
    case WindowShape::RoundedCard:
        return QStringLiteral("Modern Kart");
    case WindowShape::Octagon:
        return QStringLiteral("Pahlı (Demoscene)");
    case WindowShape::Ticket:
        return QStringLiteral("Lisans Bileti");
    }
    return {};
}

QPixmap MainWindow::renderLogoPixmap(const QString &resourcePath, int logicalSize, qreal dpr) const
{
    const int pixelSize = std::max(1, qRound(logicalSize * dpr));

    if (resourcePath.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        QSvgRenderer renderer(resourcePath);
        if (!renderer.isValid()) {
            return {};
        }
        QPixmap pm(pixelSize, pixelSize);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);

        const QSizeF defaultSize = renderer.defaultSize();
        QRectF target(0, 0, pixelSize, pixelSize);
        if (defaultSize.isValid() && defaultSize.width() > 0 && defaultSize.height() > 0) {
            const qreal aspect = defaultSize.width() / defaultSize.height();
            if (aspect > 1.0) {
                const qreal h = pixelSize / aspect;
                target = QRectF(0, (pixelSize - h) * 0.5, pixelSize, h);
            } else if (aspect < 1.0) {
                const qreal w = pixelSize * aspect;
                target = QRectF((pixelSize - w) * 0.5, 0, w, pixelSize);
            }
        }
        renderer.render(&p, target);
        pm.setDevicePixelRatio(dpr);
        return pm;
    }

    QPixmap src(resourcePath);
    if (src.isNull()) {
        return {};
    }
    QPixmap scaled = src.scaled(pixelSize, pixelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    return scaled;
}

QIcon MainWindow::createComboIcon(const QString &resourcePath) const
{
    return QIcon(renderLogoPixmap(resourcePath, 20, devicePixelRatioF()));
}

QPainterPath MainWindow::buildShapePath(const QRectF &rect, WindowShape shape, qreal inset) const
{
    const QRectF r = rect.adjusted(inset, inset, -inset, -inset);
    switch (shape) {
    case WindowShape::Capsule: {
        QPainterPath p;
        const qreal rad = r.height() * 0.5;
        p.addRoundedRect(r, rad, rad);
        return p;
    }
    case WindowShape::RoundedCard: {
        QPainterPath p;
        const qreal rad = std::max(10.0, 26.0 - inset * 0.8);
        p.addRoundedRect(r, rad, rad);
        return p;
    }
    case WindowShape::Octagon: {
        const qreal chamfer = std::max(18.0, 34.0 - inset * 0.4);
        return makeOctagonPath(r, chamfer);
    }
    case WindowShape::Ticket: {
        const qreal cornerR = std::max(8.0, 18.0 - inset * 0.6);
        const qreal notchX = rect.left() + 216.0;
        const qreal notchR = 16.0 + inset * 0.5;
        return makeTicketPath(r, cornerR, notchX, notchR);
    }
    }
    return {};
}

void MainWindow::paintCircularInwardVisualizer(QPainter &p,
                                               const QPointF &center,
                                               qreal outerRadius,
                                               const QColor &accent) const
{
    constexpr int kCount = XmAudioPlayer::kSpectrumBands;

    // Ortalama ses enerjisiyle hafifçe nefes alan iç çember ışıması
    float avgEnergy = 0.0f;
    for (float v : m_visLevels) {
        avgEnergy += v;
    }
    avgEnergy /= static_cast<float>(kCount);

    p.save();
    QPainterPath clipCircle;
    clipCircle.addEllipse(center, outerRadius - 0.5, outerRadius - 0.5);
    p.setClipPath(clipCircle);

    if (avgEnergy > 0.01f) {
        QRadialGradient glow(center, outerRadius);
        glow.setColorAt(0.68, QColor(accent.red(), accent.green(), accent.blue(), 0));
        glow.setColorAt(0.92, QColor(accent.red(), accent.green(), accent.blue(),
                                     static_cast<int>(18 + avgEnergy * 42)));
        glow.setColorAt(1.0, QColor(accent.red(), accent.green(), accent.blue(),
                                    static_cast<int>(35 + avgEnergy * 65)));
        p.fillPath(clipCircle, glow);
    }

    // Dıştan içe doğru uzanan radyal spektrum çubukları (logoya dokunmadan zarif halka bandı)
    const qreal rStart = outerRadius - 1.5;
    const qreal minLen = 2.0;
    const qreal maxExtraLen = 28.0;
    const QColor tipColor = accent.lighter(138);

    for (int i = 0; i < kCount; ++i) {
        // -pi/2'den başlayarak saat yönünde 360° dağıt (baslar üstte, tizler altta simetrik)
        const double angle = -kPi * 0.5 + (2.0 * kPi * i) / kCount;
        const qreal dx = std::cos(angle);
        const qreal dy = std::sin(angle);

        const float level = m_visLevels[static_cast<size_t>(i)];
        const qreal barLen = minLen + static_cast<qreal>(level) * maxExtraLen;

        const QPointF pOuter(center.x() + dx * rStart, center.y() + dy * rStart);
        const QPointF pInner(center.x() + dx * (rStart - barLen), center.y() + dy * (rStart - barLen));

        QLinearGradient barGrad(pOuter, pInner);
        barGrad.setColorAt(0.0, QColor(accent.red(), accent.green(), accent.blue(),
                                       static_cast<int>(145 + level * 100)));
        barGrad.setColorAt(1.0, QColor(tipColor.red(), tipColor.green(), tipColor.blue(),
                                       static_cast<int>(90 + level * 145)));

        QPen barPen(QBrush(barGrad), 2.7, Qt::SolidLine, Qt::RoundCap);
        p.setPen(barPen);
        p.drawLine(pOuter, pInner);
    }

    p.restore();
}

void MainWindow::paintPathInwardVisualizer(QPainter &p,
                                           const QPainterPath &borderPath,
                                           const QPointF &center,
                                           qreal maxBarLength,
                                           const QColor &accent) const
{
    constexpr int kCount = XmAudioPlayer::kSpectrumBands;
    const qreal minLen = 2.4;
    const QColor tipColor = accent.lighter(132);

    p.save();
    p.setClipPath(borderPath);

    for (int i = 0; i < kCount; ++i) {
        const qreal t = static_cast<qreal>(i) / static_cast<qreal>(kCount);
        const QPointF pt = borderPath.pointAtPercent(t);
        const qreal tangentDeg = borderPath.angleAtPercent(t);
        const qreal tangentRad = tangentDeg * kPi / 180.0;

        // Qt'da angleAtPercent saat yönünün tersine (y yukarı) verilir: teğet = (cos, -sin)
        // Normal vektörünü hesaplayıp içe (center yönüne) bakacak şekilde hizala
        qreal nx = std::sin(tangentRad);
        qreal ny = std::cos(tangentRad);
        const QPointF toCenter = center - pt;
        if (nx * toCenter.x() + ny * toCenter.y() < 0.0) {
            nx = -nx;
            ny = -ny;
        }

        const float level = m_visLevels[static_cast<size_t>(i)];
        const qreal barLen = minLen + static_cast<qreal>(level) * maxBarLength;

        const QPointF pOuter(pt.x() + nx * 1.5, pt.y() + ny * 1.5);
        const QPointF pInner(pt.x() + nx * (1.5 + barLen), pt.y() + ny * (1.5 + barLen));

        QLinearGradient barGrad(pOuter, pInner);
        barGrad.setColorAt(0.0, QColor(accent.red(), accent.green(), accent.blue(),
                                       static_cast<int>(135 + level * 110)));
        barGrad.setColorAt(1.0, QColor(tipColor.red(), tipColor.green(), tipColor.blue(),
                                       static_cast<int>(80 + level * 150)));

        QPen barPen(QBrush(barGrad), 2.5, Qt::SolidLine, Qt::RoundCap);
        p.setPen(barPen);
        p.drawLine(pOuter, pInner);
    }

    p.restore();
}

void MainWindow::paintLogoBay(QPainter &p, const QRectF &outerRect, const QColor &accent) const
{
    QPointF logoCenter;

    if (m_windowShape == WindowShape::Capsule) {
        const qreal pillRadius = outerRect.height() * 0.5;
        const QPointF circleCenter(outerRect.left() + pillRadius, outerRect.center().y());
        const qreal outerCircleR = pillRadius - 3.0;
        const qreal innerCircleR = pillRadius - 14.0;

        QLinearGradient ringGrad(circleCenter - QPointF(0, outerCircleR),
                                 circleCenter + QPointF(0, outerCircleR));
        ringGrad.setColorAt(0.0, QColor(QStringLiteral("#EEF2F5")));
        ringGrad.setColorAt(0.5, QColor(QStringLiteral("#B0B8C0")));
        ringGrad.setColorAt(1.0, QColor(QStringLiteral("#8D96A0")));
        p.setBrush(ringGrad);
        p.setPen(QPen(QColor(QStringLiteral("#7E8791")), 1.0));
        p.drawEllipse(circleCenter, outerCircleR, outerCircleR);

        QRadialGradient badgeGrad(circleCenter - QPointF(0, 18), innerCircleR * 1.15);
        badgeGrad.setColorAt(0.0, QColor(QStringLiteral("#FFFFFF")));
        badgeGrad.setColorAt(0.85, QColor(QStringLiteral("#F8FAFC")));
        badgeGrad.setColorAt(1.0, QColor(QStringLiteral("#E9EEF3")));
        p.setBrush(badgeGrad);
        p.setPen(Qt::NoPen);
        p.drawEllipse(circleCenter, innerCircleR, innerCircleR);

        // Renkli dış çemberden içe doğru uzanan dairesel audio visualizer
        paintCircularInwardVisualizer(p, circleCenter, innerCircleR, accent);

        // İnce keskin dış çember konturu
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), 195), 2.2));
        p.drawEllipse(circleCenter, innerCircleR, innerCircleR);

        logoCenter = circleCenter;
    } else if (m_windowShape == WindowShape::RoundedCard) {
        const QRectF bayRect(outerRect.left() + 20, outerRect.top() + 20, 184, outerRect.height() - 40);
        QPainterPath bayPath;
        bayPath.addRoundedRect(bayRect, 16, 16);

        QLinearGradient bayGrad(bayRect.topLeft(), bayRect.bottomLeft());
        bayGrad.setColorAt(0.0, QColor(accent.red(), accent.green(), accent.blue(), 18));
        bayGrad.setColorAt(1.0, QColor(accent.red(), accent.green(), accent.blue(), 34));
        p.fillPath(bayPath, bayGrad);

        paintPathInwardVisualizer(p, bayPath, bayRect.center(), 23.0, accent);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), 150), 1.8));
        p.drawPath(bayPath);

        logoCenter = bayRect.center();
    } else if (m_windowShape == WindowShape::Octagon) {
        const QRectF bayRect(outerRect.left() + 22, outerRect.top() + 20, 182, outerRect.height() - 40);
        const QPainterPath octBay = makeOctagonPath(bayRect, 24);

        QLinearGradient bayGrad(bayRect.topLeft(), bayRect.bottomRight());
        bayGrad.setColorAt(0.0, QColor(QStringLiteral("#FFFFFF")));
        bayGrad.setColorAt(1.0, QColor(accent.red(), accent.green(), accent.blue(), 26));
        p.fillPath(octBay, bayGrad);

        paintPathInwardVisualizer(p, octBay, bayRect.center(), 23.0, accent);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), 185), 2.0));
        p.drawPath(octBay);

        logoCenter = bayRect.center();
    } else {
        // Ticket: sol bilet koçanı + kesik çizgili koparma hattı
        const qreal notchX = outerRect.left() + 216.0;
        const QRectF stubRect(outerRect.left() + 22, outerRect.top() + 24, 178, outerRect.height() - 48);
        QPainterPath stubPath;
        stubPath.addRoundedRect(stubRect, 14, 14);
        p.fillPath(stubPath, QColor(accent.red(), accent.green(), accent.blue(), 16));

        paintPathInwardVisualizer(p, stubPath, stubRect.center(), 21.0, accent);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), 130), 1.6));
        p.drawPath(stubPath);

        QPen dashPen(QColor(QStringLiteral("#ADB5BD")), 1.5, Qt::DashLine);
        dashPen.setDashPattern({5.0, 5.0});
        p.setPen(dashPen);
        p.drawLine(QPointF(notchX, outerRect.top() + 28),
                   QPointF(notchX, outerRect.bottom() - 28));

        logoCenter = stubRect.center();
    }

    // Seçili dağıtım logosu
    if (m_currentProfile) {
        constexpr int kLogoSize = 98;
        const QPixmap logo = renderLogoPixmap(m_currentProfile->logoPath, kLogoSize, devicePixelRatioF());
        if (!logo.isNull()) {
            const QSize logicalSz = logo.size() / logo.devicePixelRatio();
            const QPointF topLeft(logoCenter.x() - logicalSz.width() * 0.5,
                                  logoCenter.y() - logicalSz.height() * 0.5 - 10.0);
            p.drawPixmap(topLeft, logo);
        }
    }

    // Orijinal arkaplan.png'deki klasik "by maidis" imzası
    QFont sigFont = font();
    sigFont.setPointSize(9);
    sigFont.setBold(true);
    p.setFont(sigFont);
    p.setPen(QColor(QStringLiteral("#009CD8")));
    const QRectF sigRect(logoCenter.x() - 60, logoCenter.y() + 48, 120, 20);
    p.drawText(sigRect, Qt::AlignCenter, QStringLiteral("by maidis"));
}

void MainWindow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF outerRect(kShadowMargin,
                           kShadowMargin,
                           width() - 2 * kShadowMargin,
                           height() - 2 * kShadowMargin);

    // Katmanlı yumuşak dış gölge
    for (int i = 6; i >= 1; --i) {
        const QRectF shadowRect = outerRect.adjusted(-i * 1.0, -i * 0.5 + 2.5, i * 1.0, i * 1.3 + 2.5);
        const QPainterPath shadowPath = buildShapePath(shadowRect, m_windowShape, 0.0);
        p.fillPath(shadowPath, QColor(0, 0, 0, 7 + (6 - i) * 3));
    }

    // Dış fırçalanmış metalik gümüş çerçeve
    const QPainterPath outerPath = buildShapePath(outerRect, m_windowShape, 0.0);
    QLinearGradient bezelGrad(outerRect.topLeft(), outerRect.bottomLeft());
    bezelGrad.setColorAt(0.0, QColor(QStringLiteral("#E9EDF2")));
    bezelGrad.setColorAt(0.32, QColor(QStringLiteral("#C5CCD4")));
    bezelGrad.setColorAt(0.68, QColor(QStringLiteral("#9CA4AE")));
    bezelGrad.setColorAt(1.0, QColor(QStringLiteral("#CFD6DE")));
    p.fillPath(outerPath, bezelGrad);

    p.setPen(QPen(QColor(QStringLiteral("#7F8892")), 1.2));
    p.drawPath(outerPath);

    // İç inci beyazı ana yüzey
    const QPainterPath innerPath = buildShapePath(outerRect, m_windowShape, 10.0);
    QLinearGradient surfaceGrad(outerRect.topLeft(), outerRect.bottomLeft());
    surfaceGrad.setColorAt(0.0, QColor(QStringLiteral("#FFFFFF")));
    surfaceGrad.setColorAt(0.85, QColor(QStringLiteral("#F7F9FB")));
    surfaceGrad.setColorAt(1.0, QColor(QStringLiteral("#EAEEF2")));
    p.fillPath(innerPath, surfaceGrad);

    p.setPen(QPen(QColor(QStringLiteral("#BCC4CC")), 1.0));
    p.drawPath(innerPath);

    const QColor accent = m_currentProfile ? m_currentProfile->accentColor : QColor(QStringLiteral("#E0A800"));
    paintLogoBay(p, outerRect, accent);
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (QGuiApplication::platformName().contains(QStringLiteral("wayland"), Qt::CaseInsensitive)
            && windowHandle() && windowHandle()->startSystemMove()) {
            event->accept();
            return;
        }
        m_dragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QMainWindow::mousePressEvent(event);
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
        return;
    }
    QMainWindow::mouseMoveEvent(event);
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        event->accept();
        return;
    }
    QMainWindow::mouseReleaseEvent(event);
}
