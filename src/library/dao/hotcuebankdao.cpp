// AI-generated (Claude Code). Start of AI-generated text.
#include "library/dao/hotcuebankdao.h"

#include <QSqlQuery>
#include <QVariant>

#include "library/queryutil.h"

namespace {

/// The value of parent_id for a parent ID of the API: NULL for the top level.
QVariant parentValue(int parentId) {
    return parentId == HotCueBankDao::kTopLevel ? QVariant() : QVariant(parentId);
}

int parentFromValue(const QVariant& value) {
    return value.isNull() ? HotCueBankDao::kTopLevel : value.toInt();
}

/// The SQL condition for the lists in one folder. The top level is NULL,
/// which "=" does not find.
QString parentCondition(int parentId) {
    return parentId == HotCueBankDao::kTopLevel
            ? QStringLiteral("parent_id IS NULL")
            : QStringLiteral("parent_id = :parent_id");
}

} // namespace

std::optional<HotCueBankList> HotCueBankDao::listRow(int id) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT name, parent_id, position, is_folder, image "
            "FROM hot_cue_bank_lists WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return std::nullopt;
    }
    if (!query.next()) {
        return std::nullopt;
    }
    HotCueBankList list;
    list.id = id;
    list.name = query.value(0).toString();
    list.parentId = parentFromValue(query.value(1));
    list.position = query.value(2).toInt();
    list.isFolder = query.value(3).toInt() != 0;
    list.image = query.value(4).toByteArray();
    return list;
}

QList<HotCueBank> HotCueBankDao::banks(int listId) const {
    QList<HotCueBank> result;
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT slot, track_id, hot_cue_index FROM hot_cue_banks "
            "WHERE list_id = :list_id ORDER BY slot"));
    query.bindValue(QStringLiteral(":list_id"), listId);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    while (query.next()) {
        HotCueBank bank;
        bank.slot = query.value(0).toInt();
        bank.trackId = TrackId(query.value(1));
        bank.hotCueIndex = query.value(2).toInt();
        result.append(bank);
    }
    return result;
}

int HotCueBankDao::insertList(const QString& name, int parentId, bool isFolder) {
    if (name.trimmed().isEmpty()) {
        return -1;
    }
    if (parentId != kTopLevel) {
        const auto parent = listRow(parentId);
        if (!parent || !parent->isFolder) {
            return -1;
        }
    }
    // The new list goes to the end of its folder.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
                          "INSERT INTO hot_cue_bank_lists (name, parent_id, position, is_folder) "
                          "SELECT :name, :parent, coalesce(max(position) + 1, 0), :is_folder "
                          "FROM hot_cue_bank_lists WHERE ") +
            parentCondition(parentId));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":parent"), parentValue(parentId));
    query.bindValue(QStringLiteral(":is_folder"), isFolder ? 1 : 0);
    if (parentId != kTopLevel) {
        query.bindValue(QStringLiteral(":parent_id"), parentId);
    }
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return -1;
    }
    return query.lastInsertId().toInt();
}

int HotCueBankDao::createList(const QString& name, int parentId) {
    return insertList(name, parentId, false);
}

int HotCueBankDao::createFolder(const QString& name, int parentId) {
    return insertList(name, parentId, true);
}

bool HotCueBankDao::renameList(int id, const QString& name) {
    if (name.trimmed().isEmpty()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE hot_cue_bank_lists SET name = :name WHERE id = :id"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool HotCueBankDao::deleteTree(int id) {
    QList<int> childIds;
    {
        QSqlQuery query(m_database);
        query.prepare(QStringLiteral("SELECT id FROM hot_cue_bank_lists WHERE parent_id = :id"));
        query.bindValue(QStringLiteral(":id"), id);
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            return false;
        }
        while (query.next()) {
            childIds.append(query.value(0).toInt());
        }
    }
    for (int childId : std::as_const(childIds)) {
        if (!deleteTree(childId)) {
            return false;
        }
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM hot_cue_banks WHERE list_id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    query.prepare(QStringLiteral("DELETE FROM hot_cue_bank_lists WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return true;
}

bool HotCueBankDao::deleteList(int id) {
    const auto list = listRow(id);
    if (!list) {
        return false;
    }
    ScopedTransaction transaction(m_database);
    if (!deleteTree(id)) {
        transaction.rollback();
        return false;
    }
    // The lists after it in the folder move up.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
                          "UPDATE hot_cue_bank_lists SET position = position - 1 "
                          "WHERE position > :position AND ") +
            parentCondition(list->parentId));
    query.bindValue(QStringLiteral(":position"), list->position);
    if (list->parentId != kTopLevel) {
        query.bindValue(QStringLiteral(":parent_id"), list->parentId);
    }
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        transaction.rollback();
        return false;
    }
    return transaction.commit();
}

