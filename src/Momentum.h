// Mouse-wheel momentum for every scrolling view in the app. A wheel notch normally jumps the content a fixed step and
// stops dead; here each notch gives the view a push (added to whatever it is already doing) and it glides to rest, like
// a swipe. Touchpads and touch screens already scroll with their own momentum and are left alone, and so are
// Shift/Ctrl + wheel (sideways page swipes, zoom) and views that opt out with the property `noMomentum: true`.
#pragma once
#include <QObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWheelEvent>
#include <QMetaObject>
#include <QtMath>

class Momentum : public QObject {
public:
    explicit Momentum(QQuickWindow *w) : QObject(w), m_window(w) { w->installEventFilter(this); }

protected:
    bool eventFilter(QObject *obj, QEvent *e) override
    {
        if (obj != m_window || e->type() != QEvent::Wheel) return false;
        auto *we = static_cast<QWheelEvent *>(e);
        if (!we->pixelDelta().isNull() || we->phase() != Qt::NoScrollPhase) return false;      // touchpad: it brings its own momentum
        if (we->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier)) return false;
        const int dy = we->angleDelta().y();
        if (dy == 0 || we->angleDelta().x() != 0) return false;

        QQuickItem *item = m_window->contentItem();
        QPointF p = we->position();
        while (QQuickItem *c = item->childAt(item->mapFromScene(p).x(), item->mapFromScene(p).y())) item = c;
        for (; item; item = item->parentItem()) {
            if (!item->inherits("QQuickFlickable") && !item->inherits("QQuickListView") && !item->inherits("QQuickGridView")) continue;
            if (item->property("noMomentum").toBool()) return false;
            if (!item->property("interactive").toBool()) continue;
            const qreal ch = item->property("contentHeight").toReal();
            if (ch <= item->height() + 1) continue;                      // nothing to scroll here: try the view around it
            // velocity in px/s: one notch (120) pushes ~680 px/s, which glides about 130 px; notches add up
            const qreal push = dy * 5.7;
            qreal v = item->property("verticalVelocity").toReal();
            if (v * push < 0) v = 0;                                     // turning around: stop first
            item->setProperty("maximumFlickVelocity", 7000);
            item->setProperty("flickDeceleration", 1900);
            QMetaObject::invokeMethod(item, "flick", Q_ARG(qreal, 0), Q_ARG(qreal, qBound<qreal>(-7000, v + push, 7000)));
            return true;
        }
        return false;
    }

private:
    QQuickWindow *m_window;
};
