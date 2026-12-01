#include "Models.h"
#include "Library.h"

#include <algorithm>

static bool matches(const QString &key, const QStringList &words)
{
    for (const QString &w : words) if (!key.contains(w)) return false;
    return true;
}

static QStringList queryWords(const QString &q) { return q.toLower().split(' ', Qt::SkipEmptyParts); }

// ---------------------------------------------------------------- songs

SongListModel::SongListModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(Library::instance(), &Library::changed, this, &SongListModel::refresh);
    connect(Library::instance(), &Library::songUpdated, this, [this](const QString &id) {
        const int r = indexOf(id);
        if (r >= 0) emit dataChanged(index(r), index(r));
    });
    refresh();
}

int SongListModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_rows.size(); }

QHash<int, QByteArray> SongListModel::roleNames() const
{
    return {{IdRole, "songId"}, {TitleRole, "title"}, {ArtistRole, "artist"}, {AlbumRole, "album"}, {AlbumKeyRole, "albumKey"},
            {ArtistKeyRole, "artistKey"}, {DurationRole, "duration"}, {CoverRole, "cover"}, {LikedRole, "liked"}, {TrackRole, "track"},
            {YearRole, "year"}, {GenreRole, "genre"}, {PlaysRole, "plays"}, {AddedRole, "added"}, {PathRole, "path"}, {DiscRole, "disc"}};
}

QVariant SongListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size()) return {};
    const Library *lib = Library::instance();
    const int i = m_rows[index.row()];
    if (i >= lib->songs().size()) return {};
    const Song &s = lib->songs()[i];
    switch (role) {
    case IdRole: return s.id;
    case TitleRole: return s.title;
    case ArtistRole: return s.shownArtist();
    case AlbumRole: return s.shownAlbum();
    case AlbumKeyRole: return s.albumKey();
    case ArtistKeyRole: return s.artistKey();
    case DurationRole: return s.duration;
    case CoverRole: return lib->coverPath(s);
    case LikedRole: return s.liked > 0;
    case TrackRole: return s.track;
    case YearRole: return s.year;
    case GenreRole: return s.genre;
    case PlaysRole: return s.plays;
    case AddedRole: return s.added;
    case PathRole: return s.path;
    case DiscRole: return s.disc;
    }
    return {};
}

void SongListModel::setSource(const QString &s) { if (s != m_source) { m_source = s; emit sourceChanged(); refresh(); } }
void SongListModel::setQuery(const QString &q) { if (q != m_query) { m_query = q; emit queryChanged(); refresh(); } }
void SongListModel::setSort(const QString &s) { if (s != m_sort) { m_sort = s; emit sortChanged(); refresh(); } }
void SongListModel::setDescending(bool d) { if (d != m_desc) { m_desc = d; emit sortChanged(); refresh(); } }

void SongListModel::refresh()
{
    const Library *lib = Library::instance();
    QVector<int> rows = lib->indexesFor(m_source);
    const QStringList words = queryWords(m_query);
    if (!words.isEmpty()) {
        QVector<int> keep;
        for (int i : rows) if (matches(lib->songs()[i].searchKey, words)) keep << i;
        rows = keep;
    }
    if (!m_sort.isEmpty()) {
        const auto &S = lib->songs();
        auto cmp = [&](int a, int b) -> bool {
            const Song &x = S[a], &y = S[b];
            int c = 0;
            if (m_sort == QLatin1String("title")) c = x.title.localeAwareCompare(y.title);
            else if (m_sort == QLatin1String("artist")) { c = x.shownArtist().localeAwareCompare(y.shownArtist()); if (!c) c = x.album.localeAwareCompare(y.album); if (!c) c = x.track - y.track; }
            else if (m_sort == QLatin1String("album")) { c = x.shownAlbum().localeAwareCompare(y.shownAlbum()); if (!c) c = x.disc - y.disc; if (!c) c = x.track - y.track; }
            else if (m_sort == QLatin1String("added")) c = x.added < y.added ? -1 : x.added > y.added ? 1 : 0;
            else if (m_sort == QLatin1String("plays")) c = x.plays - y.plays;
            else if (m_sort == QLatin1String("duration")) c = x.duration < y.duration ? -1 : x.duration > y.duration ? 1 : 0;
            else if (m_sort == QLatin1String("year")) c = x.year.compare(y.year);
            else if (m_sort == QLatin1String("lastPlayed")) c = x.lastPlayed < y.lastPlayed ? -1 : x.lastPlayed > y.lastPlayed ? 1 : 0;
            return m_desc ? c > 0 : c < 0;
        };
        std::stable_sort(rows.begin(), rows.end(), cmp);
    }
    if (rows == m_rows) {
        if (!m_rows.isEmpty()) emit dataChanged(index(0), index(m_rows.size() - 1));
        return;
    }
    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}

double SongListModel::totalDuration() const
{
    double d = 0;
    for (int i : m_rows) d += Library::instance()->songs()[i].duration;
    return d;
}

