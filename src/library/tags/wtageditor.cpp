// AI-generated (Claude Code). Start of AI-generated text.
#include "library/tags/wtageditor.h"

#include "library/categories/wcategorieslist.h"
#include "library/librarydialogs.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "library/libraryprotection.h"
#include "library/tags/dlgcratestotags.h"
#include "library/trackcollection.h"
#include "moc_wtageditor.cpp"

namespace {

/// The tag list of one level. A drag moves a tag inside the list or to
/// the list of another level; the editor writes the move.
class TagListWidget : public QListWidget {
  public:
    using DropHandler = std::function<void(int tagId, int levelId, int position)>;

    TagListWidget(QWidget* pParent, int levelId)
            : QListWidget(pParent),
              m_levelId(levelId) {
        setSelectionMode(QAbstractItemView::SingleSelection);
        setDragEnabled(true);
        setAcceptDrops(true);
        setDropIndicatorShown(true);
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
    }

    int levelId() const {
        return m_levelId;
    }
    void setDropHandler(DropHandler handler) {
        m_dropHandler = std::move(handler);
    }
    void setRenameHandler(std::function<void()> handler) {
        m_renameHandler = std::move(handler);
    }

  protected:
    void dragEnterEvent(QDragEnterEvent* pEvent) override {
        if (dynamic_cast<TagListWidget*>(pEvent->source())) {
            pEvent->setDropAction(Qt::MoveAction);
            pEvent->accept();
        } else {
            pEvent->ignore();
        }
    }

    void dragMoveEvent(QDragMoveEvent* pEvent) override {
        if (dynamic_cast<TagListWidget*>(pEvent->source())) {
            // Shows the drop indicator.
            QListWidget::dragMoveEvent(pEvent);
            pEvent->setDropAction(Qt::MoveAction);
            pEvent->accept();
        } else {
            pEvent->ignore();
        }
    }

    void dropEvent(QDropEvent* pEvent) override {
        auto* pSource = dynamic_cast<TagListWidget*>(pEvent->source());
        if (!pSource || !pSource->currentItem() || !m_dropHandler) {
            pEvent->ignore();
            return;
        }
        const int tagId = pSource->currentItem()->data(Qt::UserRole).toInt();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const QPoint point = pEvent->position().toPoint();
#else
        const QPoint point = pEvent->pos();
#endif
        int position = count();
        const QModelIndex index = indexAt(point);
        if (index.isValid()) {
            position = index.row();
            if (dropIndicatorPosition() == QAbstractItemView::BelowItem) {
                ++position;
            }
        }
        if (pSource == this) {
            // The tag leaves its own place first.
            if (position > pSource->currentRow()) {
                --position;
            }
            position = qBound(0, position, count() - 1);
        }
        // The editor reloads the lists: Qt must not move the item itself.
        pEvent->setDropAction(Qt::IgnoreAction);
        pEvent->accept();
        m_dropHandler(tagId, m_levelId, position);
    }

    void keyPressEvent(QKeyEvent* pEvent) override {
        if (pEvent->key() == Qt::Key_F2 && currentItem() && m_renameHandler) {
            m_renameHandler();
            return;
        }
        QListWidget::keyPressEvent(pEvent);
    }

  private:
    const int m_levelId;
    DropHandler m_dropHandler;
    std::function<void()> m_renameHandler;
};

QToolButton* makeButton(QWidget* pParent, const QString& text, const QString& toolTip) {
    auto* pButton = new QToolButton(pParent);
    pButton->setText(text);
    pButton->setToolTip(toolTip);
    pButton->setAutoRaise(false);
    return pButton;
}

/// The ID of the selected tag of a list, or -1.
int selectedTagId(const QListWidget* pList) {
    const QListWidgetItem* pItem = pList->currentItem();
    return pItem ? pItem->data(Qt::UserRole).toInt() : -1;
}

QList<TrackId> toList(const std::vector<TrackId>& trackIds) {
    return QList<TrackId>(trackIds.cbegin(), trackIds.cend());
}

} // namespace

