// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the phrases in the library: the table track_phrases
// (schema revision 50), the stick read and "Update from stick" that store
// them, and the "Phrases" column.
#include <gtest/gtest.h>

#include <QFile>
#include <QSharedPointer>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtEndian>
#include <memory>
#include <vector>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/basetrackcache.h"
#include "library/dao/phrasedao.h"
#include "library/dao/trackschema.h"
#include "library/librarytablemodel.h"
#include "library/rekordbox/anlztrackdata.h"
#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/rekordboxanlz.h"
#include "library/rekordbox/stickupdate.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "control/controlobject.h"
#include "mixer/playerinfo.h"
#include "test/librarytest.h" // includes test/mixxxdbtest.h (no include guard)
#include "track/beats.h"
#include "track/bpm.h"
#include "track/track.h"
#include "util/duration.h"

namespace {

using mixxx::PhraseDao;
using mixxx::PhraseSource;
using mixxx::StoredPhrases;
using mixxx::rekordbox::AnlzPhrase;
using mixxx::rekordbox::AnlzPhrases;
using mixxx::rekordbox::AnlzStickPhrases;

AnlzPhrase phrase(quint16 kind, quint16 beat, quint8 fill = 0, quint16 fillBeat = 0) {
    AnlzPhrase result;
    result.kind = kind;
    result.beat = beat;
    result.fill = fill;
    result.fillBeat = fillBeat;
    return result;
}

/// Seven high-mood phrases with every field that the section keeps (bank,
/// the two unknown header bytes, the Up 3 beats, fills).
AnlzPhrases highMoodSample() {
    AnlzPhrases data;
    data.mood = 1;
    data.endBeat = 225;
    data.bank = 5;
    data.headerBytes = {0x01, 0x00};
    AnlzPhrase intro = phrase(1, 1, 1, 29);
    intro.k1 = 1;
    AnlzPhrase up = phrase(2, 33, 1, 61);
    up.k2 = 1;
    up.b = 1;
    up.beat2 = 33;
    up.beat3 = 41;
    up.beat4 = 49;
    AnlzPhrase chorus = phrase(5, 65, 1, 93);
    chorus.k1 = 1;
    AnlzPhrase outro = phrase(6, 193);
    outro.k1 = 1;
    data.phrases = {intro, up, chorus, phrase(3, 97), phrase(2, 129), phrase(5, 161, 1, 191), outro};
    return data;
}

AnlzStickPhrases stickSample() {
    AnlzStickPhrases stick;
    stick.phrases = highMoodSample();
    for (int i = 0; i < 240; ++i) {
        stick.gridMs.append(static_cast<quint32>(50 + i * 469));
    }
    return stick;
}

TrackId track(int id) {
    return TrackId(QVariant(id));
}

class PhraseDaoTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
    }

    PhraseDao m_dao;
};

TEST_F(PhraseDaoTest, SchemaHasTheTable) {
    EXPECT_GE(MixxxDb::kRequiredSchemaVersion, 50);
    QSqlQuery query(dbConnection());
    EXPECT_TRUE(query.exec(QStringLiteral(
            "SELECT track_id, source, mood, bank, phrase_count, end_beat, section, grid "
            "FROM track_phrases")))
            << query.lastError().text().toStdString();
}

TEST_F(PhraseDaoTest, KeepsTheBytesOfTheSectionAndTheGrid) {
    const AnlzStickPhrases stick = stickSample();
    ASSERT_TRUE(m_dao.save(track(3), stick));

    const std::optional<StoredPhrases> loaded = m_dao.load(track(3));
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(stick, loaded->phrases);
    EXPECT_EQ(PhraseSource::Stick, loaded->source);

    // The row: the section without the mask, byte for byte, the grid as
    // big-endian u32 ms values, and the summary columns.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral(
            "SELECT source, mood, bank, phrase_count, end_beat, section, grid "
            "FROM track_phrases WHERE track_id = 3")))
            << query.lastError().text().toStdString();
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    EXPECT_EQ(1, query.value(1).toInt());
    EXPECT_EQ(5, query.value(2).toInt());
    EXPECT_EQ(7, query.value(3).toInt());
    EXPECT_EQ(225, query.value(4).toInt());
    EXPECT_EQ(mixxx::rekordbox::anlz::phraseSection(stick.phrases, false).toHex(),
            query.value(5).toByteArray().toHex());
    const QByteArray grid = query.value(6).toByteArray();
    ASSERT_EQ(4 * stick.gridMs.size(), grid.size());
    for (int i = 0; i < stick.gridMs.size(); ++i) {
        EXPECT_EQ(stick.gridMs.at(i), qFromBigEndian<quint32>(grid.constData() + 4 * i)) << i;
    }
    EXPECT_FALSE(query.next());
}

