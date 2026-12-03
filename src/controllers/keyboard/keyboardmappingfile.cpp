#include "controllers/keyboard/keyboardmappingfile.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <utility>

// AI-generated (Claude Code). Start of AI-generated text.

namespace {

const QString kMappingFileSuffix = QStringLiteral(".kbd.cfg");

bool isCommentText(const QString& trimmed) {
    return trimmed.startsWith(QLatin1String("//")) || trimmed.startsWith(QLatin1Char('#'));
}

// The same rule as ConfigObject::parse(): a trimmed line that starts with "["
// and ends with "]" is a group.
bool isGroupText(const QString& trimmed) {
    return trimmed.startsWith(QLatin1Char('[')) && trimmed.endsWith(QLatin1Char(']'));
}

// The leading spaces and tabs of a line.
QString leadingSpace(const QString& text) {
    int i = 0;
    while (i < text.size() && text.at(i).isSpace()) {
        ++i;
    }
    return text.left(i);
}

QString entryText(const QString& indent, const QString& item, const QKeySequence& keys) {
    if (keys.isEmpty()) {
        return indent + item;
    }
    return indent + item + QLatin1Char(' ') + keys.toString(QKeySequence::PortableText);
}

} // namespace

// static
KeyboardMappingFile KeyboardMappingFile::fromText(const QString& text) {
    KeyboardMappingFile mapping;
    if (text.isEmpty()) {
        return mapping;
    }
    QStringList rawLines = text.split(QLatin1Char('\n'));
    mapping.m_newlineAtEnd = text.endsWith(QLatin1Char('\n'));
    if (mapping.m_newlineAtEnd) {
        // split() gives an empty string after the last newline.
        rawLines.removeLast();
    }
    mapping.m_crlf = !rawLines.isEmpty() && rawLines.first().endsWith(QLatin1Char('\r'));

    const QRegularExpression space(QStringLiteral("\\s"));
    QString group;
    for (QString raw : std::as_const(rawLines)) {
        if (mapping.m_crlf && raw.endsWith(QLatin1Char('\r'))) {
            raw.chop(1);
        }
        Line line;
        line.text = raw;
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) {
            line.kind = Line::Kind::Blank;
        } else if (isCommentText(trimmed)) {
            line.kind = Line::Kind::Comment;
        } else if (isGroupText(trimmed)) {
            line.kind = Line::Kind::Group;
            group = trimmed;
        } else if (group.isEmpty()) {
            // The app ignores an entry before the first group: keep the line
            // as it is.
            line.kind = Line::Kind::Comment;
        } else {
            // The same split as ConfigObject::parse(): the item is the first
            // word, the key is the rest.
            line.kind = Line::Kind::Entry;
            const int split = trimmed.indexOf(space);
            const QString item = split < 0 ? trimmed : trimmed.left(split);
            const QString value = split < 0 ? QString() : trimmed.mid(split).trimmed();
            line.key = ConfigKey(group, item);
            // The same key as ConfigValueKbd gives: a text that QKeySequence
            // cannot read gives no key.
            const QKeySequence keys(value);
            line.keys = keys.toString().isEmpty() ? QKeySequence() : keys;
        }
        mapping.m_lines.append(line);
    }
    return mapping;
}

// static
bool KeyboardMappingFile::read(const QString& path, KeyboardMappingFile* pMapping) {
    if (!pMapping) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    *pMapping = fromText(QString::fromUtf8(file.readAll()));
    return true;
}

QString KeyboardMappingFile::toText() const {
    if (m_lines.isEmpty()) {
        return QString();
    }
    const QString lineEnd = m_crlf ? QStringLiteral("\r\n") : QStringLiteral("\n");
    QString text;
    for (int i = 0; i < m_lines.size(); ++i) {
        if (i > 0) {
            text += lineEnd;
        }
        text += m_lines.at(i).text;
    }
    if (m_newlineAtEnd) {
        text += lineEnd;
    }
    return text;
}

