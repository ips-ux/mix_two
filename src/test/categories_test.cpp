// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the Categories page: the categories of the first level, the
// values of a category level on a scratch library, the drill filter (one
// exact value per step) and how the track list joins it with the search text.

#include <gtest/gtest.h>

#include <QFile>
#include <QIcon>
#include <QImage>
#include <QHash>
#include <QListView>
#include <QSharedPointer>
#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <memory>
#include <vector>

#include "control/controlproxy.h"
#include "library/basetrackcache.h"
#include "library/categories/categoriesfeature.h"
#include "library/categories/categorieslist.h"
#include "library/categories/drillfilter.h"
#include "library/dao/tagdao.h"
#include "library/dao/trackschema.h"
#include "library/library_prefs.h"
#include "library/librarytablemodel.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/searchquery.h"
#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarsections.h"
#include "library/sidebar/sidebarpages.h"
#include "library/sidebarmodel.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "mixer/playerinfo.h"
#include "test/librarytest.h"
#include "track/track.h"
#include "widget/wdrillsidebar.h"

namespace {

QStringList valuesOf(const QList<CategoryValue>& values) {
    QStringList list;
    for (const auto& value : values) {
        list.append(value.value);
    }
    return list;
}

std::string str(const QStringList& list) {
    return list.join(QStringLiteral(" | ")).toStdString();
}

} // namespace

// A scratch library (deleted = mixxx_deleted):
//  #  artist        album           genre
//  1  Daft Punk     Discovery       House
//  2  Daft Punk     Homework        House
//  3  Air           Moon Safari     Downtempo
//  4  O"Neil Trio   Live "At Home"  Jazz
//  5  Kid 100%      Percent         House
//  6  Kid 1000      Thousand        Techno
//  7  (empty)       (empty)         House
//  8  Zed           Gone            Trance     (deleted)
//
// The number fields (slice 2; key = key_id, Lancelot in brackets):
//  #  key            bpm      rating  color             year
//  1  A minor (8A)   128.0    5       F870F8 Pink       1997
//  2  C major (8B)   127.6    3       FF0000 (-> Red)   2001-05-04
//  3  A minor (8A)   127.996  0       NULL              ''
//  4  NULL           0        NULL    F80900 Red        NULL
//  5  G# minor (1A)  90.0     5       NULL              1997
//  6  B major (1B)   174.5    1       1EE000 Green      2010
//  7  0 (invalid)    NULL     3       000000 (black)    abc
//  8  E minor (9A)   140.0    4       9808F8 Purple     1980   (deleted)
class CategoriesTest : public LibraryTest {
  protected:
    void SetUp() override {
        LibraryTest::SetUp();
        // The track list model needs the player information.
        m_pCrossfader = std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[Master]"), QStringLiteral("crossfader")));
        for (const char* key : {"num_decks", "num_samplers", "num_preview_decks"}) {
            m_appControls.push_back(std::make_unique<ControlObject>(
                    ConfigKey(QStringLiteral("[App]"), QString::fromLatin1(key))));
        }
        PlayerInfo::create();
        connectTrackSource();
        m_ids.append(makeTrack(1, "Daft Punk", "Discovery", "House"));
        m_ids.append(makeTrack(2, "Daft Punk", "Homework", "House"));
        m_ids.append(makeTrack(3, "Air", "Moon Safari", "Downtempo"));
        m_ids.append(makeTrack(4, "O\"Neil Trio", "Live \"At Home\"", "Jazz"));
        m_ids.append(makeTrack(5, "Kid 100%", "Percent", "House"));
        m_ids.append(makeTrack(6, "Kid 1000", "Thousand", "Techno"));
        m_ids.append(makeTrack(7, "", "", "House"));
        m_ids.append(makeTrack(8, "Zed", "Gone", "Trance"));
        using namespace mixxx::track::io::key;
        setNumbers(1, int(A_MINOR), 128.0, 5, 0xF870F8, QStringLiteral("1997"));
        setNumbers(2, int(C_MAJOR), 127.6, 3, 0xFF0000, QStringLiteral("2001-05-04"));
        setNumbers(3, int(A_MINOR), 127.996, 0, QVariant(), QStringLiteral(""));
        setNumbers(4, QVariant(), 0.0, QVariant(), 0xF80900, QVariant());
        setNumbers(5, int(G_SHARP_MINOR), 90.0, 5, QVariant(), QStringLiteral("1997"));
        setNumbers(6, int(B_MAJOR), 174.5, 1, 0x1EE000, QStringLiteral("2010"));
        setNumbers(7, int(INVALID), QVariant(), 3, 0x000000, QStringLiteral("abc"));
        setNumbers(8, int(E_MINOR), 140.0, 4, 0x9808F8, QStringLiteral("1980"));
        QSqlQuery query(database());
        ASSERT_TRUE(query.exec(QStringLiteral("UPDATE library SET mixxx_deleted=1 WHERE id=%1")
                                       .arg(id(8).toString())))
                << query.lastError().text().toStdString();
    }

    void TearDown() override {
        internalCollection()->disconnectTrackSource();
        m_pTrackSource.reset();
        PlayerInfo::destroy();
        m_appControls.clear();
        m_pCrossfader.reset();
        LibraryTest::TearDown();
    }

    QSqlDatabase database() const {
        return internalCollection()->database();
    }

    /// The track ID of the table row number `n` (1-based).
    TrackId id(int n) const {
        return m_ids.value(n - 1);
    }

    QList<TrackId> ids(std::initializer_list<int> numbers) const {
        QList<TrackId> list;
        for (int n : numbers) {
            list.append(id(n));
        }
        std::sort(list.begin(), list.end());
        return list;
    }

    /// The track source as the library window makes it (no deleted filter:
    /// the view is the plain library table).
    void connectTrackSource() {
        const QStringList columns = {
                LIBRARYTABLE_ID,
                LIBRARYTABLE_ARTIST,
                LIBRARYTABLE_ALBUM,
                LIBRARYTABLE_ALBUMARTIST,
                LIBRARYTABLE_TITLE,
                LIBRARYTABLE_GENRE,
                LIBRARYTABLE_COMMENT,
                LIBRARYTABLE_GROUPING,
                LIBRARYTABLE_YEAR,
                LIBRARYTABLE_RATING,
                LIBRARYTABLE_KEY,
                LIBRARYTABLE_KEY_ID,
                LIBRARYTABLE_BPM,
                LIBRARYTABLE_COLOR,
                // Slice 4: the record label, as in the library's columns.
                LIBRARYTABLE_LABEL,
                LIBRARYTABLE_MIXXXDELETED,
                TRACKLOCATIONSTABLE_LOCATION,
                TRACKLOCATIONSTABLE_FSDELETED};
        const QStringList searchColumns = {
                LIBRARYTABLE_ARTIST,
                LIBRARYTABLE_ALBUM,
                LIBRARYTABLE_ALBUMARTIST,
                TRACKLOCATIONSTABLE_LOCATION,
                LIBRARYTABLE_TITLE,
                LIBRARYTABLE_GENRE};
        QStringList qualified;
        for (const auto& column : columns) {
            qualified.append(mixxx::trackschema::tableForColumn(column) +
                    QLatin1Char('.') + column);
        }
        QSqlQuery query(database());
        const QString tableName = QStringLiteral("categories_cache_view");
        ASSERT_TRUE(query.exec(QStringLiteral(
                "CREATE TEMPORARY VIEW IF NOT EXISTS %1 AS SELECT %2 FROM library "
                "INNER JOIN track_locations ON library.location = track_locations.id")
                                       .arg(tableName, qualified.join(","))));
        m_pTrackSource = QSharedPointer<BaseTrackCache>(new BaseTrackCache(internalCollection(),
                tableName,
                LIBRARYTABLE_ID,
                columns,
                searchColumns,
                true));
        internalCollection()->connectTrackSource(m_pTrackSource);
    }

    TrackId makeTrack(int n, const QString& artist, const QString& album, const QString& genre) {
        const QString target = getTestDataDir().filePath(QStringLiteral("c%1.wav").arg(n));
        EXPECT_TRUE(QFile::copy(getTestDir().filePath(QStringLiteral("sine-30.wav")), target));
        TrackId trackId;
        {
            const TrackPointer pTrack = getOrAddTrackByLocation(target);
            EXPECT_TRUE(pTrack);
            if (pTrack) {
                trackId = pTrack->getId();
            }
        }
        // The track is saved when its last pointer goes; the fields are
        // written after that, so nothing writes over them.
        QSqlQuery query(database());
        query.prepare(QStringLiteral(
                "UPDATE library SET artist=:artist, album=:album, genre=:genre "
                "WHERE id=:id"));
        query.bindValue(QStringLiteral(":artist"), artist);
        query.bindValue(QStringLiteral(":album"), album);
        query.bindValue(QStringLiteral(":genre"), genre);
        query.bindValue(QStringLiteral(":id"), trackId.toVariant());
        EXPECT_TRUE(query.exec()) << query.lastError().text().toStdString();
        return trackId;
    }

    /// Writes the number fields of track `n` (a null QVariant = NULL). The
    /// key text is the traditional name of the key ID.
    void setNumbers(int n,
            const QVariant& keyId,
            const QVariant& bpm,
            const QVariant& rating,
            const QVariant& color,
            const QVariant& year) {
        // The track in memory gets the key and the BPM as the analyser
        // gives them (the keys blob and the beat grid: the app loads a
        // track's key and BPM from them, not from key_id and bpm). It is
        // saved when its pointer goes; the exact columns are written after.
        {
            const TrackPointer pTrack = trackCollectionManager()->getTrackById(id(n));
            ASSERT_TRUE(pTrack) << n;
            if (!keyId.isNull() && keyId.toInt() > 0) {
                pTrack->setKey(static_cast<mixxx::track::io::key::ChromaticKey>(keyId.toInt()),
                        mixxx::track::io::key::USER);
            }
            if (!bpm.isNull() && bpm.toDouble() > 0) {
                pTrack->trySetBpm(bpm.toDouble());
            }
        }
        QVariant keyText;
        if (!keyId.isNull() && keyId.toInt() > 0) {
            keyText = KeyUtils::keyToString(
                    static_cast<mixxx::track::io::key::ChromaticKey>(keyId.toInt()),
                    KeyUtils::KeyNotation::Traditional);
        }
        QSqlQuery query(database());
        query.prepare(QStringLiteral(
                "UPDATE library SET key=:key, key_id=:keyId, bpm=:bpm, rating=:rating, "
                "color=:color, year=:year WHERE id=:id"));
        query.bindValue(QStringLiteral(":key"), keyText);
        query.bindValue(QStringLiteral(":keyId"), keyId);
        query.bindValue(QStringLiteral(":bpm"), bpm);
        query.bindValue(QStringLiteral(":rating"), rating);
        query.bindValue(QStringLiteral(":color"), color);
        query.bindValue(QStringLiteral(":year"), year);
        query.bindValue(QStringLiteral(":id"), id(n).toVariant());
        EXPECT_TRUE(query.exec()) << query.lastError().text().toStdString();
    }

