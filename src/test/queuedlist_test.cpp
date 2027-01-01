// AI-generated (Claude Code). Start of AI-generated text.
#include "library/autodj/queuedlist.h"

#include <gtest/gtest.h>

#include <QAction>
#include <QMetaObject>

#include "control/controlobject.h"
#include "library/dao/trackschema.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "test/librarytest.h"
#include "track/track.h"
#include "widget/wtrackmenu.h"

namespace {

class QueuedListTest : public LibraryTest {
  protected:
    PlaylistDAO& playlistDao() const {
        return internalCollection()->getPlaylistDAO();
    }

    TrackId addTrack(const QString& relativePath) {
        TrackPointer pTrack = getOrAddTrackByLocation(
                getTestDir().filePath(relativePath));
        return pTrack ? pTrack->getId() : TrackId();
    }

    void makeAutoDjPlaylist() {
        if (playlistDao().getPlaylistIdFromName(AUTODJ_TABLE) < 0) {
            ASSERT_GE(playlistDao().createPlaylist(
                              AUTODJ_TABLE, PlaylistDAO::PLHT_AUTO_DJ),
                    0);
        }
    }

    static QAction* findActionWithText(const QMenu& menu, const QString& text) {
        const auto actions = menu.actions();
        for (QAction* pAction : actions) {
            if (pAction->text() == text) {
                return pAction;
            }
        }
        return nullptr;
    }
};

TEST_F(QueuedListTest, ShownNameIsQueuedWhenNothingIsSet) {
    EXPECT_EQ(QueuedList::Name::Queued, QueuedList::nameFromConfig(config()));
    const auto name = QueuedList::nameFromConfig(config());
    EXPECT_EQ(QStringLiteral("Queued"), QueuedList::shownName(name));
    EXPECT_EQ(QStringLiteral("Add to Queued Tracks"), QueuedList::addToMenuText(name));
    EXPECT_EQ(QStringLiteral("Show as Requests"), QueuedList::switchNameMenuText(name));
}

TEST_F(QueuedListTest, ShownNameFollowsTheConfigValue) {
    config()->setValue(QueuedList::kNameConfigKey, QStringLiteral("Requests"));
    auto name = QueuedList::nameFromConfig(config());
    EXPECT_EQ(QueuedList::Name::Requests, name);
    EXPECT_EQ(QStringLiteral("Requests"), QueuedList::shownName(name));
    EXPECT_EQ(QStringLiteral("Add to Requests"), QueuedList::addToMenuText(name));
    EXPECT_EQ(QStringLiteral("Show as Queued"), QueuedList::switchNameMenuText(name));

    // An unknown value gives the default name.
    config()->setValue(QueuedList::kNameConfigKey, QStringLiteral("Tag List"));
    name = QueuedList::nameFromConfig(config());
    EXPECT_EQ(QueuedList::Name::Queued, name);
}

TEST_F(QueuedListTest, SetNameWritesTheConfigValue) {
    QueuedList::setName(config(), QueuedList::Name::Requests);
    EXPECT_EQ(QStringLiteral("Requests"),
            config()->getValueString(QueuedList::kNameConfigKey));
    QueuedList::setName(config(), QueuedList::Name::Queued);
    EXPECT_EQ(QStringLiteral("Queued"),
            config()->getValueString(QueuedList::kNameConfigKey));
}

TEST_F(QueuedListTest, AddTracksAppendsToTheEndOfTheQueue) {
    makeAutoDjPlaylist();
    const TrackId first = addTrack(QStringLiteral("id3-test-data/all.mp3"));
    const TrackId second = addTrack(QStringLiteral("id3-test-data/artist.mp3"));
    const TrackId third = addTrack(
            QStringLiteral("id3-test-data/cover-test-\u00f8\u00e9~\u0142\u20ac\u02da-png.mp3"));
    ASSERT_TRUE(first.isValid());
    ASSERT_TRUE(second.isValid());
    ASSERT_TRUE(third.isValid());

    QueuedList::addTracks(trackCollectionManager(), TrackIdList{first});
    QueuedList::addTracks(trackCollectionManager(), TrackIdList{second, third});

    EXPECT_EQ((QList<TrackId>{first, second, third}), playlistDao().getAutoDJTrackIds());
}

TEST_F(QueuedListTest, TrackMenuItemFollowsTheShownName) {
    // The track menu reads these controls.
    ControlObject numSamplers(ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_samplers")));
    ControlObject numDecks(ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_decks")));
    ControlObject numPreviewDecks(
            ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_preview_decks")));
    WTrackMenu menu(nullptr, config(), nullptr, WTrackMenu::Feature::AutoDJ);
    QMetaObject::invokeMethod(&menu, "aboutToShow");
    EXPECT_NE(nullptr, findActionWithText(menu, QStringLiteral("Add to Queued Tracks")));
    // The Auto DJ items stay.
    EXPECT_NE(nullptr,
            findActionWithText(menu, QStringLiteral("Add to Auto DJ Queue (bottom)")));

    QueuedList::setName(config(), QueuedList::Name::Requests);
    QMetaObject::invokeMethod(&menu, "aboutToShow");
    EXPECT_NE(nullptr, findActionWithText(menu, QStringLiteral("Add to Requests")));
    EXPECT_EQ(nullptr, findActionWithText(menu, QStringLiteral("Add to Queued Tracks")));
}

} // namespace

// End of AI-generated text.