WTagEditor::WTagEditor(QWidget* pParent,
        TrackCollection* pTrackCollection,
        UserSettingsPointer pConfig)
        : QWidget(pParent),
          m_pTrackCollection(pTrackCollection),
          m_pModel(std::make_unique<TagEditorModel>(&pTrackCollection->tagDao())),
          m_pColumnsHost(nullptr),
          m_pColumnsLayout(nullptr),
          m_reloadPending(false) {
    // AI-generated (Claude Code). Start of AI-generated text.
    // The skin styles the editor by these names (a dark look in LateNight).
    setObjectName(QStringLiteral("TagEditor"));
    setAttribute(Qt::WA_StyledBackground, true);
    // End of AI-generated text.
    auto* pLayout = new QVBoxLayout(this);

    auto* pTop = new QHBoxLayout();
    auto* pTitle = new QLabel(tr("Tag levels"), this);
    pTitle->setObjectName(QStringLiteral("TagEditorTitle"));
    QFont titleFont = pTitle->font();
    titleFont.setBold(true);
    pTitle->setFont(titleFont);
    pTop->addWidget(pTitle);
    pTop->addStretch();
    auto* pAddLevel = new QPushButton(tr("Add level"), this);
    connect(pAddLevel, &QPushButton::clicked, this, &WTagEditor::addLevel);
    pTop->addWidget(pAddLevel);
    auto* pMore = new QToolButton(this);
    pMore->setText(tr("More"));
    pMore->setPopupMode(QToolButton::InstantPopup);
    auto* pMoreMenu = new QMenu(pMore);
    pMoreMenu->addAction(tr("Convert crates to tags..."), this, &WTagEditor::convertCrates);
    pMore->setMenu(pMoreMenu);
    pTop->addWidget(pMore);
    pLayout->addLayout(pTop);

    auto* pScroll = new QScrollArea(this);
    pScroll->setObjectName(QStringLiteral("TagEditorScroll"));
    pScroll->setWidgetResizable(true);
    pScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_pColumnsHost = new QWidget(pScroll);
    m_pColumnsHost->setObjectName(QStringLiteral("TagEditorColumns"));
    m_pColumnsLayout = new QHBoxLayout(m_pColumnsHost);
    m_pColumnsLayout->setAlignment(Qt::AlignLeft);
    pScroll->setWidget(m_pColumnsHost);
    // Mix Two: the categories list (rows of the Categories page) in a panel
    // at the left of the level columns.
    auto* pBody = new QHBoxLayout();
    if (pConfig) {
        auto* pCategoriesList = new WCategoriesList(this, pConfig);
        pCategoriesList->setFixedWidth(200);
        connect(pCategoriesList,
                &WCategoriesList::categoriesListChanged,
                this,
                &WTagEditor::categoriesListChanged);
        pBody->addWidget(pCategoriesList);
    }
    pBody->addWidget(pScroll, 1);
    pLayout->addLayout(pBody, 1);

    reload();
}

WTagEditor::~WTagEditor() = default;

void WTagEditor::onShow() {
    // Tags may have changed in the track menu.
    reload();
}

bool WTagEditor::hasFocus() const {
    return QWidget::hasFocus();
}

void WTagEditor::scheduleReload() {
    if (m_reloadPending) {
        return;
    }
    m_reloadPending = true;
    QTimer::singleShot(0, this, [this] {
        m_reloadPending = false;
        reload();
    });
}

void WTagEditor::reload() {
    while (QLayoutItem* pItem = m_pColumnsLayout->takeAt(0)) {
        if (QWidget* pWidget = pItem->widget()) {
            pWidget->deleteLater();
        }
        delete pItem;
    }
    const QList<TagEditorLevel> levels = m_pModel->levels();
    for (const auto& level : levels) {
        m_pColumnsLayout->addWidget(makeColumn(level, static_cast<int>(levels.size())));
    }
    if (levels.isEmpty()) {
        m_pColumnsLayout->addWidget(new QLabel(
                tr("There are no tag levels. Push Add level to make one."),
                m_pColumnsHost));
    }
}