    /// The track IDs that the track source gives for the search text and
    /// the drill filter, sorted. Without `drill` the call is the old one.
    QList<TrackId> filtered(const QString& search,
            const DrillFilter* pDrill = nullptr) const {
        QSet<TrackId> all;
        for (const auto& trackId : m_ids) {
            all.insert(trackId);
        }
        QHash<TrackId, int> order;
        if (pDrill) {
            m_pTrackSource->filterAndSort(
                    all, search, QString(), QString(), {}, 0, &order, *pDrill);
        } else {
            m_pTrackSource->filterAndSort(all, search, QString(), QString(), {}, 0, &order);
        }
        QList<TrackId> list;
        for (auto it = order.constBegin(); it != order.constEnd(); ++it) {
            if (it.value() >= 0) {
                list.append(it.key());
            }
        }
        std::sort(list.begin(), list.end());
        return list;
    }

    QList<TrackId> filtered(const QString& search, const DrillFilter& drill) const {
        return filtered(search, &drill);
    }

    /// The tracks of the library (not deleted) that match the node, by the
    /// SQL of the node and by match() on each track.
    void expectSqlAndMatchGive(const DrillFilter& drill, const QList<TrackId>& expected) {
        const std::unique_ptr<QueryNode> pNode = drillFilterNode(drill, database());
        ASSERT_TRUE(pNode);
        const QString sql = pNode->toSql();
        EXPECT_FALSE(sql.isEmpty());
        QSqlQuery query(database());
        ASSERT_TRUE(query.exec(QStringLiteral(
                "SELECT library.id FROM library WHERE mixxx_deleted=0 AND (%1)")
                                       .arg(sql.isEmpty() ? QStringLiteral("1") : sql)))
                << query.lastError().text().toStdString() << " SQL: " << sql.toStdString();
        QList<TrackId> bySql;
        while (query.next()) {
            bySql.append(TrackId(query.value(0)));
        }
        std::sort(bySql.begin(), bySql.end());
        EXPECT_EQ(expected, bySql) << "SQL: " << sql.toStdString();

        QList<TrackId> byMatch;
        for (int n = 1; n <= 7; ++n) {
            const TrackPointer pTrack = trackCollectionManager()->getTrackById(id(n));
            ASSERT_TRUE(pTrack) << n;
            if (pNode->match(pTrack)) {
                byMatch.append(id(n));
            }
        }
        std::sort(byMatch.begin(), byMatch.end());
        EXPECT_EQ(expected, byMatch);
    }

    std::unique_ptr<ControlObject> m_pCrossfader;
    std::vector<std::unique_ptr<ControlObject>> m_appControls;
    QSharedPointer<BaseTrackCache> m_pTrackSource;
    QList<TrackId> m_ids;
};

// ---------------------------------------------------------------------------
// The values of a category level

using CategoriesValuesTest = CategoriesTest;

TEST_F(CategoriesValuesTest, ArtistsAreDistinctSortedWithoutCaseAndNoneComesLast) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Artist);
    const QStringList expected = {
            "Air", "Daft Punk", "Kid 100%", "Kid 1000", "O\"Neil Trio", ""};
    EXPECT_EQ(expected, valuesOf(values)) << str(valuesOf(values));
}

TEST_F(CategoriesValuesTest, EachValueHasItsTrackCountWithoutDeletedTracks) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Genre);
    ASSERT_EQ(QStringList({"Downtempo", "House", "Jazz", "Techno"}), valuesOf(values))
            << str(valuesOf(values));
    EXPECT_EQ(1, values[0].trackCount);
    EXPECT_EQ(4, values[1].trackCount);
    EXPECT_EQ(1, values[2].trackCount);
    EXPECT_EQ(1, values[3].trackCount);
}

TEST_F(CategoriesValuesTest, AlbumsKeepAQuoteInTheValue) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Album);
    const QStringList expected = {"Discovery",
            "Homework",
            "Live \"At Home\"",
            "Moon Safari",
            "Percent",
            "Thousand",
            ""};
    EXPECT_EQ(expected, valuesOf(values)) << str(valuesOf(values));
}

TEST_F(CategoriesValuesTest, ThePathSoFarLimitsTheValues) {
    const QList<CategoryValue> albums = categoryValues(database(),
            CategoryField::Album,
            DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk")));
    EXPECT_EQ(QStringList({"Discovery", "Homework"}), valuesOf(albums)) << str(valuesOf(albums));

    const QList<CategoryValue> artists = categoryValues(database(),
            CategoryField::Artist,
            DrillFilter().append(CategoryField::Genre, QStringLiteral("House")));
    EXPECT_EQ(QStringList({"Daft Punk", "Kid 100%", ""}), valuesOf(artists))
            << str(valuesOf(artists));
    ASSERT_EQ(3, artists.size());
    EXPECT_EQ(2, artists[0].trackCount);
}

// ---------------------------------------------------------------------------
// Slice 2: the values of the number categories (Key, BPM, Rating, Colour,
// Year). The value is the number as text; the empty value is "(none)".

namespace {

QList<int> countsOf(const QList<CategoryValue>& values) {
    QList<int> list;
    for (const auto& value : values) {
        list.append(value.trackCount);
    }
    return list;
}

/// `n` full stars, then empty stars up to five.
QString stars(int n) {
    return QString(n, QChar(0x2605)) + QString(5 - n, QChar(0x2606));
}

QStringList labelsOf(CategoryField field,
        const QList<CategoryValue>& values,
        KeyUtils::KeyNotation notation) {
    QStringList list;
    for (const auto& value : values) {
        list.append(categoryValueLabel(field, value.value, notation));
    }
    return list;
}

} // namespace

TEST_F(CategoriesValuesTest, KeysAreKeyIdsInTheLancelotWheelOrder) {
    const QList<CategoryValue> values = categoryValues(
            database(), CategoryField::Key, DrillFilter(), KeyUtils::KeyNotation::Lancelot);
    // 1A = G# minor (21), 1B = B major (12), 8A = A minor (22), 8B = C major (1);
    // no key and the invalid key 0 are "(none)".
    EXPECT_EQ(QStringList({"21", "12", "22", "1", ""}), valuesOf(values))
            << str(valuesOf(values));
    EXPECT_EQ(QList<int>({1, 1, 2, 1, 2}), countsOf(values));
    EXPECT_EQ(QStringList({"1A", "1B", "8A", "8B", "(none)"}),
            labelsOf(CategoryField::Key, values, KeyUtils::KeyNotation::Lancelot));
}

TEST_F(CategoriesValuesTest, KeysFollowTheOpenKeyWheelWithOpenKeyNotation) {
    const QList<CategoryValue> values = categoryValues(
            database(), CategoryField::Key, DrillFilter(), KeyUtils::KeyNotation::OpenKey);
    // 1d = C major, 1m = A minor, 6d = B major, 6m = G# minor.
    EXPECT_EQ(QStringList({"1", "22", "12", "21", ""}), valuesOf(values))
            << str(valuesOf(values));
    EXPECT_EQ(QStringList({"1d", "1m", "6d", "6m", "(none)"}),
            labelsOf(CategoryField::Key, values, KeyUtils::KeyNotation::OpenKey));
}

TEST_F(CategoriesValuesTest, BpmIsTheWholeNumberOfTheBpmInHundredthsLowestFirst) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Bpm);
    // 127.6 is in 127 (the whole part, not rounded up); 127.996 shows as
    // 128.00 and is in 128; BPM 0 and no BPM are "(none)"; 90 before 127
    // (by number, not by text).
    EXPECT_EQ(QStringList({"90", "127", "128", "174", ""}), valuesOf(values))
            << str(valuesOf(values));
    EXPECT_EQ(QList<int>({1, 1, 2, 1, 2}), countsOf(values));
    EXPECT_EQ(QStringList({"90", "127", "128", "174", "(none)"}),
            labelsOf(CategoryField::Bpm, values, KeyUtils::KeyNotation::OpenKey));
}

TEST_F(CategoriesValuesTest, RatingsShowAsStarsMostStarsFirst) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Rating);
    // Rating 0 and no rating are "(none)"; the deleted track (4 stars) is out.
    EXPECT_EQ(QStringList({"5", "3", "1", ""}), valuesOf(values)) << str(valuesOf(values));
    EXPECT_EQ(QList<int>({2, 2, 1, 2}), countsOf(values));
    EXPECT_EQ(QStringList({stars(5), stars(3), stars(1), QStringLiteral("(none)")}),
            labelsOf(CategoryField::Rating, values, KeyUtils::KeyNotation::OpenKey));
}

TEST_F(CategoriesValuesTest, ColoursAreTheRekordboxColoursByIdThenNone) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Colour);
    // FF0000 and F80900 are both nearest to Red (2); black and no colour are
    // "(none)".
    EXPECT_EQ(QStringList({"1", "2", "5", ""}), valuesOf(values)) << str(valuesOf(values));
    EXPECT_EQ(QList<int>({1, 2, 1, 3}), countsOf(values));
    EXPECT_EQ(QStringList({"Pink", "Red", "Green", "(none)"}),
            labelsOf(CategoryField::Colour, values, KeyUtils::KeyNotation::OpenKey));
    EXPECT_EQ(QStringList({"Pink", "Red", "Orange", "Yellow", "Green", "Aqua", "Blue", "Purple"}),
            QStringList({categoryValueLabel(CategoryField::Colour, QStringLiteral("1")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("2")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("3")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("4")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("5")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("6")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("7")),
                    categoryValueLabel(CategoryField::Colour, QStringLiteral("8"))}));
}

TEST_F(CategoriesValuesTest, YearsAreTheFirstFourDigitsLowestFirst) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Year);
    // "2001-05-04" is in 2001; empty, NULL and "abc" are "(none)".
    EXPECT_EQ(QStringList({"1997", "2001", "2010", ""}), valuesOf(values))
            << str(valuesOf(values));
    EXPECT_EQ(QList<int>({2, 1, 1, 3}), countsOf(values));
}

TEST_F(CategoriesValuesTest, ANumberLevelBelowAPathHasOnlyTheValuesOfThePath) {
    const QList<CategoryValue> values = categoryValues(database(),
            CategoryField::Bpm,
            DrillFilter().append(CategoryField::Genre, QStringLiteral("House")));
    // House = tracks 1, 2, 5, 7.
    EXPECT_EQ(QStringList({"90", "127", "128", ""}), valuesOf(values)) << str(valuesOf(values));
}

// ---------------------------------------------------------------------------
// The drill filter

using CategoriesDrillFilterTest = CategoriesTest;

