#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QList>
#include <QWidget>
#include <memory>

#include "library/libraryview.h"

class HotCueBankViewModel;
class Library;
class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

/// Mix Two: the Hot Cue Banks view of the library pane, as rekordbox shows
/// hot cue bank lists. The left side shows the lists and folders; the right
/// side shows the 8 pads A-H of the selected list. The DJ drags a track from
/// the track list onto a pad; a right-click on a pad selects another hot cue
/// of its track, or clears the pad.
class WHotCueBanks : public QWidget, public LibraryView {
    Q_OBJECT
  public:
    WHotCueBanks(QWidget* pParent, Library* pLibrary);
    ~WHotCueBanks() override;

    void onShow() override;
    bool hasFocus() const override;

  private:
    void reloadLists();
    void addItems(QTreeWidgetItem* pParentItem, int parentId);
    void showSelectedList();
    void showListMenu(const QPoint& pos);
    void showPadMenu(int slot, const QPoint& globalPos);
    void dropOnPad(int slot, const QList<QUrl>& urls);
    void createItem(bool isFolder);
    void renameSelected();
    void deleteSelected();
    void moveSelected(int folderId);
    void setArtworkOfSelected();
    /// The ID of the selected list or folder; -1 when nothing is selected.
    int selectedId() const;
    bool selectedIsFolder() const;
    /// The folder for a new list: the selected folder, or the folder of the
    /// selected list.
    int folderForNewItem() const;
    void selectId(int id);

    Library* m_pLibrary;
    std::unique_ptr<HotCueBankViewModel> m_pModel;
    QTreeWidget* m_pTree;
    QLabel* m_pArtwork;
    QLabel* m_pListName;
    QLabel* m_pHint;
    QList<QPushButton*> m_pads;
};

// End of AI-generated text.
