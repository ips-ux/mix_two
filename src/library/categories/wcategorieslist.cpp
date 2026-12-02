// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/wcategorieslist.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "library/categories/categorieslist.h"
#include "moc_wcategorieslist.cpp"

const QString WCategoriesList::kListObjectName = QStringLiteral("CategoriesListItems");
const QString WCategoriesList::kUpObjectName = QStringLiteral("CategoriesListUp");
const QString WCategoriesList::kDownObjectName = QStringLiteral("CategoriesListDown");

WCategoriesList::WCategoriesList(QWidget* pParent, UserSettingsPointer pConfig)
        : QWidget(pParent),
          m_pConfig(std::move(pConfig)) {
    setObjectName(QStringLiteral("CategoriesList"));
    auto* pLayout = new QVBoxLayout(this);
    pLayout->setContentsMargins(0, 0, 0, 0);

    auto* pTitle = new QLabel(tr("Categories"), this);
    pTitle->setObjectName(QStringLiteral("CategoriesListTitle"));
    pLayout->addWidget(pTitle);

    m_pList = new QListWidget(this);
    m_pList->setObjectName(kListObjectName);
    m_pList->setToolTip(tr("Tick a category to show it on the Categories page."));
    pLayout->addWidget(m_pList, 1);

    auto* pButtons = new QHBoxLayout();
    m_pUp = new QPushButton(tr("Up"), this);
    m_pUp->setObjectName(kUpObjectName);
    m_pDown = new QPushButton(tr("Down"), this);
    m_pDown->setObjectName(kDownObjectName);
    pButtons->addWidget(m_pUp);
    pButtons->addWidget(m_pDown);
    pLayout->addLayout(pButtons);

    {
        const QSignalBlocker blocker(m_pList);
        for (const auto& item : mixxx::categories::loadList(m_pConfig)) {
            auto* pItem = new QListWidgetItem(item.label, m_pList);
            pItem->setData(Qt::UserRole, item.key);
            pItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            pItem->setCheckState(item.shown ? Qt::Checked : Qt::Unchecked);
        }
    }

    connect(m_pList, &QListWidget::itemChanged, this, [this](QListWidgetItem*) { save(); });
    connect(m_pUp, &QPushButton::clicked, this, [this] { moveCurrent(-1); });
    connect(m_pDown, &QPushButton::clicked, this, [this] { moveCurrent(1); });
}

QStringList WCategoriesList::keys() const {
    QStringList result;
    for (int row = 0; row < m_pList->count(); ++row) {
        result.append(m_pList->item(row)->data(Qt::UserRole).toString());
    }
    return result;
}

QStringList WCategoriesList::shownKeys() const {
    QStringList result;
    for (int row = 0; row < m_pList->count(); ++row) {
        const QListWidgetItem* pItem = m_pList->item(row);
        if (pItem->checkState() == Qt::Checked) {
            result.append(pItem->data(Qt::UserRole).toString());
        }
    }
    return result;
}

void WCategoriesList::moveCurrent(int step) {
    const int row = m_pList->currentRow();
    const int target = row + step;
    if (row < 0 || target < 0 || target >= m_pList->count()) {
        return;
    }
    {
        const QSignalBlocker blocker(m_pList);
        QListWidgetItem* pItem = m_pList->takeItem(row);
        m_pList->insertItem(target, pItem);
        m_pList->setCurrentRow(target);
    }
    save();
}

void WCategoriesList::save() {
    QList<mixxx::categories::ListItem> list;
    for (int row = 0; row < m_pList->count(); ++row) {
        const QListWidgetItem* pItem = m_pList->item(row);
        list.append(mixxx::categories::ListItem{pItem->data(Qt::UserRole).toString(),
                pItem->text(),
                pItem->checkState() == Qt::Checked});
    }
    mixxx::categories::saveList(m_pConfig, list);
    emit categoriesListChanged();
}

// End of AI-generated text.
