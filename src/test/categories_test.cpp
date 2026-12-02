// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the Categories page: the categories of the first level, the
// values of a category level on a scratch library, the drill filter (one
// exact value per step) and how the track list joins it with the search text.

#include <gtest/gtest.h>

#include <QFile>
#include <QSharedPointer>
#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <memory>
#include <vector>

#include "library/basetrackcache.h"
#include "library/categories/categoriesfeature.h"
#include "library/categories/drillfilter.h"
#include "library/dao/trackschema.h"
#include "library/librarytablemodel.h"
#include "library/searchquery.h"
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
        m_pFeature = std::make_unique<CategoriesFeature>(nullptr, m_pConfig, database());
    }

    void TearDown() override {
        m_pFeature.reset();
        CategoriesTest::TearDown();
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
    EXPECT_EQ(QStringList({"artist", "album", "genre"}), enabled);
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
        const bool expectEnabled = row < 3;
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
    EXPECT_FALSE(sidebar.flags(sidebar.index(5, 0, featureIndex)) & Qt::ItemIsEnabled);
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

// End of AI-generated text.
