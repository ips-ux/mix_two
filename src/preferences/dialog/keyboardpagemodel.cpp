// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/keyboardpagemodel.h"

#include <QBrush>
#include <QFont>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include "moc_keyboardpagemodel.cpp"

namespace {

const QString kCommentItem = QStringLiteral("//");
const QString kMenuGroup = QStringLiteral("[KeyboardShortcuts]");

struct FixedKey {
    Qt::Key key;
    const char* name;
};

// The keys that the library widgets handle themselves (the sidebar, the
// track table and the search box). They are not in the mapping and cannot be
// changed; a mapping key that uses one of them is shown as a clash.
const FixedKey kFixedKeys[] = {
        {Qt::Key_Return, QT_TRANSLATE_NOOP("KeyboardPageModel", "Load the track / open the item")},
        {Qt::Key_Up, QT_TRANSLATE_NOOP("KeyboardPageModel", "Move the selection up")},
        {Qt::Key_Down, QT_TRANSLATE_NOOP("KeyboardPageModel", "Move the selection down")},
        {Qt::Key_Left, QT_TRANSLATE_NOOP("KeyboardPageModel", "Close the sidebar item")},
        {Qt::Key_Right, QT_TRANSLATE_NOOP("KeyboardPageModel", "Open the sidebar item")},
        {Qt::Key_PageUp, QT_TRANSLATE_NOOP("KeyboardPageModel", "Move the selection a page up")},
        {Qt::Key_PageDown,
                QT_TRANSLATE_NOOP("KeyboardPageModel", "Move the selection a page down")},
        {Qt::Key_Home, QT_TRANSLATE_NOOP("KeyboardPageModel", "Go to the first row")},
        {Qt::Key_End, QT_TRANSLATE_NOOP("KeyboardPageModel", "Go to the last row")},
        {Qt::Key_Escape, QT_TRANSLATE_NOOP("KeyboardPageModel", "Leave the search / close")},
        {Qt::Key_Tab, QT_TRANSLATE_NOOP("KeyboardPageModel", "Go to the next pane")},
};

// Two mappings hold the same entries with the same keys (the text may differ).
bool sameEntries(const KeyboardMappingFile& a, const KeyboardMappingFile& b) {
    const QList<ConfigKey> keys = a.keys();
    if (keys != b.keys()) {
        return false;
    }
    for (const ConfigKey& key : keys) {
        if (a.key(key) != b.key(key)) {
            return false;
        }
    }
    return true;
}

} // namespace

KeyboardPageModel::KeyboardPageModel(QObject* pParent)
        : QAbstractTableModel(pParent) {
}

void KeyboardPageModel::load(const KeyboardMappingFile& mapping,
        const KeyboardMappingFile& shipped,
        const NameFunction& names) {
    beginResetModel();
    m_loaded = mapping;
    m_mapping = mapping;
    m_shipped = shipped;
    m_rows.clear();

    QSet<ConfigKey> seen;
    auto addRow = [&](const ConfigKey& key) {
        if (key.item == kCommentItem || seen.contains(key)) {
            return;
        }
        seen.insert(key);
        Row row;
        row.key = key;
        row.groupName = groupDisplayName(key.group);
        if (names) {
            row.actionName = names(key);
        }
        if (row.actionName.isEmpty()) {
            row.actionName = key.item;
        }
        row.defaultKeys = m_shipped.key(key);
        m_rows.append(row);
    };
    for (const ConfigKey& key : m_mapping.keys()) {
        addRow(key);
    }
    for (const ConfigKey& key : m_shipped.keys()) {
        addRow(key);
    }
    for (const FixedKey& fixed : kFixedKeys) {
        Row row;
        row.groupName = tr("Library");
        row.actionName = tr(fixed.name);
        row.keys = QKeySequence(fixed.key);
        row.defaultKeys = row.keys;
        row.fixed = true;
        m_rows.append(row);
    }
    for (int i = 0; i < m_rows.size(); ++i) {
        updateRowKeys(i);
    }
    updateClashes();
    endResetModel();
}

void KeyboardPageModel::updateRowKeys(int row) {
    Row& r = m_rows[row];
    if (r.fixed) {
        return;
    }
    if (m_mapping.hasEntry(r.key)) {
        r.keys = m_mapping.key(r.key);
    } else if (r.key.group == kMenuGroup) {
        // A menu entry with no line uses the menu's default, the shipped key.
        r.keys = r.defaultKeys;
    } else {
        // The app reads only the DJ's mapping: no line, no key.
        r.keys = QKeySequence();
    }
}

