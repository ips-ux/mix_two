#pragma once

// AI-generated (Claude Code). Start of AI-generated text.

#include <QKeySequence>
#include <QList>
#include <QLocale>
#include <QString>

#include "preferences/configobject.h"

// A keyboard mapping file (`*.kbd.cfg`) as an ordered list of lines.
//
// The file keeps its layout: group lines, blank lines and comment lines stay
// where they are, and an entry that is not changed is written back with its
// own text. Only a changed entry gets a new text (`item keys` or `item` for no
// key). The line end of the file (LF or CRLF) and the newline at the end of the
// file are kept.
//
// A comment line starts with "//" or "#" (for example "// DEVELOPER MENU");
// it is not an entry.
class KeyboardMappingFile {
  public:
    struct Line {
        enum class Kind {
            Group,
            Entry,
            Blank,
            Comment,
        };
        Kind kind = Kind::Blank;
        // The text of the line as read, without the line end. For a changed
        // entry it is the new text.
        QString text;
        // Entry only.
        ConfigKey key;
        QKeySequence keys;
    };

    KeyboardMappingFile() = default;

    // Reads the text of a mapping file.
    static KeyboardMappingFile fromText(const QString& text);
    // Reads a mapping file (UTF-8). Returns false if the file cannot be read.
    static bool read(const QString& path, KeyboardMappingFile* pMapping);

    // The text of the mapping, in the layout it was read.
    QString toText() const;
    // Writes toText() (UTF-8) through a temporary file and a rename. Returns
    // false if the file cannot be written; the old file then stays.
    bool write(const QString& path) const;

    const QList<Line>& lines() const {
        return m_lines;
    }

    // Every entry, in file order. Comment lines are not entries.
    QList<ConfigKey> keys() const;
    bool hasEntry(const ConfigKey& key) const;
    // The key of an entry; empty for an entry with no key or no entry.
    QKeySequence key(const ConfigKey& key) const;

    // Sets the key of an entry. An empty key sequence clears it: the entry
    // stays, with no key. An entry that is not in the file is added at the end
    // of its group, or in a new group at the end of the file.
    void setKey(const ConfigKey& key, const QKeySequence& keys);
    void clearKey(const ConfigKey& key) {
        setKey(key, QKeySequence());
    }
    // Removes the entry. A menu entry with no line uses the default of the
    // menu again.
    void removeEntry(const ConfigKey& key);
    // Gives the entry the value it has in `defaults` (the shipped file): its
    // key if `defaults` has the entry, else removes it.
    void resetKey(const ConfigKey& key, const KeyboardMappingFile& defaults);

    // Keys that two or more entries use. Each inner list holds the entries of
    // one key, in file order; the outer list is in the order of the first
    // entry. Entries with no key never clash. Keys compare as key sequences
    // (`Shift+d` and `Shift+D` are the same key).
    QList<QList<ConfigKey>> clashes() const;

    // The file name of a keyboard mapping in a folder: `<dir>/<name>.kbd.cfg`.
    static QString mappingFilePath(const QString& dir, const QString& name);
    // The DJ's own mapping: `<settings path>/Custom.kbd.cfg` (it may not exist).
    static QString userMappingPath(const QString& settingsPath);
    // The shipped mapping for the locale: `<resource path>/keyboard/<locale>.kbd.cfg`
    // if it exists, else `en_US.kbd.cfg` if it exists, else empty.
    static QString shippedMappingPath(const QString& resourcePath, const QLocale& locale);
    // The mapping the app loads: the DJ's own mapping if it exists, else the
    // shipped mapping.
    static QString activeMappingPath(const QString& settingsPath,
            const QString& resourcePath,
            const QLocale& locale);

  private:
    // The index of the last entry line of `key` (the line the app reads), or -1.
    int lastEntryIndex(const ConfigKey& key) const;
    // Inserts an entry line at the end of its group, or in a new group at the
    // end of the file.
    void insertEntry(const Line& entry);
    // Removes the group lines of `group` that have no line left but blank lines.
    void removeGroupIfEmpty(const QString& group);

    QList<Line> m_lines;
    bool m_crlf = false;
    bool m_newlineAtEnd = true;
};

// End of AI-generated text.
