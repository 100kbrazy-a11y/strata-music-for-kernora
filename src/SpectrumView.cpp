#include "SpectrumView.h"
#include "Player.h"
#include <QPainter>
#include <QPainterPath>

SpectrumView::SpectrumView(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &SpectrumView::changed, this, [this] { update(); });
    connect(this, &QQuickItem::visibleChanged, this, [this] { if (isVisible()) frame(); });
}

QObject *SpectrumView::player() const { return m_player; }

void SpectrumView::setPlayer(QObject *p)
{
    auto *pl = qobject_cast<Player *>(p);
    if (pl == m_player) return;
    if (m_player) disconnect(m_player, nullptr, this, nullptr);
    m_player = pl;
    if (m_player) connect(m_player, &Player::spectrumChanged, this, &SpectrumView::frame);
    emit changed();
}

void SpectrumView::frame()
{
    // hidden or see-through: no copying, no painting
    if (!m_player || !isVisible() || opacity() <= 0.001 || width() < 2 || height() < 2) return;
    m_bands = m_player->spectrum();
    update();
}

void SpectrumView::paint(QPainter *p)
{
    const int n = m_bands.size();
    if (n == 0) return;
    const qreal W = width(), H = height();
    const qreal gap = std::max<qreal>(2, W / n * 0.28);
    const qreal bw = (W - gap * (n - 1)) / n;
    const qreal r = m_rounded ? std::min<qreal>(bw / 2, 8) : 1;
    p->setPen(Qt::NoPen);
    QPainterPath wave;
    if (m_style == QLatin1String("wave")) wave.moveTo(0, H);
    for (int i = 0; i < n; ++i) {
        const qreal v = std::min<qreal>(1, m_bands[i] * m_strength);
        const qreal h = std::max(bw, v * H);
        QColor c;
        if (m_colorMode == QLatin1String("rainbow")) c = QColor::fromHslF(float(i) / n * 0.85f, 0.75f, 0.7f, 0.9f);
        else if (m_colorMode == QLatin1String("white")) c = QColor::fromRgbF(1, 1, 1, float(0.55 + v * 0.4));
        else { c = m_color; c.setAlphaF(float(0.45 + v * 0.5)); }
        const qreal x = i * (bw + gap);
        if (m_style == QLatin1String("dots")) {
            p->setBrush(c);
            const int dots = std::max(1, int(std::round(v * H / (bw + gap))));
            for (int d = 0; d < dots; ++d) p->drawEllipse(QRectF(x, H - (d + 1) * (bw + gap), bw, bw));
        } else if (m_style == QLatin1String("mirror")) {
            p->setBrush(c); p->drawRoundedRect(QRectF(x, (H - h) / 2, bw, h), r, r);
        } else if (m_style == QLatin1String("wave")) {
            wave.lineTo(x + bw / 2, H - h);
            if (i == n - 1) { wave.lineTo(W, H); wave.closeSubpath(); p->setBrush(c); p->drawPath(wave); }
        } else {
            p->setBrush(c); p->drawRoundedRect(QRectF(x, H - h, bw, h + r), r, r);
        }
    }
}
