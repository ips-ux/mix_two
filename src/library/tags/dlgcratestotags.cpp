// AI-generated (Claude Code). Start of AI-generated text.
#include "library/tags/dlgcratestotags.h"
#include "library/librarydialogs.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QVBoxLayout>

#include "moc_dlgcratestotags.cpp"

DlgCratesToTags::DlgCratesToTags(QWidget* pParent, TagEditorModel* pModel)
        : QDialog(pParent),
          m_pModel(pModel),
          m_pCrates(new QListWidget(this)),
          m_pLevel(new QComboBox(this)) {
    setWindowTitle(tr("Convert crates to tags"));
    auto* pLayout = new QVBoxLayout(this);
    auto* pIntro = new QLabel(
            tr("Each crate that you select becomes a tag of the level, with the "
               "tracks of the crate. The crates stay."),
            this);
    pIntro->setWordWrap(true);
    pLayout->addWidget(pIntro);

    for (const auto& [crateId, name] : m_pModel->crates()) {
        auto* pItem = new QListWidgetItem(name, m_pCrates);
        pItem->setData(Qt::UserRole, crateId);
        pItem->setFlags(pItem->flags() | Qt::ItemIsUserCheckable);
        pItem->setCheckState(Qt::Checked);
    }
    pLayout->addWidget(m_pCrates);

    pLayout->addWidget(new QLabel(tr("Level of the new tags:"), this));
    for (const auto& level : m_pModel->levels()) {
        m_pLevel->addItem(level.level.name, level.level.id);
    }
    pLayout->addWidget(m_pLevel);

    auto* pButtons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(pButtons, &QDialogButtonBox::accepted, this, &DlgCratesToTags::accept);
    connect(pButtons, &QDialogButtonBox::rejected, this, &DlgCratesToTags::reject);
    pLayout->addWidget(pButtons);
}

void DlgCratesToTags::accept() {
    QList<int> crateIds;
    for (int i = 0; i < m_pCrates->count(); ++i) {
        const QListWidgetItem* pItem = m_pCrates->item(i);
        if (pItem->checkState() == Qt::Checked) {
            crateIds.append(pItem->data(Qt::UserRole).toInt());
        }
    }
    if (crateIds.isEmpty() || m_pLevel->currentIndex() < 0) {
        librarydialogs::information(this,
                windowTitle(),
                tr("Select one or more crates and a level."));
        return;
    }
    m_conversion = m_pModel->convertCratesToTags(
            crateIds, m_pLevel->currentData().toInt());
    if (!m_conversion.ok) {
        librarydialogs::warning(this,
                windowTitle(),
                tr("The crates did not become tags. The library did not change."));
        return;
    }
    QDialog::accept();
}

// End of AI-generated text.
