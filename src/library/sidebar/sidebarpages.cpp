// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarpages.h"

#include "moc_sidebarpages.cpp"

const ConfigKey kSidebarPageConfigKey(
        QStringLiteral("[Library]"), QStringLiteral("sidebar_page"));

namespace {

const QString kLibraryValue = QStringLiteral("library");
const QString kCategoriesValue = QStringLiteral("categories");

} // namespace

SidebarPages::SidebarPages(QObject* pParent)
        : QObject(pParent) {
}

SidebarPages::SidebarPages(UserSettingsPointer pConfig, QObject* pParent)
        : QObject(pParent),
          m_pConfig(std::move(pConfig)) {
    if (m_pConfig &&
            m_pConfig->getValueString(kSidebarPageConfigKey) == kCategoriesValue) {
        m_page = Page::Categories;
    }
}

SidebarPages::~SidebarPages() = default;

QStringList SidebarPages::labels() const {
    return {tr("Library"), tr("Categories")};
}

SidebarPages::Page SidebarPages::page() const {
    return m_page;
}

void SidebarPages::setPage(Page page) {
    if (page == m_page) {
        return;
    }
    m_page = page;
    if (m_pConfig) {
        m_pConfig->setValue(kSidebarPageConfigKey,
                m_page == Page::Categories ? kCategoriesValue : kLibraryValue);
    }
    emit pageChanged(static_cast<int>(m_page));
}

bool SidebarPages::activate(int row) {
    if (row < 0 || row >= labels().size()) {
        return false;
    }
    setPage(static_cast<Page>(row));
    return true;
}

QString SidebarPages::categoriesPlaceholder() {
    return tr("Categories come in a later update");
}

// End of AI-generated text.
