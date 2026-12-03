#pragma once

// AI-generated (Claude Code). Start of AI-generated text.

#include <QKeySequence>
#include <QLineEdit>

class QEvent;
class QKeyEvent;

// The box of Preferences > Keyboard that reads a key combination.
//
// It reads a key press with KeyboardEventFilter::getKeySeq(), so a captured
// key is the key the app looks up when the DJ presses it. A modifier alone
// gives nothing (the box waits). Esc cancels; Esc cannot be a shortcut. Tab
// and Backtab are captured like other keys. The box accepts every key press,
// so the Preferences window does not close on Esc or apply on Return.
class KeyCaptureEdit : public QLineEdit {
    Q_OBJECT
  public:
    explicit KeyCaptureEdit(QWidget* pParent = nullptr);

    // The last captured key (empty before the first capture).
    QKeySequence keySequence() const {
        return m_keys;
    }

  signals:
    void keyCaptured(const QKeySequence& keys);
    void captureCancelled();

  protected:
    bool event(QEvent* pEvent) override;
    void keyPressEvent(QKeyEvent* pEvent) override;

  private:
    QKeySequence m_keys;
};

// End of AI-generated text.
