#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QDialog>

#include "library/tags/tageditormodel.h"

class QComboBox;
class QListWidget;

/// Mix Two: the one-time tool "Convert crates to tags". The DJ selects
/// crates and a level; each crate becomes a tag of the level with the
/// crate's tracks. The crates stay.
class DlgCratesToTags : public QDialog {
    Q_OBJECT
  public:
    DlgCratesToTags(QWidget* pParent, TagEditorModel* pModel);

    /// What the conversion did (ok is false when it did not run).
    const CratesToTagsResult& conversion() const {
        return m_conversion;
    }

    void accept() override;

  private:
    TagEditorModel* const m_pModel;
    QListWidget* m_pCrates;
    QComboBox* m_pLevel;
    CratesToTagsResult m_conversion;
};

// End of AI-generated text.