QList<int> KeyboardPageModel::updateClashes() {
    QHash<QKeySequence, QList<int>> rowsByKeys;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (!m_rows.at(i).keys.isEmpty()) {
            rowsByKeys[m_rows.at(i).keys].append(i);
        }
    }
    m_clashCount = 0;
    QList<bool> clash(m_rows.size(), false);
    for (auto it = rowsByKeys.cbegin(); it != rowsByKeys.cend(); ++it) {
        if (it.value().size() > 1) {
            ++m_clashCount;
            for (int i : it.value()) {
                clash[i] = true;
            }
        }
    }
    QList<int> changed;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).clash != clash.at(i)) {
            m_rows[i].clash = clash.at(i);
            changed.append(i);
        }
    }
    return changed;
}

void KeyboardPageModel::rowChanged(int row) {
    updateRowKeys(row);
    QList<int> changed = updateClashes();
    changed.append(row);
    for (int i : std::as_const(changed)) {
        emit dataChanged(index(i, 0), index(i, kColumnCount - 1));
    }
}

int KeyboardPageModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_rows.size());
}

int KeyboardPageModel::columnCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return kColumnCount;
}

QVariant KeyboardPageModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const Row& r = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case kGroupColumn:
            return r.groupName;
        case kActionColumn:
            return r.actionName;
        case kKeyColumn:
            return r.keys.toString(QKeySequence::NativeText);
        case kDefaultColumn:
            return r.defaultKeys.toString(QKeySequence::NativeText);
        default:
            return QVariant();
        }
    case Qt::ToolTipRole:
        if (index.column() == kActionColumn) {
            if (r.fixed) {
                return tr("A fixed key of the library; it cannot be changed.");
            }
            return QStringLiteral("%1 %2").arg(r.key.group, r.key.item);
        }
        if (index.column() == kKeyColumn && r.clash) {
            return tr("Also used by: %1")
                    .arg(clashPartners(index.row()).join(QStringLiteral(", ")));
        }
        return QVariant();
    case Qt::FontRole:
        if (index.column() == kKeyColumn && r.clash) {
            QFont font;
            font.setBold(true);
            return font;
        }
        return QVariant();
    case Qt::BackgroundRole:
        if (r.clash) {
            // Every cell of a row of a clash, so the two rows are easy to see.
            return QBrush(clashColor());
        }
        return QVariant();
    case Qt::ForegroundRole:
        if (r.fixed) {
            // A fixed row cannot change: grey text.
            return QBrush(Qt::gray);
        }
        return QVariant();
    case ConfigKeyRole:
        return QVariant::fromValue(r.key);
    case FixedRole:
        return r.fixed;
    case ClashRole:
        return r.clash;
    case KeySequenceRole:
        return r.keys;
    default:
        return QVariant();
    }
}

bool KeyboardPageModel::matchesFilter(int row, const QString& text) const {
    if (row < 0 || row >= m_rows.size()) {
        return false;
    }
    const QString needle = text.trimmed();
    if (needle.isEmpty()) {
        return true;
    }
    const Row& r = m_rows.at(row);
    const QString texts[] = {
            r.groupName,
            r.actionName,
            r.key.group,
            r.key.item,
            r.keys.toString(QKeySequence::NativeText),
            r.keys.toString(QKeySequence::PortableText),
    };
    for (const QString& haystack : texts) {
        if (haystack.contains(needle, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

QColor KeyboardPageModel::clashColor() {
    // Amber at a low alpha: the row shows as a warning on a dark and on a
    // light style, and the text keeps the colour of the style.
    return QColor(255, 170, 0, 80);
}

QVariant KeyboardPageModel::headerData(int section,
        Qt::Orientation orientation,
        int role) const {
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        switch (section) {
        case kGroupColumn:
            return tr("Group");
        case kActionColumn:
            return tr("Action");
        case kKeyColumn:
            return tr("Key");
        case kDefaultColumn:
            return tr("Default");
        default:
            break;
        }
    }
    return QAbstractTableModel::headerData(section, orientation, role);
}

Qt::ItemFlags KeyboardPageModel::flags(const QModelIndex& index) const {
    // Selectable, never edited in place (the capture box sets a key).
    return QAbstractTableModel::flags(index) & ~Qt::ItemIsEditable;
}

const KeyboardPageModel::Row& KeyboardPageModel::row(int row) const {
    static const Row kNoRow;
    if (row < 0 || row >= m_rows.size()) {
        return kNoRow;
    }
    return m_rows.at(row);
}

int KeyboardPageModel::rowOf(const ConfigKey& key) const {
    for (int i = 0; i < m_rows.size(); ++i) {
        if (!m_rows.at(i).fixed && m_rows.at(i).key == key) {
            return i;
        }
    }
    return -1;
}

QList<int> KeyboardPageModel::fixedRows() const {
    QList<int> rows;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).fixed) {
            rows.append(i);
        }
    }
    return rows;
}

