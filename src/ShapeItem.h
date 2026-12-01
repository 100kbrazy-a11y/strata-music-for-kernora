// Material 3 Expressive shapes (circle, cookies, clovers, flowers, sunny, bursts, soft polygons, squircle) that can
// morph smoothly from one to another, filled with a colour or clipped around a picture (album covers).
#pragma once
#include <QQuickPaintedItem>
#include <QImage>
#include <QColor>
#include <QPainterPath>
#include <QPointer>

class ShapeItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString shape READ shape WRITE setShape NOTIFY shapeChanged)
    Q_PROPERTY(QString shapeTo READ shapeTo WRITE setShapeTo NOTIFY shapeChanged)
    Q_PROPERTY(qreal morph READ morph WRITE setMorph NOTIFY morphChanged)       // 0 = shape, 1 = shapeTo
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY shapeChanged)    // shape "" or "rect": a rounded rectangle
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY colorChanged)
    Q_PROPERTY(qreal borderWidth READ borderWidth WRITE setBorderWidth NOTIFY colorChanged)
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged) // a picture file to clip into the shape
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(qreal inset READ inset WRITE setInset NOTIFY shapeChanged)       // shrink the shape inside the item (0..0.5)
public:
    explicit ShapeItem(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) override;

    QString shape() const { return m_shape; }
    void setShape(const QString &s) { if (s != m_shape) { m_shape = s; emit shapeChanged(); update(); } }
    QString shapeTo() const { return m_shapeTo; }
    void setShapeTo(const QString &s) { if (s != m_shapeTo) { m_shapeTo = s; emit shapeChanged(); update(); } }
    qreal morph() const { return m_morph; }
    void setMorph(qreal m) { if (!qFuzzyCompare(m, m_morph)) { m_morph = m; emit morphChanged(); update(); } }
    qreal radius() const { return m_radius; }
    void setRadius(qreal r) { if (!qFuzzyCompare(r, m_radius)) { m_radius = r; emit shapeChanged(); update(); } }
    QColor color() const { return m_color; }
    void setColor(const QColor &c) { if (c != m_color) { m_color = c; emit colorChanged(); update(); } }
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor &c) { if (c != m_borderColor) { m_borderColor = c; emit colorChanged(); update(); } }
    qreal borderWidth() const { return m_borderWidth; }
    void setBorderWidth(qreal w) { if (!qFuzzyCompare(w, m_borderWidth)) { m_borderWidth = w; emit colorChanged(); update(); } }
    QString source() const { return m_source; }
    void setSource(const QString &s);
    bool loaded() const { return !m_image.isNull(); }
    qreal inset() const { return m_inset; }
    void setInset(qreal v) { if (!qFuzzyCompare(v, m_inset)) { m_inset = v; emit shapeChanged(); update(); } }

    Q_INVOKABLE static QStringList shapes();
    /// 0..1 distance from the centre to the edge of `shape` at angle `a` (radians), the largest radius being 1
    static double radiusAt(const QString &shape, double a);

signals:
    void shapeChanged();
    void morphChanged();
    void colorChanged();
    void sourceChanged();
    void loadedChanged();

protected:
    void geometryChange(const QRectF &n, const QRectF &o) override;

private:
    QPainterPath path(const QRectF &r) const;
    void load();
    void setSourceLocal(const QString &path);
    QString m_pendingRemote;
    QString m_shape = QStringLiteral("circle"), m_shapeTo;
    qreal m_morph = 0, m_radius = 0, m_borderWidth = 0, m_inset = 0;
    QColor m_color = Qt::transparent, m_borderColor = Qt::transparent;
    QString m_source;
    QImage m_image;
    int m_loadedSize = 0;
    int m_loadSeq = 0;
};
