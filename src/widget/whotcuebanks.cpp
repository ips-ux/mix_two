// AI-generated (Claude Code). Start of AI-generated text.
#include "widget/whotcuebanks.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPixmap>
#include <QPushButton>
#include <QSplitter>
#include <QStyle>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUrl>
#include <QVBoxLayout>
#include <functional>

#include "library/hotcuebanks/hotcuebankviewmodel.h"
#include "library/library.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "moc_whotcuebanks.cpp"

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr int kFolderRole = Qt::UserRole + 1;
constexpr int kArtworkSize = 96;
const QColor kEmptyPadColor(0x4a, 0x4a, 0x4a);

/// A pad that takes a track from the track list.
class PadButton : public QPushButton {
  public:
    PadButton(int slot, QWidget* pParent)
            : QPushButton(pParent),
              m_slot(slot) {
        setAcceptDrops(true);
        setContextMenuPolicy(Qt::CustomContextMenu);
        setMinimumSize(120, 72);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    std::function<void(int, const QList<QUrl>&)> onDrop;

  protected:
    void dragEnterEvent(QDragEnterEvent* pEvent) override {
        if (isEnabled() && pEvent->mimeData()->hasUrls()) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dragMoveEvent(QDragMoveEvent* pEvent) override {
        if (isEnabled() && pEvent->mimeData()->hasUrls()) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dropEvent(QDropEvent* pEvent) override {
        if (!isEnabled() || !pEvent->mimeData()->hasUrls() || !onDrop) {
            pEvent->ignore();
            return;
        }
        pEvent->acceptProposedAction();
        onDrop(m_slot, pEvent->mimeData()->urls());
    }

  private:
    const int m_slot;
};

QString hotCueLetter(int index) {
    return QString(QChar('A' + index));
}

/// Black or white text, whichever reads better on the colour.
QColor textColorOn(const QColor& background) {
    return background.lightness() > 140 ? Qt::black : Qt::white;
}

} // namespace

WHotCueBanks::WHotCueBanks(QWidget* pParent, Library* pLibrary)
        : QWidget(pParent),
          m_pLibrary(pLibrary),
          m_pModel(std::make_unique<HotCueBankViewModel>(
                  pLibrary->trackCollectionManager()->internalCollection()->database())),
          m_pTree(new QTreeWidget(this)),
          m_pArtwork(new QLabel(this)),
          m_pListName(new QLabel(this)),
          m_pHint(new QLabel(this)) {
    setObjectName(QStringLiteral("HotCueBanks"));

    m_pTree->setObjectName(QStringLiteral("HotCueBankLists"));
    m_pTree->setHeaderHidden(true);
    m_pTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_pTree, &QTreeWidget::customContextMenuRequested, this, &WHotCueBanks::showListMenu);
    connect(m_pTree, &QTreeWidget::itemSelectionChanged, this, &WHotCueBanks::showSelectedList);

    m_pArtwork->setFixedSize(kArtworkSize, kArtworkSize);
    m_pArtwork->setAlignment(Qt::AlignCenter);
    QFont nameFont = m_pListName->font();
    nameFont.setBold(true);
    nameFont.setPointSizeF(nameFont.pointSizeF() * 1.3);
    m_pListName->setFont(nameFont);
    m_pHint->setWordWrap(true);
    // The skins style the view by these names, as the other library views.
    m_pListName->setObjectName(QStringLiteral("HotCueBankListName"));
    m_pHint->setObjectName(QStringLiteral("HotCueBankHint"));

    auto* pHeaderLayout = new QHBoxLayout();
    pHeaderLayout->addWidget(m_pArtwork);
    auto* pNameLayout = new QVBoxLayout();
    pNameLayout->addWidget(m_pListName);
    pNameLayout->addWidget(m_pHint);
    pNameLayout->addStretch();
    pHeaderLayout->addLayout(pNameLayout, 1);

    // The pads A-D in the top row and E-H in the bottom row, as on the
    // performance pads of the player.
    auto* pPadLayout = new QGridLayout();
    for (int slot = 0; slot < HotCueBankDao::kSlotCount; ++slot) {
        auto* pPad = new PadButton(slot, this);
        pPad->setObjectName(QStringLiteral("HotCueBankPad%1").arg(hotCueLetter(slot)));
        pPad->onDrop = [this](int padSlot, const QList<QUrl>& urls) {
            dropOnPad(padSlot, urls);
        };
        connect(pPad, &QPushButton::customContextMenuRequested, this, [this, pPad, slot](const QPoint& pos) {
            showPadMenu(slot, pPad->mapToGlobal(pos));
        });
        pPadLayout->addWidget(pPad, slot / 4, slot % 4);
        m_pads.append(pPad);
    }

    auto* pRight = new QWidget(this);
    auto* pRightLayout = new QVBoxLayout(pRight);
    pRightLayout->addLayout(pHeaderLayout);
    pRightLayout->addLayout(pPadLayout, 1);

    auto* pSplitter = new QSplitter(Qt::Horizontal, this);
    pSplitter->addWidget(m_pTree);
    pSplitter->addWidget(pRight);
    pSplitter->setStretchFactor(0, 1);
    pSplitter->setStretchFactor(1, 3);
    auto* pLayout = new QVBoxLayout(this);
    pLayout->setContentsMargins(0, 0, 0, 0);
    pLayout->addWidget(pSplitter);

    reloadLists();
}

WHotCueBanks::~WHotCueBanks() = default;

void WHotCueBanks::onShow() {
    const int id = selectedId();
    reloadLists();
    selectId(id);
}

bool WHotCueBanks::hasFocus() const {
    return QWidget::hasFocus() || m_pTree->hasFocus();
}

void WHotCueBanks::reloadLists() {
    const QSignalBlocker blocker(m_pTree);
    m_pTree->clear();
    addItems(nullptr, HotCueBankDao::kTopLevel);
    m_pTree->expandAll();
    showSelectedList();
}

void WHotCueBanks::addItems(QTreeWidgetItem* pParentItem, int parentId) {
    const QList<HotCueBankList> lists = m_pModel->lists(parentId);
    for (const HotCueBankList& list : lists) {
        auto* pItem = pParentItem ? new QTreeWidgetItem(pParentItem) : new QTreeWidgetItem(m_pTree);
        pItem->setText(0, list.name);
        pItem->setData(0, kIdRole, list.id);
        pItem->setData(0, kFolderRole, list.isFolder);
        pItem->setIcon(0,
                style()->standardIcon(list.isFolder ? QStyle::SP_DirIcon : QStyle::SP_FileIcon));
        if (list.isFolder) {
            addItems(pItem, list.id);
        }
    }
}

int WHotCueBanks::selectedId() const {
    const QList<QTreeWidgetItem*> items = m_pTree->selectedItems();
    return items.isEmpty() ? -1 : items.first()->data(0, kIdRole).toInt();
}

bool WHotCueBanks::selectedIsFolder() const {
    const QList<QTreeWidgetItem*> items = m_pTree->selectedItems();
    return !items.isEmpty() && items.first()->data(0, kFolderRole).toBool();
}

int WHotCueBanks::folderForNewItem() const {
    const QList<QTreeWidgetItem*> items = m_pTree->selectedItems();
    if (items.isEmpty()) {
        return HotCueBankDao::kTopLevel;
    }
    QTreeWidgetItem* pItem = items.first();
    if (pItem->data(0, kFolderRole).toBool()) {
        return pItem->data(0, kIdRole).toInt();
    }
    return pItem->parent() ? pItem->parent()->data(0, kIdRole).toInt() : HotCueBankDao::kTopLevel;
}

void WHotCueBanks::selectId(int id) {
    if (id < 0) {
        return;
    }
    QTreeWidgetItemIterator it(m_pTree);
    while (*it) {
        if ((*it)->data(0, kIdRole).toInt() == id) {
            m_pTree->setCurrentItem(*it);
            return;
        }
        ++it;
    }
}

void WHotCueBanks::showSelectedList() {
    const int id = selectedId();
    const bool isList = id >= 0 && !selectedIsFolder();
    const QList<HotCueBankPad> pads = isList ? m_pModel->pads(id) : QList<HotCueBankPad>();
    m_pListName->setText(id >= 0 ? m_pTree->selectedItems().first()->text(0) : QString());
    if (m_pTree->topLevelItemCount() == 0) {
        m_pHint->setText(tr("Right-click the list area to make a hot cue bank list."));
    } else if (!isList) {
        m_pHint->setText(tr("Select a hot cue bank list."));
    } else {
        m_pHint->setText(
                tr("Drag a track onto a pad. Right-click a pad to select a hot cue "
                   "or to clear the pad."));
    }

    const QImage image = isList ? m_pModel->artwork(id) : QImage();
    if (image.isNull()) {
        m_pArtwork->setPixmap(QPixmap());
        m_pArtwork->setText(isList ? tr("No artwork") : QString());
    } else {
        m_pArtwork->setPixmap(QPixmap::fromImage(image.scaled(kArtworkSize,
                kArtworkSize,
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation)));
    }

    for (int slot = 0; slot < m_pads.size(); ++slot) {
        QPushButton* pPad = m_pads[slot];
        pPad->setEnabled(isList);
        QString text = hotCueLetter(slot);
        QColor background = kEmptyPadColor;
        if (slot < pads.size() && !pads[slot].isEmpty()) {
            const HotCueBankPad& pad = pads[slot];
            text += QStringLiteral("\n") + pad.title + QStringLiteral("\n") + pad.hotCueName;
            if (pad.color.isValid()) {
                background = pad.color;
            }
        }
        pPad->setText(text);
        pPad->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; color: %2; }")
                        .arg(background.name(), textColorOn(background).name()));
    }
}

