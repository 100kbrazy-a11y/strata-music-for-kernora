// The music library: the folders you add, every song in them with its tags and cover, favorites, playlists,
// smart playlists, play counts and listening history. Saved as one JSON file in ~/.local/share/strata-music.
#pragma once
#include <QObject>
#include <QHash>
#include <QSet>
#include <QVector>
#include <QStringList>
#include <QVariantMap>
#include <QTimer>
#include <QFileSystemWatcher>
#include <QFutureWatcher>

struct Song {
    QString id, path, title, artist, album, albumArtist, genre, year, cover, yt;
    int track = 0, disc = 0, plays = 0, skips = 0;
    double duration = 0, added = 0, lastPlayed = 0, liked = 0;   // liked = when it became a favorite (0 = not one)
    qint64 size = 0;
    double mtime = 0;

    QString shownArtist() const;
    QString shownAlbum() const;
    QString albumKey() const;
    QString artistKey() const;
    QString searchKey;   // lower-cased title/artist/album/genre, built once
    void buildKey();
};

struct Playlist {
    QString id, name, description;
    QStringList songIds;
    double created = 0;
};

/// "Most played", "Never played"… : rules on fields plus a limit, recomputed live
struct SmartPlaylist {
    QString id, name;
    QVariantList rules;     // [{field, op, value}]
    bool matchAll = true;
    QString sort = QStringLiteral("added");
    bool desc = true;
    int limit = 0;
};

QString primaryArtist(const QString &s);

class Library : public QObject {
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int songCount READ songCount NOTIFY changed)
    Q_PROPERTY(int albumCount READ albumCount NOTIFY changed)
    Q_PROPERTY(int artistCount READ artistCount NOTIFY changed)
    Q_PROPERTY(QStringList folders READ folders NOTIFY foldersChanged)
    Q_PROPERTY(QVariantList playlists READ playlistList NOTIFY playlistsChanged)
    Q_PROPERTY(QVariantList smartPlaylists READ smartList NOTIFY playlistsChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(QString scanStatus READ scanStatus NOTIFY scanningChanged)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(QString downloadDir READ downloadDir CONSTANT)
public:
    explicit Library(QObject *parent = nullptr);
    static Library *instance();

    // ---- for C++ (models, player)
    const QVector<Song> &songs() const { return m_songs; }
    const Song *song(const QString &id) const;
    Song *songMut(const QString &id);
    QVector<int> indexesFor(const QString &source) const;   // "all", "favorites", "recent", "playlist:ID", "smart:ID", "album:KEY", "artist:NAME", "genre:NAME"
    struct Album { QString key, title, artist, year, cover, genre; int count = 0; double added = 0; double duration = 0; QVector<int> songs; };
    struct Artist { QString name, cover; int count = 0, albums = 0; double added = 0; int plays = 0; };
    const QVector<Album> &albums() const { return m_albums; }
    const QVector<Artist> &artists() const { return m_artists; }
    const Album *album(const QString &key) const;
    QString coverDir() const;
    QString coverPath(const Song &s) const;

    int revision() const { return m_revision; }
    int songCount() const { return m_songs.size(); }
    int albumCount() const { return m_albums.size(); }
    int artistCount() const { return m_artists.size(); }
    QStringList folders() const { return m_folders; }
    QVariantList playlistList() const;
    QVariantList smartList() const;
    bool scanning() const { return m_scanning; }
    QString scanStatus() const { return m_scanStatus; }
    QString dataDir() const;
    QString downloadDir() const;

    // ---- for QML
    Q_INVOKABLE QVariantMap get(const QString &id) const;
    Q_INVOKABLE QVariantMap albumInfo(const QString &key) const;
    Q_INVOKABLE QVariantMap artistInfo(const QString &name) const;
    Q_INVOKABLE QVariantMap playlistInfo(const QString &id) const;
    Q_INVOKABLE QStringList idsOf(const QString &source) const;
    Q_INVOKABLE QStringList genres() const;
    Q_INVOKABLE void addFolder(const QString &pathOrUrl);
    Q_INVOKABLE void removeFolder(const QString &path);
    Q_INVOKABLE void addFiles(const QStringList &pathsOrUrls);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE bool isLiked(const QString &id) const;
    Q_INVOKABLE void setLiked(const QStringList &ids, bool on);
    Q_INVOKABLE void toggleLike(const QString &id);
    Q_INVOKABLE QString createPlaylist(const QString &name, const QStringList &ids = {});
    Q_INVOKABLE void renamePlaylist(const QString &id, const QString &name);
    Q_INVOKABLE void setPlaylistDescription(const QString &id, const QString &text);
    Q_INVOKABLE void deletePlaylist(const QString &id);
    Q_INVOKABLE QString duplicatePlaylist(const QString &id);
    Q_INVOKABLE int addToPlaylist(const QString &id, const QStringList &ids);
    Q_INVOKABLE void removeFromPlaylist(const QString &id, const QList<int> &positions);
    Q_INVOKABLE void movePlaylistItem(const QString &id, int from, int to);
    Q_INVOKABLE QString exportM3u(const QString &id);
    Q_INVOKABLE QString importM3u(const QString &pathOrUrl);
    Q_INVOKABLE QString saveSmartPlaylist(const QVariantMap &def);
    Q_INVOKABLE void deleteSmartPlaylist(const QString &id);
    Q_INVOKABLE void removeSongs(const QStringList &ids, bool deleteFiles);
    Q_INVOKABLE void editInfo(const QStringList &ids, const QVariantMap &fields);
    Q_INVOKABLE void setCover(const QStringList &ids, const QString &imagePathOrUrl);
    Q_INVOKABLE void setCoverData(const QStringList &ids, const QByteArray &data);
    Q_INVOKABLE QVariantList duplicates() const;
    Q_INVOKABLE QVariantList history(int limit = 200) const;
    Q_INVOKABLE QVariantMap replay(int year, int month) const;   // month 0 = the whole year
    Q_INVOKABLE QVariantMap stats() const;
    Q_INVOKABLE QStringList missingCoverIds() const;

    // ---- for the player
    void recordPlay(const QString &id, double seconds);
    void recordSkip(const QString &id);
    /// a downloaded file the app made: adds it right away with the tags it knows
    QString addDownloaded(const QString &path, const QVariantMap &meta, const QByteArray &cover);

signals:
    void changed();
    void foldersChanged();
    void playlistsChanged();
    void likesChanged();
    void scanningChanged();
    void songUpdated(const QString &id);
    void message(const QString &text);

private:
    void load();
    void saveSoon();
    void saveNow();
    void rebuild();
    void scan(const QStringList &roots, const QStringList &files);
    QString storeCover(const QByteArray &data, const QString &key);
    QString findFolderCover(const QString &dir, const QString &key);
    QString newId() const;

    QVector<Song> m_songs;
    QHash<QString, int> m_byId;
    QHash<QString, int> m_byPath;
    QVector<Album> m_albums;
    QHash<QString, int> m_albumIndex;
    QVector<Artist> m_artists;
    QVector<Playlist> m_playlists;
    QVector<SmartPlaylist> m_smart;
    QStringList m_folders;
    QVariantList m_history;   // [{id, t, s}] newest last
    int m_revision = 0;
    bool m_scanning = false;
    QString m_scanStatus;
    QTimer m_saveTimer, m_watchTimer;
    QFileSystemWatcher m_watcher;
    bool m_rescanQueued = false;
};