TEST_F(CategoriesDrillFilterTest, StepsCompareByFieldAndValue) {
    DrillFilter a;
    EXPECT_TRUE(a.isEmpty());
    a.append(CategoryField::Artist, QStringLiteral("Air"));
    DrillFilter b;
    b.append(CategoryField::Artist, QStringLiteral("Air"));
    EXPECT_EQ(a, b);
    b.append(CategoryField::Album, QStringLiteral("Moon Safari"));
    EXPECT_NE(a, b);
    EXPECT_EQ(2, b.steps().size());
    EXPECT_EQ(QStringLiteral("artist"), categoryColumn(CategoryField::Artist));
    EXPECT_EQ(QStringLiteral("album"), categoryColumn(CategoryField::Album));
    EXPECT_EQ(QStringLiteral("genre"), categoryColumn(CategoryField::Genre));
}

TEST_F(CategoriesDrillFilterTest, AnArtistMatchesOnlyThatExactArtist) {
    expectSqlAndMatchGive(
            DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk")),
            ids({1, 2}));
}

TEST_F(CategoriesDrillFilterTest, AValueWithAQuoteMatches) {
    expectSqlAndMatchGive(
            DrillFilter().append(CategoryField::Artist, QStringLiteral("O\"Neil Trio")),
            ids({4}));
    expectSqlAndMatchGive(
            DrillFilter().append(CategoryField::Album, QStringLiteral("Live \"At Home\"")),
            ids({4}));
}

TEST_F(CategoriesDrillFilterTest, APercentSignIsNotAWildcard) {
    expectSqlAndMatchGive(
            DrillFilter().append(CategoryField::Artist, QStringLiteral("Kid 100%")),
            ids({5}));
}

TEST_F(CategoriesDrillFilterTest, AnEmptyValueMatchesTracksWithNoValue) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Artist, QString()), ids({7}));
}

TEST_F(CategoriesDrillFilterTest, TwoStepsMustBothMatch) {
    expectSqlAndMatchGive(DrillFilter()
                                  .append(CategoryField::Genre, QStringLiteral("House"))
                                  .append(CategoryField::Artist, QStringLiteral("Daft Punk"))
                                  .append(CategoryField::Album, QStringLiteral("Homework")),
            ids({2}));
}

TEST_F(CategoriesDrillFilterTest, TheNumberFieldsHaveTheirColumns) {
    EXPECT_EQ(QStringLiteral("key_id"), categoryColumn(CategoryField::Key));
    EXPECT_EQ(QStringLiteral("bpm"), categoryColumn(CategoryField::Bpm));
    EXPECT_EQ(QStringLiteral("rating"), categoryColumn(CategoryField::Rating));
    EXPECT_EQ(QStringLiteral("color"), categoryColumn(CategoryField::Colour));
    EXPECT_EQ(QStringLiteral("year"), categoryColumn(CategoryField::Year));
}

TEST_F(CategoriesDrillFilterTest, AKeyMatchesOnlyThatKeyNotItsNeighbours) {
    // C major (8B) is next to A minor (8A) on the wheel: not matched.
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Key, QStringLiteral("22")),
            ids({1, 3}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Key, QStringLiteral("1")),
            ids({2}));
}

TEST_F(CategoriesDrillFilterTest, NoKeyMatchesANullAndTheInvalidKey) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Key, QString()), ids({4, 7}));
}

TEST_F(CategoriesDrillFilterTest, AWholeBpmMatchesItsHundredthsRange) {
    // 127.6 in 127; 128.0 and 127.996 (128.00) in 128, not in 127.
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Bpm, QStringLiteral("127")),
            ids({2}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Bpm, QStringLiteral("128")),
            ids({1, 3}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Bpm, QStringLiteral("174")),
            ids({6}));
}

TEST_F(CategoriesDrillFilterTest, NoBpmMatchesBpmZeroAndNull) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Bpm, QString()), ids({4, 7}));
}

TEST_F(CategoriesDrillFilterTest, ARatingMatchesThoseStarsAndNoneMatchesZeroAndNull) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Rating, QStringLiteral("5")),
            ids({1, 5}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Rating, QString()), ids({3, 4}));
}

TEST_F(CategoriesDrillFilterTest, AColourMatchesEveryRgbNearestToIt) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Colour, QStringLiteral("2")),
            ids({2, 4}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Colour, QStringLiteral("1")),
            ids({1}));
}

TEST_F(CategoriesDrillFilterTest, NoColourMatchesNullAndBlack) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Colour, QString()), ids({3, 5, 7}));
}

TEST_F(CategoriesDrillFilterTest, AYearMatchesTheFirstFourDigits) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Year, QStringLiteral("1997")),
            ids({1, 5}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Year, QStringLiteral("2001")),
            ids({2}));
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Year, QString()), ids({3, 4, 7}));
}

TEST_F(CategoriesDrillFilterTest, ATextStepAndANumberStepMustBothMatch) {
    expectSqlAndMatchGive(DrillFilter()
                                  .append(CategoryField::Genre, QStringLiteral("House"))
                                  .append(CategoryField::Rating, QStringLiteral("5")),
            ids({1, 5}));
    expectSqlAndMatchGive(DrillFilter()
                                  .append(CategoryField::Genre, QStringLiteral("House"))
                                  .append(CategoryField::Bpm, QStringLiteral("128")),
            ids({1}));
}

// ---------------------------------------------------------------------------
// The track source: the drill filter AND the search text

using CategoriesTrackCacheTest = CategoriesTest;

TEST_F(CategoriesTrackCacheTest, AnEmptyDrillFilterChangesNothing) {
    for (const QString& search : {QString(),
                 QStringLiteral("house"),
                 QStringLiteral("daft"),
                 QStringLiteral("artist:\"Air\""),
                 QStringLiteral("-punk"),
                 QStringLiteral("kid | air")}) {
        EXPECT_EQ(filtered(search), filtered(search, DrillFilter())) << search.toStdString();
    }
}

