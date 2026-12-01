// Material 3 colours. A seed colour (Kernora's / KDE's accent, the playing song's cover, or one you pick) becomes a full
// dark or light scheme: primary, secondary, tertiary, containers and the tinted surfaces, by tone like Material You does.
#pragma once
#include <QObject>
#include <QColor>
#include <QVariantMap>
#include <QFileSystemWatcher>
#include <QTimer>

class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap c READ colors NOTIFY changed)          // the app's scheme
    Q_PROPERTY(QVariantMap cover READ coverColors NOTIFY coverChanged)   // always from the playing song's cover
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QColor seed READ seed NOTIFY changed)
    Q_PROPERTY(QColor coverSeed READ coverSeed NOTIFY coverChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily CONSTANT)
    Q_PROPERTY(bool kernora READ kernora CONSTANT)
public:
    explicit Theme(QObject *parent = nullptr);
    static Theme *instance();

    QVariantMap colors() const { return m_colors; }
    QVariantMap coverColors() const { return m_cover; }
    bool dark() const { return m_dark; }
    QColor seed() const { return m_seed; }
    QColor coverSeed() const { return m_coverSeed; }
    QString fontFamily() const { return m_font; }
    bool kernora() const { return m_kernora; }
    void setFontFamily(const QString &f) { m_font = f; }

    Q_INVOKABLE QVariantMap schemeFor(const QColor &seed, bool dark) const;
    Q_INVOKABLE QColor tone(const QColor &seed, double tone, double chroma = -1) const;
    Q_INVOKABLE QVariantList swatches() const;
    Q_INVOKABLE QVariantMap schemeFromImage(const QString &path, bool dark) const;   // an album page's own colours   // colours to pick from in Settings
    /// the most colourful common colour of a picture (what Material You does with wallpapers)
    static QColor seedFromImage(const QString &path);

public slots:
    void setCover(const QString &imagePath);
    void refresh();

signals:
    void changed();
    void coverChanged();

private:
    QColor systemSeed(bool *darkOut) const;
    QVariantMap m_colors, m_cover;
    QColor m_seed, m_coverSeed{QColor("#7f5af0")};
    bool m_dark = true;
    bool m_kernora = false;
    QString m_font;
    QFileSystemWatcher m_watch;
    QTimer m_debounce;
};
