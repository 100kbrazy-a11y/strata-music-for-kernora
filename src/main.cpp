// Strata Music for Kernora (and Debian): the start of the app.
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include "Frames.h"
#include <QUrl>
#include <unistd.h>

#include "AudioEngine.h"
#include "Common.h"
#include "Icons.h"
#include "Integrations.h"
#include "Library.h"
#include "Lyrics.h"
#include "Models.h"
#include "Online.h"
#include "Player.h"
#include "Prefs.h"
#include "ShapeItem.h"
#include "Theme.h"
#include "Tools.h"
#include "YouTube.h"
#include "YtDlp.h"
#include "SpectrumView.h"
#include <QTimer>
#include "Sphere.h"
#include "Momentum.h"

static QString serverName() { return QStringLiteral("strata-music-") + QString::number(getuid()); }

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);   // the hidden YouTube page (QtWebEngine) needs this
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("strata-music"));
    app.setOrganizationName(QStringLiteral("strata-music"));
    app.setApplicationDisplayName(QStringLiteral("Strata Music"));
    app.setApplicationVersion(QStringLiteral(STRATA_VERSION));
    app.setDesktopFileName(QStringLiteral("strata-music"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("strata-music"), QIcon(QStringLiteral(":/strata.png"))));

    QCommandLineParser args;
    args.addHelpOption();
    args.addVersionOption();
    args.addOption({QStringLiteral("restarted"), QStringLiteral("Started again after an update.")});
    args.addOption({QStringLiteral("yt-download"), QStringLiteral("Download one YouTube video id and quit (used by the build checks)."), QStringLiteral("id")});
    args.addOption({QStringLiteral("yt-search"), QStringLiteral("(build checks) search YouTube for this and quit."), QStringLiteral("query")});
    args.addOption({QStringLiteral("sphere-job"), QStringLiteral("(build checks) after 3 s, ask a paired phone (key:what) to do something."), QStringLiteral("job")});
    args.addOption({QStringLiteral("tour"), QStringLiteral("Open every page once and quit (used by the build checks).")});
    args.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Songs, folders or music packs to add and play."));
    args.process(app);
    QStringList files;
    for (const QString &f : args.positionalArguments()) files << (QFileInfo::exists(f) ? QFileInfo(f).absoluteFilePath() : f);

    // one Strata at a time: a second start hands its files to the first and leaves
    if (!args.isSet(QStringLiteral("tour")) && !args.isSet(QStringLiteral("yt-download")) && !args.isSet(QStringLiteral("yt-search"))) {
        QLocalSocket probe;
        probe.connectToServer(serverName());
        if (probe.waitForConnected(400)) {
            probe.write((files.isEmpty() ? QStringLiteral("raise") : files.join('\n')).toUtf8());
            probe.waitForBytesWritten(1000);
            return 0;
        }
    }
    QLocalServer::removeServer(serverName());
    QLocalServer server;
    server.listen(serverName());

    // Google Sans Flex: Kernora's own font. Debian gets the copy inside the app.
    QString family = QStringLiteral("Google Sans Flex");
    if (!QFontDatabase::families().contains(family)) {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/GoogleSansFlex-latin.ttf"));
        const QStringList fams = QFontDatabase::applicationFontFamilies(id);
        family = fams.isEmpty() ? QString() : fams.first();
    }
    if (!family.isEmpty()) { QFont f(family); f.setPointSizeF(10.5); app.setFont(f); }

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    auto *prefs = new Prefs(&app);
    auto *theme = new Theme(&app);
    theme->setFontFamily(family.isEmpty() ? app.font().family() : family);
    auto *library = new Library(&app);
    auto *player = new Player(library, &app);
    auto *lyrics = new Lyrics(&app);
    auto *online = new Online(&app);
    auto *tools = new Tools(&app);
    auto *updater = new Updater(&app);
    auto *youtube = new YouTube(&app);
    auto *sphere = new Sphere(player, library, &app);
    auto *discord = new Discord(player, &app);
    auto *mpris = new Mpris(player, &app);
    auto *notifier = new Notifier(player, &app);

    qmlRegisterType<ShapeItem>("Strata.Core", 1, 0, "MaterialShape");
    qmlRegisterType<SongListModel>("Strata.Core", 1, 0, "SongList");
    qmlRegisterType<AlbumListModel>("Strata.Core", 1, 0, "AlbumList");
    qmlRegisterType<ArtistListModel>("Strata.Core", 1, 0, "ArtistList");
    qmlRegisterType<QrItem>("Strata.Core", 1, 0, "QrCode");
    qmlRegisterType<SpectrumView>("Strata.Core", 1, 0, "SpectrumView");
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Prefs", prefs);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Theme", theme);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Library", library);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Player", player);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Lyrics", lyrics);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Online", online);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Tools", tools);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Updater", updater);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "YouTube", youtube);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Discord", discord);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Notifier", notifier);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Sphere", sphere);
    auto *frames = new Frames(&app);
    qmlRegisterSingletonInstance("Strata.Core", 1, 0, "Frames", frames);

    QQmlApplicationEngine engine;
    Strata::engine() = &engine;
    engine.rootContext()->setContextProperty(QStringLiteral("strataTour"), args.isSet(QStringLiteral("tour")));
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    engine.addImportPath(QStringLiteral("qrc:/qml"));
    engine.load(qEnvironmentVariableIsSet("STRATA_QML") ? QUrl::fromLocalFile(qEnvironmentVariable("STRATA_QML")) : QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());   // (null when a test file is loaded)

    if (window) new Momentum(window);
    frames->attach(window);   // wheel scrolling with momentum

    auto raise = [window] { if (window) { window->show(); window->raise(); window->requestActivate(); } };
    QObject::connect(mpris, &Mpris::raiseRequested, &app, raise);
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&server, library, player, raise] {
        QLocalSocket *c = server.nextPendingConnection();
        QObject::connect(c, &QLocalSocket::readyRead, c, [c, library, player, raise] {
            const QString msg = QString::fromUtf8(c->readAll());
            raise();
            if (msg != QLatin1String("raise")) {
                const QStringList paths = msg.split('\n', Qt::SkipEmptyParts);
                library->addFiles(paths);
                QObject::connect(library, &Library::changed, player, [library, player, paths]() {
                    QStringList ids;
                    for (const Song &s : library->songs()) if (paths.contains(s.path)) ids << s.id;
                    if (!ids.isEmpty()) player->playSongs(ids, 0, QStringLiteral("Opened files"));
                }, Qt::SingleShotConnection);
            }
            c->deleteLater();
        });
    });
    if (!files.isEmpty()) {
        library->addFiles(files);
        QObject::connect(library, &Library::changed, player, [library, player, files]() {
            QStringList ids;
            for (const Song &s : library->songs()) if (files.contains(s.path)) ids << s.id;
            if (!ids.isEmpty()) player->playSongs(ids, 0, QStringLiteral("Opened files"));
        }, Qt::SingleShotConnection);
    }
    if (prefs->value(QStringLiteral("autoUpdate")).toBool()) QTimer::singleShot(8000, updater, [updater] { updater->check(true); });
    Q_UNUSED(lyrics); Q_UNUSED(online); Q_UNUSED(tools); Q_UNUSED(youtube); Q_UNUSED(discord); Q_UNUSED(notifier);
    if (args.isSet(QStringLiteral("yt-search"))) {
        const QString q = args.value(QStringLiteral("yt-search"));
        QObject::connect(YouTube::instance(), &YouTube::logChanged, &app, [] { const QStringList l = YouTube::instance()->log(); if (!l.isEmpty()) qInfo("yt-log: %s", qPrintable(l.last())); });
        if (q == QLatin1String("--test")) QTimer::singleShot(0, [&engine] {
            YouTube::instance()->test(engine.evaluate(QStringLiteral("(function(m) { console.info('yt-test:', m); Qt.quit() })")));
        }); else QTimer::singleShot(0, [q, &engine] {
            QJSValue cb = engine.evaluate(QStringLiteral("(function(r, e) { console.info('yt-search:', e ? 'FAILED ' + e : r.length + ' results, first: ' + (r[0] ? r[0].title + ' / ' + r[0].artist + ' / ' + r[0].id : '-')); Qt.quit() })"));
            YouTube::instance()->search(q, QStringLiteral("song"), cb);
        });
        QTimer::singleShot(200000, [] { qInfo("yt-search: TIMEOUT"); QCoreApplication::exit(3); });
    }
    if (args.isSet(QStringLiteral("sphere-job"))) {
        const QString j = args.value(QStringLiteral("sphere-job"));
        QTimer::singleShot(3000, [j] {
            Sphere *sp = Sphere::instance();
            const QString key = j.section(':', 0, 0), what = j.section(':', 1);
            if (what == QLatin1String("push")) sp->getFromPhone(key); else if (what == QLatin1String("pull")) sp->sendToPhone(key); else sp->phoneControl(key, what);
            qInfo("sphere-job: queued %s, phone missing here %d", qPrintable(what), sp->phoneMissingHere(key));
        });
    }
    if (args.isSet(QStringLiteral("yt-download"))) {   // build check: one real download, end to end
        const QString vid = args.value(QStringLiteral("yt-download"));
        QObject::connect(YouTube::instance(), &YouTube::logChanged, &app, [] { const QStringList l = YouTube::instance()->log(); if (!l.isEmpty()) qInfo("yt-log: %s", qPrintable(l.last())); });
        QObject::connect(YouTube::instance(), &YouTube::downloaded, &app, [](const QString &, const QString &song) { qInfo("yt-download: OK %s", qPrintable(song)); QCoreApplication::exit(0); });
        QObject::connect(YouTube::instance(), &YouTube::downloadsChanged, &app, [] {
            for (const QVariant &v : YouTube::instance()->downloads()) {
                const QVariantMap d = v.toMap();
                if (d.value("state").toString() == QLatin1String("failed")) { qInfo("yt-download: FAILED %s", qPrintable(d.value("error").toString())); QCoreApplication::exit(2); }
            }
        });
        QObject::connect(YtDlp::instance(), &YtDlp::status, &app, [](const QString &s) { qInfo("yt-download: %s", qPrintable(s)); });
        QTimer::singleShot(0, [vid] { YouTube::instance()->download({QVariantMap{{"id", vid}}}); });
        QTimer::singleShot(240000, [] { qInfo("yt-download: TIMEOUT"); QCoreApplication::exit(3); });
    }
    return app.exec();
}
