#include "ShapeItem.h"

#include <QPainter>
#include <QCache>
#include <QMutex>
#include <QImageReader>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QUrl>
#include <QGuiApplication>
#include <QFileInfo>
#include <cmath>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>

namespace {
QMutex cacheLock;
QCache<QString, QImage> &cache() { static QCache<QString, QImage> c(220 * 1024); return c; }   // ~220 MB of decoded covers at most
int bucket(int px) { for (int b : {64, 128, 256, 512, 1024}) if (px <= b) return b; return 1400; }

double smoothstep(double x) { return x * x * (3 - 2 * x); }

double polygon(int n, double a, double roundness)
{
    const double seg = 2 * M_PI / n;
    double t = std::fmod(a + M_PI / 2, seg);
    if (t < 0) t += seg;
    const double r = std::cos(M_PI / n) / std::cos(t - M_PI / n);
    return std::pow(r, 1.0 - roundness) ;
}

double superellipse(double a, double n)
{
    return std::pow(std::pow(std::abs(std::cos(a)), n) + std::pow(std::abs(std::sin(a)), n), -1.0 / n);
}
}

QStringList ShapeItem::shapes()
{
    return {"circle", "squircle", "square", "cookie4", "cookie6", "cookie7", "cookie9", "cookie12", "clover4", "clover8",
            "flower", "sunny", "verySunny", "burst", "softBurst", "pentagon", "triangle", "hexagon", "puffy", "gem", "pixelCircle"};
}

double ShapeItem::radiusAt(const QString &s, double a)
{
    // each shape as a radius around its centre; dividing by its own largest radius makes them all fill the same box
    if (s == QLatin1String("circle") || s.isEmpty()) return 1.0;
    if (s == QLatin1String("squircle")) return superellipse(a, 4.2) / superellipse(M_PI / 4, 4.2);
    if (s == QLatin1String("square")) return superellipse(a, 7.0) / superellipse(M_PI / 4, 7.0);
    if (s == QLatin1String("cookie4")) return 1 - 0.16 * (0.5 - 0.5 * std::cos(4 * a));
    if (s == QLatin1String("cookie6")) return 1 - 0.12 * (0.5 - 0.5 * std::cos(6 * a));
    if (s == QLatin1String("cookie7")) return 1 - 0.11 * (0.5 - 0.5 * std::cos(7 * a + M_PI / 2));
    if (s == QLatin1String("cookie9")) return 1 - 0.085 * (0.5 - 0.5 * std::cos(9 * a + M_PI / 2));
    if (s == QLatin1String("cookie12")) return 1 - 0.07 * (0.5 - 0.5 * std::cos(12 * a));
    if (s == QLatin1String("clover4")) return 1 - 0.36 * std::pow(std::abs(std::sin(2 * a)), 5);
    if (s == QLatin1String("clover8")) return 1 - 0.24 * std::pow(std::abs(std::sin(4 * a)), 4);
    if (s == QLatin1String("flower")) return 1 - 0.2 * std::pow(std::abs(std::sin(4 * a)), 1.4);
    if (s == QLatin1String("sunny")) return 0.84 + 0.16 * std::pow(0.5 + 0.5 * std::cos(8 * a), 1.6);
    if (s == QLatin1String("verySunny")) return 0.74 + 0.26 * std::pow(0.5 + 0.5 * std::cos(8 * a), 2.2);
    if (s == QLatin1String("burst")) return 0.72 + 0.28 * std::pow(0.5 + 0.5 * std::cos(12 * a), 3.0);
    if (s == QLatin1String("softBurst")) return 0.8 + 0.2 * smoothstep(0.5 + 0.5 * std::cos(10 * a));
    if (s == QLatin1String("pentagon")) return polygon(5, a, 0.28) / polygon(5, -M_PI / 2, 0.28);
    if (s == QLatin1String("triangle")) return polygon(3, a, 0.42) / polygon(3, -M_PI / 2, 0.42);
    if (s == QLatin1String("hexagon")) return polygon(6, a + M_PI / 6, 0.25) / polygon(6, -M_PI / 2 + M_PI / 6, 0.25);
    if (s == QLatin1String("puffy")) return 1 - 0.22 * std::pow(std::abs(std::sin(2 * a)), 2.2);
    if (s == QLatin1String("gem")) { const double r = polygon(6, a, 0.22); return r * (0.9 + 0.1 * std::abs(std::sin(a))) / 1.0; }
    if (s == QLatin1String("pixelCircle")) { const double r = 1.0; const double steps = 14; return std::round(r * steps * (0.97 + 0.03 * std::cos(16 * a))) / steps; }
    return 1.0;
}

ShapeItem::ShapeItem(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::Image);
    setFlag(ItemHasContents, true);
}

QPainterPath ShapeItem::path(const QRectF &box) const
{
    QPainterPath p;
    const QRectF r = box.adjusted(box.width() * m_inset, box.height() * m_inset, -box.width() * m_inset, -box.height() * m_inset);
    if (m_shape.isEmpty() || m_shape == QLatin1String("rect")) {
        const qreal rad = std::min({m_radius, r.width() / 2, r.height() / 2});
        p.addRoundedRect(r, rad, rad);
        return p;
    }
    const QString b = m_shapeTo.isEmpty() ? m_shape : m_shapeTo;
    const double t = m_shapeTo.isEmpty() ? 0 : std::clamp(double(m_morph), 0.0, 1.0);
    const int n = std::clamp(int(std::max(r.width(), r.height()) * 1.1), 96, 360);
    const QPointF c = r.center();
    const double rx = r.width() / 2, ry = r.height() / 2;
    for (int i = 0; i <= n; ++i) {
        const double a = 2 * M_PI * i / n - M_PI / 2;
        double rr = radiusAt(m_shape, a);
        if (t > 0) rr = rr * (1 - t) + radiusAt(b, a) * t;
        const QPointF pt(c.x() + std::cos(a) * rr * rx, c.y() + std::sin(a) * rr * ry);
        if (i == 0) p.moveTo(pt); else p.lineTo(pt);
    }
    p.closeSubpath();
    return p;
}

