#include "Player.h"
#include "AudioEngine.h"
#include "Library.h"
#include "Prefs.h"
#include "Theme.h"

#include <QRandomGenerator>
#include <QFile>
#include <QCoreApplication>
#include <algorithm>
#include <array>

static Player *s_player = nullptr;

static const QList<QPair<QString, std::array<double, 10>>> kPresets = {
    {"Flat", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Bass Boost", {6, 5, 4, 2, 0, 0, 0, 0, 0, 0}},
    {"Bass Reducer", {-6, -5, -4, -2, 0, 0, 0, 0, 0, 0}},
    {"Treble Boost", {0, 0, 0, 0, 0, 1, 2, 4, 5, 6}},
    {"Treble Reducer", {0, 0, 0, 0, 0, -1, -2, -4, -5, -6}},
    {"Vocal Boost", {-2, -2, -1, 0, 2, 4, 4, 2, 0, -1}},
    {"Loudness", {6, 4, 0, 0, -2, 0, -1, -4, 4, 2}},
    {"Rock", {5, 4, 3, 1, -1, -1, 1, 3, 4, 5}},
    {"Pop", {-1, 0, 2, 4, 4, 2, 0, -1, -1, -1}},
    {"Hip-Hop", {5, 4, 1, 3, -1, -1, 1, -1, 2, 3}},
    {"Electronic", {4, 4, 1, 0, -2, 2, 1, 1, 4, 5}},
    {"Jazz", {4, 3, 1, 2, -2, -2, 0, 1, 3, 4}},
    {"Classical", {5, 4, 3, 2, -1, -1, 0, 2, 3, 4}},
    {"Acoustic", {4, 4, 3, 1, 2, 1, 3, 3, 3, 2}},
    {"Late Night", {3, 2, 1, 0, -1, -1, 0, 1, 1, 0}},
    {"Small Speakers", {6, 5, 4, 3, 2, 0, -1, -2, -3, -4}},
};

Player::Player(Library *lib, QObject *parent) : QObject(parent), m_lib(lib)
{
    s_player = this;
    m_engine = new AudioEngine(this);
    connect(m_engine, &AudioEngine::advanced, this, &Player::onAdvanced);
    connect(m_engine, &AudioEngine::finished, this, &Player::onFinished);
    connect(m_engine, &AudioEngine::outputChanged, this, &Player::outputsChanged);

    m_shuffle = Prefs::get("shuffle").toBool();
    m_repeat = Prefs::get("repeat").toInt();
    m_engine->setVolume(Prefs::get("volume").toDouble());
    m_engine->setSpeed(Prefs::get("speed").toDouble(), Prefs::get("pitchFollows").toBool());
    m_engine->setCrossfade(Prefs::get("crossfade").toDouble());
    applyEq();
    const QString dev = Prefs::get("outputDevice").toString();
    if (!dev.isEmpty()) m_engine->setOutputDevice(dev.toUtf8());

    connect(Prefs::instance(), &Prefs::changedKey, this, [this](const QString &k, const QVariant &) {
        if (k == QLatin1String("crossfade")) m_engine->setCrossfade(Prefs::get("crossfade").toDouble());
        else if (k == QLatin1String("pitchFollows") || k == QLatin1String("speed")) { m_engine->setSpeed(Prefs::get("speed").toDouble(), Prefs::get("pitchFollows").toBool()); emit speedChanged(); }
        else if (k.startsWith(QLatin1String("eq"))) applyEq();
        else if (k == QLatin1String("gapless")) prepareNext();
    });

    m_tick.setInterval(50);
    connect(&m_tick, &QTimer::timeout, this, &Player::tick);
    m_tick.start();
    m_spectrumTimer.setInterval(16);
    connect(&m_spectrumTimer, &QTimer::timeout, this, [this] {
        const int n = std::clamp(Prefs::get("vizBars").toInt(), 8, 128);
        std::vector<float> v(size_t(n), 0.f);
        m_engine->spectrum(v.data(), n);
        m_spectrum.resize(n);
        for (int i = 0; i < n; ++i) m_spectrum[i] = v[size_t(i)];
        emit spectrumChanged();
    });
    m_sleep.setSingleShot(true);
    connect(&m_sleep, &QTimer::timeout, this, [this] { pause(); m_sleepMinutes = 0; emit sleepChanged(); emit toast(QStringLiteral("Sleep timer: paused")); });
    m_saveTimer.setInterval(5000);
    connect(&m_saveTimer, &QTimer::timeout, this, &Player::saveState);
    m_saveTimer.start();
    // songs change (an edit, a new cover): keep the current song's details fresh
    connect(m_lib, &Library::songUpdated, this, [this](const QString &id) { if (id == m_currentId) setCurrent(id); });
    connect(m_lib, &Library::likesChanged, this, [this] { if (!m_currentId.isEmpty()) setCurrent(m_currentId); });
    if (Prefs::get("resumeLast").toBool()) QTimer::singleShot(1200, this, &Player::restoreState);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { countListen(); saveState(); });
}

