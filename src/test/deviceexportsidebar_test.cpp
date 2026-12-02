// AI-generated (Claude Code). Start of AI-generated text.
// Export from the sidebar: the export dialog with a stick and several
// playlists chosen (a drop on a stick header, the menu "Export to device >
// <stick>"), and the controls of the button "Export playlist to device".
#include <gtest/gtest.h>

#include <QSignalSpy>
#include <QTemporaryDir>

#include "control/controlobject.h"
#include "library/dao/playlistdao.h"
#include "library/export/devicelibraryplusexportrequest.h"
#include "library/export/dlgdeviceexport.h"
#include "library/playlistexportcontrols.h"
#include "test/librarytest.h"
#include "test/mixxxtest.h"

using namespace mixxx;

namespace {

class DeviceExportSidebarTest : public LibraryTest {
  protected:
    void SetUp() override {
        ASSERT_TRUE(m_stick.isValid());
        PlaylistDAO& playlists = internalCollection()->getPlaylistDAO();
        m_first = playlists.createPlaylist(QStringLiteral("Warmup"));
        m_second = playlists.createPlaylist(QStringLiteral("Peak"));
        m_third = playlists.createPlaylist(QStringLiteral("Closing"));
        ASSERT_GE(m_first, 0);
        ASSERT_GE(m_second, 0);
        ASSERT_GE(m_third, 0);
    }

    QTemporaryDir m_stick;
    int m_first = -1;
    int m_second = -1;
    int m_third = -1;
};

TEST_F(DeviceExportSidebarTest, TheDialogChoosesTheStickAndEveryDroppedPlaylist) {
    DlgDeviceExport dialog(nullptr, config(), trackCollectionManager());

    dialog.setInitialStickAndPlaylists(m_stick.path(), {m_first, m_third});

    // The folder is no mounted volume: it is added to the list and chosen.
    EXPECT_EQ(m_stick.path(), dialog.selectedStickRoot());
    const auto pRequest = dialog.makeRequest(dialog.selectedStickRoot());
    EXPECT_EQ(m_stick.path(), pRequest->stickRoot);
    EXPECT_EQ((QSet<int>{m_first, m_third}), pRequest->playlistIds);
    EXPECT_TRUE(pRequest->crateIds.isEmpty());
    EXPECT_TRUE(pRequest->trackIds.isEmpty());
}

TEST_F(DeviceExportSidebarTest, UnknownPlaylistsAreIgnored) {
    DlgDeviceExport dialog(nullptr, config(), trackCollectionManager());

    dialog.setInitialStickAndPlaylists(m_stick.path(), {m_second, 987654});

    EXPECT_EQ((QSet<int>{m_second}),
            dialog.makeRequest(dialog.selectedStickRoot())->playlistIds);
}

TEST_F(DeviceExportSidebarTest, ChosenPlaylistsReplaceTheTracksOfTheTrackMenu) {
    DlgDeviceExport dialog(nullptr, config(), trackCollectionManager());
    dialog.setInitialTracks({TrackId(QVariant(7))});

    dialog.setInitialStickAndPlaylists(m_stick.path(), {m_first});

    const auto pRequest = dialog.makeRequest(dialog.selectedStickRoot());
    EXPECT_TRUE(pRequest->trackIds.isEmpty());
    EXPECT_EQ((QSet<int>{m_first}), pRequest->playlistIds);
}

TEST_F(DeviceExportSidebarTest, AnEmptyStickRootKeepsTheStickThatTheDialogHad) {
    DlgDeviceExport dialog(nullptr, config(), trackCollectionManager());
    dialog.setInitialStickAndPlaylists(m_stick.path(), {m_first});
    ASSERT_EQ(m_stick.path(), dialog.selectedStickRoot());

    // "Export to device > Choose...": playlists only.
    dialog.setInitialStickAndPlaylists(QString(), {m_second, m_third});

    EXPECT_EQ(m_stick.path(), dialog.selectedStickRoot());
    EXPECT_EQ((QSet<int>{m_second, m_third}),
            dialog.makeRequest(dialog.selectedStickRoot())->playlistIds);
}

// The controls of the button above the track list.
class DeviceExportButtonTest : public MixxxTest {};

TEST_F(DeviceExportButtonTest, PlaylistSelectedFollowsTheShownPlaylist) {
    PlaylistExportControls controls;
    const ConfigKey selectedKey(QStringLiteral("[Library]"), QStringLiteral("playlist_selected"));
    ASSERT_TRUE(ControlObject::exists(selectedKey));
    EXPECT_EQ(0.0, ControlObject::get(selectedKey));

    controls.setSelectedPlaylist(5);
    EXPECT_EQ(5, controls.selectedPlaylist());
    EXPECT_EQ(1.0, ControlObject::get(selectedKey));

    controls.setSelectedPlaylist(-1);
    EXPECT_EQ(-1, controls.selectedPlaylist());
    EXPECT_EQ(0.0, ControlObject::get(selectedKey));
}

TEST_F(DeviceExportButtonTest, ThePushAsksForTheExportOfTheShownPlaylistOnly) {
    PlaylistExportControls controls;
    const ConfigKey pushKey(
            QStringLiteral("[Library]"), QStringLiteral("export_playlist_to_device"));
    ASSERT_TRUE(ControlObject::exists(pushKey));
    QSignalSpy requested(&controls, &PlaylistExportControls::exportPlaylistRequested);

    // No playlist shown: nothing.
    ControlObject::set(pushKey, 1.0);
    ControlObject::set(pushKey, 0.0);
    EXPECT_EQ(0, requested.count());

    controls.setSelectedPlaylist(5);
    ControlObject::set(pushKey, 1.0);
    ControlObject::set(pushKey, 0.0); // the release asks nothing
    ASSERT_EQ(1, requested.count());
    EXPECT_EQ(5, requested.at(0).at(0).toInt());
}

} // namespace
// End of AI-generated text.