QWidget* WTagEditor::makeColumn(const TagEditorLevel& level, int levelCount) {
    auto* pColumn = new QFrame(m_pColumnsHost);
    pColumn->setObjectName(QStringLiteral("TagEditorLevel"));
    pColumn->setFrameShape(QFrame::StyledPanel);
    // AI-generated (Claude Code). Start of AI-generated text.
    // As wide as its rows of buttons need with the skin's padding: a fixed
    // width cut the button texts. (A minimum width would also let the
    // columns layout squeeze the column to it.)
    pColumn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    // End of AI-generated text.
    auto* pLayout = new QVBoxLayout(pColumn);

    auto* pName = new QLabel(level.level.name, pColumn);
    QFont nameFont = pName->font();
    nameFont.setBold(true);
    pName->setFont(nameFont);
    pName->setToolTip(tr("Level %1").arg(level.level.position + 1));
    pLayout->addWidget(pName);
    if (!level.exported) {
        auto* pNote = new QLabel(tr("Not exported"), pColumn);
        pNote->setEnabled(false);
        pNote->setToolTip(TagEditorModel::extraLevelWarning());
        pLayout->addWidget(pNote);
    }

    const TagLevel tagLevel = level.level;
    auto* pLevelButtons = new QHBoxLayout();
    auto* pLeft = makeButton(pColumn, QStringLiteral("<"), tr("Move the level to the left"));
    pLeft->setEnabled(tagLevel.position > 0);
    connect(pLeft, &QToolButton::clicked, this, [this, tagLevel] {
        change([this, tagLevel] { return m_pModel->moveLevelUp(tagLevel.id); }, true);
    });
    auto* pRight = makeButton(pColumn, QStringLiteral(">"), tr("Move the level to the right"));
    pRight->setEnabled(tagLevel.position < levelCount - 1);
    connect(pRight, &QToolButton::clicked, this, [this, tagLevel] {
        change([this, tagLevel] { return m_pModel->moveLevelDown(tagLevel.id); }, true);
    });
    auto* pRenameLevel = makeButton(pColumn, tr("Rename"), tr("Rename the level"));
    connect(pRenameLevel, &QToolButton::clicked, this, [this, tagLevel] {
        renameLevel(tagLevel);
    });
    auto* pDeleteLevel = makeButton(pColumn, tr("Delete"), tr("Delete the level and its tags"));
    connect(pDeleteLevel, &QToolButton::clicked, this, [this, tagLevel] {
        deleteLevel(tagLevel);
    });
    pLevelButtons->addWidget(pLeft);
    pLevelButtons->addWidget(pRight);
    pLevelButtons->addStretch();
    pLevelButtons->addWidget(pRenameLevel);
    pLevelButtons->addWidget(pDeleteLevel);
    pLayout->addLayout(pLevelButtons);

    auto* pList = new TagListWidget(pColumn, tagLevel.id);
    for (const auto& tag : level.tags) {
        auto* pItem = new QListWidgetItem(
                QStringLiteral("%1 (%2)").arg(tag.tag.name).arg(tag.trackCount), pList);
        pItem->setData(Qt::UserRole, tag.tag.id);
        pItem->setToolTip(tag.trackCount == 1
                        ? tr("On 1 track")
                        : tr("On %1 tracks").arg(tag.trackCount));
    }
    pList->setDropHandler([this](int tagId, int levelId, int position) {
        change([this, tagId, levelId, position] {
            return m_pModel->moveTag(tagId, levelId, position);
        },
                true);
    });
    pList->setRenameHandler([this, pList] {
        renameTag(selectedTagId(pList));
    });
    connect(pList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* pItem) {
        renameTag(pItem->data(Qt::UserRole).toInt());
    });
    pLayout->addWidget(pList, 1);

    auto* pTagButtons = new QHBoxLayout();
    auto* pAddTag = makeButton(pColumn, tr("Add tag"), tr("Add a tag to the level"));
    connect(pAddTag, &QToolButton::clicked, this, [this, tagLevel] {
        addTag(tagLevel);
    });
    auto* pRenameTag = makeButton(pColumn, tr("Rename"), tr("Rename the selected tag"));
    connect(pRenameTag, &QToolButton::clicked, this, [this, pList] {
        renameTag(selectedTagId(pList));
    });
    auto* pDeleteTag = makeButton(pColumn, tr("Delete"), tr("Delete the selected tag"));
    connect(pDeleteTag, &QToolButton::clicked, this, [this, pList] {
        deleteTag(selectedTagId(pList));
    });
    auto* pUp = makeButton(pColumn, tr("Up"), tr("Move the selected tag up"));
    connect(pUp, &QToolButton::clicked, this, [this, pList] {
        const int tagId = selectedTagId(pList);
        change([this, tagId] { return m_pModel->moveTagUp(tagId); }, true);
    });
    auto* pDown = makeButton(pColumn, tr("Down"), tr("Move the selected tag down"));
    connect(pDown, &QToolButton::clicked, this, [this, pList] {
        const int tagId = selectedTagId(pList);
        change([this, tagId] { return m_pModel->moveTagDown(tagId); }, true);
    });
    // AI-generated (Claude Code). Start of AI-generated text.
    // Two rows: five buttons in one row of the fixed column width cut their
    // texts with the skin's padding.
    pTagButtons->addWidget(pAddTag);
    pTagButtons->addWidget(pRenameTag);
    pTagButtons->addWidget(pDeleteTag);
    pTagButtons->addStretch();
    pLayout->addLayout(pTagButtons);
    auto* pMoveButtons = new QHBoxLayout();
    pMoveButtons->addWidget(pUp);
    pMoveButtons->addWidget(pDown);
    pMoveButtons->addStretch();
    pLayout->addLayout(pMoveButtons);
    // End of AI-generated text.
    return pColumn;
}

