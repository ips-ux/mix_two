#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Export from the drill-in sidebar, the parts that need no widget: the drag
// data of several sidebar items, the playlists in it, the connected sticks,
// the entries of the "Export to device" menu, and the state of a drag that
// opens the stick headers as drop targets.

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <functional>

class SidebarSections;

namespace sidebarexport {

/// The drag data of sidebar items: one drag ID per line, in the given order.
QByteArray encodeNodeIds(const QStringList& nodeIds);
/// The drag IDs in the data; empty lines are skipped.
QStringList decodeNodeIds(const QByteArray& data);

/// The playlist IDs of the "playlist:<id>" drag IDs, in their order, each
/// once. Folders and other items are left out.
QList<int> playlistIdsOfNodes(const QStringList& nodeIds);

/// The playlist IDs in a folder and in the folders below it.
using FolderPlaylistsFunction = std::function<QList<int>(int folderId)>;
/// As above, but a "folder:<id>" drag ID gives the playlists in the folder
/// (through `folderPlaylists`) at its place in the order.
QList<int> playlistIdsOfNodes(const QStringList& nodeIds,
        const FolderPlaylistsFunction& folderPlaylists);

/// A connected stick: the label of its sidebar header and its root folder.
struct StickTarget {
    QString label;
    QString root;

    bool operator==(const StickTarget& other) const {
        return label == other.label && root == other.root;
    }
};

/// The sticks of the sidebar sections, in section order.
QList<StickTarget> connectedSticks(const SidebarSections& sections);

/// One entry of the menu "Export to device". An empty `stickRoot` is the
/// entry "Choose..." (the export dialog with no stick chosen).
struct ExportMenuEntry {
    QString text;
    QString stickRoot;

    bool operator==(const ExportMenuEntry& other) const {
        return text == other.text && stickRoot == other.stickRoot;
    }
};

/// One entry per stick (its label), then "Choose...".
QList<ExportMenuEntry> exportMenuEntries(const QList<StickTarget>& sticks);

} // namespace sidebarexport

/// The state of a drag of sidebar items over the drill-in sidebar. A drag
/// with at least one playlist shows the stick headers as drop targets; the
/// header under the mouse is highlighted; a drop on a stick header asks for
/// the export of the playlists to that stick. The widget draws what this
/// object says.
class SidebarDragState : public QObject {
    Q_OBJECT
  public:
    explicit SidebarDragState(const SidebarSections* pSections, QObject* pParent = nullptr);
    ~SidebarDragState() override;

    /// Lets a dragged folder export its playlists. With no function, a
    /// folder is left out.
    void setFolderPlaylistsFunction(sidebarexport::FolderPlaylistsFunction folderPlaylists);

    /// A drag of these items starts.
    void begin(const QStringList& nodeIds);
    bool isActive() const;
    /// True while the drag holds a playlist: the stick headers are open.
    bool sticksShown() const;
    /// True for a stick section while the sticks are shown.
    bool isDropTarget(int section) const;
    /// The mouse is over the header of `section` (-1: over none).
    void hover(int section);
    /// The highlighted section, else -1.
    int highlightedSection() const;
    /// A drop on the header of `section`. True when it asked for an export.
    /// The drag ends in every case.
    bool drop(int section);
    /// The drag ends with no drop.
    void cancel();

  signals:
    void sticksShownChanged(bool shown);
    void highlightChanged(int section);
    void exportToStickRequested(const QList<int>& playlistIds, const QString& stickRoot);

  private:
    void end();

    const SidebarSections* m_pSections;
    sidebarexport::FolderPlaylistsFunction m_folderPlaylists;
    QList<int> m_playlistIds;
    bool m_active = false;
    int m_highlighted = -1;
};
// End of AI-generated text.