bool KeyboardPageModel::isEditableRow(int row) const {
    return row >= 0 && row < m_rows.size() && !m_rows.at(row).fixed;
}

bool KeyboardPageModel::setKey(int row, const QKeySequence& keys) {
    if (!isEditableRow(row)) {
        return false;
    }
    m_mapping.setKey(m_rows.at(row).key, keys);
    rowChanged(row);
    return true;
}

bool KeyboardPageModel::clearKey(int row) {
    if (!isEditableRow(row)) {
        return false;
    }
    m_mapping.clearKey(m_rows.at(row).key);
    rowChanged(row);
    return true;
}

bool KeyboardPageModel::resetKey(int row) {
    if (!isEditableRow(row)) {
        return false;
    }
    m_mapping.resetKey(m_rows.at(row).key, m_shipped);
    rowChanged(row);
    return true;
}

void KeyboardPageModel::resetAll() {
    beginResetModel();
    m_mapping = m_shipped;
    for (int i = 0; i < m_rows.size(); ++i) {
        updateRowKeys(i);
    }
    updateClashes();
    endResetModel();
}

int KeyboardPageModel::clashCount() const {
    return m_clashCount;
}

QStringList KeyboardPageModel::clashPartners(int row) const {
    QStringList partners;
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).keys.isEmpty()) {
        return partners;
    }
    const QKeySequence keys = m_rows.at(row).keys;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (i != row && m_rows.at(i).keys == keys) {
            partners.append(QStringLiteral("%1 > %2").arg(
                    m_rows.at(i).groupName, m_rows.at(i).actionName));
        }
    }
    return partners;
}

bool KeyboardPageModel::isChanged() const {
    return !sameEntries(m_mapping, m_loaded);
}

bool KeyboardPageModel::isShipped() const {
    return m_mapping.toText() == m_shipped.toText();
}

const KeyboardMappingFile& KeyboardPageModel::mapping() const {
    return m_mapping;
}

QString KeyboardPageModel::groupDisplayName(const QString& group) {
    static const QRegularExpression kNumbered(QStringLiteral(
            "^\\[(Channel|PreviewDeck|Sampler|Microphone|Auxiliary)(\\d+)\\]$"));
    static const QRegularExpression kQuickEffect(
            QStringLiteral("^\\[QuickEffectRack1_\\[Channel(\\d+)\\]\\]$"));
    static const QRegularExpression kEqualizer(
            QStringLiteral("^\\[EqualizerRack1_\\[Channel(\\d+)\\]_Effect1\\]$"));

    QRegularExpressionMatch match = kNumbered.match(group);
    if (match.hasMatch()) {
        const QString kind = match.captured(1);
        const QString number = match.captured(2);
        if (kind == QStringLiteral("Channel")) {
            return tr("Deck %1").arg(number);
        }
        if (kind == QStringLiteral("PreviewDeck")) {
            return tr("Preview Deck %1").arg(number);
        }
        if (kind == QStringLiteral("Sampler")) {
            return tr("Sampler %1").arg(number);
        }
        if (kind == QStringLiteral("Microphone")) {
            return tr("Microphone %1").arg(number);
        }
        return tr("Auxiliary %1").arg(number);
    }
    match = kQuickEffect.match(group);
    if (match.hasMatch()) {
        return tr("Quick Effect Deck %1").arg(match.captured(1));
    }
    match = kEqualizer.match(group);
    if (match.hasMatch()) {
        return tr("Equalizer Deck %1").arg(match.captured(1));
    }
    if (group == QStringLiteral("[Microphone]")) {
        return tr("Microphone");
    }
    if (group == kMenuGroup) {
        return tr("Menu");
    }
    if (group == QStringLiteral("[Library]")) {
        return tr("Library");
    }
    if (group == QStringLiteral("[AutoDJ]")) {
        return tr("Auto DJ");
    }
    if (group == QStringLiteral("[Master]")) {
        return tr("Mixer");
    }
    if (group.startsWith(QLatin1Char('[')) && group.endsWith(QLatin1Char(']'))) {
        return group.mid(1, group.size() - 2);
    }
    return group;
}

// End of AI-generated text.
