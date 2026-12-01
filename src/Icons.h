// Material Symbols (Rounded) for QML: Image { source: "image://icon/play_arrow-fill/#ffffff" }
#pragma once
#include <QQuickImageProvider>
#include <QSvgRenderer>
#include <QPainter>
#include <QFile>
#include <QHash>
#include <QMutex>

class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override
    {
        const QString name = id.section('/', 0, 0);
        QString color = id.section('/', 1);
        if (color.isEmpty()) color = QStringLiteral("#000000");
        QByteArray svg;
        {
            QMutexLocker l(&m_lock);
            auto it = m_svg.constFind(name);
            if (it != m_svg.constEnd()) svg = *it;
            else {
                QFile f(QStringLiteral(":/icons/") + name + QStringLiteral(".svg"));
                if (f.open(QIODevice::ReadOnly)) svg = f.readAll();
                m_svg.insert(name, svg);
            }
        }
        const int w = requested.width() > 0 ? requested.width() : 48;
        const int h = requested.height() > 0 ? requested.height() : w;
        QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        if (!svg.isEmpty()) {
            QByteArray tinted = svg;
            tinted.replace("<svg ", QByteArray("<svg fill=\"") + color.toUtf8() + "\" ");
            QSvgRenderer r(tinted);
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing);
            r.render(&p);
        }
        if (size) *size = QSize(w, h);
        return img;
    }
private:
    QMutex m_lock;
    QHash<QString, QByteArray> m_svg;
};
