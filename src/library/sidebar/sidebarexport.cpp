// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarexport.h"

#include <QObject>
#include <QSet>

#include "library/sidebar/sidebarsections.h"
#include "library/trackset/playlistdrop.h"
#include "moc_sidebarexport.cpp"

namespace sidebarexport {

QByteArray encodeNodeIds(const QStringList& nodeIds) {
    return nodeIds.join(QLatin1Char('\n')).toUtf8();
}

QStringList decodeNodeIds(const QByteArray& data) {
    QStringList nodeIds;
    const QStringList lines = QString::fromUtf8(data).split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const QString nodeId = line.trimmed();
        if (!nodeId.isEmpty()) {
            nodeIds.append(nodeId);
        }
    }
    return nodeIds;
}

QList<int> playlistIdsOfNodes(const QStringList& nodeIds) {
    return playlistIdsOfNodes(nodeIds, FolderPlaylistsFunction());
}

QList<int> playlistIdsOfNodes(const QStringList& nodeIds,
        const FolderPlaylistsFunction& folderPlaylists) {
    QList<int> playlistIds;
    QSet<int> seen;
    const auto add = [&playlistIds, &seen](int playlistId) {
        if (playlistId >= 0 && !seen.contains(playlistId)) {
            seen.insert(playlistId);
            playlistIds.append(playlistId);
        }
    };
    for (const QString& nodeId : nodeIds) {
        const playlistdrop::Node node = playlistdrop::parseNodeId(nodeId);
        if (node.kind == playlistdrop::NodeKind::Playlist) {
            add(node.id);
        } else if (node.kind == playlistdrop::NodeKind::Folder && folderPlaylists) {
            const QList<int> inFolder = folderPlaylists(node.id);
            for (int playlistId : inFolder) {
                add(playlistId);
            }
        }
    }
    return playlistIds;
}

QList<StickTarget> connectedSticks(const SidebarSections& sections) {
    QList<StickTarget> sticks;
    for (int section = 0; section < sections.count(); ++section) {
        if (sections.isLibrary(section)) {
            continue;
        }
        const QString root = sections.key(section);
        if (root.isEmpty()) {
            continue;
        }
        sticks.append(StickTarget{sections.label(section), root});
    }
    return sticks;
}

QList<ExportMenuEntry> exportMenuEntries(const QList<StickTarget>& sticks) {
    QList<ExportMenuEntry> entries;
    for (const StickTarget& stick : sticks) {
        entries.append(ExportMenuEntry{stick.label, stick.root});
    }
    entries.append(ExportMenuEntry{QObject::tr("Choose..."), QString()});
    return entries;
}

} // namespace sidebarexport

SidebarDragState::SidebarDragState(const SidebarSections* pSections, QObject* pParent)
        : QObject(pParent),
          m_pSections(pSections) {
}

SidebarDragState::~SidebarDragState() = default;

void SidebarDragState::setFolderPlaylistsFunction(
        sidebarexport::FolderPlaylistsFunction folderPlaylists) {
    m_folderPlaylists = std::move(folderPlaylists);
}

void SidebarDragState::begin(const QStringList& nodeIds) {
    if (m_active) {
        end();
    }
    if (nodeIds.isEmpty()) {
        return;
    }
    m_active = true;
    m_playlistIds = sidebarexport::playlistIdsOfNodes(nodeIds, m_folderPlaylists);
    if (!m_playlistIds.isEmpty()) {
        emit sticksShownChanged(true);
    }
}

bool SidebarDragState::isActive() const {
    return m_active;
}

bool SidebarDragState::sticksShown() const {
    return m_active && !m_playlistIds.isEmpty();
}

bool SidebarDragState::isDropTarget(int section) const {
    if (!sticksShown() || !m_pSections) {
        return false;
    }
    return section >= 0 && section < m_pSections->count() &&
            !m_pSections->isLibrary(section);
}

void SidebarDragState::hover(int section) {
    const int highlighted = isDropTarget(section) ? section : -1;
    if (highlighted == m_highlighted) {
        return;
    }
    m_highlighted = highlighted;
    emit highlightChanged(m_highlighted);
}

int SidebarDragState::highlightedSection() const {
    return m_highlighted;
}

bool SidebarDragState::drop(int section) {
    if (isDropTarget(section)) {
        const QString root = m_pSections->key(section);
        if (!root.isEmpty()) {
            const QList<int> playlistIds = m_playlistIds;
            end();
            emit exportToStickRequested(playlistIds, root);
            return true;
        }
    }
    end();
    return false;
}

void SidebarDragState::cancel() {
    end();
}

void SidebarDragState::end() {
    const bool wasShown = sticksShown();
    m_active = false;
    m_playlistIds.clear();
    if (m_highlighted != -1) {
        m_highlighted = -1;
        emit highlightChanged(-1);
    }
    if (wasShown) {
        emit sticksShownChanged(false);
    }
}
// End of AI-generated text.
