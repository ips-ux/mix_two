#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The jump box of the drill-in sidebar ("Jump to any list"): a plain search of
// the list names at any depth of the sidebar model. It searches every item
// below a feature root of the Library section and every item below a stick
// row (sticks that are not read yet have no children, so they give nothing).
// Feature roots and stick rows themselves are not results: they show as the
// first level or as headers. Top-level items with a skip key (the Computer
// feature: a lazy file system) are not searched.

#include <QAbstractListModel>
#include <QList>
#include <QPersistentModelIndex>
#include <QString>
#include <QStringList>

#include "library/sidebar/sidebarpath.h"

class QAbstractItemModel;

struct SidebarSearchOptions {
    // The header label of the Library section (the first path step).
    QString libraryLabel = QStringLiteral("Library");
    // The key of the top-level item whose children are the sticks.
    QString stickParentKey;
    // Keys of top-level items that are not searched.
    QStringList skipKeys;
    SidebarPath::KeyFunction keyFunction = SidebarPath::defaultKey;
    // The search stops after this number of results.
    int maxResults = 100;
};

struct SidebarSearchResult {
    // The name of the list or folder.
    QString label;
    // The section label and the labels of the ancestors below the section
    // root, joined with " > ": "Library > Playlists > Folder A" or
    // "STICK_A > Lists" (the stick name shows in the result line).
    QString pathText;
    // "Library" or the stick label.
    QString sectionLabel;
    // Empty for the Library section, else the stick key.
    QString sectionKey;
    QPersistentModelIndex index;
    bool hasChildren = false;
};

// Finds every list whose name holds `text` (case-insensitive, trimmed). An
// empty text finds nothing. Order: the Library section first, in model
// order, depth first; then each stick in row order, depth first.
QList<SidebarSearchResult> findLists(const QAbstractItemModel& model,
        const QString& text,
        const SidebarSearchOptions& options);

// The results list that replaces the sections while the jump box has text.
// It searches again when the sidebar model changes.
class SidebarJumpModel : public QAbstractListModel {
    Q_OBJECT
  public:
    enum Roles {
        PathTextRole = Qt::UserRole + 1,
        SectionLabelRole,
        HasChildrenRole,
    };

    SidebarJumpModel(QAbstractItemModel* pSource,
            SidebarSearchOptions options,
            QObject* pParent = nullptr);
    ~SidebarJumpModel() override;

    void setText(const QString& text);
    QString text() const;
    // True while the trimmed text is not empty (the results show).
    bool isActive() const;

    SidebarSearchResult result(int row) const;
    QModelIndex sourceIndex(int row) const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

  signals:
    void activeChanged(bool active);

  private:
    void search();

    QAbstractItemModel* m_pSource;
    SidebarSearchOptions m_options;
    QString m_text;
    QList<SidebarSearchResult> m_results;
};

// End of AI-generated text.