TEST_F(PhraseDaoTest, SavingAgainReplacesAndRemoveDeletes) {
    ASSERT_TRUE(m_dao.save(track(3), stickSample()));
    AnlzStickPhrases other = stickSample();
    other.phrases.mood = 2;
    other.phrases.phrases = {phrase(1, 1), phrase(9, 17), phrase(10, 33)};
    other.phrases.endBeat = 49;
    ASSERT_TRUE(m_dao.save(track(3), other, PhraseSource::Analysed));
    const std::optional<StoredPhrases> loaded = m_dao.load(track(3));
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(other, loaded->phrases);
    EXPECT_EQ(PhraseSource::Analysed, loaded->source);
    QSqlQuery count(dbConnection());
    ASSERT_TRUE(count.exec(QStringLiteral("SELECT COUNT(*) FROM track_phrases")));
    ASSERT_TRUE(count.next());
    EXPECT_EQ(1, count.value(0).toInt());

    EXPECT_TRUE(m_dao.remove(track(3)));
    EXPECT_FALSE(m_dao.load(track(3)).has_value());
    EXPECT_FALSE(m_dao.load(track(4)).has_value());
    EXPECT_FALSE(m_dao.save(TrackId(), stickSample()));
}

TEST_F(PhraseDaoTest, TheColumnShowsTheMoodAndTheCount) {
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral(
            "INSERT INTO library (id, artist, title) VALUES (3, 'A', 'With'), (4, 'B', 'Without')")))
            << query.lastError().text().toStdString();
    ASSERT_TRUE(m_dao.save(track(3), stickSample()));
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT id, %1 FROM library ORDER BY id")
                    .arg(PhraseDao::columnSql(QStringLiteral("library.id")))))
            << query.lastError().text().toStdString();
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("High (7)"), query.value(1).toString());
    ASSERT_TRUE(query.next());
    EXPECT_TRUE(query.value(1).isNull());

    const AnlzPhrases high = highMoodSample();
    EXPECT_EQ(QStringLiteral("High (7)"), mixxx::phraseColumnText(&high));
    AnlzPhrases mid = high;
    mid.mood = 2;
    mid.phrases.resize(3);
    EXPECT_EQ(QStringLiteral("Mid (3)"), mixxx::phraseColumnText(&mid));
    AnlzPhrases low = mid;
    low.mood = 3;
    EXPECT_EQ(QStringLiteral("Low (3)"), mixxx::phraseColumnText(&low));
    EXPECT_EQ(QString(), mixxx::phraseColumnText(nullptr));
}

// ---------------------------------------------------------------------------
// The stick read and "Update from stick" store the phrases of a library
// track.

constexpr int kRate = 44100;

