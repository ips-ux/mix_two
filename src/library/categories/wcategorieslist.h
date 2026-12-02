#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The "Categories" area of the categories editor: a check list of the
// categories of the Categories page (a tick = shown) with Up and Down.
// Each change is saved at once (categorieslist.h) and announced by
// categoriesListChanged(), so that the Categories page shows it.

#include <QWidget>

#include "preferences/usersettings.h"

class QListWidget;
class QPushButton;

class WCategoriesList : public QWidget {
    Q_OBJECT
  public:
    /// Object names, for the skin and the tests.
    static const QString kListObjectName;     // "CategoriesListItems"
    static const QString kUpObjectName;       // "CategoriesListUp"
    static const QString kDownObjectName;     // "CategoriesListDown"

    WCategoriesList(QWidget* pParent, UserSettingsPointer pConfig);

    /// The category keys in the list order (item data Qt::UserRole).
    QStringList keys() const;
    /// The keys with a tick.
    QStringList shownKeys() const;

  signals:
    void categoriesListChanged();

  private:
    /// Moves the current row by `step` (-1 up, +1 down) and saves.
    void moveCurrent(int step);
    /// Saves the list and emits categoriesListChanged().
    void save();

    UserSettingsPointer m_pConfig;
    QListWidget* m_pList = nullptr;
    QPushButton* m_pUp = nullptr;
    QPushButton* m_pDown = nullptr;
};

// End of AI-generated text.
