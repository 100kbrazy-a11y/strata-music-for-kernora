#include "Theme.h"
#include "Prefs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPalette>
#include <QSettings>
#include <QStandardPaths>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <cmath>
#include <array>

static Theme *s_theme = nullptr;

// ---------------------------------------------------------------- colour maths (sRGB <-> CIE Lab/LCh, D65)
// Material's "tone" is CIE L*, so a tone t is the colour with L* = t, the seed's hue, and as much of the chroma
// as fits in sRGB.

namespace {
struct Lab { double L, a, b; };

double lin(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
double delin(double c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055; }
double f(double t) { return t > 216.0 / 24389 ? std::cbrt(t) : (24389.0 / 27 * t + 16) / 116; }
double finv(double t) { return t * t * t > 216.0 / 24389 ? t * t * t : (116 * t - 16) / (24389.0 / 27); }
const double Xn = 0.95047, Yn = 1.0, Zn = 1.08883;

Lab toLab(const QColor &c)
{
    const double r = lin(c.redF()), g = lin(c.greenF()), b = lin(c.blueF());
    const double X = 0.4124 * r + 0.3576 * g + 0.1805 * b;
    const double Y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    const double Z = 0.0193 * r + 0.1192 * g + 0.9505 * b;
    const double fx = f(X / Xn), fy = f(Y / Yn), fz = f(Z / Zn);
    return {116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)};
}

bool fromLab(const Lab &l, QColor *out)
{
    const double fy = (l.L + 16) / 116, fx = fy + l.a / 500, fz = fy - l.b / 200;
    const double X = Xn * finv(fx), Y = Yn * finv(fy), Z = Zn * finv(fz);
    double r = 3.2406 * X - 1.5372 * Y - 0.4986 * Z;
    double g = -0.9689 * X + 1.8758 * Y + 0.0415 * Z;
    double b = 0.0557 * X - 0.2040 * Y + 1.0570 * Z;
    const bool inGamut = r >= -0.0005 && r <= 1.0005 && g >= -0.0005 && g <= 1.0005 && b >= -0.0005 && b <= 1.0005;
    r = std::clamp(delin(std::clamp(r, 0.0, 1.0)), 0.0, 1.0);
    g = std::clamp(delin(std::clamp(g, 0.0, 1.0)), 0.0, 1.0);
    b = std::clamp(delin(std::clamp(b, 0.0, 1.0)), 0.0, 1.0);
    *out = QColor::fromRgbF(float(r), float(g), float(b));
    return inGamut;
}

void hueChroma(const QColor &c, double *hue, double *chroma)
{
    const Lab l = toLab(c);
    *chroma = std::hypot(l.a, l.b);
    double h = std::atan2(l.b, l.a) * 180 / M_PI;
    if (h < 0) h += 360;
    *hue = h;
}

/// the colour with lightness `t`, hue `hue` and the most chroma up to `chroma` that sRGB can show
QColor toneOf(double hue, double chroma, double t)
{
    if (t >= 99.9) return Qt::white;
    if (t <= 0.1) return Qt::black;
    const double hr = hue * M_PI / 180;
    QColor out;
    if (fromLab({t, chroma * std::cos(hr), chroma * std::sin(hr)}, &out)) return out;
    double lo = 0, hi = chroma;
    for (int i = 0; i < 18; ++i) {
        const double mid = (lo + hi) / 2;
        if (fromLab({t, mid * std::cos(hr), mid * std::sin(hr)}, &out)) lo = mid; else hi = mid;
    }
    fromLab({t, lo * std::cos(hr), lo * std::sin(hr)}, &out);
    return out;
}
}

// ---------------------------------------------------------------- the scheme