TEST_F(CategoriesTrackCacheTest, ADrillFilterLimitsTheTracks) {
    EXPECT_EQ(ids({1, 2}),
            filtered(QString(),
                    DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk"))));
    EXPECT_EQ(ids({4}),
            filtered(QString(),
                    DrillFilter().append(CategoryField::Artist, QStringLiteral("O\"Neil Trio"))));
}

TEST_F(CategoriesTrackCacheTest, TheSearchTextNarrowsTheDrillFilter) {
    const DrillFilter house = DrillFilter().append(CategoryField::Genre, QStringLiteral("House"));
    ASSERT_EQ(ids({1, 2, 5, 7}), filtered(QString(), house));

    EXPECT_EQ(ids({1}), filtered(QStringLiteral("discovery"), house));
    EXPECT_EQ(ids({5}), filtered(QStringLiteral("kid"), house));
    EXPECT_EQ(QList<TrackId>(), filtered(QStringLiteral("air"), house));
}

TEST_F(CategoriesTrackCacheTest, ATrackChangedInMemoryIsMatchedByItsNewValue) {
    const TrackPointer pAir = trackCollectionManager()->getTrackById(id(3));
    ASSERT_TRUE(pAir);
    pAir->setArtist(QStringLiteral("Daft Punk"));

    EXPECT_EQ(ids({1, 2, 3}),
            filtered(QString(),
                    DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk"))));
    EXPECT_EQ(QList<TrackId>(),
            filtered(QString(),
                    DrillFilter().append(CategoryField::Artist, QStringLiteral("Air"))));
}

TEST_F(CategoriesTrackCacheTest, ANumberStepAndTheSearchTextJoin) {
    const DrillFilter bpm128 = DrillFilter().append(CategoryField::Bpm, QStringLiteral("128"));
    ASSERT_EQ(ids({1, 3}), filtered(QString(), bpm128));
    EXPECT_EQ(ids({1}), filtered(QStringLiteral("daft"), bpm128));
}

TEST_F(CategoriesTrackCacheTest, ATrackWithANewColourInMemoryIsMatchedByIt) {
    const TrackPointer pAir = trackCollectionManager()->getTrackById(id(3));
    ASSERT_TRUE(pAir);
    pAir->setColor(mixxx::RgbColor::optional(mixxx::RgbColor::code_t{0xF870F8}));

    EXPECT_EQ(ids({1, 3}),
            filtered(QString(), DrillFilter().append(CategoryField::Colour, QStringLiteral("1"))));
    EXPECT_EQ(ids({5, 7}),
            filtered(QString(), DrillFilter().append(CategoryField::Colour, QString())));
}

TEST_F(CategoriesTrackCacheTest, TheLibraryTableModelUsesItsDrillFilter) {
    LibraryTableModel model(nullptr, trackCollectionManager(), "mixxx.db.model.test_categories");
    model.setTableModel();
    model.select();
    ASSERT_EQ(7, model.rowCount());

    const DrillFilter daftPunk =
            DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk"));
    model.setDrillFilter(daftPunk);
    EXPECT_EQ(daftPunk, model.drillFilter());
    model.select();
    EXPECT_EQ(2, model.rowCount());

    model.setSearch(QStringLiteral("homework"));
    model.select();
    EXPECT_EQ(1, model.rowCount());

    model.setSearch(QString());
    model.setDrillFilter(DrillFilter());
    model.select();
    EXPECT_EQ(7, model.rowCount());
}

// ---------------------------------------------------------------------------
// The Categories feature and its sidebar model

class CategoriesFeatureTest : public CategoriesTest {
  protected:
    void SetUp() override {
        CategoriesTest::SetUp();
        m_pConfig = UserSettingsPointer(new UserSettings(QString()));
        // The DJ's key notation (the Library makes this control in the app).
        // The test library may have made the control already.
        if (!ControlObject::exists(mixxx::library::prefs::kKeyNotationConfigKey)) {
            m_pKeyNotationControl = std::make_unique<ControlObject>(
                    mixxx::library::prefs::kKeyNotationConfigKey);
        }
        m_pKeyNotation = std::make_unique<ControlProxy>(
                mixxx::library::prefs::kKeyNotationConfigKey);
        m_oldKeyNotation = m_pKeyNotation->get();
        m_pKeyNotation->set(static_cast<double>(KeyUtils::KeyNotation::Lancelot));
        m_pFeature = std::make_unique<CategoriesFeature>(nullptr, m_pConfig, database());
    }

    void TearDown() override {
        m_pFeature.reset();
        m_pKeyNotation->set(m_oldKeyNotation);
        m_pKeyNotation.reset();
        m_pKeyNotationControl.reset();
        CategoriesTest::TearDown();
    }

    QStringList childData(const QModelIndex& parent) const {
        QStringList data;
        for (int row = 0; row < model()->rowCount(parent); ++row) {
            data.append(model()->index(row, 0, parent).data(TreeItemModel::kDataRole).toString());
        }
        return data;
    }

    QAbstractItemModel* model() const {
        return m_pFeature->sidebarModel();
    }

    QModelIndex child(const QModelIndex& parent, const QString& label) const {
        for (int row = 0; row < model()->rowCount(parent); ++row) {
            const QModelIndex index = model()->index(row, 0, parent);
            if (index.data(Qt::DisplayRole).toString() == label) {
                return index;
            }
        }
        return QModelIndex();
    }

    /// The item at the end of `labels`; each step is activated first, as a
    /// click in the sidebar does, so that the feature makes its children.
    QModelIndex open(const QStringList& labels) {
        QModelIndex parent;
        for (const QString& label : labels) {
            const QModelIndex index = child(parent, label);
            if (!index.isValid()) {
                ADD_FAILURE() << "no item " << label.toStdString() << " below "
                              << parent.data(Qt::DisplayRole).toString().toStdString();
                return QModelIndex();
            }
            m_pFeature->activateChild(index);
            parent = child(parent, label);
        }
        return parent;
    }

    QStringList childLabels(const QModelIndex& parent) const {
        QStringList labels;
        for (int row = 0; row < model()->rowCount(parent); ++row) {
            labels.append(model()->index(row, 0, parent).data(Qt::DisplayRole).toString());
        }
        return labels;
    }

    UserSettingsPointer m_pConfig;
    std::unique_ptr<ControlObject> m_pKeyNotationControl;
    std::unique_ptr<ControlProxy> m_pKeyNotation;
    double m_oldKeyNotation = 0;
    std::unique_ptr<CategoriesFeature> m_pFeature;
};

// Categories slice 3: By Tag (Classic) and By Tag move to
// the top of the list and are enabled.
TEST_F(CategoriesFeatureTest, TheEntriesAreByTagClassicByTagArtistAlbumGenreThenTheLaterOnes) {
    const QList<CategoriesFeature::Entry> entries = CategoriesFeature::entries();
    QStringList keys;
    QStringList labels;
    QStringList enabled;
    for (const auto& entry : entries) {
        keys.append(entry.key);
        labels.append(entry.label);
        if (entry.enabled) {
            enabled.append(entry.key);
        }
    }
    EXPECT_EQ(QStringList({"bytagclassic",
                      "bytag",
                      "artist",
                      "album",
                      "genre",
                      "key",
                      "bpm",
                      "rating",
                      "colour",
                      "year",
                      "label"}),
            keys);
    EXPECT_EQ(QStringList({"By Tag (Classic)",
                      "By Tag",
                      "Artist",
                      "Album",
                      "Genre",
                      "Key",
                      "BPM",
                      "Rating",
                      "Colour",
                      "Year",
                      "Label"}),
            labels);
    // Slice 4: every category, Label too.
    EXPECT_EQ(QStringList({"bytagclassic",
                      "bytag",
                      "artist",
                      "album",
                      "genre",
                      "key",
                      "bpm",
                      "rating",
                      "colour",
                      "year",
                      "label"}),
            enabled);
}

TEST_F(CategoriesFeatureTest, TheSidebarModelShowsAndEnablesEveryEntry) {
    ASSERT_EQ(11, model()->rowCount());
    EXPECT_EQ(QStringList({"By Tag (Classic)",
                      "By Tag",
                      "Artist",
                      "Album",
                      "Genre",
                      "Key",
                      "BPM",
                      "Rating",
                      "Colour",
                      "Year",
                      "Label"}),
            childLabels(QModelIndex()));
    for (int row = 0; row < model()->rowCount(); ++row) {
        const QModelIndex index = model()->index(row, 0);
        EXPECT_TRUE(model()->flags(index) & Qt::ItemIsEnabled)
                << index.data().toString().toStdString();
    }
    EXPECT_EQ(QStringLiteral("bytagclassic"), model()->index(0, 0).data(TreeItemModel::kDataRole));
}

TEST_F(CategoriesFeatureTest, TheLibrarySidebarModelEnablesEveryCategory) {
    SidebarModel sidebar;
    sidebar.addLibraryFeature(m_pFeature.get());
    const QModelIndex featureIndex = sidebar.index(0, 0);
    ASSERT_TRUE(featureIndex.isValid());
    ASSERT_EQ(11, sidebar.rowCount(featureIndex));
    EXPECT_TRUE(sidebar.flags(sidebar.index(0, 0, featureIndex)) & Qt::ItemIsEnabled);
    // Every category is enabled.
    for (int row = 0; row < sidebar.rowCount(featureIndex); ++row) {
        EXPECT_TRUE(sidebar.flags(sidebar.index(row, 0, featureIndex)) & Qt::ItemIsEnabled) << row;
    }
}

TEST_F(CategoriesFeatureTest, SelectingCategoriesShowsTheEditor) {
    QSignalSpy views(m_pFeature.get(), &LibraryFeature::switchToView);
    QSignalSpy searchOff(m_pFeature.get(), &LibraryFeature::disableSearch);

    m_pFeature->activate();

    ASSERT_EQ(1, views.count());
    EXPECT_EQ(QStringLiteral("TAGSEDITOR"), views[0][0].toString());
    EXPECT_EQ(CategoriesFeature::kEditorViewName, views[0][0].toString());
    EXPECT_EQ(1, searchOff.count());
}

TEST_F(CategoriesFeatureTest, PickingArtistListsTheArtistsOfTheLibrary) {
    const QModelIndex artist = open({"Artist"});
    ASSERT_TRUE(artist.isValid());

    EXPECT_EQ(QStringList({"Air", "Daft Punk", "Kid 100%", "Kid 1000", "O\"Neil Trio", "(none)"}),
            childLabels(artist));
    EXPECT_TRUE(m_pFeature->drillFilterOf(artist).isEmpty());
}

TEST_F(CategoriesFeatureTest, PickingAnArtistSetsTheDrillFilterAndListsItsAlbums) {
    QSignalSpy changed(m_pFeature.get(), &CategoriesFeature::drillFilterChanged);

    const QModelIndex daftPunk = open({"Artist", "Daft Punk"});
    ASSERT_TRUE(daftPunk.isValid());

    const DrillFilter expected =
            DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk"));
    EXPECT_EQ(expected, m_pFeature->drillFilterOf(daftPunk));
    EXPECT_EQ(expected, m_pFeature->currentDrillFilter());
    EXPECT_GE(changed.count(), 1);
    EXPECT_EQ(QStringList({"Discovery", "Homework"}), childLabels(daftPunk));
}

TEST_F(CategoriesFeatureTest, AnAlbumOfAnArtistAddsASecondStepAndHasNoChildren) {
    const QModelIndex discovery = open({"Artist", "Daft Punk", "Discovery"});
    ASSERT_TRUE(discovery.isValid());

    EXPECT_EQ(DrillFilter()
                      .append(CategoryField::Artist, QStringLiteral("Daft Punk"))
                      .append(CategoryField::Album, QStringLiteral("Discovery")),
            m_pFeature->currentDrillFilter());
    EXPECT_EQ(0, model()->rowCount(discovery));
}

TEST_F(CategoriesFeatureTest, AlbumListsAlbumsAndGenreListsArtistsOfThatGenre) {
    EXPECT_EQ(QStringList({"Discovery",
                      "Homework",
                      "Live \"At Home\"",
                      "Moon Safari",
                      "Percent",
                      "Thousand",
                      "(none)"}),
            childLabels(open({"Album"})));

    const QModelIndex house = open({"Genre", "House"});
    ASSERT_TRUE(house.isValid());
    EXPECT_EQ(QStringList({"Daft Punk", "Kid 100%", "(none)"}), childLabels(house));

    open({"Genre", "House", "(none)"});
    EXPECT_EQ(DrillFilter()
                      .append(CategoryField::Genre, QStringLiteral("House"))
                      .append(CategoryField::Artist, QString()),
            m_pFeature->currentDrillFilter());
}

TEST_F(CategoriesFeatureTest, AQuoteInAPickedValueStaysInTheDrillFilter) {
    open({"Artist", "O\"Neil Trio"});
    EXPECT_EQ(DrillFilter().append(CategoryField::Artist, QStringLiteral("O\"Neil Trio")),
            m_pFeature->currentDrillFilter());
}

TEST_F(CategoriesFeatureTest, ALaterPickShowsANewArtistOfTheLibrary) {
    ASSERT_EQ(6, childLabels(open({"Artist"})).size());
    QSqlQuery query(database());
    ASSERT_TRUE(query.exec(QStringLiteral("UPDATE library SET artist='Bonobo' WHERE id=%1")
                                   .arg(id(6).toString())));

    EXPECT_EQ(QStringList({"Air", "Bonobo", "Daft Punk", "Kid 100%", "O\"Neil Trio", "(none)"}),
            childLabels(open({"Artist"})));
}

// ---------------------------------------------------------------------------
// Slice 2: the number categories in the feature

TEST_F(CategoriesFeatureTest, KeyListsTheKeysInTheDjsNotationAndWheelOrder) {
    const QModelIndex key = open({"Key"});
    ASSERT_TRUE(key.isValid());
    EXPECT_EQ(QStringList({"1A", "1B", "8A", "8B", "(none)"}), childLabels(key));
    EXPECT_EQ(QStringList({"21", "12", "22", "1", ""}), childData(key));
}

TEST_F(CategoriesFeatureTest, KeyFollowsAChangeOfTheNotation) {
    m_pKeyNotation->set(static_cast<double>(KeyUtils::KeyNotation::OpenKey));
    EXPECT_EQ(QStringList({"1d", "1m", "6d", "6m", "(none)"}), childLabels(open({"Key"})));
}

TEST_F(CategoriesFeatureTest, PickingAKeySetsItsIdAndHasNoChildren) {
    const QModelIndex am = open({"Key", "8A"});
    ASSERT_TRUE(am.isValid());
    EXPECT_EQ(DrillFilter().append(CategoryField::Key, QStringLiteral("22")),
            m_pFeature->currentDrillFilter());
    EXPECT_EQ(0, model()->rowCount(am));
}

TEST_F(CategoriesFeatureTest, BpmListsWholeNumbersThenNone) {
    EXPECT_EQ(QStringList({"90", "127", "128", "174", "(none)"}), childLabels(open({"BPM"})));
    open({"BPM", "(none)"});
    EXPECT_EQ(DrillFilter().append(CategoryField::Bpm, QString()),
            m_pFeature->currentDrillFilter());
}

TEST_F(CategoriesFeatureTest, RatingListsStarsMostFirst) {
    const QModelIndex rating = open({"Rating"});
    EXPECT_EQ(QStringList({stars(5), stars(3), stars(1), QStringLiteral("(none)")}),
            childLabels(rating));
    EXPECT_EQ(QStringList({"5", "3", "1", ""}), childData(rating));
}

TEST_F(CategoriesFeatureTest, ColourListsTheColourNamesWithASwatch) {
    SidebarModel sidebar;
    sidebar.addLibraryFeature(m_pFeature.get());
    const QModelIndex colour = open({"Colour"});
    ASSERT_TRUE(colour.isValid());
    EXPECT_EQ(QStringList({"Pink", "Red", "Green", "(none)"}), childLabels(colour));
    EXPECT_EQ(QStringList({"1", "2", "5", ""}), childData(colour));

    // The swatch is the rekordbox colour, as the sidebar shows it.
    const QModelIndex featureIndex = sidebar.index(0, 0);
    const QModelIndex sidebarColour = sidebar.index(8, 0, featureIndex);
    ASSERT_EQ(QStringLiteral("Colour"), sidebarColour.data().toString());
    ASSERT_EQ(4, sidebar.rowCount(sidebarColour));
    const QIcon pink = qvariant_cast<QIcon>(
            sidebar.index(0, 0, sidebarColour).data(Qt::DecorationRole));
    ASSERT_FALSE(pink.isNull());
    const QImage image = pink.pixmap(16, 16).toImage();
    EXPECT_EQ(mixxx::rekordbox::dlpColorRgb(1).value() & 0xffffffu, image.pixel(8, 8) & 0xffffffu);
    // "(none)" has no swatch.
    EXPECT_TRUE(qvariant_cast<QIcon>(sidebar.index(3, 0, sidebarColour).data(Qt::DecorationRole))
                        .isNull());
}

TEST_F(CategoriesFeatureTest, YearListsYearsLowestFirstAndAPickFilters) {
    EXPECT_EQ(QStringList({"1997", "2001", "2010", "(none)"}), childLabels(open({"Year"})));
    open({"Year", "2001"});
    EXPECT_EQ(DrillFilter().append(CategoryField::Year, QStringLiteral("2001")),
            m_pFeature->currentDrillFilter());
}

// ---------------------------------------------------------------------------
// Slice 2: the knob and the breadcrumb over the real Categories sidebar

class CategoriesKnobTest : public CategoriesFeatureTest {
  protected:
    void SetUp() override {
        CategoriesFeatureTest::SetUp();
        m_pSidebar = std::make_unique<SidebarModel>();
        m_pSidebar->addLibraryFeature(m_pFeature.get());
        m_pSections = std::make_unique<SidebarSections>(m_pSidebar.get(), keyOf);
        m_pSections->setLibrary(QStringLiteral("Categories"), QStringList(), QString());
        m_pSections->setLibraryRootKey(QStringLiteral("categories"));
        m_pSections->setLibraryHeaderShown(false);
        m_pKnob = std::make_unique<SidebarKnob>(m_pSections.get(), []() {
            return qint64(1000);
        });
        m_pKnob->setTopSelections({QStringLiteral("Library"), QStringLiteral("Categories")});
        // As the widget does: a press clicks the item, so the feature makes
        // its children and shows its tracks.
        m_pKnob->setActivateHook([this](const QModelIndex& index) {
            m_pSidebar->clicked(index);
        });
    }

    void TearDown() override {
        m_pKnob.reset();
        m_pSections.reset();
        m_pSidebar.reset();
        CategoriesFeatureTest::TearDown();
    }

    /// The key of a sidebar item as the drill-in widget makes it: the icon
    /// name of the feature item, else the item data, else the label.
    static QString keyOf(const QModelIndex& index) {
        if (!index.parent().isValid()) {
            const QString iconName = index.data(SidebarModel::IconNameRole).toString();
            if (!iconName.isEmpty()) {
                return iconName;
            }
        }
        const QString data = index.data(SidebarModel::DataRole).toString();
        return data.isEmpty() ? index.data(Qt::DisplayRole).toString() : data;
    }

    QStringList orderLabels() const {
        QStringList labels;
        for (const auto& item : m_pKnob->order()) {
            labels.append(item.label);
        }
        return labels;
    }

    void moveTo(const QString& label) {
        const int target = orderLabels().indexOf(label);
        ASSERT_GE(target, 0) << label.toStdString() << " in " << str(orderLabels());
        m_pKnob->move(target - m_pKnob->position());
        ASSERT_EQ(label, m_pKnob->cursor().label);
    }

    SidebarBreadcrumb* breadcrumb() const {
        return m_pSections->breadcrumb(0);
    }

    std::unique_ptr<SidebarModel> m_pSidebar;
    std::unique_ptr<SidebarSections> m_pSections;
    std::unique_ptr<SidebarKnob> m_pKnob;
};

TEST_F(CategoriesKnobTest, TheKnobTurnsOverEveryCategory) {
    // Slice 3: By Tag (Classic) and By Tag are enabled and come first.
    EXPECT_EQ(QStringList({"Library",
                      "Categories",
                      "By Tag (Classic)",
                      "By Tag",
                      "Artist",
                      "Album",
                      "Genre",
                      "Key",
                      "BPM",
                      "Rating",
                      "Colour",
                      "Year",
                      "Label"}),
            orderLabels());
}

TEST_F(CategoriesKnobTest, PressOnKeyDrillsInWithTheKeysInWheelOrder) {
    moveTo(QStringLiteral("Key"));
    m_pKnob->press();

    ASSERT_NE(nullptr, breadcrumb());
    EXPECT_EQ(QStringList({"Categories", "Key"}), breadcrumb()->labels());
    EXPECT_EQ(QStringList({"Library", "Categories", "1A", "1B", "8A", "8B", "(none)"}),
            orderLabels());
    EXPECT_EQ(QStringLiteral("1A"), m_pKnob->cursor().label);
}

TEST_F(CategoriesKnobTest, PressOnAKeyShowsItsTracksAndTheLevelStays) {
    moveTo(QStringLiteral("Key"));
    m_pKnob->press();
    moveTo(QStringLiteral("8A"));

    m_pKnob->press();

    EXPECT_EQ(QStringList({"Categories", "Key"}), breadcrumb()->labels());
    EXPECT_EQ(DrillFilter().append(CategoryField::Key, QStringLiteral("22")),
            m_pFeature->currentDrillFilter());
}

TEST_F(CategoriesKnobTest, BackFromTheRatingLevelPutsTheCursorOnRating) {
    moveTo(QStringLiteral("Rating"));
    m_pKnob->press();
    ASSERT_EQ(QStringList({"Categories", "Rating"}), breadcrumb()->labels());
    EXPECT_EQ(QStringList({"Library",
                      "Categories",
                      stars(5),
                      stars(3),
                      stars(1),
                      QStringLiteral("(none)")}),
            orderLabels());

    EXPECT_TRUE(m_pKnob->back());
    EXPECT_EQ(QStringList({"Categories"}), breadcrumb()->labels());
    EXPECT_EQ(QStringLiteral("Rating"), m_pKnob->cursor().label);
}

TEST_F(CategoriesKnobTest, ColourAndBpmAndYearDrillInByTheKnob) {
    for (const QString& category :
            {QStringLiteral("Colour"), QStringLiteral("BPM"), QStringLiteral("Year")}) {
        moveTo(category);
        m_pKnob->press();
        EXPECT_EQ(QStringList({"Categories", category}), breadcrumb()->labels())
                << category.toStdString();
        EXPECT_TRUE(m_pKnob->back());
    }
}

// Categories slice 3: By Tag (levels) and By Tag (Classic)
//
// The library starts with the levels Genre, Components, Situation, Level 4.
// Tags in the editor's order (not by name):
//   Genre:      House, Techno, Disco, Gone
//   Components: (no tags)
//   Situation:  Peak, Warm up
//   Level 4:    Vocal
// Tracks (8 is deleted):
//   1  House, Peak
//   2  House, Techno, Warm up      (two tags in one level)
//   3  Techno, Peak, Vocal
//   4  Disco
//   5  (no tags)
//   6  Peak                        (no Genre tag)
//   7  House, Vocal                (no Situation tag)
//   8  Gone                        (deleted)

class CategoriesTagTest : public CategoriesFeatureTest {
  protected:
    void SetUp() override {
        CategoriesFeatureTest::SetUp();
        TagDao& tagDao = internalCollection()->tagDao();
        const QList<TagLevel> levels = tagDao.levels();
        ASSERT_EQ(4, levels.size());
        for (const auto& level : levels) {
            m_levelIds.insert(level.name, level.id);
        }
        ASSERT_TRUE(m_levelIds.contains(QStringLiteral("Genre")));
        ASSERT_TRUE(m_levelIds.contains(QStringLiteral("Situation")));
        ASSERT_TRUE(m_levelIds.contains(QStringLiteral("Level 4")));
        makeTag("Genre", "House", {1, 2, 7});
        makeTag("Genre", "Techno", {2, 3});
        makeTag("Genre", "Disco", {4});
        makeTag("Genre", "Gone", {8});
        makeTag("Situation", "Peak", {1, 3, 6});
        makeTag("Situation", "Warm up", {2});
        makeTag("Level 4", "Vocal", {3, 7});
    }

    void makeTag(const QString& level, const QString& name, std::initializer_list<int> tracks) {
        TagDao& tagDao = internalCollection()->tagDao();
        const int tagId = tagDao.createTag(m_levelIds.value(level), name);
        ASSERT_GE(tagId, 0) << name.toStdString();
        m_tagIds.insert(name, tagId);
        QList<TrackId> trackIds;
        for (int n : tracks) {
            trackIds.append(id(n));
        }
        ASSERT_TRUE(tagDao.setTrackTag(trackIds, tagId, true)) << name.toStdString();
    }

    int tag(const QString& name) const {
        return m_tagIds.value(name, -1);
    }
    int level(const QString& name) const {
        return m_levelIds.value(name, -1);
    }

    static QStringList namesOf(const QList<Tag>& tags) {
        QStringList names;
        for (const auto& tag : tags) {
            names.append(tag.name);
        }
        return names;
    }

    QHash<QString, int> m_levelIds;
    QHash<QString, int> m_tagIds;
};

// The drill filter with tags --------------------------------------------------

using CategoriesTagFilterTest = CategoriesTagTest;

TEST_F(CategoriesTagFilterTest, TagStepsAndTagGroupsCompareByTheirTags) {
    const DrillFilter house = DrillFilter().appendTag(tag("House"));
    EXPECT_FALSE(house.isEmpty());
    ASSERT_EQ(1, house.steps().size());
    EXPECT_EQ(CategoryField::Tag, house.steps()[0].field);
    EXPECT_EQ(house, DrillFilter().appendTag(tag("House")));
    EXPECT_NE(house, DrillFilter().appendTag(tag("Techno")));

    const DrillFilter all = DrillFilter().addTagGroup({tag("House")}, TagMatch::All);
    EXPECT_FALSE(all.isEmpty());
    ASSERT_EQ(1, all.tagGroups().size());
    EXPECT_EQ(QList<int>({tag("House")}), all.tagGroups()[0].tagIds);
    EXPECT_NE(all, DrillFilter().addTagGroup({tag("House")}, TagMatch::Any));
}

TEST_F(CategoriesTagFilterTest, ATagStepMatchesTheTracksWithThatTag) {
    expectSqlAndMatchGive(DrillFilter().appendTag(tag("House")), ids({1, 2, 7}));
}

TEST_F(CategoriesTagFilterTest, TwoTagStepsMustBothMatch) {
    expectSqlAndMatchGive(DrillFilter().appendTag(tag("House")).appendTag(tag("Peak")), ids({1}));
}

TEST_F(CategoriesTagFilterTest, AndWithinACategoryNeedsEveryTickedTag) {
    expectSqlAndMatchGive(
            DrillFilter().addTagGroup({tag("House"), tag("Techno")}, TagMatch::All), ids({2}));
}

TEST_F(CategoriesTagFilterTest, OrWithinACategoryNeedsOneTickedTag) {
    expectSqlAndMatchGive(DrillFilter().addTagGroup({tag("House"), tag("Techno")}, TagMatch::Any),
            ids({1, 2, 3, 7}));
}

TEST_F(CategoriesTagFilterTest, CategoriesAreJoinedByAnd) {
    expectSqlAndMatchGive(DrillFilter()
                                  .addTagGroup({tag("House"), tag("Techno")}, TagMatch::Any)
                                  .addTagGroup({tag("Peak"), tag("Warm up")}, TagMatch::Any),
            ids({1, 2, 3}));
    expectSqlAndMatchGive(DrillFilter()
                                  .addTagGroup({tag("House")}, TagMatch::All)
                                  .addTagGroup({tag("Peak")}, TagMatch::All),
            ids({1}));
}

TEST_F(CategoriesTagFilterTest, TheSearchTextNarrowsTheTickedTags) {
    const DrillFilter anyGenre =
            DrillFilter().addTagGroup({tag("House"), tag("Techno")}, TagMatch::Any);
    ASSERT_EQ(ids({1, 2, 3, 7}), filtered(QString(), anyGenre));
    EXPECT_EQ(ids({1, 2}), filtered(QStringLiteral("daft"), anyGenre));
}

// The By Tag levels -------------------------------------------------------------

TEST_F(CategoriesTagFilterTest, LevelOneListsItsTagsInTheEditorOrderThatTracksHave) {
    const TagLevelValues values = nextTagLevel(database(), 0);
    EXPECT_EQ(0, values.levelPosition);
    // "Gone" is only on a deleted track.
    EXPECT_EQ(QStringList({"House", "Techno", "Disco"}), namesOf(values.tags))
            << str(namesOf(values.tags));
}

TEST_F(CategoriesTagFilterTest, ALevelWithNoTagsInTheTracksIsSkipped) {
    // Components (level 2) has no tags: the next level is Situation.
    TagLevelValues values = nextTagLevel(database(), 1, DrillFilter().appendTag(tag("House")));
    EXPECT_EQ(2, values.levelPosition);
    EXPECT_EQ(QStringList({"Peak", "Warm up"}), namesOf(values.tags)) << str(namesOf(values.tags));

    values = nextTagLevel(database(), 1, DrillFilter().appendTag(tag("Techno")));
    EXPECT_EQ(2, values.levelPosition);
    EXPECT_EQ(QStringList({"Peak", "Warm up"}), namesOf(values.tags)) << str(namesOf(values.tags));

    // Below House > Peak (track 1) no later level has a tag; below
    // Techno > Peak (track 3) Level 4 has Vocal.
    values = nextTagLevel(database(), 3, DrillFilter().appendTag(tag("House")).appendTag(tag("Peak")));
    EXPECT_EQ(-1, values.levelPosition);
    values = nextTagLevel(database(), 3, DrillFilter().appendTag(tag("Techno")).appendTag(tag("Peak")));
    EXPECT_EQ(3, values.levelPosition);
    EXPECT_EQ(QStringList({"Vocal"}), namesOf(values.tags));
}

TEST_F(CategoriesTagFilterTest, TheDrillEndsWhenNoLaterLevelHasTags) {
    const TagLevelValues values = nextTagLevel(database(), 1, DrillFilter().appendTag(tag("Disco")));
    EXPECT_EQ(-1, values.levelPosition);
    EXPECT_TRUE(values.tags.isEmpty());
}

// The feature: By Tag ---------------------------------------------------------------

using CategoriesByTagTest = CategoriesTagTest;

TEST_F(CategoriesByTagTest, ByTagListsTheLevelOneTagsInTheEditorOrder) {
    const QModelIndex byTag = open({"By Tag"});
    ASSERT_TRUE(byTag.isValid());
    EXPECT_EQ(QStringList({"House", "Techno", "Disco"}), childLabels(byTag))
            << str(childLabels(byTag));
    EXPECT_TRUE(m_pFeature->drillFilterOf(byTag).isEmpty());
}

TEST_F(CategoriesByTagTest, PickingATagFiltersItsTracksAndListsTheNextLevelWithTags) {
    QSignalSpy changed(m_pFeature.get(), &CategoriesFeature::drillFilterChanged);
    const QModelIndex house = open({"By Tag", "House"});
    ASSERT_TRUE(house.isValid());

    const DrillFilter expected = DrillFilter().appendTag(tag("House"));
    EXPECT_EQ(expected, m_pFeature->currentDrillFilter());
    EXPECT_EQ(expected, m_pFeature->drillFilterOf(house));
    EXPECT_GE(changed.count(), 1);
    EXPECT_EQ(ids({1, 2, 7}), filtered(QString(), m_pFeature->currentDrillFilter()));
    // Components has no tags: Situation follows Genre.
    EXPECT_EQ(QStringList({"Peak", "Warm up"}), childLabels(house)) << str(childLabels(house));
}

TEST_F(CategoriesByTagTest, ATrackWithTwoTagsOfALevelShowsUnderEach) {
    open({"By Tag", "House"});
    EXPECT_TRUE(filtered(QString(), m_pFeature->currentDrillFilter()).contains(id(2)));
    open({"By Tag", "Techno"});
    EXPECT_EQ(ids({2, 3}), filtered(QString(), m_pFeature->currentDrillFilter()));
}

TEST_F(CategoriesByTagTest, TheDrillEndsWhereNoLaterLevelHasTags) {
    EXPECT_EQ(0, model()->rowCount(open({"By Tag", "Disco"})));
    EXPECT_EQ(0, model()->rowCount(open({"By Tag", "House", "Peak"})));

    const QModelIndex peak = open({"By Tag", "Techno", "Peak"});
    EXPECT_EQ(QStringList({"Vocal"}), childLabels(peak));
    const QModelIndex vocal = open({"By Tag", "Techno", "Peak", "Vocal"});
    EXPECT_EQ(0, model()->rowCount(vocal));
    EXPECT_EQ(DrillFilter().appendTag(tag("Techno")).appendTag(tag("Peak")).appendTag(tag("Vocal")),
            m_pFeature->currentDrillFilter());
    EXPECT_EQ(ids({3}), filtered(QString(), m_pFeature->currentDrillFilter()));
}

// The feature: By Tag (Classic) -----------------------------------------------------

using CategoriesByTagClassicTest = CategoriesTagTest;

TEST_F(CategoriesByTagClassicTest, ItListsTheCategoriesWithTagsThenMatchClearAndTheTags) {
    const QModelIndex classic = open({"By Tag (Classic)"});
    ASSERT_TRUE(classic.isValid());
    // Components has no tags and is left out.
    EXPECT_EQ(QStringList({"Genre", "Situation", "Level 4"}), childLabels(classic))
            << str(childLabels(classic));

    const QModelIndex genre = open({"By Tag (Classic)", "Genre"});
    // Every tag of the category in the editor's order (a tick list, as rekordbox).
    EXPECT_EQ(QStringList({"Match: AND", "Clear", "House", "Techno", "Disco", "Gone"}),
            childLabels(genre))
            << str(childLabels(genre));
    const QModelIndex house = child(genre, QStringLiteral("House"));
    ASSERT_TRUE(house.isValid());
    EXPECT_TRUE(model()->flags(house) & Qt::ItemIsUserCheckable);
    EXPECT_EQ(Qt::Unchecked, house.data(Qt::CheckStateRole).toInt());
}

TEST_F(CategoriesByTagClassicTest, ATickFiltersTheTracksAtOnce) {
    QSignalSpy changed(m_pFeature.get(), &CategoriesFeature::drillFilterChanged);
    const QModelIndex genre = open({"By Tag (Classic)", "Genre"});
    const int before = changed.count();

    m_pFeature->activateChild(child(genre, QStringLiteral("House")));

    EXPECT_TRUE(m_pFeature->isTagTicked(tag("House")));
    EXPECT_EQ(Qt::Checked, child(genre, QStringLiteral("House")).data(Qt::CheckStateRole).toInt());
    EXPECT_GT(changed.count(), before);
    EXPECT_EQ(DrillFilter().addTagGroup({tag("House")}, TagMatch::All),
            m_pFeature->currentDrillFilter());
    EXPECT_EQ(ids({1, 2, 7}), filtered(QString(), m_pFeature->currentDrillFilter()));

    // A second press takes the tick away.
    m_pFeature->activateChild(child(genre, QStringLiteral("House")));
    EXPECT_FALSE(m_pFeature->isTagTicked(tag("House")));
}

TEST_F(CategoriesByTagClassicTest, TheAndOrSwitchActsWithinTheCategory) {
    const QModelIndex genre = open({"By Tag (Classic)", "Genre"});
    m_pFeature->activateChild(child(genre, QStringLiteral("House")));
    m_pFeature->activateChild(child(genre, QStringLiteral("Techno")));
    EXPECT_EQ(TagMatch::All, m_pFeature->levelMatch(level("Genre")));
    EXPECT_EQ(ids({2}), filtered(QString(), m_pFeature->currentDrillFilter()));

    m_pFeature->activateChild(child(genre, QStringLiteral("Match: AND")));

    EXPECT_EQ(TagMatch::Any, m_pFeature->levelMatch(level("Genre")));
    EXPECT_TRUE(child(genre, QStringLiteral("Match: OR")).isValid()) << str(childLabels(genre));
    EXPECT_EQ(DrillFilter().addTagGroup({tag("House"), tag("Techno")}, TagMatch::Any),
            m_pFeature->currentDrillFilter());
    EXPECT_EQ(ids({1, 2, 3, 7}), filtered(QString(), m_pFeature->currentDrillFilter()));
    // The switch of another category stays And.
    EXPECT_EQ(TagMatch::All, m_pFeature->levelMatch(level("Situation")));
}

TEST_F(CategoriesByTagClassicTest, TicksOfTwoCategoriesJoinByAndAndSurviveACategoryChange) {
    const QModelIndex genre = open({"By Tag (Classic)", "Genre"});
    m_pFeature->activateChild(child(genre, QStringLiteral("House")));
    m_pFeature->activateChild(child(genre, QStringLiteral("Match: AND")));

    const QModelIndex situation = open({"By Tag (Classic)", "Situation"});
    EXPECT_TRUE(m_pFeature->isTagTicked(tag("House")));
    m_pFeature->activateChild(child(situation, QStringLiteral("Peak")));

    EXPECT_EQ(DrillFilter()
                      .addTagGroup({tag("House")}, TagMatch::Any)
                      .addTagGroup({tag("Peak")}, TagMatch::All),
            m_pFeature->currentDrillFilter());
    EXPECT_EQ(m_pFeature->tickFilter(), m_pFeature->currentDrillFilter());
    EXPECT_EQ(ids({1}), filtered(QString(), m_pFeature->currentDrillFilter()));
}

TEST_F(CategoriesByTagClassicTest, ClearTakesAwayEveryTick) {
    const QModelIndex genre = open({"By Tag (Classic)", "Genre"});
    m_pFeature->activateChild(child(genre, QStringLiteral("House")));
    const QModelIndex situation = open({"By Tag (Classic)", "Situation"});
    m_pFeature->activateChild(child(situation, QStringLiteral("Peak")));
    ASSERT_TRUE(m_pFeature->isTagTicked(tag("Peak")));

    m_pFeature->activateChild(child(situation, QStringLiteral("Clear")));

    EXPECT_FALSE(m_pFeature->isTagTicked(tag("House")));
    EXPECT_FALSE(m_pFeature->isTagTicked(tag("Peak")));
    EXPECT_TRUE(m_pFeature->tickFilter().isEmpty());
    // No tick: no tag filter, every track shows (the track list leaves the
    // deleted tracks out by itself; the fixture's filtered() does not).
    EXPECT_TRUE(m_pFeature->currentDrillFilter().isEmpty());
}

TEST_F(CategoriesByTagClassicTest, TheCheckBoxOfATagTicksIt) {
    const QModelIndex genre = open({"By Tag (Classic)", "Genre"});
    const QModelIndex techno = child(genre, QStringLiteral("Techno"));
    ASSERT_TRUE(techno.isValid());

    EXPECT_TRUE(model()->setData(techno, Qt::Checked, Qt::CheckStateRole));

    EXPECT_TRUE(m_pFeature->isTagTicked(tag("Techno")));
    EXPECT_EQ(ids({2, 3}), filtered(QString(), m_pFeature->currentDrillFilter()));
}

TEST_F(CategoriesByTagClassicTest, TicksAndSwitchesAreNotKeptAfterARestart) {
    m_pFeature->setTagTicked(tag("House"), true);
    m_pFeature->setLevelMatch(level("Genre"), TagMatch::Any);
    ASSERT_TRUE(m_pFeature->isTagTicked(tag("House")));
    ASSERT_EQ(TagMatch::Any, m_pFeature->levelMatch(level("Genre")));

    m_pFeature = std::make_unique<CategoriesFeature>(nullptr, m_pConfig, database());

    EXPECT_FALSE(m_pFeature->isTagTicked(tag("House")));
    EXPECT_EQ(TagMatch::All, m_pFeature->levelMatch(level("Genre")));
}

// A real WDrillSidebar (each sidebar slice has a test that
// goes through the widget's click path) -------------------------------------------

class CategoriesSidebarWidgetTest : public CategoriesTagTest {
  protected:
    void SetUp() override {
        CategoriesTagTest::SetUp();
        m_pLibraryModel = std::make_unique<SidebarModel>();
        m_pCategoriesModel = std::make_unique<SidebarModel>();
        m_pCategoriesModel->addLibraryFeature(m_pFeature.get());
        m_pSidebar = std::make_unique<WDrillSidebar>();
        m_pSidebar->setSidebarModel(m_pLibraryModel.get());
        m_pSidebar->setCategoriesModel(m_pCategoriesModel.get());
        m_pSidebar->setSlideDurationMs(0);
        // As Library::bindSidebarWidget routes a Categories item.
        QObject::connect(m_pSidebar.get(),
                &WDrillSidebar::pressed,
                m_pCategoriesModel.get(),
                &SidebarModel::pressed);
        QObject::connect(m_pSidebar.get(),
                &WDrillSidebar::clicked,
                m_pCategoriesModel.get(),
                &SidebarModel::clicked);
        QObject::connect(m_pSidebar.get(),
                &WDrillSidebar::expanded,
                m_pCategoriesModel.get(),
                &SidebarModel::doubleClicked);
        m_pSidebar->resize(300, 600);
        m_pSidebar->show();
        QCoreApplication::processEvents();
        SidebarPages* pPages = m_pSidebar->findChild<SidebarPages*>();
        ASSERT_NE(nullptr, pPages);
        pPages->setPage(SidebarPages::Page::Categories);
        QCoreApplication::processEvents();
    }

    void TearDown() override {
        // The widget and the models go before the feature.
        m_pSidebar.reset();
        m_pCategoriesModel.reset();
        m_pLibraryModel.reset();
        CategoriesTagTest::TearDown();
    }

    QStringList listLabels() const {
        QStringList labels;
        QListView* pList = m_pSidebar->listView();
        if (!pList || !pList->model()) {
            return labels;
        }
        for (int row = 0; row < pList->model()->rowCount(); ++row) {
            labels.append(pList->model()->index(row, 0).data().toString());
        }
        return labels;
    }

    QModelIndex listRow(const QString& label) const {
        QListView* pList = m_pSidebar->listView();
        if (!pList || !pList->model()) {
            return QModelIndex();
        }
        for (int row = 0; row < pList->model()->rowCount(); ++row) {
            const QModelIndex index = pList->model()->index(row, 0);
            if (index.data().toString() == label) {
                return index;
            }
        }
        return QModelIndex();
    }

    /// A mouse click on the row of the open list, as the DJ does.
    void clickRow(const QString& label) {
        const QModelIndex index = listRow(label);
        ASSERT_TRUE(index.isValid()) << label.toStdString() << " not in " << str(listLabels());
        QListView* pList = m_pSidebar->listView();
        QTest::mouseClick(pList->viewport(),
                Qt::LeftButton,
                Qt::NoModifier,
                pList->visualRect(index).center());
        QCoreApplication::processEvents();
    }

    QStringList crumbs() const {
        return m_pSidebar->breadcrumb() ? m_pSidebar->breadcrumb()->labels() : QStringList();
    }

    std::unique_ptr<SidebarModel> m_pLibraryModel;
    std::unique_ptr<SidebarModel> m_pCategoriesModel;
    std::unique_ptr<WDrillSidebar> m_pSidebar;
};

TEST_F(CategoriesSidebarWidgetTest, ByTagAndByTagClassicAreTheFirstRowsOfThePage) {
    const QStringList labels = listLabels();
    ASSERT_GE(labels.size(), 2) << str(labels);
    EXPECT_EQ(QStringLiteral("By Tag (Classic)"), labels[0]) << str(labels);
    EXPECT_EQ(QStringLiteral("By Tag"), labels[1]) << str(labels);
}

TEST_F(CategoriesSidebarWidgetTest, AClickOnByTagDrillsInThroughTheLevels) {
    clickRow(QStringLiteral("By Tag"));
    EXPECT_EQ(QStringList({"Categories", "By Tag"}), crumbs()) << str(crumbs());
    EXPECT_EQ(QStringList({"House", "Techno", "Disco"}), listLabels()) << str(listLabels());

    clickRow(QStringLiteral("House"));
    EXPECT_EQ(QStringList({"Categories", "By Tag", "House"}), crumbs()) << str(crumbs());
    EXPECT_EQ(QStringList({"Peak", "Warm up"}), listLabels()) << str(listLabels());
    EXPECT_EQ(DrillFilter().appendTag(tag("House")), m_pFeature->currentDrillFilter());
}

TEST_F(CategoriesSidebarWidgetTest, AClickAndAKnobPressOnAClassicTagTickIt) {
    clickRow(QStringLiteral("By Tag (Classic)"));
    clickRow(QStringLiteral("Genre"));
    ASSERT_EQ(QStringList({"Categories", "By Tag (Classic)", "Genre"}), crumbs()) << str(crumbs());

    clickRow(QStringLiteral("House"));
    EXPECT_TRUE(m_pFeature->isTagTicked(tag("House")));
    EXPECT_EQ(Qt::Checked, listRow(QStringLiteral("House")).data(Qt::CheckStateRole).toInt());
    // A tag is a tick item, not a level: the path stays on the category.
    EXPECT_EQ(QStringList({"Categories", "By Tag (Classic)", "Genre"}), crumbs()) << str(crumbs());

    // The knob press ticks the tag at the cursor.
    SidebarKnob* pKnob = m_pSidebar->knob();
    ASSERT_NE(nullptr, pKnob);
    int target = -1;
    const QList<SidebarKnobItem> order = pKnob->order();
    for (int i = 0; i < order.size(); ++i) {
        if (order[i].label == QStringLiteral("Techno")) {
            target = i;
        }
    }
    ASSERT_GE(target, 0);
    m_pSidebar->moveCursor(target - pKnob->position());
    ASSERT_EQ(QStringLiteral("Techno"), pKnob->cursor().label);
    m_pSidebar->activateCursor();

    EXPECT_TRUE(m_pFeature->isTagTicked(tag("Techno")));
    EXPECT_EQ(QStringList({"Categories", "By Tag (Classic)", "Genre"}), crumbs()) << str(crumbs());
    EXPECT_EQ(ids({2}), filtered(QString(), m_pFeature->currentDrillFilter()));
}

// Slice 4 follow-up: Match and Clear act in place like the tags, so a knob
// press on them keeps the focus in the sidebar.
TEST_F(CategoriesSidebarWidgetTest, AKnobPressOnMatchOrClearKeepsTheFocusInTheSidebar) {
    clickRow(QStringLiteral("By Tag (Classic)"));
    clickRow(QStringLiteral("Genre"));
    ASSERT_EQ(QStringList({"Categories", "By Tag (Classic)", "Genre"}), crumbs()) << str(crumbs());
    clickRow(QStringLiteral("House"));
    ASSERT_TRUE(m_pFeature->isTagTicked(tag("House")));

    EXPECT_TRUE(listRow(QStringLiteral("Clear")).data(TreeItemModel::kStaysInSidebarRole).toBool());
    EXPECT_FALSE(
            listRow(QStringLiteral("House")).data(TreeItemModel::kStaysInSidebarRole).toBool());

    QSignalSpy focus(m_pSidebar.get(), &WDrillSidebar::setLibraryFocus);
    SidebarKnob* pKnob = m_pSidebar->knob();
    ASSERT_NE(nullptr, pKnob);
    const auto moveKnobTo = [&](const QString& label) {
        const QList<SidebarKnobItem> order = pKnob->order();
        for (int i = 0; i < order.size(); ++i) {
            if (order[i].label == label) {
                m_pSidebar->moveCursor(i - pKnob->position());
                return pKnob->cursor().label == label;
            }
        }
        return false;
    };

    ASSERT_TRUE(moveKnobTo(QStringLiteral("Match: AND")));
    m_pSidebar->activateCursor();
    EXPECT_TRUE(listRow(QStringLiteral("Match: OR")).isValid());
    ASSERT_TRUE(moveKnobTo(QStringLiteral("Clear")));
    m_pSidebar->activateCursor();
    EXPECT_FALSE(m_pFeature->isTagTicked(tag("House")));

    EXPECT_EQ(0, focus.count());
    EXPECT_EQ(QStringList({"Categories", "By Tag (Classic)", "Genre"}), crumbs()) << str(crumbs());
}

// ---------------------------------------------------------------------------
// Slice 4: Label (schema 49)
//
// Labels of the scratch library (written by SQL into library.label):
//  1 Warp   2 Warp   3 Ninja Tune   4 Label "X"   5 ''   6 NULL   7 Kompakt
//  8 Zed Records (deleted)

class CategoriesLabelTest : public CategoriesFeatureTest {
  protected:
    void SetUp() override {
        CategoriesFeatureTest::SetUp();
        const QList<QPair<int, QVariant>> labels = {{1, QStringLiteral("Warp")},
                {2, QStringLiteral("Warp")},
                {3, QStringLiteral("Ninja Tune")},
                {4, QStringLiteral("Label \"X\"")},
                {5, QStringLiteral("")},
                {6, QVariant()},
                {7, QStringLiteral("Kompakt")},
                {8, QStringLiteral("Zed Records")}};
        for (const auto& pair : labels) {
            QSqlQuery query(database());
            query.prepare(QStringLiteral("UPDATE library SET label=:label WHERE id=:id"));
            query.bindValue(QStringLiteral(":label"), pair.second);
            query.bindValue(QStringLiteral(":id"), id(pair.first).toVariant());
            ASSERT_TRUE(query.exec())
                    << pair.first << ": " << query.lastError().text().toStdString();
        }
    }
};

TEST_F(CategoriesLabelTest, LabelIsTheLabelColumn) {
    EXPECT_EQ(QStringLiteral("label"), categoryColumn(CategoryField::Label));
    EXPECT_EQ(LIBRARYTABLE_LABEL, categoryColumn(CategoryField::Label));
}

TEST_F(CategoriesLabelTest, LabelsAreDistinctSortedWithoutCaseAndNoneComesLast) {
    const QList<CategoryValue> values = categoryValues(database(), CategoryField::Label);
    EXPECT_EQ(QStringList({"Kompakt", "Label \"X\"", "Ninja Tune", "Warp", ""}), valuesOf(values))
            << str(valuesOf(values));
    for (const auto& value : values) {
        if (value.value == QStringLiteral("Warp") || value.value.isEmpty()) {
            EXPECT_EQ(2, value.trackCount) << value.value.toStdString();
        } else {
            EXPECT_EQ(1, value.trackCount) << value.value.toStdString();
        }
    }
}

TEST_F(CategoriesLabelTest, ALabelMatchesThatExactLabelBySqlAndByTrack) {
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Label, QStringLiteral("Warp")),
            ids({1, 2}));
    expectSqlAndMatchGive(
            DrillFilter().append(CategoryField::Label, QStringLiteral("Label \"X\"")), ids({4}));
    // "(none)": an empty label and no label.
    expectSqlAndMatchGive(DrillFilter().append(CategoryField::Label, QString()), ids({5, 6}));
}

TEST_F(CategoriesLabelTest, PickingLabelListsTheLabelsAndALabelHasOnlyTracks) {
    const QModelIndex label = open({"Label"});
    ASSERT_TRUE(label.isValid());
    EXPECT_EQ(QStringList({"Kompakt", "Label \"X\"", "Ninja Tune", "Warp", "(none)"}),
            childLabels(label));

    const QModelIndex warp = open({"Label", "Warp"});
    ASSERT_TRUE(warp.isValid());
    EXPECT_EQ(DrillFilter().append(CategoryField::Label, QStringLiteral("Warp")),
            m_pFeature->currentDrillFilter());
    // Label > tracks: a label has no level below it.
    EXPECT_EQ(0, model()->rowCount(warp));
}

TEST_F(CategoriesLabelTest, TheLibraryTableHasALabelColumnHiddenByDefault) {
    LibraryTableModel tableModel(nullptr,
            trackCollectionManager(),
            "mixxx.db.model.categories.labeltest");
    tableModel.setTableModel();
    const int column = tableModel.fieldIndex(LIBRARYTABLE_LABEL);
    ASSERT_GE(column, 0);
    EXPECT_TRUE(tableModel.isColumnHiddenByDefault(column));
    EXPECT_EQ(QStringLiteral("Label"),
            tableModel.headerData(column, Qt::Horizontal, Qt::DisplayRole).toString());
}

// ---------------------------------------------------------------------------
// Slice 4: the DJ's categories list (order and hidden ones)

namespace {

QStringList keysOf(const QList<mixxx::categories::ListItem>& list) {
    QStringList keys;
    for (const auto& item : list) {
        keys.append(item.key);
    }
    return keys;
}

QStringList hiddenOf(const QList<mixxx::categories::ListItem>& list) {
    QStringList keys;
    for (const auto& item : list) {
        if (!item.shown) {
            keys.append(item.key);
        }
    }
    return keys;
}

const QStringList kDefaultKeys = {"bytagclassic",
        "bytag",
        "artist",
        "album",
        "genre",
        "key",
        "bpm",
        "rating",
        "colour",
        "year",
        "label"};

} // namespace

using CategoriesListTest = CategoriesFeatureTest;

TEST_F(CategoriesListTest, WithNothingSavedEveryCategoryShowsInTheEntriesOrder) {
    const auto list = mixxx::categories::loadList(m_pConfig);
    EXPECT_EQ(kDefaultKeys, keysOf(list)) << str(keysOf(list));
    EXPECT_TRUE(hiddenOf(list).isEmpty());
    ASSERT_EQ(11, list.size());
    EXPECT_EQ(QStringLiteral("Label"), list.last().label);
}

TEST_F(CategoriesListTest, TheSavedOrderComesFirstThenTheMissingKeysAndUnknownKeysGo) {
    m_pConfig->setValue(mixxx::categories::kCategoriesOrderConfigKey,
            QStringLiteral("year,label,old_key,artist"));
    m_pConfig->setValue(
            mixxx::categories::kCategoriesHiddenConfigKey, QStringLiteral("album,bytag,old_key"));

    const auto list = mixxx::categories::loadList(m_pConfig);
    EXPECT_EQ(QStringList({"year",
                      "label",
                      "artist",
                      "bytagclassic",
                      "bytag",
                      "album",
                      "genre",
                      "key",
                      "bpm",
                      "rating",
                      "colour"}),
            keysOf(list))
            << str(keysOf(list));
    EXPECT_EQ(QStringList({"bytag", "album"}), hiddenOf(list));
}

TEST_F(CategoriesListTest, SavingWritesTheOrderAndTheHiddenKeys) {
    auto list = mixxx::categories::loadList(m_pConfig);
    ASSERT_EQ(11, list.size());
    list.move(10, 0);      // Label first
    list[1].shown = false; // By Tag (Classic)
    list[3].shown = false; // Artist
    mixxx::categories::saveList(m_pConfig, list);

    EXPECT_EQ(QStringLiteral(
                      "label,bytagclassic,bytag,artist,album,genre,key,bpm,rating,colour,year"),
            m_pConfig->getValueString(mixxx::categories::kCategoriesOrderConfigKey));
    EXPECT_EQ(QStringLiteral("bytagclassic,artist"),
            m_pConfig->getValueString(mixxx::categories::kCategoriesHiddenConfigKey));
    EXPECT_EQ(list, mixxx::categories::loadList(m_pConfig));
}

TEST_F(CategoriesListTest, TheListStaysOverARestart) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("mixxx.cfg"));
    {
        UserSettingsPointer pConfig(new UserSettings(file));
        auto list = mixxx::categories::loadList(pConfig);
        ASSERT_EQ(11, list.size());
        list.move(9, 0); // Year first
        list[5].shown = false; // Genre
        mixxx::categories::saveList(pConfig, list);
        pConfig->save();
    }
    UserSettingsPointer pConfig(new UserSettings(file));
    const auto list = mixxx::categories::loadList(pConfig);
    ASSERT_EQ(11, list.size());
    EXPECT_EQ(QStringLiteral("year"), list.first().key);
    EXPECT_EQ(QStringList({"genre"}), hiddenOf(list));
}