/// Writes the ANLZ files of a 30 s track at 120 BPM with the high-mood
/// phrases into `stickRoot` and returns the path of the .DAT file.
QString writeStickAnalysis(const QString& stickRoot) {
    TrackPointer pTemporary(Track::newTemporary());
    pTemporary->setAudioProperties(mixxx::audio::ChannelCount(2),
            mixxx::audio::SampleRate(kRate),
            mixxx::audio::Bitrate(),
            mixxx::Duration::fromSeconds(30));
    pTemporary->trySetBeats(mixxx::Beats::fromConstTempo(
            mixxx::audio::SampleRate(kRate), mixxx::audio::FramePos(0), mixxx::Bpm(120)));
    auto data = mixxx::rekordbox::anlzCuesAndGridFrom(*pTemporary, nullptr, nullptr);
    EXPECT_TRUE(data);
    if (!data) {
        return {};
    }
    data->stickPath = QStringLiteral("/Contents/A/track.wav");
    AnlzPhrases phrases = highMoodSample();
    phrases.endBeat = 57;
    phrases.phrases = {phrase(1, 1), phrase(5, 17), phrase(6, 41)};
    phrases.phrases[0].k1 = 1;
    data->phrases = phrases;
    const QString folder = stickRoot + QStringLiteral("/PIONEER/USBANLZ/P001/0001");
    QString error;
    EXPECT_TRUE(mixxx::rekordbox::writeAnlzFiles(*data, folder, &error)) << qPrintable(error);
    return folder + QStringLiteral("/ANLZ0000.DAT");
}

class PhraseLibraryTest : public LibraryTest {
  protected:
    TrackPointer addTrack(const QString& name) {
        const QString target = getTestDataDir().filePath(name);
        EXPECT_TRUE(QFile::copy(getTestDir().filePath(QStringLiteral("sine-30.wav")), target));
        return getOrAddTrackByLocation(target);
    }

    std::optional<StoredPhrases> stored(TrackId trackId) const {
        PhraseDao dao;
        dao.initialize(dbConnection());
        return dao.load(trackId);
    }
};

TEST_F(PhraseLibraryTest, TheStickReadStoresThePhrasesOfALibraryTrack) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    const QString datPath = writeStickAnalysis(stick.path());
    const auto onStick = mixxx::rekordbox::readAnlzStickPhrases(datPath, 0);
    ASSERT_TRUE(onStick.has_value());

    TrackId trackId;
    {
        const TrackPointer pTrack = addTrack(QStringLiteral("phrases.wav"));
        ASSERT_TRUE(pTrack);
        trackId = pTrack->getId();
        ASSERT_TRUE(trackId.isValid());
        mixxx::rekordbox::readAnalysisFiles(
                pTrack, mixxx::audio::SampleRate(kRate), 0, datPath);
        ASSERT_TRUE(pTrack->getStickPhrases());
        EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
                trackCollectionManager()->saveTrack(pTrack));
    }
    const std::optional<StoredPhrases> row = stored(trackId);
    ASSERT_TRUE(row.has_value());
    EXPECT_EQ(*onStick, row->phrases);
    EXPECT_EQ(PhraseSource::Stick, row->source);

    // A new load of the track has the phrases.
    const TrackPointer pLoaded = trackCollectionManager()->getTrackById(trackId);
    ASSERT_TRUE(pLoaded);
    ASSERT_TRUE(pLoaded->getStickPhrases());
    EXPECT_EQ(*onStick, *pLoaded->getStickPhrases());
}

TEST_F(PhraseLibraryTest, TakenPhrasesAreStoredForTheLibraryTrack) {
    using namespace mixxx::rekordbox;
    StickTrackAnalysis onStick;
    onStick.phrases = stickSample();
    StickTakePicks picks;
    picks.phrases = true;
    EXPECT_TRUE(picks.any());

    TrackId trackId;
    {
        const TrackPointer pTrack = addTrack(QStringLiteral("take.wav"));
        ASSERT_TRUE(pTrack);
        trackId = pTrack->getId();
        applyStickAnalysis(pTrack.get(), onStick, picks);
        ASSERT_TRUE(pTrack->getStickPhrases());
        EXPECT_EQ(stickSample(), *pTrack->getStickPhrases());
        EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
                trackCollectionManager()->saveTrack(pTrack));
    }
    const std::optional<StoredPhrases> row = stored(trackId);
    ASSERT_TRUE(row.has_value());
    EXPECT_EQ(stickSample(), row->phrases);
}

// ---------------------------------------------------------------------------
// The "Phrases" column of the library table.

