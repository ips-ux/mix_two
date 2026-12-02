#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QList>
#include <QWidget>
#include <functional>
#include <memory>
#include <optional>

#include "library/libraryview.h"
#include "library/tags/tageditormodel.h"
#include "preferences/usersettings.h"

class QHBoxLayout;
class TrackCollection;

/// Mix Two: the categories editor. One column per tag level, left to
/// right = level 1, 2, ...; each column lists the tags of the level with
/// their track counts. Each change writes at once.
class WTagEditor : public QWidget, public LibraryView {
    Q_OBJECT
  public:
    /// With a config, the editor shows the categories list (the rows of the
    /// Categories page) in a panel at its left.
    WTagEditor(QWidget* pParent,
            TrackCollection* pTrackCollection,
            UserSettingsPointer pConfig = UserSettingsPointer());
    ~WTagEditor() override;

    void onShow() override;
    bool hasFocus() const override;

  signals:
    /// The DJ changed the categories list (shown ones or their order).
    void categoriesListChanged();

  private:
    void reload();
    /// Reloads after the current event (a drop or a click in a column that
    /// the reload deletes).
    void scheduleReload();
    QWidget* makeColumn(const TagEditorLevel& level, int levelCount);

    /// False (with the protection message) when Library Protection is on.
    bool changesAllowed();
    /// Runs a change. When `touchesTrackColumns`, the tag columns of the
    /// tracks that had a tag before the change show the new text.
    void change(const std::function<bool()>& doChange, bool touchesTrackColumns);
    /// Asks for a name until `check` gives no error, or the DJ cancels.
    std::optional<QString> askName(const QString& title,
            const QString& label,
            const QString& initial,
            const std::function<QString(const QString&)>& check);

    void addLevel();
    void renameLevel(const TagLevel& level);
    void deleteLevel(const TagLevel& level);
    void addTag(const TagLevel& level);
    void renameTag(int tagId);
    void deleteTag(int tagId);
    void convertCrates();

    TrackCollection* const m_pTrackCollection;
    std::unique_ptr<TagEditorModel> m_pModel;
    QWidget* m_pColumnsHost;
    QHBoxLayout* m_pColumnsLayout;
    bool m_reloadPending;
};

// End of AI-generated text.