TEST_F(CategoriesListTest, TheFeatureShowsOnlyTheShownCategoriesInTheSavedOrder) {
    m_pConfig->setValue(
            mixxx::categories::kCategoriesOrderConfigKey, QStringLiteral("label,year,artist"));
    m_pConfig->setValue(mixxx::categories::kCategoriesHiddenConfigKey,
            QStringLiteral("album,bytagclassic,bytag"));
    m_pFeature->reloadCategoriesList();

    EXPECT_EQ(QStringList({"Label", "Year", "Artist", "Genre", "Key", "BPM", "Rating", "Colour"}),
            childLabels(QModelIndex()));
    // A category still drills in at its new place.
    EXPECT_EQ(QStringList({"1997", "2001", "2010", "(none)"}), childLabels(open({"Year"})));
}

TEST_F(CategoriesListTest, AHiddenCategoryShowsAgainWhenItIsTicked) {
    m_pConfig->setValue(mixxx::categories::kCategoriesHiddenConfigKey, QStringLiteral("genre"));
    m_pFeature->reloadCategoriesList();
    ASSERT_FALSE(childLabels(QModelIndex()).contains(QStringLiteral("Genre")));

    m_pConfig->setValue(mixxx::categories::kCategoriesHiddenConfigKey, QString());
    m_pFeature->reloadCategoriesList();
    EXPECT_EQ(QStringLiteral("Genre"), childLabels(QModelIndex()).value(4));
    EXPECT_EQ(11, model()->rowCount());
}