void WHotCueBanks::showListMenu(const QPoint& pos) {
    QTreeWidgetItem* pItem = m_pTree->itemAt(pos);
    if (pItem) {
        m_pTree->setCurrentItem(pItem);
    } else {
        m_pTree->clearSelection();
    }
    const int id = selectedId();
    QMenu menu(this);
    menu.addAction(tr("New List"), this, [this]() { createItem(false); });
    menu.addAction(tr("New Folder"), this, [this]() { createItem(true); });
    if (id >= 0) {
        menu.addSeparator();
        menu.addAction(tr("Rename"), this, &WHotCueBanks::renameSelected);
        menu.addAction(tr("Delete"), this, &WHotCueBanks::deleteSelected);
        QMenu* pMove = menu.addMenu(tr("Move to Folder"));
        if (pItem && pItem->parent()) {
            pMove->addAction(tr("Top Level"), this, [this]() {
                moveSelected(HotCueBankDao::kTopLevel);
            });
        }
        const QList<HotCueBankList> targets = m_pModel->moveTargets(id);
        for (const HotCueBankList& target : targets) {
            const int targetId = target.id;
            pMove->addAction(target.name, this, [this, targetId]() { moveSelected(targetId); });
        }
        pMove->setEnabled(!pMove->isEmpty());
        if (!selectedIsFolder()) {
            menu.addSeparator();
            menu.addAction(tr("Set Artwork..."), this, &WHotCueBanks::setArtworkOfSelected);
            QAction* pRemove = menu.addAction(tr("Remove Artwork"), this, [this, id]() {
                m_pModel->clearArtwork(id);
                showSelectedList();
            });
            pRemove->setEnabled(!m_pModel->artwork(id).isNull());
        }
    }
    menu.exec(m_pTree->viewport()->mapToGlobal(pos));
}

