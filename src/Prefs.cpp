#include "Prefs.h"
#include <QJSValue>

static Prefs *s_prefs = nullptr;

Prefs::Prefs(QObject *parent) : QQmlPropertyMap(this, parent), m_store(QStringLiteral("strata-music"), QStringLiteral("strata-music"))
{
    s_prefs = this;
    m_defaults = {
        {"sphereEnabled", true},         // Strata Sphere: phones on the same Wi-Fi can pair and play here
        {"spherePhones", "[]"},
        {"sphereId", ""},
        // look
        {"colorSource", "system"},       // system (Kernora / KDE accent), cover, custom
        {"customColor", "#7f5af0"},
        {"themeMode", "system"},         // system, dark, light
        {"motion", true},                // moving shapes, springs, wavy seek bar
        {"backgroundShapes", true},
        {"leaves", "auto"},              // auto (by the date), leaves (autumn), snow (winter), spring, summer, off
        {"density", "comfortable"},      // comfortable, compact
        {"coverShape", "cookie9"},       // the player's cover shape
        {"spinCover", true},
        {"listCovers", true},
        {"songsLayout", "list"},         // list, table
        {"albumSize", 180},
        {"showTabLabels", true},
        // player
        {"playerPages", "lyrics,now,artist"},
        {"startPage", "now"},
        {"showVisualizer", true},
        {"vizBars", 48},
        {"vizHeight", 0.22},
        {"vizStyle", "bars"},            // bars, wave, dots, mirror
        {"vizColor", "accent"},          // accent, white, rainbow
        {"vizRounded", true},
        {"vizStrength", 1.0},
        {"wavySeek", true},
        {"remainingTime", false},
        {"mediaBarButtons", "prev,play,next"},
        // playback
        {"volume", 0.8},
        {"crossfade", 0},
        {"gapless", true},
        {"speed", 1.0},
        {"pitchFollows", true},
        {"eqOn", false},
        {"eqPreset", "Flat"},
        {"eqGains", QVariantList{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        {"eqPreamp", 0},
        {"prevRestarts", 3.0},
        {"resumeLast", true},
        {"outputDevice", ""},
        {"shuffle", false},
        {"repeat", 0},
        // lyrics
        {"lyricsSize", 30},
        {"lyricsAlign", "left"},
        {"lyricsWordHighlight", true},
        {"lyricsDim", 0.35},
        {"lyricsBlur", true},
        {"lyricsTranslate", false},
        // library
        {"watchFolders", true},
        {"autoInfo", true},
        {"songsSort", "title"},
        {"albumsSort", "title"},
        {"artistsSort", "name"},
        {"startTab", "home"},
        // downloads / YouTube
        {"downloadFormat", "opus"},      // opus, m4a, mp3
        {"downloadLyrics", true},
        {"concurrentDownloads", 2},
        {"ytInSearch", true},
        {"homeReleases", true},
        // integrations
        {"discord", true},
        {"discordCover", true},
        {"discordTimeline", true},
        {"discordHidePaused", false},
        {"mpris", true},
        {"notifySong", false},
        {"autoUpdate", true},
        {"language", ""},
        // state
        {"lastSong", ""},
        {"lastPosition", 0},
        {"lastQueue", QStringList()},
        {"lastIndex", 0},
        {"recentSearches", QStringList()},
        {"firstRun", true},
        {"sidebarWidth", 280},
    };
    for (auto it = m_defaults.begin(); it != m_defaults.end(); ++it) {
        QVariant v = m_store.contains(it.key()) ? m_store.value(it.key()) : it.value();
        // QSettings gives strings back from ini files: put the right type back
        if (it.value().typeId() == QMetaType::Bool && v.typeId() == QMetaType::QString) v = v.toString() == QLatin1String("true");
        else if (it.value().typeId() == QMetaType::Double && v.typeId() == QMetaType::QString) v = v.toDouble();
        else if (it.value().typeId() == QMetaType::Int && v.typeId() == QMetaType::QString) v = v.toInt();
        else if (it.value().typeId() == QMetaType::QVariantList && v.typeId() == QMetaType::QString) v = QVariantList{};
        else if (it.value().typeId() == QMetaType::QStringList && v.typeId() == QMetaType::QString) v = v.toString().isEmpty() ? QStringList() : QStringList{v.toString()};
        insert(it.key(), v);
    }
}

Prefs *Prefs::instance() { return s_prefs; }

QVariant Prefs::updateValue(const QString &key, const QVariant &input)
{
    store(key, input);
    QMetaObject::invokeMethod(this, [this, key, input] { emit changedKey(key, input); }, Qt::QueuedConnection);
    return input;
}

void Prefs::store(const QString &key, const QVariant &v)
{
    QVariant out = v;
    if (out.canConvert<QJSValue>()) out = out.value<QJSValue>().toVariant();
    m_store.setValue(key, out);
}

void Prefs::reset(const QStringList &keys)
{
    for (const QString &k : keys) {
        if (!m_defaults.contains(k)) continue;
        insert(k, m_defaults[k]);
        m_store.remove(k);
        emit valueChanged(k, m_defaults[k]);
        emit changedKey(k, m_defaults[k]);
    }
}
