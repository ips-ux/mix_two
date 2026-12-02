// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QFile>
#include <QImage>
#include <QLabel>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTreeWidget>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/hotcuebanks/hotcuebankviewmodel.h"
#include "test/mixxxdbtest.h"

namespace {

class HotCueBankViewModelTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_pModel = std::make_unique<HotCueBankViewModel>(dbConnection());
    }

    /// Adds a library track with a title. Returns its ID.
    TrackId addTrack(int id, const QString& title, bool deleted = false) {
        QSqlQuery query(dbConnection());
        query.prepare(QStringLiteral(
                "INSERT INTO library (id, title, mixxx_deleted) VALUES (:id, :title, :deleted)"));
        query.bindValue(QStringLiteral(":id"), id);
        query.bindValue(QStringLiteral(":title"), title);
        query.bindValue(QStringLiteral(":deleted"), deleted ? 1 : 0);
        EXPECT_TRUE(query.exec()) << query.lastError().text().toStdString();
        return TrackId(QVariant(id));
    }

    /// Adds a hot cue (0 is hot cue A) to a track.
    void addHotCue(TrackId trackId, int hotCue, const QString& label, QRgb color) {
        QSqlQuery query(dbConnection());
        query.prepare(QStringLiteral(
                "INSERT INTO cues (track_id, type, position, length, hotcue, label, color) "
                "VALUES (:track_id, 1, :position, 0, :hotcue, :label, :color)"));
        query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
        query.bindValue(QStringLiteral(":position"), 1000.0 * (hotCue + 1));
        query.bindValue(QStringLiteral(":hotcue"), hotCue);
        // The column takes no NULL: a hot cue with no label has an empty one.
        query.bindValue(QStringLiteral(":label"), label.isNull() ? QStringLiteral("") : label);
        query.bindValue(QStringLiteral(":color"), static_cast<qint64>(color & 0xFFFFFF));
        EXPECT_TRUE(query.exec()) << query.lastError().text().toStdString();
    }

    void setDeleted(TrackId trackId) {
        QSqlQuery query(dbConnection());
        query.prepare(QStringLiteral("UPDATE library SET mixxx_deleted = 1 WHERE id = :id"));
        query.bindValue(QStringLiteral(":id"), trackId.toVariant());
        EXPECT_TRUE(query.exec()) << query.lastError().text().toStdString();
    }

    std::unique_ptr<HotCueBankViewModel> m_pModel;
};

TEST_F(HotCueBankViewModelTest, ListsAndFoldersInTheirOrder) {
    const int folder = m_pModel->createFolder(QStringLiteral("Sets"));
    const int first = m_pModel->createList(QStringLiteral("Opening"));
    const int inside = m_pModel->createList(QStringLiteral("Peak"), folder);
    ASSERT_GE(folder, 0);
    ASSERT_GE(first, 0);
    ASSERT_GE(inside, 0);

    const QList<HotCueBankList> top = m_pModel->lists();
    ASSERT_EQ(2, top.size());
    EXPECT_EQ(QStringLiteral("Sets"), top[0].name);
    EXPECT_TRUE(top[0].isFolder);
    EXPECT_EQ(QStringLiteral("Opening"), top[1].name);
    ASSERT_EQ(1, m_pModel->lists(folder).size());
    EXPECT_EQ(QStringLiteral("Peak"), m_pModel->lists(folder)[0].name);

    EXPECT_TRUE(m_pModel->rename(first, QStringLiteral("Warm Up")));
    EXPECT_EQ(QStringLiteral("Warm Up"), m_pModel->lists()[1].name);
    EXPECT_FALSE(m_pModel->rename(first, QStringLiteral("  ")));

    EXPECT_TRUE(m_pModel->remove(folder));
    ASSERT_EQ(1, m_pModel->lists().size());
    EXPECT_EQ(0, m_pModel->lists()[0].position);
}

