// AI-generated (Claude Code). Start of AI-generated text.
#include "library/playlistexportcontrols.h"

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "moc_playlistexportcontrols.cpp"

namespace {

const QString kLibraryGroup = QStringLiteral("[Library]");

} // namespace

PlaylistExportControls::PlaylistExportControls(QObject* pParent)
        : QObject(pParent),
          m_pPlaylistSelected(std::make_unique<ControlObject>(
                  ConfigKey(kLibraryGroup, QStringLiteral("playlist_selected")))),
          m_pExportPlaylist(std::make_unique<ControlPushButton>(
                  ConfigKey(kLibraryGroup, QStringLiteral("export_playlist_to_device")))) {
    m_pPlaylistSelected->setReadOnly();
    connect(m_pExportPlaylist.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                // On press only, and only while a playlist is shown.
                if (value > 0.0 && m_playlistId >= 0) {
                    emit exportPlaylistRequested(m_playlistId);
                }
            });
}

PlaylistExportControls::~PlaylistExportControls() = default;

void PlaylistExportControls::setSelectedPlaylist(int playlistId) {
    m_playlistId = playlistId >= 0 ? playlistId : -1;
    m_pPlaylistSelected->forceSet(m_playlistId >= 0 ? 1.0 : 0.0);
}

int PlaylistExportControls::selectedPlaylist() const {
    return m_playlistId;
}
// End of AI-generated text.
