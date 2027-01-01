#ifndef DISTROREGISTRY_HPP
#define DISTROREGISTRY_HPP

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>

enum class SegmentKind {
    Fixed,        // Constant prefix/tag (e.g., "UBU", "ARCH")
    UpperLetters, // A-Z (all 26 letters, fixing the original 'Z' off-by-one bug)
    Digits,       // 0-9 (all 10 digits, fixing the original '0' off-by-one bug)
    AlphaNum,     // A-Z and 0-9
    SafeAlphaNum, // A-Z and 2-9 excluding ambiguous 0/1/I/O
    HexUpper,     // 0-9 and A-F
    NixBase32     // Lowercase nix-store style base32 (0-9, a-z minus e,o,t,u)
};

struct KeySegmentSpec {
    SegmentKind kind = SegmentKind::AlphaNum;
    int length = 5;
    QString fixedValue;
};

struct DistroProfile {
    QString id;
    QString name;
    QString tagline;
    QString logoPath;
    QColor accentColor;
    QString separator = QStringLiteral("-");
    QList<KeySegmentSpec> segments;
    QStringList resetSegments;

    QString formatPattern() const;
    QString generateSegment(int index) const;
    QStringList generateAllSegments() const;
};

class DistroRegistry
{
public:
    static const QList<DistroProfile> &all();
    static const DistroProfile &byIndex(int index);
};

#endif // DISTROREGISTRY_HPP
