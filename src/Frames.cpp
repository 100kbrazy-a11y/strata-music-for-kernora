#include "Frames.h"
#include <QQuickWindow>
#include <algorithm>

Frames::Frames(QObject *parent) : QObject(parent) {
    m_clock.start();
    m_check.setInterval(250);
    connect(&m_check, &QTimer::timeout, this, &Frames::check);
    m_check.start();
}

void Frames::attach(QQuickWindow *w) {
    m_win = w;
    if (!w) return;
    // frameSwapped comes from the render thread; handle it on ours
    connect(w, &QQuickWindow::frameSwapped, this, &Frames::swapped, Qt::QueuedConnection);
    if (m_need > 0) w->update();
}

void Frames::need(int delta) {
    m_need = std::max(0, m_need + delta);
    if (m_need == 0) setDrawing(true);   // nobody is waiting for frames: nothing to hold back
    if (m_need > 0 && m_win) m_win->update();
}

void Frames::swapped() {
    const qint64 now = m_clock.elapsed();
    if (m_last >= 0) {
        // a gap means the window wasn't being drawn: don't jump ahead, carry on from where it was
        const double dt = std::clamp((now - m_last) / 1000.0, 0.0, 0.05);
        m_t += dt;
        emit tick();
    }
    m_last = now;
    setDrawing(true);
    if (m_need > 0 && m_win) m_win->update();   // keep the next frame coming while something is moving
}

void Frames::check() {
    const qint64 now = m_clock.elapsed();
    if (m_need > 0 && m_last >= 0 && now - m_last > 400) setDrawing(false);
    if (m_need > 0 && m_win) m_win->update();      // nudge: frames start again as soon as the window is shown
}

void Frames::setDrawing(bool d) {
    if (d == m_drawing) return;
    m_drawing = d;
    emit drawingChanged();
}
