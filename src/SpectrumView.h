// The visualizer, drawn in C++. It used to be a QML Canvas repainted from JavaScript every frame (60 times a second, on the
// same thread that runs the player's page slides), which made swiping between pages stutter. This reads the spectrum
// straight from the player and does nothing at all while it's hidden.
#pragma once
#include <QQuickPaintedItem>
#include <QPointer>
#include <QColor>

class Player;

class SpectrumView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QObject *player READ player WRITE setPlayer NOTIFY changed)
    Q_PROPERTY(QString style MEMBER m_style NOTIFY changed)          // bars, mirror, dots, wave
    Q_PROPERTY(QString colorMode MEMBER m_colorMode NOTIFY changed)  // accent, white, rainbow
    Q_PROPERTY(QColor color MEMBER m_color NOTIFY changed)
    Q_PROPERTY(qreal strength MEMBER m_strength NOTIFY changed)
    Q_PROPERTY(bool rounded MEMBER m_rounded NOTIFY changed)
public:
    explicit SpectrumView(QQuickItem *parent = nullptr);
    QObject *player() const;
    void setPlayer(QObject *p);
    void paint(QPainter *p) override;
signals:
    void changed();
private:
    void frame();
    QPointer<Player> m_player;
    QList<qreal> m_bands;
    QString m_style = QStringLiteral("bars"), m_colorMode = QStringLiteral("accent");
    QColor m_color = Qt::white;
    qreal m_strength = 1;
    bool m_rounded = true;
};