QStringList SongListModel::ids() const
{
    QStringList out;
    out.reserve(m_rows.size());
    for (int i : m_rows) out << Library::instance()->songs()[i].id;
    return out;
}

QString SongListModel::idAt(int row) const { return row >= 0 && row < m_rows.size() ? Library::instance()->songs()[m_rows[row]].id : QString(); }
QVariantMap SongListModel::get(int row) const { return Library::instance()->get(idAt(row)); }

int SongListModel::indexOf(const QString &id) const
{
    const auto &S = Library::instance()->songs();
    for (int r = 0; r < m_rows.size(); ++r) if (S[m_rows[r]].id == id) return r;
    return -1;
}

// ---------------------------------------------------------------- albums

AlbumListModel::AlbumListModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(Library::instance(), &Library::changed, this, &AlbumListModel::refresh);
    refresh();
}

int AlbumListModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_rows.size(); }

QHash<int, QByteArray> AlbumListModel::roleNames() const
{
    return {{KeyRole, "albumKey"}, {TitleRole, "title"}, {ArtistRole, "artist"}, {YearRole, "year"}, {CoverRole, "cover"},
            {CountRole, "songCount"}, {AddedRole, "added"}, {GenreRole, "genre"}};
}

QVariant AlbumListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size()) return {};
    const auto &A = Library::instance()->albums();
    if (m_rows[index.row()] >= A.size()) return {};
    const Library::Album &a = A[m_rows[index.row()]];
    switch (role) {
    case KeyRole: return a.key;
    case TitleRole: return a.title;
    case ArtistRole: return a.artist;
    case YearRole: return a.year;
    case CoverRole: return a.cover;
    case CountRole: return a.count;
    case AddedRole: return a.added;
    case GenreRole: return a.genre;
    }
    return {};
}

QVariantMap AlbumListModel::get(int row) const
{
    if (row < 0 || row >= m_rows.size()) return {};
    return Library::instance()->albumInfo(Library::instance()->albums()[m_rows[row]].key);
}

void AlbumListModel::refresh()
{
    const auto &A = Library::instance()->albums();
    const QStringList words = queryWords(m_query);
    QVector<int> rows;
    for (int i = 0; i < A.size(); ++i) {
        if (!m_artist.isEmpty() && A[i].artist != m_artist) continue;
        if (!words.isEmpty() && !matches((A[i].title + ' ' + A[i].artist + ' ' + A[i].year).toLower(), words)) continue;
        rows << i;
    }
    std::stable_sort(rows.begin(), rows.end(), [&](int x, int y) {
        const auto &a = A[x], &b = A[y];
        if (m_sort == QLatin1String("artist")) { const int c = a.artist.localeAwareCompare(b.artist); return c ? c < 0 : a.year < b.year; }
        if (m_sort == QLatin1String("year")) return a.year > b.year;
        if (m_sort == QLatin1String("added")) return a.added > b.added;
        return a.title.localeAwareCompare(b.title) < 0;
    });
    if (rows == m_rows) { if (!rows.isEmpty()) emit dataChanged(index(0), index(rows.size() - 1)); return; }
    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}

// ---------------------------------------------------------------- artists

ArtistListModel::ArtistListModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(Library::instance(), &Library::changed, this, &ArtistListModel::refresh);
    refresh();
}

int ArtistListModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_rows.size(); }

QHash<int, QByteArray> ArtistListModel::roleNames() const
{
    return {{NameRole, "name"}, {CoverRole, "cover"}, {CountRole, "songCount"}, {AlbumsRole, "albumCount"}, {PlaysRole, "plays"}};
}

QVariant ArtistListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size()) return {};
    const auto &A = Library::instance()->artists();
    if (m_rows[index.row()] >= A.size()) return {};
    const Library::Artist &a = A[m_rows[index.row()]];
    switch (role) {
    case NameRole: return a.name;
    case CoverRole: return a.cover;
    case CountRole: return a.count;
    case AlbumsRole: return a.albums;
    case PlaysRole: return a.plays;
    }
    return {};
}

void ArtistListModel::refresh()
{
    const auto &A = Library::instance()->artists();
    const QStringList words = queryWords(m_query);
    QVector<int> rows;
    for (int i = 0; i < A.size(); ++i) if (words.isEmpty() || matches(A[i].name.toLower(), words)) rows << i;
    std::stable_sort(rows.begin(), rows.end(), [&](int x, int y) {
        const auto &a = A[x], &b = A[y];
        if (m_sort == QLatin1String("count")) return a.count > b.count;
        if (m_sort == QLatin1String("plays")) return a.plays > b.plays;
        if (m_sort == QLatin1String("added")) return a.added > b.added;
        return a.name.localeAwareCompare(b.name) < 0;
    });
    if (rows == m_rows) { if (!rows.isEmpty()) emit dataChanged(index(0), index(rows.size() - 1)); return; }
    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}
