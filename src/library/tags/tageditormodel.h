#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QList>
#include <QString>
#include <utility>

#include "library/dao/tagdao.h"
#include "track/trackid.h"

/// Mix Two: a tag as the categories editor shows it.
struct TagEditorTag {
    Tag tag;
    /// The number of tracks that have the tag.
    int trackCount = 0;
};

/// Mix Two: a level as the categories editor shows it (one column).
struct TagEditorLevel {
    TagLevel level;
    /// False for a level after the fourth: a stick holds four categories.
    bool exported = true;
    QList<TagEditorTag> tags;
};

/// Mix Two: what "Convert crates to tags of a level" did.
struct CratesToTagsResult {
    bool ok = false;
    /// Crates that became a new tag.
    int tagsCreated = 0;
    /// Crates whose name the level had already: their tracks joined it.
    int tagsMerged = 0;
    /// The tracks that got a tag, sorted, once each (the views refresh them).
    QList<TrackId> trackIds;
};

/// Mix Two: the logic of the categories editor, without widgets. Each
/// change writes at once through the TagDao (no Apply). The widget
/// (WTagEditor) asks it for the text of its questions and reloads levels()
/// after each change.
class TagEditorModel {
  public:
    explicit TagEditorModel(TagDao* pTagDao);

    /// The levels in their order, each with its tags and track counts.
    QList<TagEditorLevel> levels() const;

    /// True when one more level would be the fifth (or later): the editor
    /// asks first, with extraLevelWarning().
    bool addLevelNeedsConfirm() const;
    /// "rekordbox sticks hold four categories; a fifth level is not exported"
    static QString extraLevelWarning();
    /// Adds a level after the last one. Returns its ID, or -1 when the name
    /// is not valid, or when the level would be the fifth (or later) and
    /// `confirmed` is false.
    int addLevel(const QString& name, bool confirmed);
    bool renameLevel(int levelId, const QString& name);
    /// One place to the left (up) or right (down). False at the end.
    bool moveLevelUp(int levelId);
    bool moveLevelDown(int levelId);
    bool moveLevel(int levelId, int position);
    /// "Delete level 'Situation' and its 6 tags? They are on 112 tracks."
    QString deleteLevelQuestion(int levelId) const;
    bool deleteLevel(int levelId);

    int addTag(int levelId, const QString& name);
    bool renameTag(int tagId, const QString& name);
    bool moveTagUp(int tagId);
    bool moveTagDown(int tagId);
    /// To a place in its level or in another level; the tracks keep it.
    bool moveTag(int tagId, int levelId, int position);
    /// "Delete tag 'Peak'? It is on 37 tracks."
    QString deleteTagQuestion(int tagId) const;
    bool deleteTag(int tagId);

    /// Why a level name cannot be used (empty when it can). `exceptLevelId`
    /// is the level being renamed.
    QString levelNameError(const QString& name, int exceptLevelId = -1) const;
    /// Why a tag name cannot be used in a level (empty when it can). Also
    /// for "New tag..." in the track menu.
    QString tagNameError(int levelId, const QString& name, int exceptTagId = -1) const;

    /// The one-time tool: each crate becomes a tag of the level with the
    /// crate's name and tracks. A name the level has already gets the
    /// crate's tracks too. The crates and their tracks stay.
    CratesToTagsResult convertCratesToTags(const QList<int>& crateIds, int levelId);
    /// The crates by name, as (ID, name), for the tool's list.
    QList<std::pair<int, QString>> crates() const;

  private:
    TagDao* m_pTagDao;
};

// End of AI-generated text.