Player::~Player() = default;

Player *Player::instance() { return s_player; }

double Player::duration() const
{
    const double d = m_engine->duration();
    return d > 0 ? d : m_current.value("duration").toDouble();
}
double Player::volume() const { return Prefs::get("volume").toDouble(); }
void Player::setVolume(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    Prefs::set("volume", v);
    m_engine->setVolume(v);
    emit volumeChanged();
}
double Player::speed() const { return Prefs::get("speed").toDouble(); }
void Player::setSpeed(double s)
{
    s = std::round(std::clamp(s, 0.5, 2.0) * 20) / 20;
    Prefs::set("speed", s);
    m_engine->setSpeed(s, Prefs::get("pitchFollows").toBool());
    emit speedChanged();
}

void Player::applyEq()
{
    std::array<double, 10> g{};
    const QVariantList list = Prefs::get("eqGains").toList();
    for (int i = 0; i < 10 && i < list.size(); ++i) g[size_t(i)] = std::clamp(list[i].toDouble(), -12.0, 12.0);
    m_engine->setEq(Prefs::get("eqOn").toBool(), g, Prefs::get("eqPreamp").toDouble());
}

QVariantList Player::eqPresets() const
{
    QVariantList out;
    for (const auto &p : kPresets) {
        QVariantList g;
        for (double x : p.second) g << x;
        out << QVariantMap{{"name", p.first}, {"gains", g}};
    }
    return out;
}

// ---------------------------------------------------------------- queue

void Player::playSongs(const QStringList &ids, int startAt, const QString &context, bool shuffled)
{
    if (ids.isEmpty()) return;
    countListen();
    m_unshuffled = ids;
    m_context = context;
    startAt = std::clamp(startAt, 0, int(ids.size()) - 1);
    if (shuffled && !m_shuffle) { m_shuffle = true; Prefs::set("shuffle", true); emit modeChanged(); }
    if (m_shuffle) {
        QStringList rest = ids;
        const QString first = shuffled ? rest.takeAt(QRandomGenerator::global()->bounded(int(rest.size()))) : rest.takeAt(startAt);
        for (int i = rest.size() - 1; i > 0; --i) rest.swapItemsAt(i, QRandomGenerator::global()->bounded(i + 1));
        m_queue = QStringList{first} + rest;
        startAt = 0;
    } else m_queue = ids;
    emit queueChanged();
    start(startAt);
}

void Player::playSong(const QString &id) { playSongs({id}, 0, QString()); }

void Player::playNext(const QStringList &ids)
{
    if (m_queue.isEmpty()) { playSongs(ids); return; }
    for (int i = ids.size() - 1; i >= 0; --i) { m_queue.insert(m_index + 1, ids[i]); m_unshuffled << ids[i]; }
    emit queueChanged();
    prepareNext();
    emit toast(ids.size() == 1 ? QStringLiteral("Playing next") : QStringLiteral("%1 songs playing next").arg(ids.size()));
}

