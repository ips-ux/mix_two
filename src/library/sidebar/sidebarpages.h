#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The two selections at the top of the drill-in sidebar: Library and
// Categories. Library shows the jump box, the pinned playlists and the
// sections; Categories shows a placeholder line until the categories exist.
// With a configuration, the selection is saved and the next start opens it
// again; without one, the sidebar starts on Library.

#include <QObject>
#include <QString>
#include <QStringList>

#include "preferences/usersettings.h"

// [Library],sidebar_page: "library" or "categories".
extern const ConfigKey kSidebarPageConfigKey;

class SidebarPages : public QObject {
    Q_OBJECT
  public:
    enum class Page {
        Library = 0,
        Categories = 1,
    };

    explicit SidebarPages(QObject* pParent = nullptr);
    // Reads the saved page; each change is saved.
    explicit SidebarPages(UserSettingsPointer pConfig, QObject* pParent = nullptr);
    ~SidebarPages() override;

    // The labels of the selections, in their order (row = int(Page)).
    QStringList labels() const;
    Page page() const;
    void setPage(Page page);
    // Selects the page of a row of labels(). False for a row out of range.
    bool activate(int row);

    // The text that the Categories page shows until the categories exist.
    static QString categoriesPlaceholder();

  signals:
    // `page` is int(Page). Emitted only when the page changes.
    void pageChanged(int page);

  private:
    UserSettingsPointer m_pConfig;
    Page m_page = Page::Library;
};

// End of AI-generated text.