bool HotCueBankDao::moveList(int id, int folderId) {
    const auto list = listRow(id);
    if (!list) {
        return false;
    }
    if (folderId == list->parentId) {
        return true;
    }
    // The target must be a folder, and not the item or a folder in it.
    for (int ancestor = folderId; ancestor != kTopLevel;) {
        if (ancestor == id) {
            return false;
        }
        const auto folder = listRow(ancestor);
        if (!folder || !folder->isFolder) {
            return false;
        }
        ancestor = folder->parentId;
    }
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
                          "UPDATE hot_cue_bank_lists SET position = position - 1 "
                          "WHERE position > :position AND ") +
            parentCondition(list->parentId));
    query.bindValue(QStringLiteral(":position"), list->position);
    if (list->parentId != kTopLevel) {
        query.bindValue(QStringLiteral(":parent_id"), list->parentId);
    }
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        transaction.rollback();
        return false;
    }
    query.prepare(QStringLiteral(
                          "UPDATE hot_cue_bank_lists SET parent_id = :parent, position = "
                          "(SELECT coalesce(max(position) + 1, 0) FROM hot_cue_bank_lists "
                          "WHERE id != :self AND ") +
            parentCondition(folderId) + QStringLiteral(") WHERE id = :id"));
    query.bindValue(QStringLiteral(":parent"), parentValue(folderId));
    query.bindValue(QStringLiteral(":self"), id);
    query.bindValue(QStringLiteral(":id"), id);
    if (folderId != kTopLevel) {
        query.bindValue(QStringLiteral(":parent_id"), folderId);
    }
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        transaction.rollback();
        return false;
    }
    return transaction.commit();
}

bool HotCueBankDao::setImage(int id, const QByteArray& png) {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE hot_cue_bank_lists SET image = :image WHERE id = :id"));
    // Empty bytes write NULL: no artwork.
    query.bindValue(QStringLiteral(":image"), png.isEmpty() ? QVariant() : QVariant(png));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool HotCueBankDao::setBank(int listId, int slot, TrackId trackId, int hotCueIndex) {
    if (slot < 0 || slot >= kSlotCount || !trackId.isValid() || hotCueIndex < 0) {
        return false;
    }
    const auto list = listRow(listId);
    if (!list || list->isFolder) {
        return false;
    }
    // Each pad of a list plays a hot cue of another track.
    const QList<HotCueBank> current = banks(listId);
    for (const HotCueBank& bank : current) {
        if (bank.slot != slot && bank.trackId == trackId) {
            return false;
        }
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO hot_cue_banks (list_id, slot, track_id, hot_cue_index) "
            "VALUES (:list_id, :slot, :track_id, :hot_cue_index)"));
    query.bindValue(QStringLiteral(":list_id"), listId);
    query.bindValue(QStringLiteral(":slot"), slot);
    query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
    query.bindValue(QStringLiteral(":hot_cue_index"), hotCueIndex);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return true;
}

bool HotCueBankDao::clearBank(int listId, int slot) {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "DELETE FROM hot_cue_banks WHERE list_id = :list_id AND slot = :slot"));
    query.bindValue(QStringLiteral(":list_id"), listId);
    query.bindValue(QStringLiteral(":slot"), slot);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return true;
}

std::optional<HotCueBankList> HotCueBankDao::list(int id) const {
    auto result = listRow(id);
    if (result && !result->isFolder) {
        result->banks = banks(id);
    }
    return result;
}

QList<HotCueBankList> HotCueBankDao::children(int parentId) const {
    QList<int> ids;
    {
        QSqlQuery query(m_database);
        query.prepare(QStringLiteral("SELECT id FROM hot_cue_bank_lists WHERE ") +
                parentCondition(parentId) + QStringLiteral(" ORDER BY position, id"));
        if (parentId != kTopLevel) {
            query.bindValue(QStringLiteral(":parent_id"), parentId);
        }
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            return {};
        }
        while (query.next()) {
            ids.append(query.value(0).toInt());
        }
    }
    QList<HotCueBankList> result;
    for (int id : std::as_const(ids)) {
        if (auto one = list(id)) {
            result.append(*one);
        }
    }
    return result;
}

// End of AI-generated text.