void ShapeItem::paint(QPainter *painter)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QRectF box(0, 0, width(), height());
    const qreal bw = m_borderWidth;
    const QPainterPath p = path(bw > 0 ? box.adjusted(bw / 2, bw / 2, -bw / 2, -bw / 2) : box);
    if (m_color.alpha() > 0) painter->fillPath(p, m_color);
    if (!m_image.isNull()) {
        painter->save();
        painter->setClipPath(p);
        // fill the shape, cropping the picture's longer side (like "cover")
        const QSizeF img = m_image.size();
        const double s = std::max(box.width() / img.width(), box.height() / img.height());
        const QSizeF drawn(img.width() * s, img.height() * s);
        painter->drawImage(QRectF(box.center().x() - drawn.width() / 2, box.center().y() - drawn.height() / 2, drawn.width(), drawn.height()), m_image);
        painter->restore();
    }
    if (bw > 0 && m_borderColor.alpha() > 0) {
        QPen pen(m_borderColor, bw);
        painter->strokePath(p, pen);
    }
}

void ShapeItem::geometryChange(const QRectF &n, const QRectF &o)
{
    QQuickPaintedItem::geometryChange(n, o);
    if (!m_source.isEmpty() && bucket(int(std::max(n.width(), n.height()) * 2)) > m_loadedSize) load();
}

static QString remoteCachePath(const QString &url)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music/thumbs");
    return dir + '/' + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex().left(24)) + QStringLiteral(".img");
}

void ShapeItem::setSource(const QString &s)
{
    QString path = s.startsWith(QLatin1String("file:")) ? QUrl(s).toLocalFile() : s;
    // pictures from the internet (YouTube thumbnails, artist photos) are saved in the cache first
    if (path.startsWith(QLatin1String("http"))) {
        const QString cached = remoteCachePath(path);
        if (!QFile::exists(cached)) {
            static QNetworkAccessManager *net = new QNetworkAccessManager(qApp);
            QDir().mkpath(QFileInfo(cached).absolutePath());
            QNetworkReply *r = net->get(QNetworkRequest(QUrl(path)));
            QPointer<ShapeItem> self(this);
            const QString want = path;
            m_pendingRemote = want;
            connect(r, &QNetworkReply::finished, qApp, [r, cached, self, want] {
                r->deleteLater();
                if (r->error() == QNetworkReply::NoError) { QFile f(cached); if (f.open(QIODevice::WriteOnly)) { f.write(r->readAll()); f.close(); } }
                if (self && self->m_pendingRemote == want && QFile::exists(cached)) { self->m_source.clear(); self->setSourceLocal(cached); }
            });
            if (m_source.isEmpty()) return;
            m_source.clear();
            if (!m_image.isNull()) { m_image = QImage(); emit loadedChanged(); update(); }
            return;
        }
        path = cached;
    }
    m_pendingRemote.clear();
    setSourceLocal(path);
}

void ShapeItem::setSourceLocal(const QString &path)
{
    if (path == m_source) return;
    m_source = path;
    emit sourceChanged();
    m_loadedSize = 0;
    if (path.isEmpty()) {
        if (!m_image.isNull()) { m_image = QImage(); emit loadedChanged(); update(); }
        return;
    }
    load();
}

void ShapeItem::load()
{
    if (width() <= 0 || height() <= 0) return;
    const int size = bucket(int(std::max(width(), height()) * 2));   // twice the size: sharp on HiDPI screens
    const QString key = m_source + QLatin1Char('@') + QString::number(size);
    {
        QMutexLocker l(&cacheLock);
        if (QImage *hit = cache().object(key)) {
            m_image = *hit; m_loadedSize = size;
            emit loadedChanged(); update();
            return;
        }
    }
    const int seq = ++m_loadSeq;
    const QString path = m_source;
    auto *w = new QFutureWatcher<QImage>(this);
    QPointer<ShapeItem> self(this);
    connect(w, &QFutureWatcher<QImage>::finished, this, [this, w, seq, size, key] {
        QImage img = w->result();
        w->deleteLater();
        if (seq != m_loadSeq) return;
        if (!img.isNull()) {
            QMutexLocker l(&cacheLock);
            cache().insert(key, new QImage(img), int(img.sizeInBytes() / 1024) + 1);
        }
        m_image = img;
        m_loadedSize = size;
        emit loadedChanged();
        update();
    });
    w->setFuture(QtConcurrent::run([path, size] {
        QImageReader r(path);
        r.setAutoTransform(true);
        const QSize full = r.size();
        if (full.isValid() && (full.width() > size || full.height() > size)) {
            QSize scaled = full;
            scaled.scale(size, size, Qt::KeepAspectRatioByExpanding);
            r.setScaledSize(scaled);
        }
        QImage img = r.read();
        if (!img.isNull() && img.format() != QImage::Format_ARGB32_Premultiplied && img.format() != QImage::Format_RGB32)
            img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        return img;
    }));
}
