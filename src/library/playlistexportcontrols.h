#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The controls of the button "Export playlist to device" above the track list:
// [Library],playlist_selected (read only: 1 while a playlist or a history
// list is shown, else 0) and [Library],export_playlist_to_device (push: asks
// for the export of that playlist). The skin places the button.

#include <QObject>
#include <memory>

class ControlObject;
class ControlPushButton;

class PlaylistExportControls : public QObject {
    Q_OBJECT
  public:
    explicit PlaylistExportControls(QObject* pParent = nullptr);
    ~PlaylistExportControls() override;

    /// The playlist that the track list shows now; -1 (no playlist) clears it.
    void setSelectedPlaylist(int playlistId);
    int selectedPlaylist() const;

  signals:
    /// The button was pushed while a playlist is shown.
    void exportPlaylistRequested(int playlistId);

  private:
    std::unique_ptr<ControlObject> m_pPlaylistSelected;
    std::unique_ptr<ControlPushButton> m_pExportPlaylist;
    int m_playlistId = -1;
};
// End of AI-generated text.
