#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QQuickWindow;

/**
 * A clock for the moving decorations (living background, seasonal effects, spinning covers).
 *
 * It only moves on when the window really shows a new frame, so everything keeps moving whenever you can see Strata, also
 * in the compositor's overview and the Alt+Tab switcher (Strata no longer needs to be the focused app). When the window
 * is not being drawn at all (another workspace, minimised) the compositor stops asking for frames, the clock stands
 * still, and when you come back everything carries on from exactly where it was instead of starting over.
 *
 *  - t:       seconds of "seen" time.
 *  - drawing: a frame was shown in the last moment; animations made with Qt's own animation types use it as `paused`.
 *  - need(+1/-1): something on screen is moving, so keep frames coming (see FrameUser.qml).
 */
class Frames : public QObject {
    Q_OBJECT
    Q_PROPERTY(double t READ t NOTIFY tick)
    Q_PROPERTY(bool drawing READ drawing NOTIFY drawingChanged)
public:
    explicit Frames(QObject *parent = nullptr);
    void attach(QQuickWindow *w);
    double t() const { return m_t; }
    bool drawing() const { return m_drawing; }
    Q_INVOKABLE void need(int delta);
signals:
    void tick();
    void drawingChanged();
private:
    void swapped();
    void check();
    void setDrawing(bool d);
    QPointer<QQuickWindow> m_win;
    QElapsedTimer m_clock;
    qint64 m_last = -1;
    double m_t = 0;
    bool m_drawing = true;
    int m_need = 0;
    QTimer m_check;
};
