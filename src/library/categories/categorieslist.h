#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The DJ's list of the Categories page: the order of the categories and the
// hidden ones, set in the categories editor. Saved in
// [Library],categories_order (keys joined by commas) and
// [Library],categories_hidden (keys joined by commas).

#include <QList>
#include <QString>

#include "preferences/usersettings.h"

namespace mixxx {
namespace categories {

extern const ConfigKey kCategoriesOrderConfigKey;
extern const ConfigKey kCategoriesHiddenConfigKey;

struct ListItem {
    QString key;
    QString label;
    bool shown = true;

    bool operator==(const ListItem& other) const {
        return key == other.key && label == other.label && shown == other.shown;
    }
};

/// Every category of CategoriesFeature::entries() in the DJ's order: the
/// saved keys first (an unknown key is dropped), then the keys that the
/// saved order does not have, in the entries order. A hidden key has
/// `shown` false. With nothing saved: the entries order, all shown.
QList<ListItem> loadList(const UserSettingsPointer& pConfig);

/// Saves the order (all keys) and the hidden keys of `list`.
void saveList(const UserSettingsPointer& pConfig, const QList<ListItem>& list);

} // namespace categories
} // namespace mixxx

// End of AI-generated text.