QVariantMap Theme::schemeFor(const QColor &seedIn, bool dark) const
{
    QColor seed = seedIn.isValid() ? seedIn : QColor("#7f5af0");
    double h, c;
    hueChroma(seed, &h, &c);
    // Material 3 "expressive": a lively primary, a calm secondary, a tertiary turned a little round the colour wheel
    const double pc = std::clamp(std::max(c, 44.0), 0.0, 96.0);
    const bool grey = c < 8;   // a grey cover: keep it grey-ish
    const double P = grey ? 10 : pc, S = grey ? 6 : 18, T = grey ? 12 : 34, N = grey ? 2 : 6, NV = grey ? 4 : 10;
    const double th = std::fmod(h + 60, 360);
    auto p = [&](double t) { return toneOf(h, P, t); };
    auto s = [&](double t) { return toneOf(h, S, t); };
    auto ter = [&](double t) { return toneOf(th, T, t); };
    auto n = [&](double t) { return toneOf(h, N, t); };
    auto nv = [&](double t) { return toneOf(h, NV, t); };
    auto e = [&](double t) { return toneOf(30, 80, t); };
    QVariantMap m;
    if (dark) {
        m = {{"primary", p(80)}, {"onPrimary", p(20)}, {"primaryContainer", p(30)}, {"onPrimaryContainer", p(90)},
             {"secondary", s(80)}, {"onSecondary", s(20)}, {"secondaryContainer", s(30)}, {"onSecondaryContainer", s(90)},
             {"tertiary", ter(80)}, {"onTertiary", ter(20)}, {"tertiaryContainer", ter(30)}, {"onTertiaryContainer", ter(90)},
             {"error", e(80)}, {"onError", e(20)}, {"errorContainer", e(30)}, {"onErrorContainer", e(90)},
             {"surface", n(6)}, {"surfaceDim", n(6)}, {"surfaceBright", n(24)},
             {"surfaceContainerLowest", n(4)}, {"surfaceContainerLow", n(10)}, {"surfaceContainer", n(12)},
             {"surfaceContainerHigh", n(17)}, {"surfaceContainerHighest", n(22)},
             {"onSurface", n(90)}, {"onSurfaceVariant", nv(80)}, {"outline", nv(60)}, {"outlineVariant", nv(30)},
             {"inverseSurface", n(90)}, {"inverseOnSurface", n(20)}, {"inversePrimary", p(40)},
             {"primaryFixed", p(90)}, {"primaryFixedDim", p(80)}, {"tertiaryFixed", ter(90)}, {"secondaryFixed", s(90)}};
    } else {
        m = {{"primary", p(40)}, {"onPrimary", p(100)}, {"primaryContainer", p(90)}, {"onPrimaryContainer", p(10)},
             {"secondary", s(40)}, {"onSecondary", s(100)}, {"secondaryContainer", s(90)}, {"onSecondaryContainer", s(10)},
             {"tertiary", ter(40)}, {"onTertiary", ter(100)}, {"tertiaryContainer", ter(90)}, {"onTertiaryContainer", ter(10)},
             {"error", e(40)}, {"onError", e(100)}, {"errorContainer", e(90)}, {"onErrorContainer", e(10)},
             {"surface", n(98)}, {"surfaceDim", n(87)}, {"surfaceBright", n(98)},
             {"surfaceContainerLowest", n(100)}, {"surfaceContainerLow", n(96)}, {"surfaceContainer", n(94)},
             {"surfaceContainerHigh", n(92)}, {"surfaceContainerHighest", n(90)},
             {"onSurface", n(10)}, {"onSurfaceVariant", nv(30)}, {"outline", nv(50)}, {"outlineVariant", nv(80)},
             {"inverseSurface", n(20)}, {"inverseOnSurface", n(95)}, {"inversePrimary", p(80)},
             {"primaryFixed", p(90)}, {"primaryFixedDim", p(80)}, {"tertiaryFixed", ter(90)}, {"secondaryFixed", s(90)}};
    }
    m["scrim"] = QColor(0, 0, 0);
    m["shadow"] = QColor(0, 0, 0);
    m["seed"] = seed;
    m["dark"] = dark;
    return m;
}

QColor Theme::tone(const QColor &seed, double t, double chroma) const
{
    double h, c;
    hueChroma(seed, &h, &c);
    return toneOf(h, chroma < 0 ? c : chroma, t);
}

QVariantMap Theme::schemeFromImage(const QString &path, bool dark) const
{
    static QHash<QString, QColor> cache;
    QColor c = cache.value(path);
    if (!c.isValid() && !path.isEmpty()) { c = seedFromImage(path); if (c.isValid()) cache.insert(path, c); }
    return schemeFor(c.isValid() ? c : m_seed, dark);
}

QVariantList Theme::swatches() const
{
    // twenty colours round the wheel, like Kernora's colour picker
    QVariantList out;
    for (int i = 0; i < 18; ++i) out << toneOf(i * 20.0 + 10, 60, 55);
    out << toneOf(250, 6, 55) << toneOf(40, 4, 50);
    return out;
}

QColor Theme::seedFromImage(const QString &path)
{
    QImage img(path);
    if (img.isNull()) return {};
    img = img.scaled(56, 56, Qt::IgnoreAspectRatio, Qt::FastTransformation).convertToFormat(QImage::Format_RGB32);
    std::array<double, 36> weight{};
    std::array<std::array<double, 3>, 36> sum{};
    double greyWeight = 0;
    std::array<double, 3> greySum{};
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QColor c(row[x]);
            const Lab l = toLab(c);
            const double ch = std::hypot(l.a, l.b);
            if (l.L < 12 || l.L > 96) continue;
            if (ch < 14) { greyWeight += 1; greySum[0] += c.redF(); greySum[1] += c.greenF(); greySum[2] += c.blueF(); continue; }
            double h = std::atan2(l.b, l.a) * 180 / M_PI;
            if (h < 0) h += 360;
            const int bin = int(h / 10) % 36;
            const double w = ch * ch / 1000.0 * (1.0 - std::abs(l.L - 55) / 90.0);
            weight[bin] += w;
            sum[bin][0] += c.redF() * w; sum[bin][1] += c.greenF() * w; sum[bin][2] += c.blueF() * w;
        }
    }
    // the strongest hue, counting its neighbours a little
    int best = -1; double bestW = 0;
    for (int i = 0; i < 36; ++i) {
        const double w = weight[i] + 0.5 * (weight[(i + 35) % 36] + weight[(i + 1) % 36]);
        if (w > bestW) { bestW = w; best = i; }
    }
    if (best < 0 || weight[best] <= 0 || bestW < 4) {
        if (greyWeight <= 0) return {};
        return QColor::fromRgbF(float(greySum[0] / greyWeight), float(greySum[1] / greyWeight), float(greySum[2] / greyWeight));
    }
    return QColor::fromRgbF(float(sum[best][0] / weight[best]), float(sum[best][1] / weight[best]), float(sum[best][2] / weight[best]));
}