void Player::addToQueue(const QStringList &ids)
{
    if (m_queue.isEmpty()) { playSongs(ids); return; }
    m_queue << ids;
    m_unshuffled << ids;
    emit queueChanged();
    prepareNext();
    emit toast(ids.size() == 1 ? QStringLiteral("Added to queue") : QStringLiteral("Added %1 songs to queue").arg(ids.size()));
}

void Player::removeFromQueue(int row)
{
    const int i = m_index + 1 + row;
    if (i <= m_index || i >= m_queue.size()) return;
    m_queue.removeAt(i);
    emit queueChanged();
    prepareNext();
}

void Player::moveInQueue(int from, int to)
{
    const int a = m_index + 1 + from, b = m_index + 1 + to;
    if (a <= m_index || b <= m_index || a >= m_queue.size() || b >= m_queue.size()) return;
    m_queue.move(a, b);
    emit queueChanged();
    prepareNext();
}

void Player::jumpTo(int row)
{
    const int i = m_index + 1 + row;
    if (i < 0 || i >= m_queue.size()) return;
    countListen();
    start(i);
}

void Player::clearUpNext()
{
    while (m_queue.size() > m_index + 1) m_queue.removeLast();
    emit queueChanged();
    prepareNext();
}

QVariantList Player::upNext() const
{
    QVariantList out;
    for (int i = m_index + 1; i < m_queue.size() && out.size() < 200; ++i) {
        QVariantMap m = m_lib->get(m_queue[i]);
        if (m.isEmpty()) continue;
        out << m;
    }
    return out;
}

QVariantList Player::historyList() const
{
    QVariantList out;
    for (int i = std::min(m_index - 1, int(m_queue.size()) - 1); i >= 0 && out.size() < 50; --i) out << m_lib->get(m_queue[i]);
    return out;
}

void Player::setShuffle(bool on)
{
    if (on == m_shuffle) return;
    m_shuffle = on;
    Prefs::set("shuffle", on);
    if (!m_queue.isEmpty()) {
        const QString cur = m_currentId;
        if (on) {
            QStringList rest = m_queue.mid(m_index + 1);
            for (int i = rest.size() - 1; i > 0; --i) rest.swapItemsAt(i, QRandomGenerator::global()->bounded(i + 1));
            m_queue = m_queue.mid(0, m_index + 1) + rest;
        } else {
            // back to the order the songs were in, carrying on from the current song
            m_queue = m_unshuffled;
            m_index = std::max(0, int(m_queue.indexOf(cur)));
        }
        emit queueChanged();
        prepareNext();
    }
    emit modeChanged();
}

void Player::setRepeat(int r)
{
    m_repeat = std::clamp(r, 0, 2);
    Prefs::set("repeat", m_repeat);
    emit modeChanged();
    prepareNext();
}

void Player::cycleRepeat() { setRepeat((m_repeat + 1) % 3); }

int Player::nextIndex() const
{
    if (m_queue.isEmpty()) return -1;
    if (m_repeat == 2) return m_index;
    if (m_index + 1 < m_queue.size()) return m_index + 1;
    return m_repeat == 1 ? 0 : -1;
}

// ---------------------------------------------------------------- playing

void Player::setCurrent(const QString &id)
{
    const bool changed = id != m_currentId;
    m_currentId = id;
    m_current = m_lib->get(id);
    if (changed) Theme::instance()->setCover(m_current.value("cover").toString());
    emit currentChanged();
}

