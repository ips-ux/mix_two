// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the Categories page: the categories of the first level, the
// values of a category level on a scratch library, the drill filter (one
// exact value per step) and how the track list joins it with the search text.

#include <gtest/gtest.h>

#include <QFile>
#include <QIcon>
#include <QImage>
#include <QSharedPointer>
#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <memory>
#include <vector>

#include "control/controlproxy.h"
#include "library/basetrackcache.h"
#include "library/categories/categoriesfeature.h"
#include "library/categories/drillfilter.h"
#include "library/dao/trackschema.h"
#include "library/library_prefs.h"
#include "library/librarytablemodel.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/searchquery.h"
#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarsections.h"
#include "library/sidebarmodel.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "mixer/playerinfo.h"
#include "test/librarytest.h"
#include "track/track.h"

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

TEST_F(CategoriesFeatureTest, TheEntriesAreArtistAlbumGenreThenTheLaterCategories) {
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
    EXPECT_EQ(QStringList({"artist",
                      "album",
                      "genre",
                      "bytagclassic",
                      "bytag",
                      "key",
                      "bpm",
                      "rating",
                      "colour",
                      "year"}),
            keys);
    EXPECT_EQ(QStringList({"Artist",
                      "Album",
                      "Genre",
                      "By Tag (Classic)",
                      "By Tag",
                      "Key",
                      "BPM",
                      "Rating",
                      "Colour",
                      "Year"}),
            labels);
    // Slice 2: every category but the two tag ones.
    EXPECT_EQ(QStringList({"artist", "album", "genre", "key", "bpm", "rating", "colour", "year"}),
            enabled);
}

TEST_F(CategoriesFeatureTest, TheSidebarModelShowsEveryEntryAndEnablesOnlyTheReadyOnes) {
    ASSERT_EQ(10, model()->rowCount());
    EXPECT_EQ(QStringList({"Artist",
                      "Album",
                      "Genre",
                      "By Tag (Classic)",
                      "By Tag",
                      "Key",
                      "BPM",
                      "Rating",
                      "Colour",
                      "Year"}),
            childLabels(QModelIndex()));
    for (int row = 0; row < model()->rowCount(); ++row) {
        const QModelIndex index = model()->index(row, 0);
        const bool expectEnabled = row < 3 || row > 4; // not By Tag (Classic), By Tag
        EXPECT_EQ(expectEnabled, bool(model()->flags(index) & Qt::ItemIsEnabled))
                << index.data().toString().toStdString();
    }
    EXPECT_EQ(QStringLiteral("artist"), model()->index(0, 0).data(TreeItemModel::kDataRole));
}

TEST_F(CategoriesFeatureTest, TheLibrarySidebarModelKeepsTheLaterCategoriesDisabled) {
    SidebarModel sidebar;
    sidebar.addLibraryFeature(m_pFeature.get());
    const QModelIndex featureIndex = sidebar.index(0, 0);
    ASSERT_TRUE(featureIndex.isValid());
    ASSERT_EQ(10, sidebar.rowCount(featureIndex));
    EXPECT_TRUE(sidebar.flags(sidebar.index(0, 0, featureIndex)) & Qt::ItemIsEnabled);
    EXPECT_FALSE(sidebar.flags(sidebar.index(3, 0, featureIndex)) & Qt::ItemIsEnabled);
    EXPECT_FALSE(sidebar.flags(sidebar.index(4, 0, featureIndex)) & Qt::ItemIsEnabled);
    // Slice 2: Key is enabled.
    EXPECT_TRUE(sidebar.flags(sidebar.index(5, 0, featureIndex)) & Qt::ItemIsEnabled);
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

TEST_F(CategoriesKnobTest, TheKnobTurnsOverEveryCategoryButTheTagOnes) {
    EXPECT_EQ(QStringList({"Library",
                      "Categories",
                      "Artist",
                      "Album",
                      "Genre",
                      "Key",
                      "BPM",
                      "Rating",
                      "Colour",
                      "Year"}),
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

// End of AI-generated text.
