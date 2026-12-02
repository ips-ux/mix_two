#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The drill-in library sidebar. It has sections: the Library section first,
// then one section per connected stick (named with its volume label). Each
// section has a header line and a body with a breadcrumb row and the list of
// its open level; the header is the first breadcrumb step. When the DJ goes
// into a section, its body slides open and the other bodies shrink to their
// header line. A click on an item shows its tracks; an item with children
// also opens its level. Backspace or Esc goes up one level. The skin shows it
// in place of the tree when the preference [Library],sidebar_style is
// "drillin".

#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QWidget>

#include "library/library_decl.h"
#include "widget/wbasewidget.h"

class QListView;
class QParallelAnimationGroup;
class QVBoxLayout;
class SidebarBreadcrumb;
class SidebarModel;
class SidebarSections;
class WSidebarSection;

class WDrillSidebar : public QWidget, public WBaseWidget {
    Q_OBJECT
  public:
    explicit WDrillSidebar(QWidget* pParent = nullptr);
    ~WDrillSidebar() override;

    void setSidebarModel(SidebarModel* pModel);
    // The slide time of the sections in ms (0 = no slide).
    void setSlideDurationMs(int durationMs);
    // Installs `pFilter` on the list of every section (also later ones).
    void installListEventFilter(QObject* pFilter);

    // The key that finds a sidebar item again after a feature rebuilds its
    // tree: the icon name of a feature root, the item data of a child (a
    // playlist or crate ID, the root of a stick), else the label.
    static QString keyOfIndex(const QModelIndex& index);

    // Used by the library controls (keyboard and controller). They act on
    // the open section (on the Library section in the overview).
    // Moves the cursor in the open level by `steps` rows.
    void moveCursor(int steps);
    // Activates the item at the cursor, as a click does.
    void activateCursor();
    // Goes up one level. Returns false at the top level.
    bool goBack();
    // Asks the feature to rename the item at the cursor.
    void renameCursorItem();
    // True when the item at the cursor has no children.
    bool isLeafAtCursor() const;

    // The list of the open section (of the Library section in the overview).
    QListView* listView() const;
    const SidebarBreadcrumb* breadcrumb() const;
    const SidebarSections* sections() const {
        return m_pSections;
    }

  public slots:
    void selectIndex(const QModelIndex& index, bool scrollToIndex = true);
    void slotSetFont(const QFont& font);

  signals:
    void pressed(const QModelIndex& index);
    void clicked(const QModelIndex& index);
    // An item with children opens for the first time (lazy children).
    void expanded(const QModelIndex& index);
    void rightClicked(const QPoint& globalPos, const QModelIndex& index);
    void renameItem(const QModelIndex& index);
    void deleteItem(const QModelIndex& index);
    FocusWidget setLibraryFocus(FocusWidget newFocus,
            Qt::FocusReason focusReason = Qt::OtherFocusReason);

  protected:
    bool event(QEvent* pEvent) override;

  private:
    friend class WDrillSidebarListView;

    WSidebarSection* activeSection() const;
    WSidebarSection* sectionOfKey(const QString& key) const;
    int indexOfSection(const WSidebarSection* pSection) const;
    QModelIndex sourceIndexAtRow(const WSidebarSection* pSection, int row) const;
    QModelIndex cursorSourceIndex(const WSidebarSection* pSection) const;
    void activateRow(WSidebarSection* pSection, int row);
    void activateHeader(WSidebarSection* pSection);
    void selectSourceIndex(WSidebarSection* pSection, const QModelIndex& sourceIndex);
    void rebuildBreadcrumbBar(WSidebarSection* pSection);
    void slotLevelChanged(WSidebarSection* pSection);
    void updateReadingLine(WSidebarSection* pSection);
    void slotSectionsChanged();
    void slotOpenSectionChanged();
    void slideSections();

    QPointer<SidebarModel> m_pModel;
    SidebarSections* m_pSections = nullptr;
    QList<WSidebarSection*> m_sectionWidgets;
    QVBoxLayout* m_pLayout;
    QParallelAnimationGroup* m_pSlide = nullptr;
    int m_slideDurationMs = 150;
    QList<QPointer<QObject>> m_listEventFilters;
};

// End of AI-generated text.