// ---------------------------------------------------------------- where the seed comes from

Theme::Theme(QObject *parent) : QObject(parent)
{
    s_theme = this;
    m_kernora = QFile::exists(QStringLiteral("/usr/share/kernora")) || QFile::exists(QStringLiteral("/etc/kernora-release"))
        || QSettings(QStringLiteral("/etc/os-release"), QSettings::IniFormat).value(QStringLiteral("ID")).toString() == QLatin1String("kernora");
    // the system colours change (Kernora's colour, dark theme, a new wallpaper): follow at once
    const QString cfg = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &f : {cfg + QStringLiteral("/kdeglobals"), cfg + QStringLiteral("/kernorarc")})
        if (QFile::exists(f)) m_watch.addPath(f);
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(250);
    connect(&m_debounce, &QTimer::timeout, this, &Theme::refresh);
    connect(&m_watch, &QFileSystemWatcher::fileChanged, this, [this](const QString &p) {
        if (!m_watch.files().contains(p) && QFile::exists(p)) m_watch.addPath(p);   // the file was replaced
        m_debounce.start();
    });
    connect(qApp, &QGuiApplication::paletteChanged, this, [this] { m_debounce.start(); });
    connect(Prefs::instance(), &Prefs::changedKey, this, [this](const QString &k) {
        if (k == QLatin1String("colorSource") || k == QLatin1String("customColor") || k == QLatin1String("themeMode")) refresh();
    });
    m_cover = schemeFor(m_coverSeed, true);
    refresh();
}

Theme *Theme::instance() { return s_theme; }

static QColor parseKdeColor(const QVariant &v)
{
    const QStringList parts = v.toStringList().size() >= 3 ? v.toStringList() : v.toString().split(',');
    if (parts.size() < 3) return {};
    return QColor(parts[0].trimmed().toInt(), parts[1].trimmed().toInt(), parts[2].trimmed().toInt());
}

QColor Theme::systemSeed(bool *darkOut) const
{
    const QString cfg = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QSettings kde(cfg + QStringLiteral("/kdeglobals"), QSettings::IniFormat);
    QColor accent = parseKdeColor(kde.value(QStringLiteral("General/AccentColor")));
    if (!accent.isValid()) accent = parseKdeColor(kde.value(QStringLiteral("Colors:Selection/BackgroundNormal")));
    const QColor window = parseKdeColor(kde.value(QStringLiteral("Colors:Window/BackgroundNormal")));
    const QString scheme = kde.value(QStringLiteral("General/ColorScheme")).toString();
    const QPalette pal = QGuiApplication::palette();
    if (!accent.isValid()) accent = pal.color(QPalette::Highlight);
    bool dark;
    if (scheme.endsWith(QLatin1String("Dark"))) dark = true;
    else if (scheme.endsWith(QLatin1String("Light"))) dark = false;
    else if (window.isValid()) dark = window.lightnessF() < 0.5;
    else dark = pal.color(QPalette::Window).lightnessF() < 0.5;
    if (darkOut) *darkOut = dark;
    return accent;
}

void Theme::refresh()
{
    bool sysDark = true;
    const QColor sys = systemSeed(&sysDark);
    const QString mode = Prefs::get(QStringLiteral("themeMode")).toString();
    m_dark = mode == QLatin1String("dark") ? true : mode == QLatin1String("light") ? false : sysDark;
    const QString src = Prefs::get(QStringLiteral("colorSource")).toString();
    if (src == QLatin1String("cover")) m_seed = m_coverSeed;
    else if (src == QLatin1String("custom")) m_seed = QColor(Prefs::get(QStringLiteral("customColor")).toString());
    else m_seed = sys;
    if (!m_seed.isValid()) m_seed = QColor("#7f5af0");
    m_colors = schemeFor(m_seed, m_dark);
    emit changed();
}

void Theme::setCover(const QString &imagePath)
{
    auto *w = new QFutureWatcher<QColor>(this);
    connect(w, &QFutureWatcher<QColor>::finished, this, [this, w] {
        QColor c = w->result();
        w->deleteLater();
        if (!c.isValid()) c = m_seed.isValid() ? m_seed : QColor("#7f5af0");
        if (c == m_coverSeed) return;
        m_coverSeed = c;
        m_cover = schemeFor(c, true);
        emit coverChanged();
        if (Prefs::get(QStringLiteral("colorSource")).toString() == QLatin1String("cover")) refresh();
    });
    w->setFuture(QtConcurrent::run([imagePath] { return imagePath.isEmpty() ? QColor() : Theme::seedFromImage(imagePath); }));
}