void Player::start(int index, double at, bool autoplay)
{
    if (index < 0 || index >= m_queue.size()) return;
    // a song that won't open is skipped, up to a few in a row
    for (int tries = 0; tries < 5 && index < m_queue.size(); ++tries) {
        const QString id = m_queue[index];
        const Song *s = m_lib->song(id);
        QString err;
        if (s && m_engine->load(id, s->path, at, &err)) {
            m_index = index;
            m_listened = 0;
            m_counted = false;
            m_position = at;
            m_lastTickPos = at;
            setCurrent(id);
            emit queueChanged();
            if (autoplay) { m_engine->setPlaying(true); if (!m_playing) { m_playing = true; emit playingChanged(); } }
            else { m_engine->setPlaying(false); if (m_playing) { m_playing = false; emit playingChanged(); } }
            m_error.clear();
            emit errorChanged();
            emit positionChanged();
            emit songStarted(id);
            prepareNext();
            return;
        }
        m_error = s ? QStringLiteral("Couldn't play “%1”: %2").arg(s->title, err) : QStringLiteral("That song is no longer in the library");
        emit errorChanged();
        emit toast(m_error);
        m_queue.removeAt(index);
        emit queueChanged();
        at = 0;
        if (index >= m_queue.size()) break;
    }
    stop();
}

void Player::prepareNext()
{
    const int n = nextIndex();
    if (n < 0 || !Prefs::get("gapless").toBool()) { m_engine->setNext({}, {}); return; }
    const Song *s = m_lib->song(m_queue[n]);
    if (!s) { m_engine->setNext({}, {}); return; }
    // repeat one: the same song again, as its own copy
    m_engine->setNext(n == m_index ? s->id + QStringLiteral("#again") : s->id, s->path);
}

void Player::onAdvanced(const QString &rawId)
{
    countListen();
    const QString id = rawId.section('#', 0, 0);
    const int n = nextIndex();
    if (n >= 0 && m_queue[n] == id) m_index = n;
    else { const int i = m_queue.indexOf(id, m_index); if (i >= 0) m_index = i; }
    m_listened = 0;
    m_counted = false;
    m_position = 0;
    m_lastTickPos = 0;
    setCurrent(id);
    emit queueChanged();
    emit songStarted(id);
    if (m_sleepAtEnd) { m_sleepAtEnd = false; emit sleepChanged(); pause(); seek(0); return; }
    prepareNext();
}

void Player::onFinished(const QString &)
{
    countListen();
    if (m_sleepAtEnd) { m_sleepAtEnd = false; emit sleepChanged(); }
    const int n = nextIndex();
    if (n >= 0 && !m_sleepAtEnd) { start(n); return; }
    // the end of the queue: stay on the last song, paused at its start
    m_playing = false;
    emit playingChanged();
    if (!m_queue.isEmpty() && m_index >= 0) start(m_index, 0, false);
}

void Player::countListen()
{
    if (m_currentId.isEmpty() || m_counted) return;
    const double d = duration();
    if (m_listened >= std::min(30.0, d * 0.5)) { m_lib->recordPlay(m_currentId, m_listened); m_counted = true; }
    else if (m_listened > 1 && m_listened < 15) m_lib->recordSkip(m_currentId);
}

void Player::tick()
{
    if (m_currentId.isEmpty()) return;
    const double p = m_engine->position();
    if (m_playing) {
        const double delta = p - m_lastTickPos;
        if (delta > 0 && delta < 1.0) m_listened += delta;
        if (!m_counted && m_listened >= std::min(30.0, duration() * 0.5)) { m_lib->recordPlay(m_currentId, m_listened); m_counted = true; }
    }
    m_lastTickPos = p;
    if (std::abs(p - m_position) > 0.001) { m_position = p; emit positionChanged(); }
}

void Player::toggle() { m_playing ? pause() : play(); }

void Player::play()
{
    if (m_currentId.isEmpty()) {
        // nothing loaded: play the library
        const QStringList all = m_lib->idsOf(QStringLiteral("all"));
        if (!all.isEmpty()) playSongs(all, 0, QStringLiteral("Songs"), true);
        return;
    }
    if (m_engine->currentId().isEmpty()) { start(m_index, m_position); return; }
    m_engine->setPlaying(true);
    m_playing = true;
    emit playingChanged();
}

void Player::pause()
{
    m_engine->setPlaying(false);
    if (m_playing) { m_playing = false; emit playingChanged(); }
    saveState();
}

