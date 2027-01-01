#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the RELEASE FX and PAD FX settings on the Effects page of the
// preferences. The widgets show the saved [ReleaseFX] and [PadFX] controls
// (PadFxManager); apply() writes them. Labels only: no tool tips.

#include <QGroupBox>

class QCheckBox;
class QComboBox;

/// The RELEASE FX of SHIFT + BEAT FX ON/OFF: type, beat and the option
/// "Apply RELEASE FX on CFX" (rekordbox 6 manual p.163).
class ReleaseFxPrefGroup : public QGroupBox {
    Q_OBJECT
  public:
    explicit ReleaseFxPrefGroup(QWidget* pParent);

    /// Shows the saved values (also for Cancel).
    void update();
    /// Saves the shown values.
    void apply();
    /// Shows the defaults; apply() saves them.
    void resetToDefaults();

  private:
    QComboBox* m_pType;
    QComboBox* m_pBeat;
    QCheckBox* m_pApplyOnCfx;
};
// End of AI-generated text.