bool WTagEditor::changesAllowed() {
    if (mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::EditTrackInfo)) {
        return true;
    }
    mixxx::library::showProtectionMessage(this);
    return false;
}

void WTagEditor::change(const std::function<bool()>& doChange, bool touchesTrackColumns) {
    if (!changesAllowed()) {
        return;
    }
    // Before the change: a delete removes the links.
    const QList<TrackId> tagged = touchesTrackColumns
            ? toList(m_pTrackCollection->getTagDao().trackIdsWithTag(-1))
            : QList<TrackId>();
    if (doChange() && touchesTrackColumns) {
        m_pTrackCollection->tagsOfTracksChanged(tagged);
    }
    scheduleReload();
}

std::optional<QString> WTagEditor::askName(const QString& title,
        const QString& label,
        const QString& initial,
        const std::function<QString(const QString&)>& check) {
    QString name = initial;
    while (true) {
        bool ok = false;
        name = librarydialogs::getText(this, title, label, QLineEdit::Normal, name, &ok);
        if (!ok) {
            return std::nullopt;
        }
        const QString error = check(name);
        if (error.isEmpty()) {
            return name;
        }
        librarydialogs::warning(this, title, error);
    }
}

void WTagEditor::addLevel() {
    if (!changesAllowed()) {
        return;
    }
    const bool needsConfirm = m_pModel->addLevelNeedsConfirm();
    if (needsConfirm &&
            librarydialogs::question(this,
                    tr("Add level"),
                    TagEditorModel::extraLevelWarning() + QStringLiteral(".\n") +
                            tr("Add the level?"),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    const auto name = askName(tr("Add level"),
            tr("Name of the new level:"),
            QString(),
            [this](const QString& name) { return m_pModel->levelNameError(name); });
    if (!name) {
        return;
    }
    change([this, name, needsConfirm] {
        return m_pModel->addLevel(*name, needsConfirm) >= 0;
    },
            false);
}

void WTagEditor::renameLevel(const TagLevel& level) {
    const auto name = askName(tr("Rename level"),
            tr("New name of the level:"),
            level.name,
            [this, level](const QString& name) {
                return m_pModel->levelNameError(name, level.id);
            });
    if (!name || *name == level.name) {
        return;
    }
    change([this, level, name] { return m_pModel->renameLevel(level.id, *name); }, false);
}

void WTagEditor::deleteLevel(const TagLevel& level) {
    if (librarydialogs::question(this,
                tr("Delete level"),
                m_pModel->deleteLevelQuestion(level.id),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    change([this, level] { return m_pModel->deleteLevel(level.id); }, true);
}

void WTagEditor::addTag(const TagLevel& level) {
    const auto name = askName(tr("Add tag"),
            tr("Name of the new tag in level '%1':").arg(level.name),
            QString(),
            [this, level](const QString& name) {
                return m_pModel->tagNameError(level.id, name);
            });
    if (!name) {
        return;
    }
    change([this, level, name] { return m_pModel->addTag(level.id, *name) >= 0; }, false);
}

void WTagEditor::renameTag(int tagId) {
    const auto tag = m_pTrackCollection->getTagDao().tag(tagId);
    if (!tag) {
        return;
    }
    const auto name = askName(tr("Rename tag"),
            tr("New name of the tag:"),
            tag->name,
            [this, tag](const QString& name) {
                return m_pModel->tagNameError(tag->levelId, name, tag->id);
            });
    if (!name || *name == tag->name) {
        return;
    }
    change([this, tagId, name] { return m_pModel->renameTag(tagId, *name); }, true);
}

void WTagEditor::deleteTag(int tagId) {
    if (tagId < 0) {
        return;
    }
    if (librarydialogs::question(this,
                tr("Delete tag"),
                m_pModel->deleteTagQuestion(tagId),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    change([this, tagId] { return m_pModel->deleteTag(tagId); }, true);
}

void WTagEditor::convertCrates() {
    if (!changesAllowed()) {
        return;
    }
    if (m_pModel->crates().isEmpty()) {
        librarydialogs::information(this, tr("Convert crates to tags"), tr("There are no crates."));
        return;
    }
    DlgCratesToTags dialog(this, m_pModel.get());
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const CratesToTagsResult& result = dialog.conversion();
    m_pTrackCollection->tagsOfTracksChanged(result.trackIds);
    reload();
    librarydialogs::information(this,
            tr("Convert crates to tags"),
            tr("Crates that became new tags: %1. Crates that joined a tag with "
               "the same name: %2.")
                    .arg(result.tagsCreated)
                    .arg(result.tagsMerged));
}

// End of AI-generated text.
