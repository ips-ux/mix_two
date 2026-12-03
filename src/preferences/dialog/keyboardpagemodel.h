#pragma once

// AI-generated (Claude Code). Start of AI-generated text.

#include <QAbstractTableModel>
#include <QColor>
#include <QKeySequence>
#include <QList>
#include <QString>
#include <functional>

#include "controllers/keyboard/keyboardmappingfile.h"
#include "preferences/configobject.h"

// The rows of Preferences > Keyboard.
//
// The rows are the entries of the DJ's mapping (Custom.kbd.cfg, or the shipped
// file when there is none) and of the shipped file of the locale, in file
// order, then the fixed keys of the app (Return, the arrow keys, Esc, Tab in
// the library). A fixed row cannot be changed.
//
// A change goes into the mapping in the model; nothing is written until the
// page applies it (mapping()). Two rows with the same key are both marked as
// a clash; the model never moves a key away from a row.
class KeyboardPageModel : public QAbstractTableModel {
    Q_OBJECT
  public:
    enum Column {
        kGroupColumn = 0,
        kActionColumn,
        kKeyColumn,
        kDefaultColumn,
        kColumnCount,
    };
    enum Role {
        ConfigKeyRole = Qt::UserRole + 1,
        FixedRole,
        ClashRole,
        KeySequenceRole,
    };

    struct Row {
        // Empty for a fixed row.
        ConfigKey key;
        // The shown group name, for example "Deck 1" for [Channel1].
        QString groupName;
        // The shown action name: the name from the name function, else the
        // item name of the key.
        QString actionName;
        // The key the row has now (in the model).
        QKeySequence keys;
        // The key of the shipped file (empty if the shipped file has no key).
        QKeySequence defaultKeys;
        bool fixed = false;
        bool clash = false;
    };

    // Gives the shown action name of a key; an empty text means "no name".
    using NameFunction = std::function<QString(const ConfigKey&)>;

    explicit KeyboardPageModel(QObject* pParent = nullptr);

    // Makes the rows from the DJ's mapping and the shipped mapping.
    void load(const KeyboardMappingFile& mapping,
            const KeyboardMappingFile& shipped,
            const NameFunction& names = NameFunction());

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section,
            Qt::Orientation orientation,
            int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    const Row& row(int row) const;
    // The row of a key, or -1.
    int rowOf(const ConfigKey& key) const;
    // The rows of the fixed keys, in their order on the page.
    QList<int> fixedRows() const;

    // Sets the key of a row. Returns false for a fixed row or a bad row.
    bool setKey(int row, const QKeySequence& keys);
    // Clears the key of a row (the entry stays, with no key).
    bool clearKey(int row);
    // Gives the row its shipped value.
    bool resetKey(int row);
    // Gives every row its shipped value.
    void resetAll();

    // The number of keys that two or more rows use.
    int clashCount() const;
    // The other rows that use the key of `row` ("Deck 1 > Play"), for the tooltip.
    QStringList clashPartners(int row) const;

    // True when the row has the text in its shown group or action name, its
    // raw group or item name, or its key (not case-sensitive). An empty text
    // (or only spaces) matches every row; a bad row matches nothing.
    bool matchesFilter(int row, const QString& text) const;

    // The background of the rows of a clash: a light warning tint that lets
    // the text colour of the style show through.
    static QColor clashColor();

    // True when the mapping differs from the mapping given to load().
    bool isChanged() const;
    // True when the mapping is the shipped mapping (same text).
    bool isShipped() const;
    // The mapping with every change of the page.
    const KeyboardMappingFile& mapping() const;

    // The shown name of a group: "Deck 1" for [Channel1], "Menu" for
    // [KeyboardShortcuts], "Quick Effect Deck 1" for
    // [QuickEffectRack1_[Channel1]]; else the group text without brackets.
    static QString groupDisplayName(const QString& group);

  private:
    bool isEditableRow(int row) const;
    // Sets the key of a row from the mapping (fixed rows keep theirs).
    void updateRowKeys(int row);
    // Sets the clash flag of every row; returns the rows whose flag changed.
    QList<int> updateClashes();
    // After a change of one row: its key, the clashes, dataChanged.
    void rowChanged(int row);

    QList<Row> m_rows;
    int m_clashCount = 0;
    KeyboardMappingFile m_loaded;
    KeyboardMappingFile m_mapping;
    KeyboardMappingFile m_shipped;
};

// End of AI-generated text.
