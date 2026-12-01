// Every setting, readable and writable from QML as Prefs.name. Saved to ~/.config/strata-music/strata-music.conf.
#pragma once
#include <QQmlPropertyMap>
#include <QSettings>
#include <QTimer>

class Prefs : public QQmlPropertyMap {
    Q_OBJECT
public:
    explicit Prefs(QObject *parent = nullptr);
    static Prefs *instance();
    static QVariant get(const QString &key) { return instance()->value(key); }
    static void set(const QString &key, const QVariant &v) { instance()->insert(key, v); instance()->store(key, v); emit instance()->changedKey(key, v); }
    Q_INVOKABLE void reset(const QStringList &keys);
    Q_INVOKABLE QVariant defaultOf(const QString &key) const { return m_defaults.value(key); }
signals:
    void changedKey(const QString &key, const QVariant &value);
protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;
private:
    void store(const QString &key, const QVariant &v);
    QSettings m_store;
    QVariantMap m_defaults;
};
