#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The sections of the drill-in sidebar: the Library section first, then one
// section per connected stick. The stick sections are the children of one
// top-level item of the sidebar model (the rekordbox feature root); that item
// itself is not shown, neither as a section nor behind "More". Each section has
// its own breadcrumb; the header label is the first breadcrumb step. At most
// one section is open; with no open section the sidebar shows the overview.

#include <QList>
#include <QObject>
#include <QPersistentModelIndex>
#include <QStringList>

#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarstate.h"

class QAbstractItemModel;
class SidebarBreadcrumb;

class SidebarSections : public QObject {
    Q_OBJECT
  public:
    SidebarSections(
            QAbstractItemModel* pModel,
            SidebarPath::KeyFunction keyFunction = SidebarPath::defaultKey,
            QObject* pParent = nullptr);
    ~SidebarSections() override;

    // The Library section: header label, the keys of its first level (in
    // order) and the label of the "More" line.
    void setLibrary(const QString& label,
            const QStringList& primaryKeys,
            const QString& moreLabel);
    // The key of the top-level item whose children are the sticks.
    void setStickParentKey(const QString& key);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The Library section starts below the top item with this key, not at
    /// the top of the model (the Categories page: its one feature item).
    void setLibraryRootKey(const QString& key);
    /// False: the knob leaves out the header of the Library section (the
    /// Categories page has no header line).
    void setLibraryHeaderShown(bool shown);
    bool libraryHeaderShown() const;
    // End of AI-generated text.

    // Number of sections (the Library section and one per stick).
    int count() const;
    bool isLibrary(int section) const;
    // The header label: "Library" or the stick label (the volume name).
    QString label(int section) const;
    // The key of the section root (the stick key; empty for Library).
    QString key(int section) const;
    // The section root (invalid for the Library section).
    QModelIndex rootIndex(int section) const;
    SidebarBreadcrumb* breadcrumb(int section) const;
    // The section that shows `index`; -1 when no section shows it.
    int sectionOf(const QModelIndex& index) const;
    // The key function that finds items again after a model reset.
    const SidebarPath::KeyFunction& keyFunction() const {
        return m_keyFunction;
    }

    // The open section; -1 = overview (no section open).
    int openSection() const;
    void open(int section);
    void closeToOverview();
    // A click on a header: a shrunk section opens; the open section goes
    // back to its root (breadcrumb step 0).
    void activateHeader(int section);

    // Opens the section and the level that show `index`, and selects it.
    // Returns false when no section shows `index`.
    bool selectIndex(const QModelIndex& index);
    // Opens `index` as a jump box result or a pin does: its section opens,
    // the breadcrumb goes to its level (into it, for an item with
    // children), and it is selected. False when no section shows `index`.
    bool openItem(const QModelIndex& index);
    // The selected item (found again by key after a model reset).
    QModelIndex selectedIndex() const;
    // The row of the selected item in the open level of the open section;
    // -1 when it is not in that level.
    int selectedRow() const;

    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // Slice 7b: the place to save and to open again at the next start.
    /// The key of the Library section in a SidebarState ("::library").
    static QString libraryKey();
    /// The open section and the path in it: the selected item when it is in
    /// the open level, else the open level itself; empty for the overview.
    SidebarState state() const;
    /// Opens the saved place at the nearest step that still exists:
    /// - Library key: the deepest found step. A list found at full depth
    ///   opens its level and is selected (returned, so the caller shows its
    ///   tracks). A folder (an item with children) opens as the level,
    ///   nothing selected. A list found short of full depth opens its parent
    ///   level, nothing selected. No step found: the Library root level.
    /// - A step with a key in `stopKeys` ends the path there: that item
    ///   opens as the level, nothing below it is opened or selected
    ///   (Computer: no folder is read at start).
    /// - A stick key or an empty / unknown key: the overview. A stick is
    ///   never opened at start (it would read the stick without a click).
    /// Returns the selected list, or an invalid index.
    QModelIndex restoreState(const SidebarState& state, const QStringList& stopKeys = {});
    // End of AI-generated text.

  signals:
    // A section was added or removed, or a header label changed.
    void sectionsChanged();
    void openSectionChanged(int section);
    void selectionChanged();

  private:
    struct StickSection {
        QString key;
        QString label;
        QPersistentModelIndex root;
        SidebarBreadcrumb* pBreadcrumb = nullptr;
    };

    // The top-level item with the stick parent key, or invalid.
    QModelIndex findStickParent() const;
    // Builds the stick sections again from the rows of the stick parent.
    // Keeps the breadcrumb of a stick that is still there (same key).
    void rebuildSticks();
    // Sets the open section to -1 when its stick is gone.
    void checkOpenSection();
    int stickIndexOfKey(const QString& key) const;
    // Sets the root of the Library breadcrumb to the top item with the
    // root key, when it has no root yet.
    void findLibraryRoot();

    void slotModelAboutToBeReset();
    void slotModelReset();
    void slotRowsInserted(const QModelIndex& parent);
    void slotRowsRemoved(const QModelIndex& parent);
    void slotDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight);

    QAbstractItemModel* m_pModel;
    SidebarPath::KeyFunction m_keyFunction;
    QString m_libraryLabel;
    SidebarBreadcrumb* m_pLibraryBreadcrumb = nullptr;
    QString m_libraryRootKey;
    bool m_libraryHeaderShown = true;
    QString m_stickParentKey;
    QPersistentModelIndex m_stickParent;
    QList<StickSection> m_sticks;
    // The open section: kLibraryKey, a stick key, or empty (overview).
    QString m_openKey;
    int m_lastOpenSection = -1;
    QPersistentModelIndex m_selected;
    // The path of the selected item from the top level of the model.
    SidebarPath m_selectedPath;
};

// End of AI-generated text.
