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

class QSpinBox;

/// The PAD FX table: bank 1 and 2, pad 1 to 16, each with an effect, a
/// beat, a level and HOLD (HOLD only for a Release FX). What a type does
/// not use is disabled, not hidden, so the layout does not shift. A saved
/// change applies at the next press of the pad.
class PadFxTableEditor : public QGroupBox {
    Q_OBJECT
  public:
    explicit PadFxTableEditor(QWidget* pParent);

    void update();
    void apply();
    void resetToDefaults();

  private:
    struct Row {
        QComboBox* pType;
        QComboBox* pBeat;
        QSpinBox* pLevel;
        QCheckBox* pHold;
    };
    void typeChanged(int preset);

    QList<Row> m_rows; // by preset
};
// End of AI-generated text.
