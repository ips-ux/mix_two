// AI-generated (Claude Code). Start of AI-generated text.
#include "library/tags/tagsfeature.h"

#include "controllers/keyboard/keyboardeventfilter.h"
#include "library/library.h"
#include "library/tags/wtageditor.h"
#include "library/trackcollectionmanager.h"
#include "moc_tagsfeature.cpp"
#include "widget/wlibrary.h"

namespace {

const QString kViewName = QStringLiteral("TAGSEDITOR");

} // namespace

TagsFeature::TagsFeature(Library* pLibrary, UserSettingsPointer pConfig)
        : LibraryFeature(pLibrary, pConfig, QStringLiteral("tags")),
          m_pSidebarModel(make_parented<TreeItemModel>(this)) {
}

QVariant TagsFeature::title() {
    return tr("Tags");
}

TreeItemModel* TagsFeature::sidebarModel() const {
    return m_pSidebarModel;
}

void TagsFeature::bindLibraryWidget(WLibrary* pLibraryWidget, KeyboardEventFilter* pKeyboard) {
    // WLibrary owns the view.
    auto* pEditor = new WTagEditor(pLibraryWidget,
            m_pLibrary->trackCollectionManager()->internalCollection(),
            m_pConfig);
    connect(pEditor,
            &WTagEditor::categoriesListChanged,
            this,
            &TagsFeature::categoriesListChanged);
    pEditor->installEventFilter(pKeyboard);
    pLibraryWidget->registerView(kViewName, pEditor);
}

void TagsFeature::activate() {
    emit switchToView(kViewName);
    emit disableSearch();
    emit enableCoverArtDisplay(false);
}

// End of AI-generated text.