void Player::stop()
{
    countListen();
    m_engine->clear();
    m_playing = false;
    m_currentId.clear();
    m_current.clear();
    m_queue.clear();
    m_index = -1;
    m_position = 0;
    emit playingChanged();
    emit currentChanged();
    emit queueChanged();
    emit positionChanged();
}

void Player::next()
{
    if (m_queue.isEmpty()) return;
    countListen();
    int n = m_index + 1;
    if (n >= m_queue.size()) n = m_repeat == 1 || m_repeat == 2 ? 0 : -1;
    if (n < 0) { pause(); seek(0); return; }
    start(n, 0, true);
}

void Player::previous()
{
    if (m_queue.isEmpty()) return;
    if (m_position > Prefs::get("prevRestarts").toDouble() || m_index <= 0) { seek(0); if (!m_playing) play(); return; }
    countListen();
    start(m_index - 1, 0, true);
}

void Player::seek(double seconds)
{
    if (m_currentId.isEmpty()) return;
    if (m_engine->currentId().isEmpty()) { start(m_index, seconds, m_playing); return; }
    m_engine->seek(seconds);
    m_position = seconds;
    m_lastTickPos = seconds;
    emit positionChanged();
    emit seeked(seconds);
    prepareNext();
}

void Player::seekBy(double s) { seek(std::clamp(m_position + s, 0.0, std::max(0.0, duration() - 1))); }

void Player::setSpectrumActive(bool on)
{
    if (on == m_spectrumActive) return;
    m_spectrumActive = on;
    if (on) m_spectrumTimer.start(); else m_spectrumTimer.stop();
    emit spectrumActiveChanged();
}

// ---------------------------------------------------------------- sleep timer, outputs

void Player::sleepIn(int minutes)
{
    m_sleepAtEnd = false;
    m_sleepMinutes = minutes;
    if (minutes <= 0) m_sleep.stop();
    else { m_sleep.start(minutes * 60000); m_sleepClock.start(); }
    emit sleepChanged();
}

void Player::sleepAfterSong() { m_sleep.stop(); m_sleepMinutes = 0; m_sleepAtEnd = true; m_engine->setNext({}, {}); emit sleepChanged(); }

int Player::sleepMinutesLeft() const
{
    if (!m_sleep.isActive()) return 0;
    return std::max(1, int((m_sleepMinutes * 60000 - m_sleepClock.elapsed()) / 60000.0 + 0.99));
}

QStringList Player::outputDevices() const { return m_engine->outputDeviceNames(); }

void Player::setOutput(int index)
{
    const auto ids = m_engine->outputDeviceIds();
    const QByteArray id = index >= 0 && index < ids.size() ? ids[index] : QByteArray();
    Prefs::set("outputDevice", QString::fromUtf8(id));
    const double at = m_position;
    const bool was = m_playing;
    m_engine->setOutputDevice(id);
    if (!m_currentId.isEmpty()) { seek(at); if (was) play(); }
}

// ---------------------------------------------------------------- picking up where you left off

void Player::saveState()
{
    if (m_currentId.isEmpty()) return;
    Prefs::set("lastSong", m_currentId);
    Prefs::set("lastPosition", m_position);
    Prefs::set("lastQueue", m_queue.mid(std::max(0, m_index - 50), 1000));
    Prefs::set("lastIndex", std::min(m_index, 50));
    Prefs::set("lastContext", m_context);
}

void Player::restoreState()
{
    if (!m_currentId.isEmpty()) return;
    QStringList q = Prefs::get("lastQueue").toStringList();
    q.erase(std::remove_if(q.begin(), q.end(), [this](const QString &id) { return !m_lib->song(id); }), q.end());
    const QString last = Prefs::get("lastSong").toString();
    const int i = q.indexOf(last);
    if (i < 0) return;
    m_queue = q;
    m_unshuffled = q;
    m_context = Prefs::get("lastContext").toString();
    start(i, Prefs::get("lastPosition").toDouble(), false);
}
