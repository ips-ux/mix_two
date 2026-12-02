// AI-generated (Claude Code). Start of AI-generated text.
#include "library/tags/tageditormodel.h"

#include <QCoreApplication>
#include <QSqlQuery>
#include <QVariant>
#include <algorithm>

#include "library/queryutil.h"

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("TagEditorModel", text);
}

/// The place of a tag in its level, or -1.
int indexOfTag(const QList<Tag>& tags, int tagId) {
    for (int i = 0; i < tags.size(); ++i) {
        if (tags[i].id == tagId) {
            return i;
        }
    }
    return -1;
}

} // namespace

TagEditorModel::TagEditorModel(TagDao* pTagDao)
        : m_pTagDao(pTagDao) {
}

QList<TagEditorLevel> TagEditorModel::levels() const {
    QList<TagEditorLevel> result;
    const QList<TagLevel> levels = m_pTagDao->levels();
    for (int i = 0; i < levels.size(); ++i) {
        TagEditorLevel editorLevel;
        editorLevel.level = levels[i];
        editorLevel.exported = i < TagDao::kSoftLevelCap;
        for (const auto& tag : m_pTagDao->tags(levels[i].id)) {
            editorLevel.tags.append(TagEditorTag{tag, m_pTagDao->trackCountOfTag(tag.id)});
        }
        result.append(editorLevel);
    }
    return result;
}

bool TagEditorModel::addLevelNeedsConfirm() const {
    return m_pTagDao->levels().size() >= TagDao::kSoftLevelCap;
}

// static
QString TagEditorModel::extraLevelWarning() {
    return tr("rekordbox sticks hold four categories; a fifth level is not exported");
}

int TagEditorModel::addLevel(const QString& name, bool confirmed) {
    if (!levelNameError(name).isEmpty() || (addLevelNeedsConfirm() && !confirmed)) {
        return -1;
    }
    return m_pTagDao->createLevel(name.trimmed());
}

bool TagEditorModel::renameLevel(int levelId, const QString& name) {
    if (!levelNameError(name, levelId).isEmpty()) {
        return false;
    }
    return m_pTagDao->renameLevel(levelId, name.trimmed());
}

bool TagEditorModel::moveLevelUp(int levelId) {
    const auto level = m_pTagDao->level(levelId);
    if (!level || level->position <= 0) {
        return false;
    }
    return m_pTagDao->moveLevel(levelId, level->position - 1);
}

bool TagEditorModel::moveLevelDown(int levelId) {
    const auto level = m_pTagDao->level(levelId);
    if (!level || level->position >= m_pTagDao->levels().size() - 1) {
        return false;
    }
    return m_pTagDao->moveLevel(levelId, level->position + 1);
}

bool TagEditorModel::moveLevel(int levelId, int position) {
    return m_pTagDao->moveLevel(levelId, position);
}

QString TagEditorModel::deleteLevelQuestion(int levelId) const {
    const auto level = m_pTagDao->level(levelId);
    if (!level) {
        return QString();
    }
    const int tagCount = static_cast<int>(m_pTagDao->tags(levelId).size());
    if (tagCount == 0) {
        return tr("Delete level '%1'? It has no tags.").arg(level->name);
    }
    const QString question = tagCount == 1
            ? tr("Delete level '%1' and its 1 tag?").arg(level->name)
            : tr("Delete level '%1' and its %2 tags?").arg(level->name).arg(tagCount);
    const int trackCount = m_pTagDao->trackCountOfLevel(levelId);
    QString tracks;
    if (trackCount <= 0) {
        tracks = tagCount == 1 ? tr("No track has it.") : tr("No track has them.");
    } else {
        const QString subject = tagCount == 1 ? tr("It is on") : tr("They are on");
        tracks = trackCount == 1
                ? tr("%1 1 track.").arg(subject)
                : tr("%1 %2 tracks.").arg(subject).arg(trackCount);
    }
    return question + QLatin1Char(' ') + tracks;
}

bool TagEditorModel::deleteLevel(int levelId) {
    return m_pTagDao->deleteLevel(levelId);
}

int TagEditorModel::addTag(int levelId, const QString& name) {
    if (!tagNameError(levelId, name).isEmpty()) {
        return -1;
    }
    return m_pTagDao->createTag(levelId, name.trimmed());
}

bool TagEditorModel::renameTag(int tagId, const QString& name) {
    const auto tag = m_pTagDao->tag(tagId);
    if (!tag || !tagNameError(tag->levelId, name, tagId).isEmpty()) {
        return false;
    }
    return m_pTagDao->renameTag(tagId, name.trimmed());
}

bool TagEditorModel::moveTagUp(int tagId) {
    const auto tag = m_pTagDao->tag(tagId);
    if (!tag || tag->position <= 0) {
        return false;
    }
    return m_pTagDao->moveTag(tagId, tag->levelId, tag->position - 1);
}