TEST_F(CategoriesListTest, ANewFeatureReadsTheSavedList) {
    auto list = mixxx::categories::loadList(m_pConfig);
    ASSERT_EQ(11, list.size());
    list.move(10, 0);      // Label first
    list[4].shown = false; // Album
    mixxx::categories::saveList(m_pConfig, list);

    CategoriesFeature feature(nullptr, m_pConfig, database());
    const QAbstractItemModel* pModel = feature.sidebarModel();
    ASSERT_EQ(10, pModel->rowCount());
    EXPECT_EQ(QStringLiteral("Label"), pModel->index(0, 0).data().toString());
    EXPECT_EQ(QStringLiteral("Artist"), pModel->index(3, 0).data().toString());
    EXPECT_EQ(QStringLiteral("Genre"), pModel->index(4, 0).data().toString());
}

TEST_F(CategoriesKnobTest, TheKnobFollowsTheShownOrder) {
    m_pConfig->setValue(
            mixxx::categories::kCategoriesOrderConfigKey, QStringLiteral("label,year,key"));
    m_pConfig->setValue(mixxx::categories::kCategoriesHiddenConfigKey, QStringLiteral("artist"));
    m_pFeature->reloadCategoriesList();

    EXPECT_EQ(QStringList({"Library",
                      "Categories",
                      "Label",
                      "Year",
                      "Key",
                      "By Tag (Classic)",
                      "By Tag",
                      "Album",
                      "Genre",
                      "BPM",
                      "Rating",
                      "Colour"}),
            orderLabels());
    moveTo(QStringLiteral("Year"));
    m_pKnob->press();
    EXPECT_EQ(QStringList({"Categories", "Year"}), breadcrumb()->labels());
}

// End of AI-generated text.
