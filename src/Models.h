// List models the pages show: songs (from any source, searched and sorted), albums and artists.
#pragma once
#include <QAbstractListModel>
#include <QStringList>
#include <QVector>
#include <QVariantMap>

class Library;

class SongListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY sortChanged)          // "" (source order), title, artist, album, added, plays, duration, year
    Q_PROPERTY(bool descending READ descending WRITE setDescending NOTIFY sortChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(double totalDuration READ totalDuration NOTIFY countChanged)
public:
    enum Roles { IdRole = Qt::UserRole + 1, TitleRole, ArtistRole, AlbumRole, AlbumKeyRole, ArtistKeyRole, DurationRole, CoverRole,
                 LikedRole, TrackRole, YearRole, GenreRole, PlaysRole, AddedRole, PathRole, DiscRole };
    explicit SongListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString source() const { return m_source; }
    void setSource(const QString &s);
    QString query() const { return m_query; }
    void setQuery(const QString &q);
    QString sort() const { return m_sort; }
    void setSort(const QString &s);
    bool descending() const { return m_desc; }
    void setDescending(bool d);
    int count() const { return m_rows.size(); }
    double totalDuration() const;

    Q_INVOKABLE QStringList ids() const;
    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE int indexOf(const QString &id) const;

signals:
    void sourceChanged();
    void queryChanged();
    void sortChanged();
    void countChanged();

private:
    void refresh();
    QString m_source = QStringLiteral("all"), m_query, m_sort;
    bool m_desc = false;
    QVector<int> m_rows;
};

class AlbumListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString artist READ artist WRITE setArtist NOTIFY changedProps)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY changedProps)
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY changedProps)   // title, artist, year, added
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Roles { KeyRole = Qt::UserRole + 1, TitleRole, ArtistRole, YearRole, CoverRole, CountRole, AddedRole, GenreRole };
    explicit AlbumListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString artist() const { return m_artist; }
    void setArtist(const QString &a) { if (a != m_artist) { m_artist = a; emit changedProps(); refresh(); } }
    QString query() const { return m_query; }
    void setQuery(const QString &q) { if (q != m_query) { m_query = q; emit changedProps(); refresh(); } }
    QString sort() const { return m_sort; }
    void setSort(const QString &s) { if (s != m_sort) { m_sort = s; emit changedProps(); refresh(); } }
    int count() const { return m_rows.size(); }
    Q_INVOKABLE QVariantMap get(int row) const;
signals:
    void changedProps();
    void countChanged();
private:
    void refresh();
    QString m_artist, m_query, m_sort = QStringLiteral("title");
    QVector<int> m_rows;
};

class ArtistListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY changedProps)
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY changedProps)   // name, count, plays, added
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Roles { NameRole = Qt::UserRole + 1, CoverRole, CountRole, AlbumsRole, PlaysRole };
    explicit ArtistListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString query() const { return m_query; }
    void setQuery(const QString &q) { if (q != m_query) { m_query = q; emit changedProps(); refresh(); } }
    QString sort() const { return m_sort; }
    void setSort(const QString &s) { if (s != m_sort) { m_sort = s; emit changedProps(); refresh(); } }
    int count() const { return m_rows.size(); }
signals:
    void changedProps();
    void countChanged();
private:
    void refresh();
    QString m_query, m_sort = QStringLiteral("name");
    QVector<int> m_rows;
};
