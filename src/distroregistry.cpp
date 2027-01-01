#include "distroregistry.hpp"

#include <QRandomGenerator>

namespace {

QString charsetFor(SegmentKind kind)
{
    switch (kind) {
    case SegmentKind::UpperLetters:
        return QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
    case SegmentKind::Digits:
        return QStringLiteral("0123456789");
    case SegmentKind::AlphaNum:
        return QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
    case SegmentKind::SafeAlphaNum:
        return QStringLiteral("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
    case SegmentKind::HexUpper:
        return QStringLiteral("0123456789ABCDEF");
    case SegmentKind::NixBase32:
        return QStringLiteral("0123456789abcdfghijklmnpqrsvwxyz");
    case SegmentKind::Fixed:
        return {};
    }
    return {};
}

QChar placeholderFor(SegmentKind kind)
{
    switch (kind) {
    case SegmentKind::UpperLetters:
        return u'A';
    case SegmentKind::Digits:
        return u'0';
    case SegmentKind::AlphaNum:
    case SegmentKind::SafeAlphaNum:
        return u'X';
    case SegmentKind::HexUpper:
        return u'H';
    case SegmentKind::NixBase32:
        return u'n';
    case SegmentKind::Fixed:
        return u'?';
    }
    return u'X';
}

KeySegmentSpec fixedSeg(const QString &text)
{
    return KeySegmentSpec{SegmentKind::Fixed, static_cast<int>(text.size()), text};
}

KeySegmentSpec seg(SegmentKind kind, int len)
{
    return KeySegmentSpec{kind, len, {}};
}

} // namespace

QString DistroProfile::formatPattern() const
{
    QStringList parts;
    parts.reserve(segments.size());
    for (const auto &spec : segments) {
        if (spec.kind == SegmentKind::Fixed) {
            parts.append(spec.fixedValue);
        } else {
            parts.append(QString(spec.length, placeholderFor(spec.kind)));
        }
    }
    return parts.join(separator);
}

QString DistroProfile::generateSegment(int index) const
{
    if (index < 0 || index >= segments.size()) {
        return {};
    }

    const auto &spec = segments.at(index);
    if (spec.kind == SegmentKind::Fixed) {
        return spec.fixedValue;
    }

    const QString alphabet = charsetFor(spec.kind);
    const auto alphabetSize = static_cast<quint32>(alphabet.size());
    auto *rng = QRandomGenerator::global();

    QString out;
    out.reserve(spec.length);
    for (int i = 0; i < spec.length; ++i) {
        out.append(alphabet.at(static_cast<qsizetype>(rng->bounded(alphabetSize))));
    }
    return out;
}

QStringList DistroProfile::generateAllSegments() const
{
    QStringList result;
    result.reserve(segments.size());
    for (int i = 0; i < segments.size(); ++i) {
        result.append(generateSegment(i));
    }
    return result;
}

const QList<DistroProfile> &DistroRegistry::all()
{
    static const QList<DistroProfile> kProfiles = {
        {
            QStringLiteral("pardus"),
            QStringLiteral("Pardus"),
            QStringLiteral("Özgürlük için... (Klasik 5×5 Biçim)"),
            QStringLiteral(":/logos/pardus.png"),
            QColor(QStringLiteral("#E0A800")),
            QStringLiteral("-"),
            {
                seg(SegmentKind::UpperLetters, 5),
                seg(SegmentKind::Digits, 5),
                seg(SegmentKind::UpperLetters, 5),
                seg(SegmentKind::Digits, 5),
                seg(SegmentKind::UpperLetters, 5),
            },
            {QStringLiteral("PARDUS"), QStringLiteral("2011"), QStringLiteral("PARDUS"),
             QStringLiteral("2011"), QStringLiteral("OLEY")}
        },
        {
            QStringLiteral("pisilinux"),
            QStringLiteral("PiSi Linux"),
            QStringLiteral("Özgürlük Şimdi Başladı (PiSi Paket Mirası)"),
            QStringLiteral(":/logos/pisilinux.png"),
            QColor(QStringLiteral("#D80058")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("PISI")),
                seg(SegmentKind::UpperLetters, 4),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::AlphaNum, 4),
                seg(SegmentKind::Digits, 4),
            },
            {QStringLiteral("PISI"), QStringLiteral("KEDI"), QStringLiteral("2013"),
             QStringLiteral("YALI"), QStringLiteral("OLEY")}
        },
        {
            QStringLiteral("ubuntu"),
            QStringLiteral("Ubuntu"),
            QStringLiteral("Linux for Human Beings (UBU + 4×4)"),
            QStringLiteral(":/logos/ubuntu.svg"),
            QColor(QStringLiteral("#E95420")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("UBU")),
                seg(SegmentKind::SafeAlphaNum, 4),
                seg(SegmentKind::SafeAlphaNum, 4),
                seg(SegmentKind::SafeAlphaNum, 4),
                seg(SegmentKind::SafeAlphaNum, 4),
            },
            {QStringLiteral("UBU"), QStringLiteral("FREE"), QStringLiteral("OPEN"),
             QStringLiteral("SNAP"), QStringLiteral("2404")}
        },
        {
            QStringLiteral("debian"),
            QStringLiteral("Debian"),
            QStringLiteral("The Universal Operating System (Hex UUID)"),
            QStringLiteral(":/logos/debian.svg"),
            QColor(QStringLiteral("#A81D33")),
            QStringLiteral("-"),
            {
                seg(SegmentKind::HexUpper, 8),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::HexUpper, 4),
            },
            {QStringLiteral("DEADBEEF"), QStringLiteral("CAFE"), QStringLiteral("B007"),
             QStringLiteral("F00D")}
        },
        {
            QStringLiteral("fedora"),
            QStringLiteral("Fedora"),
            QStringLiteral("Freedom, Friends, Features, First"),
            QStringLiteral(":/logos/fedora.svg"),
            QColor(QStringLiteral("#51A2DA")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("FED")),
                seg(SegmentKind::UpperLetters, 6),
                seg(SegmentKind::Digits, 6),
                seg(SegmentKind::UpperLetters, 6),
            },
            {QStringLiteral("FED"), QStringLiteral("BLUEHT"), QStringLiteral("000042"),
             QStringLiteral("SELINX")}
        },
        {
            QStringLiteral("archlinux"),
            QStringLiteral("Arch Linux"),
            QStringLiteral("I use Arch, btw. (Rolling 3×5)"),
            QStringLiteral(":/logos/archlinux.svg"),
            QColor(QStringLiteral("#1793D1")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("ARCH")),
                seg(SegmentKind::AlphaNum, 5),
                seg(SegmentKind::AlphaNum, 5),
                seg(SegmentKind::AlphaNum, 5),
            },
            {QStringLiteral("ARCH"), QStringLiteral("IUSEA"), QStringLiteral("RCHBT"),
             QStringLiteral("WROLL")}
        },
        {
            QStringLiteral("linuxmint"),
            QStringLiteral("Linux Mint"),
            QStringLiteral("From freedom came elegance"),
            QStringLiteral(":/logos/linuxmint.svg"),
            QColor(QStringLiteral("#69B53F")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("MINT")),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::UpperLetters, 4),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::UpperLetters, 4),
            },
            {QStringLiteral("MINT"), QStringLiteral("2026"), QStringLiteral("CINA"),
             QStringLiteral("0000"), QStringLiteral("FREE")}
        },
        {
            QStringLiteral("opensuse"),
            QStringLiteral("openSUSE"),
            QStringLiteral("The makers' choice for sysadmins & devs"),
            QStringLiteral(":/logos/opensuse.svg"),
            QColor(QStringLiteral("#73BA25")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("SUSE")),
                seg(SegmentKind::SafeAlphaNum, 5),
                seg(SegmentKind::SafeAlphaNum, 5),
                seg(SegmentKind::SafeAlphaNum, 5),
            },
            {QStringLiteral("SUSE"), QStringLiteral("GECKO"), QStringLiteral("ZYPPR"),
             QStringLiteral("YAST2")}
        },
        {
            QStringLiteral("manjaro"),
            QStringLiteral("Manjaro"),
            QStringLiteral("Enjoy the simplicity"),
            QStringLiteral(":/logos/manjaro.svg"),
            QColor(QStringLiteral("#35BF5C")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("MNJ")),
                seg(SegmentKind::Digits, 5),
                seg(SegmentKind::AlphaNum, 5),
                seg(SegmentKind::Digits, 5),
            },
            {QStringLiteral("MNJ"), QStringLiteral("00000"), QStringLiteral("GREEN"),
             QStringLiteral("99999")}
        },
        {
            QStringLiteral("gentoo"),
            QStringLiteral("Gentoo"),
            QStringLiteral("Compile everything from source (Hex 3×6)"),
            QStringLiteral(":/logos/gentoo.svg"),
            QColor(QStringLiteral("#54487A")),
            QStringLiteral(":"),
            {
                fixedSeg(QStringLiteral("GNT")),
                seg(SegmentKind::HexUpper, 6),
                seg(SegmentKind::HexUpper, 6),
                seg(SegmentKind::HexUpper, 6),
            },
            {QStringLiteral("GNT"), QStringLiteral("EMERGE"), QStringLiteral("CFLAG5"),
             QStringLiteral("02PIPE")}
        },
        {
            QStringLiteral("kalilinux"),
            QStringLiteral("Kali Linux"),
            QStringLiteral("The quieter you become, the more you hear"),
            QStringLiteral(":/logos/kalilinux.svg"),
            QColor(QStringLiteral("#367BF0")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("KALI")),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::Digits, 4),
            },
            {QStringLiteral("KALI"), QStringLiteral("ROOT"), QStringLiteral("1337"),
             QStringLiteral("HACK"), QStringLiteral("0000")}
        },
        {
            QStringLiteral("nixos"),
            QStringLiteral("NixOS"),
            QStringLiteral("Declarative & reproducible (Nix Base32)"),
            QStringLiteral(":/logos/nixos.svg"),
            QColor(QStringLiteral("#5277C3")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("nix")),
                seg(SegmentKind::NixBase32, 8),
                seg(SegmentKind::NixBase32, 8),
                seg(SegmentKind::NixBase32, 8),
            },
            {QStringLiteral("nix"), QStringLiteral("flake000"), QStringLiteral("purefunc"),
             QStringLiteral("r3pr0duc")}
        },
        {
            QStringLiteral("popos"),
            QStringLiteral("Pop!_OS"),
            QStringLiteral("COSMIC desktop by System76"),
            QStringLiteral(":/logos/popos.svg"),
            QColor(QStringLiteral("#48B9C7")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("POP")),
                seg(SegmentKind::UpperLetters, 5),
                seg(SegmentKind::Digits, 5),
                seg(SegmentKind::AlphaNum, 5),
            },
            {QStringLiteral("POP"), QStringLiteral("COSMC"), QStringLiteral("76000"),
             QStringLiteral("SYS76")}
        },
        {
            QStringLiteral("alpinelinux"),
            QStringLiteral("Alpine Linux"),
            QStringLiteral("Small. Simple. Secure. (Minimal 4×3)"),
            QStringLiteral(":/logos/alpinelinux.svg"),
            QColor(QStringLiteral("#0D597F")),
            QStringLiteral(":"),
            {
                fixedSeg(QStringLiteral("ALP")),
                seg(SegmentKind::Digits, 3),
                seg(SegmentKind::UpperLetters, 3),
                seg(SegmentKind::Digits, 3),
                seg(SegmentKind::UpperLetters, 3),
            },
            {QStringLiteral("ALP"), QStringLiteral("005"), QStringLiteral("MIB"),
             QStringLiteral("000"), QStringLiteral("MSL")}
        },
        {
            QStringLiteral("endeavouros"),
            QStringLiteral("EndeavourOS"),
            QStringLiteral("A terminal-centric distro with a vibrant community"),
            QStringLiteral(":/logos/endeavouros.svg"),
            QColor(QStringLiteral("#7F7FFF")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("EOS")),
                seg(SegmentKind::AlphaNum, 6),
                seg(SegmentKind::AlphaNum, 6),
                seg(SegmentKind::AlphaNum, 6),
            },
            {QStringLiteral("EOS"), QStringLiteral("PURPLE"), QStringLiteral("SPACE0"),
             QStringLiteral("ARCH00")}
        },
        {
            QStringLiteral("slackware"),
            QStringLiteral("Slackware"),
            QStringLiteral("Old-school 1993 numeric serial"),
            QStringLiteral(":/logos/slackware.svg"),
            QColor(QStringLiteral("#2566A6")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("SLK")),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::Digits, 4),
            },
            {QStringLiteral("SLK"), QStringLiteral("1993"), QStringLiteral("1500"),
             QStringLiteral("0000"), QStringLiteral("1993")}
        },
        {
            QStringLiteral("rockylinux"),
            QStringLiteral("Rocky Linux"),
            QStringLiteral("Enterprise Linux, community-driven"),
            QStringLiteral(":/logos/rockylinux.svg"),
            QColor(QStringLiteral("#10B981")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("RKY")),
                seg(SegmentKind::SafeAlphaNum, 5),
                seg(SegmentKind::Digits, 4),
                seg(SegmentKind::SafeAlphaNum, 5),
            },
            {QStringLiteral("RKY"), QStringLiteral("SOLID"), QStringLiteral("0009"),
             QStringLiteral("ENTPR")}
        },
        {
            QStringLiteral("redhat"),
            QStringLiteral("Red Hat Enterprise Linux"),
            QStringLiteral("Enterprise subscription parody key"),
            QStringLiteral(":/logos/redhat.svg"),
            QColor(QStringLiteral("#EE0000")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("RHEL")),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::HexUpper, 4),
                seg(SegmentKind::HexUpper, 4),
            },
            {QStringLiteral("RHEL"), QStringLiteral("5UB5"), QStringLiteral("FREE"),
             QStringLiteral("DEVS"), QStringLiteral("0009")}
        },
        {
            QStringLiteral("linux"),
            QStringLiteral("Generic Linux (Tux)"),
            QStringLiteral("Any kernel, any distro — GPLv2 forever"),
            QStringLiteral(":/logos/linux.svg"),
            QColor(QStringLiteral("#333333")),
            QStringLiteral("-"),
            {
                fixedSeg(QStringLiteral("TUX")),
                seg(SegmentKind::AlphaNum, 4),
                seg(SegmentKind::AlphaNum, 4),
                seg(SegmentKind::AlphaNum, 4),
                fixedSeg(QStringLiteral("GPL")),
            },
            {QStringLiteral("TUX"), QStringLiteral("1991"), QStringLiteral("FOSS"),
             QStringLiteral("KERN"), QStringLiteral("GPL")}
        }
    };
    return kProfiles;
}

const DistroProfile &DistroRegistry::byIndex(int index)
{
    const auto &list = all();
    if (index < 0 || index >= list.size()) {
        return list.first();
    }
    return list.at(index);
}