void WHotCueBanks::createItem(bool isFolder) {
    bool ok = false;
    const QString name = QInputDialog::getText(this,
            isFolder ? tr("New Folder") : tr("New List"),
            tr("Type a name:"),
            QLineEdit::Normal,
            isFolder ? tr("New Folder") : tr("New List"),
            &ok);
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }
    const int parentId = folderForNewItem();
    const int id = isFolder ? m_pModel->createFolder(name.trimmed(), parentId)
                            : m_pModel->createList(name.trimmed(), parentId);
    reloadLists();
    selectId(id);
}

void WHotCueBanks::renameSelected() {
    const int id = selectedId();
    if (id < 0) {
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this,
            tr("Rename"),
            tr("Type a new name:"),
            QLineEdit::Normal,
            m_pTree->selectedItems().first()->text(0),
            &ok);
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }
    m_pModel->rename(id, name.trimmed());
    reloadLists();
    selectId(id);
}

void WHotCueBanks::deleteSelected() {
    const int id = selectedId();
    if (id < 0) {
        return;
    }
    const QString name = m_pTree->selectedItems().first()->text(0);
    const QString question = selectedIsFolder()
            ? tr("Do you want to delete the folder \"%1\" and all lists in it?").arg(name)
            : tr("Do you want to delete the list \"%1\"?").arg(name);
    if (QMessageBox::question(this, tr("Delete"), question) != QMessageBox::Yes) {
        return;
    }
    m_pModel->remove(id);
    reloadLists();
}