bool KeyboardMappingFile::write(const QString& path) const {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    const QByteArray bytes = toText().toUtf8();
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

QList<ConfigKey> KeyboardMappingFile::keys() const {
    QList<ConfigKey> result;
    for (const Line& line : m_lines) {
        if (line.kind == Line::Kind::Entry && !result.contains(line.key)) {
            result.append(line.key);
        }
    }
    return result;
}

int KeyboardMappingFile::lastEntryIndex(const ConfigKey& key) const {
    // The app reads the last line of an entry that is in the file twice.
    for (int i = m_lines.size() - 1; i >= 0; --i) {
        const Line& line = m_lines.at(i);
        if (line.kind == Line::Kind::Entry && line.key == key) {
            return i;
        }
    }
    return -1;
}

bool KeyboardMappingFile::hasEntry(const ConfigKey& key) const {
    return lastEntryIndex(key) >= 0;
}

QKeySequence KeyboardMappingFile::key(const ConfigKey& key) const {
    const int index = lastEntryIndex(key);
    return index < 0 ? QKeySequence() : m_lines.at(index).keys;
}

void KeyboardMappingFile::insertEntry(const Line& entry) {
    // After the last entry of the last group with that name (or after the
    // group line if the group has no entry).
    int insertAt = -1;
    bool inGroup = false;
    for (int i = 0; i < m_lines.size(); ++i) {
        const Line& line = m_lines.at(i);
        if (line.kind == Line::Kind::Group) {
            inGroup = line.text.trimmed() == entry.key.group;
            if (inGroup) {
                insertAt = i + 1;
            }
        } else if (inGroup && line.kind == Line::Kind::Entry) {
            insertAt = i + 1;
        }
    }
    if (insertAt >= 0) {
        m_lines.insert(insertAt, entry);
        return;
    }
    // A new group at the end of the file, after a blank line.
    if (!m_lines.isEmpty() && m_lines.last().kind != Line::Kind::Blank) {
        m_lines.append(Line());
    }
    Line group;
    group.kind = Line::Kind::Group;
    group.text = entry.key.group;
    m_lines.append(group);
    m_lines.append(entry);
}

void KeyboardMappingFile::setKey(const ConfigKey& key, const QKeySequence& keys) {
    const int index = lastEntryIndex(key);
    if (index >= 0) {
        Line& line = m_lines[index];
        if (line.keys == keys) {
            // The same key: keep the text ("play d" stays lowercase).
            return;
        }
        line.text = entryText(leadingSpace(line.text), key.item, keys);
        line.keys = keys;
        return;
    }
    Line entry;
    entry.kind = Line::Kind::Entry;
    entry.key = key;
    entry.keys = keys;
    entry.text = entryText(QString(), key.item, keys);
    insertEntry(entry);
}

void KeyboardMappingFile::removeEntry(const ConfigKey& key) {
    bool removed = false;
    for (int i = m_lines.size() - 1; i >= 0; --i) {
        const Line& line = m_lines.at(i);
        if (line.kind == Line::Kind::Entry && line.key == key) {
            m_lines.removeAt(i);
            removed = true;
        }
    }
    if (removed) {
        removeGroupIfEmpty(key.group);
    }
}

void KeyboardMappingFile::removeGroupIfEmpty(const QString& group) {
    // A group line with that name is removed when only blank lines follow it
    // up to the next group or the end of the file. A group at the end of the
    // file also takes the blank lines before it, so that adding an entry in a
    // new group and removing it again gives the text back.
    for (int i = m_lines.size() - 1; i >= 0; --i) {
        const Line& line = m_lines.at(i);
        if (line.kind != Line::Kind::Group || line.text.trimmed() != group) {
            continue;
        }
        int end = i + 1;
        while (end < m_lines.size() && m_lines.at(end).kind == Line::Kind::Blank) {
            ++end;
        }
        if (end == m_lines.size()) {
            int start = i;
            while (start > 0 && m_lines.at(start - 1).kind == Line::Kind::Blank) {
                --start;
            }
            m_lines.erase(m_lines.begin() + start, m_lines.end());
            i = start;
        } else if (m_lines.at(end).kind == Line::Kind::Group) {
            // Keep the blank lines before the next group.
            m_lines.removeAt(i);
        }
    }
}

void KeyboardMappingFile::resetKey(const ConfigKey& key, const KeyboardMappingFile& defaults) {
    const int defaultIndex = defaults.lastEntryIndex(key);
    if (defaultIndex < 0) {
        removeEntry(key);
        return;
    }
    // The shipped line as it is, so that its text ("Ctrl+q") comes back too.
    const Line& shippedLine = defaults.m_lines.at(defaultIndex);
    const int index = lastEntryIndex(key);
    if (index >= 0) {
        m_lines[index] = shippedLine;
    } else {
        insertEntry(shippedLine);
    }
}

QList<QList<ConfigKey>> KeyboardMappingFile::clashes() const {
    QList<QKeySequence> order;
    QHash<QKeySequence, QList<ConfigKey>> byKeys;
    const QList<ConfigKey> entries = keys();
    for (const ConfigKey& configKey : entries) {
        const QKeySequence keys = key(configKey);
        if (keys.isEmpty()) {
            continue;
        }
        if (!byKeys.contains(keys)) {
            order.append(keys);
        }
        byKeys[keys].append(configKey);
    }
    QList<QList<ConfigKey>> result;
    for (const QKeySequence& keys : std::as_const(order)) {
        const QList<ConfigKey>& clash = byKeys[keys];
        if (clash.size() > 1) {
            result.append(clash);
        }
    }
    return result;
}

// static
QString KeyboardMappingFile::mappingFilePath(const QString& dir, const QString& name) {
    return QDir(dir).filePath(name + kMappingFileSuffix);
}

// static
QString KeyboardMappingFile::userMappingPath(const QString& settingsPath) {
    return mappingFilePath(settingsPath, QStringLiteral("Custom"));
}

// static
QString KeyboardMappingFile::shippedMappingPath(
        const QString& resourcePath, const QLocale& locale) {
    const QString dir = QDir(resourcePath).filePath(QStringLiteral("keyboard"));
    const QString localePath = mappingFilePath(dir, locale.name());
    if (QFile::exists(localePath)) {
        return localePath;
    }
    const QString enUsPath = mappingFilePath(dir, QStringLiteral("en_US"));
    if (QFile::exists(enUsPath)) {
        return enUsPath;
    }
    return QString();
}

// static
QString KeyboardMappingFile::activeMappingPath(const QString& settingsPath,
        const QString& resourcePath,
        const QLocale& locale) {
    const QString userPath = userMappingPath(settingsPath);
    if (QFile::exists(userPath)) {
        return userPath;
    }
    return shippedMappingPath(resourcePath, locale);
}

// End of AI-generated text.