TEST_F(HotCueBankViewModelTest, MovesAListIntoAFolder) {
    const int folder = m_pModel->createFolder(QStringLiteral("Sets"));
    const int inner = m_pModel->createFolder(QStringLiteral("Inner"), folder);
    const int first = m_pModel->createList(QStringLiteral("One"));
    const int second = m_pModel->createList(QStringLiteral("Two"));

    EXPECT_TRUE(m_pModel->moveToFolder(first, folder));
    // The lists after it in the old folder move up; it goes to the end of
    // the new folder.
    const QList<HotCueBankList> top = m_pModel->lists();
    ASSERT_EQ(2, top.size());
    EXPECT_EQ(second, top[1].id);
    EXPECT_EQ(1, top[1].position);
    const QList<HotCueBankList> inFolder = m_pModel->lists(folder);
    ASSERT_EQ(2, inFolder.size());
    EXPECT_EQ(first, inFolder[1].id);
    EXPECT_EQ(1, inFolder[1].position);

    // Back to the top level.
    EXPECT_TRUE(m_pModel->moveToFolder(first, HotCueBankDao::kTopLevel));
    EXPECT_EQ(3, m_pModel->lists().size());

    // A folder never goes into itself or into a folder that it holds, and a
    // list is not a target.
    EXPECT_FALSE(m_pModel->moveToFolder(folder, folder));
    EXPECT_FALSE(m_pModel->moveToFolder(folder, inner));
    EXPECT_FALSE(m_pModel->moveToFolder(second, first));
    // The targets of the menu: every folder that the item can go into.
    const QList<HotCueBankList> targets = m_pModel->moveTargets(folder);
    EXPECT_TRUE(targets.isEmpty());
    EXPECT_EQ(2, m_pModel->moveTargets(second).size());
}

TEST_F(HotCueBankViewModelTest, SetsArtworkFromAFile) {
    const int list = m_pModel->createList(QStringLiteral("Art"));
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("art.jpg"));
    QImage image(32, 32, QImage::Format_RGB32);
    image.fill(Qt::blue);
    ASSERT_TRUE(image.save(path, "JPG"));

    EXPECT_TRUE(m_pModel->setArtworkFromFile(list, path));
    const QImage stored = m_pModel->artwork(list);
    EXPECT_FALSE(stored.isNull());
    EXPECT_EQ(QSize(32, 32), stored.size());

    EXPECT_FALSE(m_pModel->setArtworkFromFile(list, dir.filePath(QStringLiteral("none.jpg"))));
    EXPECT_FALSE(m_pModel->artwork(list).isNull());

    EXPECT_TRUE(m_pModel->clearArtwork(list));
    EXPECT_TRUE(m_pModel->artwork(list).isNull());
}

TEST_F(HotCueBankViewModelTest, EightPadsAndEmptyPadsAreGrey) {
    const int list = m_pModel->createList(QStringLiteral("Pads"));
    const QList<HotCueBankPad> pads = m_pModel->pads(list);
    ASSERT_EQ(8, pads.size());
    for (int slot = 0; slot < 8; ++slot) {
        EXPECT_EQ(slot, pads[slot].slot);
        EXPECT_EQ(QChar('A' + slot), pads[slot].letter);
        EXPECT_TRUE(pads[slot].isEmpty());
    }
    // A folder has no pads.
    const int folder = m_pModel->createFolder(QStringLiteral("Folder"));
    EXPECT_TRUE(m_pModel->pads(folder).isEmpty());
}

TEST_F(HotCueBankViewModelTest, ADroppedTrackGivesItsFirstHotCue) {
    const int list = m_pModel->createList(QStringLiteral("Drops"));
    const TrackId track = addTrack(1, QStringLiteral("Night Drive"));
    addHotCue(track, 3, QStringLiteral("Drop"), qRgb(0, 255, 0));
    addHotCue(track, 1, QStringLiteral("Intro"), qRgb(255, 0, 0));

    EXPECT_TRUE(m_pModel->assignTrack(list, 2, track));
    const HotCueBankPad pad = m_pModel->pads(list)[2];
    EXPECT_FALSE(pad.isEmpty());
    EXPECT_EQ(track, pad.trackId);
    EXPECT_EQ(QStringLiteral("Night Drive"), pad.title);
    EXPECT_EQ(1, pad.hotCueIndex);
    EXPECT_EQ(QStringLiteral("Intro"), pad.hotCueName);
    EXPECT_EQ(QColor(255, 0, 0), pad.color);

    // A track with no hot cue does not go on a pad.
    const TrackId noCues = addTrack(2, QStringLiteral("Plain"));
    EXPECT_FALSE(m_pModel->assignTrack(list, 3, noCues));
    EXPECT_TRUE(m_pModel->pads(list)[3].isEmpty());
}