class LibraryPhrasesColumnTest : public PhraseLibraryTest {
  protected:
    // The table model asks the players for the loaded tracks (as in
    // categories_test.cpp).
    void SetUp() override {
        PhraseLibraryTest::SetUp();
        m_pCrossfader = std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[Master]"), QStringLiteral("crossfader")));
        for (const char* key : {"num_decks", "num_samplers", "num_preview_decks"}) {
            m_appControls.push_back(std::make_unique<ControlObject>(
                    ConfigKey(QStringLiteral("[App]"), QString::fromLatin1(key))));
        }
        PlayerInfo::create();
    }

    void TearDown() override {
        if (m_pTrackSource) {
            internalCollection()->disconnectTrackSource();
            m_pTrackSource.reset();
        }
        PlayerInfo::destroy();
        m_appControls.clear();
        m_pCrossfader.reset();
        PhraseLibraryTest::TearDown();
    }

    std::unique_ptr<ControlObject> m_pCrossfader;
    std::vector<std::unique_ptr<ControlObject>> m_appControls;

    /// The track source as the library window makes it, with the column.
    void connectTrackSource() {
        const QStringList columns = {LIBRARYTABLE_ID,
                LIBRARYTABLE_ARTIST,
                LIBRARYTABLE_TITLE,
                LIBRARYTABLE_PHRASES,
                LIBRARYTABLE_MIXXXDELETED,
                TRACKLOCATIONSTABLE_LOCATION,
                TRACKLOCATIONSTABLE_FSDELETED};
        QStringList qualified;
        for (const auto& column : columns) {
            if (column == LIBRARYTABLE_PHRASES) {
                qualified.append(PhraseDao::columnSql(QStringLiteral("library.id")) +
                        QStringLiteral(" AS ") + column);
                continue;
            }
            qualified.append(mixxx::trackschema::tableForColumn(column) +
                    QLatin1Char('.') + column);
        }
        QSqlQuery query(dbConnection());
        const QString tableName = QStringLiteral("phrases_cache_view");
        ASSERT_TRUE(query.exec(QStringLiteral(
                "CREATE TEMPORARY VIEW IF NOT EXISTS %1 AS SELECT %2 FROM library "
                "INNER JOIN track_locations ON library.location = track_locations.id")
                                       .arg(tableName, qualified.join(","))))
                << query.lastError().text().toStdString();
        m_pTrackSource = QSharedPointer<BaseTrackCache>(new BaseTrackCache(internalCollection(),
                tableName,
                LIBRARYTABLE_ID,
                columns,
                {LIBRARYTABLE_ARTIST, LIBRARYTABLE_TITLE},
                true));
        internalCollection()->connectTrackSource(m_pTrackSource);
    }

    QSharedPointer<BaseTrackCache> m_pTrackSource;
};

TEST_F(LibraryPhrasesColumnTest, ShowsTheMoodAndTheCountAndIsHiddenByDefault) {
    TrackId trackId;
    {
        const TrackPointer pTrack = addTrack(QStringLiteral("column.wav"));
        ASSERT_TRUE(pTrack);
        trackId = pTrack->getId();
    }
    {
        PhraseDao dao;
        dao.initialize(dbConnection());
        ASSERT_TRUE(dao.save(trackId, stickSample()));
    }
    connectTrackSource();
    LibraryTableModel tableModel(nullptr,
            trackCollectionManager(),
            "mixxx.db.model.phrases.columntest");
    tableModel.setTableModel();
    tableModel.select();
    const int column = tableModel.fieldIndex(LIBRARYTABLE_PHRASES);
    ASSERT_GE(column, 0);
    EXPECT_TRUE(tableModel.isColumnHiddenByDefault(column));
    EXPECT_EQ(QStringLiteral("Phrases"),
            tableModel.headerData(column, Qt::Horizontal, Qt::DisplayRole).toString());
    ASSERT_EQ(1, tableModel.rowCount());
    EXPECT_EQ(QStringLiteral("High (7)"),
            tableModel.data(tableModel.index(0, column), Qt::DisplayRole).toString());
}

} // namespace

// End of AI-generated text.
