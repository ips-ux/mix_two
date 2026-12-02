#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include "library/libraryfeature.h"
#include "library/treeitemmodel.h"
#include "preferences/usersettings.h"
#include "util/parented_ptr.h"

/// Mix Two: the sidebar item "Tags". It opens the categories editor.
/// Temporary until the Categories page hosts the editor.
class TagsFeature final : public LibraryFeature {
    Q_OBJECT
  public:
    TagsFeature(Library* pLibrary, UserSettingsPointer pConfig);
    ~TagsFeature() override = default;

    QVariant title() override;
    void bindLibraryWidget(WLibrary* pLibraryWidget, KeyboardEventFilter* pKeyboard) override;
    TreeItemModel* sidebarModel() const override;

  public slots:
    void activate() override;

  signals:
    /// The editor's categories list changed (forwarded from the editor).
    void categoriesListChanged();

  private:
    parented_ptr<TreeItemModel> m_pSidebarModel;
};

// End of AI-generated text.