TEST_F(HotCueBankViewModelTest, PicksAnotherHotCueAndClears) {
    const int list = m_pModel->createList(QStringLiteral("Pick"));
    const TrackId track = addTrack(1, QStringLiteral("Night Drive"));
    addHotCue(track, 0, QStringLiteral("Intro"), qRgb(255, 0, 0));
    addHotCue(track, 5, QString(), qRgb(0, 0, 255));
    ASSERT_TRUE(m_pModel->assignTrack(list, 0, track));

    const QList<HotCueBankTrackCue> cues = m_pModel->hotCuesOf(track);
    ASSERT_EQ(2, cues.size());
    EXPECT_EQ(0, cues[0].index);
    EXPECT_EQ(5, cues[1].index);

    EXPECT_TRUE(m_pModel->pickHotCue(list, 0, 5));
    HotCueBankPad pad = m_pModel->pads(list)[0];
    EXPECT_EQ(5, pad.hotCueIndex);
    // A hot cue with no name shows its letter.
    EXPECT_EQ(QStringLiteral("Hot Cue F"), pad.hotCueName);
    EXPECT_EQ(QColor(0, 0, 255), pad.color);

    // Only a hot cue that the track has, and only on a pad with a track.
    EXPECT_FALSE(m_pModel->pickHotCue(list, 0, 2));
    EXPECT_FALSE(m_pModel->pickHotCue(list, 1, 0));
    EXPECT_EQ(5, m_pModel->pads(list)[0].hotCueIndex);

    EXPECT_TRUE(m_pModel->clearPad(list, 0));
    EXPECT_TRUE(m_pModel->pads(list)[0].isEmpty());
}

TEST_F(HotCueBankViewModelTest, HidesBanksOfDeletedTracks) {
    const int list = m_pModel->createList(QStringLiteral("Hidden"));
    const TrackId kept = addTrack(1, QStringLiteral("Kept"));
    const TrackId gone = addTrack(2, QStringLiteral("Gone"));
    const TrackId deleted = addTrack(3, QStringLiteral("Deleted"), true);
    addHotCue(kept, 0, QString(), qRgb(255, 0, 0));
    addHotCue(gone, 0, QString(), qRgb(255, 0, 0));
    addHotCue(deleted, 0, QString(), qRgb(255, 0, 0));
    ASSERT_TRUE(m_pModel->assignTrack(list, 0, kept));
    ASSERT_TRUE(m_pModel->assignTrack(list, 1, gone));
    // A deleted track does not go on a pad.
    EXPECT_FALSE(m_pModel->assignTrack(list, 2, deleted));

    setDeleted(gone);
    QList<HotCueBankPad> pads = m_pModel->pads(list);
    EXPECT_FALSE(pads[0].isEmpty());
    EXPECT_TRUE(pads[1].isEmpty());
    // The lists give the visible banks only.
    ASSERT_EQ(1, m_pModel->lists()[0].banks.size());
    EXPECT_EQ(kept, m_pModel->lists()[0].banks[0].trackId);

    // A track that is not in the library at all is hidden too.
    {
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec(QStringLiteral("DELETE FROM library WHERE id = 1")));
    }
    pads = m_pModel->pads(list);
    EXPECT_TRUE(pads[0].isEmpty());
    // The pad of a hidden bank takes a new track.
    const TrackId other = addTrack(4, QStringLiteral("Other"));
    addHotCue(other, 0, QString(), qRgb(255, 0, 0));
    EXPECT_TRUE(m_pModel->assignTrack(list, 1, other));
    EXPECT_EQ(other, m_pModel->pads(list)[1].trackId);
}

// The Hot Cue Banks view in the dark LateNight skin: the list area is dark as
// the other library lists, and the hint text is light.
class HotCueBankSkinTest : public MixxxTest {};

TEST_F(HotCueBankSkinTest, LateNightGivesTheBankListADarkBackgroundAndTheHintLightText) {
    QFile file(config()->getResourcePath() + QStringLiteral("skins/LateNight/style.qss"));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QWidget view;
    view.setObjectName(QStringLiteral("HotCueBanks"));
    auto* pLists = new QTreeWidget(&view);
    pLists->setObjectName(QStringLiteral("HotCueBankLists"));
    auto* pName = new QLabel(QStringLiteral("List"), &view);
    pName->setObjectName(QStringLiteral("HotCueBankListName"));
    auto* pHint = new QLabel(QStringLiteral("Hint"), &view);
    pHint->setObjectName(QStringLiteral("HotCueBankHint"));
    view.setStyleSheet(QString::fromUtf8(file.readAll()));
    view.ensurePolished();
    pLists->ensurePolished();
    pName->ensurePolished();
    pHint->ensurePolished();

    EXPECT_LT(pLists->palette().color(QPalette::Base).lightness(), 64);
    EXPECT_GT(pLists->palette().color(QPalette::Text).lightness(), 128);
    EXPECT_GT(pName->palette().color(QPalette::WindowText).lightness(), 128);
    EXPECT_GT(pHint->palette().color(QPalette::WindowText).lightness(), 128);
}

} // namespace
// End of AI-generated text.