bool TagEditorModel::moveTagDown(int tagId) {
    const auto tag = m_pTagDao->tag(tagId);
    if (!tag) {
        return false;
    }
    const QList<Tag> tags = m_pTagDao->tags(tag->levelId);
    const int index = indexOfTag(tags, tagId);
    if (index < 0 || index >= tags.size() - 1) {
        return false;
    }
    return m_pTagDao->moveTag(tagId, tag->levelId, index + 1);
}

bool TagEditorModel::moveTag(int tagId, int levelId, int position) {
    return m_pTagDao->moveTag(tagId, levelId, position);
}

QString TagEditorModel::deleteTagQuestion(int tagId) const {
    const auto tag = m_pTagDao->tag(tagId);
    if (!tag) {
        return QString();
    }
    const int trackCount = m_pTagDao->trackCountOfTag(tagId);
    if (trackCount <= 0) {
        return tr("Delete tag '%1'? No track has it.").arg(tag->name);
    }
    if (trackCount == 1) {
        return tr("Delete tag '%1'? It is on 1 track.").arg(tag->name);
    }
    return tr("Delete tag '%1'? It is on %2 tracks.").arg(tag->name).arg(trackCount);
}

bool TagEditorModel::deleteTag(int tagId) {
    return m_pTagDao->deleteTag(tagId);
}

QString TagEditorModel::levelNameError(const QString& name, int exceptLevelId) const {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return tr("A level needs a name.");
    }
    for (const auto& level : m_pTagDao->levels()) {
        if (level.id != exceptLevelId && level.name == trimmed) {
            return tr("There is a level '%1' already.").arg(trimmed);
        }
    }
    return QString();
}

QString TagEditorModel::tagNameError(int levelId, const QString& name, int exceptTagId) const {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return tr("A tag needs a name.");
    }
    for (const auto& tag : m_pTagDao->tags(levelId)) {
        if (tag.id != exceptTagId && tag.name == trimmed) {
            const auto level = m_pTagDao->level(levelId);
            return tr("Level '%1' has a tag '%2' already.")
                    .arg(level ? level->name : QString(), trimmed);
        }
    }
    return QString();
}

CratesToTagsResult TagEditorModel::convertCratesToTags(
        const QList<int>& crateIds, int levelId) {
    CratesToTagsResult result;
    if (!m_pTagDao->level(levelId)) {
        return result;
    }
    const QSqlDatabase database = m_pTagDao->database();
    ScopedTransaction transaction(database);
    QList<TrackId> allTrackIds;
    for (int crateId : crateIds) {
        QSqlQuery query(database);
        query.prepare(QStringLiteral("SELECT name FROM crates WHERE id = :id"));
        query.bindValue(QStringLiteral(":id"), crateId);
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            transaction.rollback();
            return CratesToTagsResult();
        }
        if (!query.next()) {
            // A crate that is gone: nothing to take.
            continue;
        }
        const QString name = query.value(0).toString().trimmed();
        if (name.isEmpty()) {
            continue;
        }
        int tagId = -1;
        for (const auto& tag : m_pTagDao->tags(levelId)) {
            if (tag.name == name) {
                tagId = tag.id;
                break;
            }
        }
        if (tagId >= 0) {
            ++result.tagsMerged;
        } else {
            tagId = m_pTagDao->createTag(levelId, name);
            if (tagId < 0) {
                transaction.rollback();
                return CratesToTagsResult();
            }
            ++result.tagsCreated;
        }
        QList<TrackId> trackIds;
        query.prepare(QStringLiteral(
                "SELECT track_id FROM crate_tracks WHERE crate_id = :id ORDER BY track_id"));
        query.bindValue(QStringLiteral(":id"), crateId);
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            transaction.rollback();
            return CratesToTagsResult();
        }
        while (query.next()) {
            trackIds.append(TrackId(query.value(0)));
        }
        // Not through TagDao::setTrackTag(): it opens its own transaction.
        query.prepare(QStringLiteral(
                "INSERT OR IGNORE INTO track_tags (track_id, tag_id) "
                "SELECT track_id, :tag_id FROM crate_tracks WHERE crate_id = :id"));
        query.bindValue(QStringLiteral(":tag_id"), tagId);
        query.bindValue(QStringLiteral(":id"), crateId);
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            transaction.rollback();
            return CratesToTagsResult();
        }
        allTrackIds.append(trackIds);
    }
    if (!transaction.commit()) {
        return CratesToTagsResult();
    }
    std::sort(allTrackIds.begin(), allTrackIds.end());
    allTrackIds.erase(std::unique(allTrackIds.begin(), allTrackIds.end()), allTrackIds.end());
    result.trackIds = allTrackIds;
    result.ok = true;
    return result;
}

QList<std::pair<int, QString>> TagEditorModel::crates() const {
    QList<std::pair<int, QString>> result;
    QSqlQuery query(m_pTagDao->database());
    if (!query.exec(QStringLiteral("SELECT id, name FROM crates ORDER BY lower(name)"))) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    while (query.next()) {
        result.append({query.value(0).toInt(), query.value(1).toString()});
    }
    return result;
}

// End of AI-generated text.
