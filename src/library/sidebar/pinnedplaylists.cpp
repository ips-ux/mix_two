// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/pinnedplaylists.h"

#include <QUrl>

#include "moc_pinnedplaylists.cpp"

const ConfigKey kPinnedPlaylistsConfigKey(
        QStringLiteral("[Library]"), QStringLiteral("pinned_playlists"));

namespace {

const QChar kPinSeparator = QLatin1Char(',');

QString lastKey(const SidebarPath& path) {
    return path.isEmpty() ? QString() : path.steps().last().key;
}

} // namespace

PinnedPlaylists::PinnedPlaylists(UserSettingsPointer pConfig,
        const QString& playlistRootKey,
        QObject* pParent)
        : QObject(pParent),
          m_pConfig(std::move(pConfig)),
          m_playlistRootKey(playlistRootKey) {
    load();
}

PinnedPlaylists::~PinnedPlaylists() = default;

bool PinnedPlaylists::canPin(const SidebarPath& path) const {
    if (path.depth() < 2) {
        return false;
    }
    return rootKeys().contains(path.steps().first().key);
}

QList<SidebarPath> PinnedPlaylists::pins() const {
    return m_pins;
}

int PinnedPlaylists::count() const {
    return static_cast<int>(m_pins.size());
}

bool PinnedPlaylists::isPinned(const SidebarPath& path) const {
    return !path.isEmpty() && isPinnedKey(lastKey(path));
}

bool PinnedPlaylists::isPinnedKey(const QString& playlistKey) const {
    if (playlistKey.isEmpty()) {
        return false;
    }
    for (const auto& pin : m_pins) {
        if (lastKey(pin) == playlistKey) {
            return true;
        }
    }
    return false;
}

bool PinnedPlaylists::pin(const SidebarPath& path) {
    if (!canPin(path) || isPinned(path)) {
        return false;
    }
    m_pins.append(path);
    save();
    emit changed();
    return true;
}

bool PinnedPlaylists::unpin(const SidebarPath& path) {
    const QString key = lastKey(path);
    for (int row = 0; row < m_pins.size(); ++row) {
        if (lastKey(m_pins[row]) == key) {
            return unpinAt(row);
        }
    }
    return false;
}

bool PinnedPlaylists::unpinAt(int row) {
    if (row < 0 || row >= m_pins.size()) {
        return false;
    }
    m_pins.removeAt(row);
    save();
    emit changed();
    return true;
}

bool PinnedPlaylists::move(int from, int to) {
    if (from < 0 || from >= m_pins.size() || to < 0 || to >= m_pins.size()) {
        return false;
    }
    if (from == to) {
        return true;
    }
    m_pins.move(from, to);
    save();
    emit changed();
    return true;
}

void PinnedPlaylists::updatePath(int row, const SidebarPath& path) {
    if (row < 0 || row >= m_pins.size() || !canPin(path) || m_pins[row] == path) {
        return;
    }
    // No `changed`: the list model calls this while it finds the pins.
    m_pins[row] = path;
    save();
}

void PinnedPlaylists::load() {
    m_pins.clear();
    if (!m_pConfig) {
        return;
    }
    const QString text = m_pConfig->getValueString(kPinnedPlaylistsConfigKey);
    const QStringList entries = text.split(kPinSeparator, Qt::SkipEmptyParts);
    for (const QString& entry : entries) {
        const SidebarPath path = SidebarPath::fromString(
                QUrl::fromPercentEncoding(entry.toUtf8()));
        // An entry that is not a pin path is skipped; the next save drops it.
        if (canPin(path) && !isPinned(path)) {
            m_pins.append(path);
        }
    }
}

void PinnedPlaylists::save() const {
    if (!m_pConfig) {
        return;
    }
    QStringList entries;
    entries.reserve(m_pins.size());
    for (const auto& pin : m_pins) {
        entries.append(QString::fromUtf8(QUrl::toPercentEncoding(pin.toString())));
    }
    m_pConfig->setValue(kPinnedPlaylistsConfigKey, entries.join(kPinSeparator));
}

void PinnedPlaylists::setRootKeys(const QStringList& rootKeys) {
    if (rootKeys == this->rootKeys()) {
        return;
    }
    m_rootKeys = rootKeys;
    // Pins below a root that was not allowed at the start were skipped by
    // load(): read them again.
    load();
    emit changed();
}

QStringList PinnedPlaylists::rootKeys() const {
    if (m_rootKeys.isEmpty()) {
        return QStringList{m_playlistRootKey};
    }
    return m_rootKeys;
}
// End of AI-generated text.