void WHotCueBanks::moveSelected(int folderId) {
    const int id = selectedId();
    if (id < 0) {
        return;
    }
    m_pModel->moveToFolder(id, folderId);
    reloadLists();
    selectId(id);
}

void WHotCueBanks::setArtworkOfSelected() {
    const int id = selectedId();
    if (id < 0 || selectedIsFolder()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this,
            tr("Select Artwork"),
            QString(),
            tr("Image Files (*.png *.jpg *.jpeg *.bmp)"));
    if (path.isEmpty()) {
        return;
    }
    if (!m_pModel->setArtworkFromFile(id, path)) {
        QMessageBox::warning(this, tr("Set Artwork"), tr("Mix Two cannot read this image file."));
    }
    showSelectedList();
}

void WHotCueBanks::dropOnPad(int slot, const QList<QUrl>& urls) {
    const int id = selectedId();
    if (id < 0 || selectedIsFolder()) {
        return;
    }
    const QList<TrackId> trackIds =
            m_pLibrary->trackCollectionManager()->resolveTrackIdsFromUrls(urls, false);
    if (trackIds.isEmpty()) {
        m_pHint->setText(tr("Drag a track from the library onto the pad."));
        return;
    }
    const TrackId trackId = trackIds.first();
    if (!m_pModel->assignTrack(id, slot, trackId)) {
        showSelectedList();
        m_pHint->setText(m_pModel->hotCuesOf(trackId).isEmpty()
                        ? tr("The track has no hot cue. Set a hot cue on the track first.")
                        : tr("The track is on another pad of this list."));
        return;
    }
    showSelectedList();
}

void WHotCueBanks::showPadMenu(int slot, const QPoint& globalPos) {
    const int id = selectedId();
    if (id < 0 || selectedIsFolder()) {
        return;
    }
    const QList<HotCueBankPad> pads = m_pModel->pads(id);
    if (slot >= pads.size()) {
        return;
    }
    const HotCueBankPad pad = pads[slot];
    QMenu menu(this);
    if (!pad.isEmpty()) {
        const QList<HotCueBankTrackCue> cues = m_pModel->hotCuesOf(pad.trackId);
        for (int index = 0; index < HotCueBankDao::kSlotCount; ++index) {
            QString text = tr("Hot Cue %1").arg(hotCueLetter(index));
            bool exists = false;
            for (const HotCueBankTrackCue& cue : cues) {
                if (cue.index == index) {
                    exists = true;
                    if (!cue.label.isEmpty()) {
                        text += QStringLiteral(": ") + cue.label;
                    }
                }
            }
            QAction* pAction = menu.addAction(text, this, [this, id, slot, index]() {
                m_pModel->pickHotCue(id, slot, index);
                showSelectedList();
            });
            pAction->setCheckable(true);
            pAction->setChecked(index == pad.hotCueIndex);
            pAction->setEnabled(exists);
        }
        menu.addSeparator();
    }
    QAction* pClear = menu.addAction(tr("Clear"), this, [this, id, slot]() {
        m_pModel->clearPad(id, slot);
        showSelectedList();
    });
    pClear->setEnabled(!pad.isEmpty());
    menu.exec(globalPos);
}

// End of AI-generated text.
