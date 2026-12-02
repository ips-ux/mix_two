// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/categorieslist.h"

#include "library/categories/categoriesfeature.h"

namespace mixxx {
namespace categories {

const ConfigKey kCategoriesOrderConfigKey =
        ConfigKey(QStringLiteral("[Library]"), QStringLiteral("categories_order"));
const ConfigKey kCategoriesHiddenConfigKey =
        ConfigKey(QStringLiteral("[Library]"), QStringLiteral("categories_hidden"));

namespace {

const QString kSeparator = QStringLiteral(",");

QStringList keysOf(const QString& text) {
    QStringList keys;
    for (const QString& part : text.split(kSeparator, Qt::SkipEmptyParts)) {
        const QString key = part.trimmed();
        if (!key.isEmpty() && !keys.contains(key)) {
            keys.append(key);
        }
    }
    return keys;
}

} // namespace

QList<ListItem> loadList(const UserSettingsPointer& pConfig) {
    const QList<CategoriesFeature::Entry> entries = CategoriesFeature::entries();
    QStringList savedOrder;
    QStringList hidden;
    if (pConfig) {
        savedOrder = keysOf(pConfig->getValueString(kCategoriesOrderConfigKey));
        hidden = keysOf(pConfig->getValueString(kCategoriesHiddenConfigKey));
    }
    QList<ListItem> list;
    auto appendKey = [&](const QString& key) {
        for (const auto& item : std::as_const(list)) {
            if (item.key == key) {
                return;
            }
        }
        for (const auto& entry : entries) {
            if (entry.key == key) {
                list.append(ListItem{entry.key, entry.label, !hidden.contains(entry.key)});
                return;
            }
        }
        // An unknown key (an older or newer version) is dropped.
    };
    for (const QString& key : std::as_const(savedOrder)) {
        appendKey(key);
    }
    for (const auto& entry : entries) {
        appendKey(entry.key);
    }
    return list;
}

void saveList(const UserSettingsPointer& pConfig, const QList<ListItem>& list) {
    if (!pConfig) {
        return;
    }
    QStringList order;
    QStringList hidden;
    for (const auto& item : list) {
        order.append(item.key);
        if (!item.shown) {
            hidden.append(item.key);
        }
    }
    pConfig->setValue(kCategoriesOrderConfigKey, order.join(kSeparator));
    pConfig->setValue(kCategoriesHiddenConfigKey, hidden.join(kSeparator));
}

} // namespace categories
} // namespace mixxx

// End of AI-generated text.
