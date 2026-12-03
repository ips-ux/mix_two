// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/keycaptureedit.h"

#include <QEvent>
#include <QKeyEvent>

#include "controllers/keyboard/keyboardeventfilter.h"
#include "moc_keycaptureedit.cpp"

KeyCaptureEdit::KeyCaptureEdit(QWidget* pParent)
        : QLineEdit(pParent) {
    setReadOnly(true);
    setPlaceholderText(tr("Press a key combination"));
    setToolTip(tr("Press the key combination for the selected action.\n"
                  "Esc cancels; Esc cannot be a shortcut."));
}

bool KeyCaptureEdit::event(QEvent* pEvent) {
    switch (pEvent->type()) {
    case QEvent::ShortcutOverride:
        // The key press comes here, not to a shortcut of the window.
        pEvent->accept();
        return true;
    case QEvent::KeyPress: {
        QKeyEvent* pKeyEvent = static_cast<QKeyEvent*>(pEvent);
        if (pKeyEvent->key() == Qt::Key_Tab || pKeyEvent->key() == Qt::Key_Backtab) {
            // QWidget::event() would move the focus instead.
            keyPressEvent(pKeyEvent);
            return true;
        }
        break;
    }
    default:
        break;
    }
    return QLineEdit::event(pEvent);
}

void KeyCaptureEdit::keyPressEvent(QKeyEvent* pEvent) {
    // Every key press stops here: Return does not apply the window and Esc
    // does not close it.
    pEvent->accept();
    if (pEvent->key() == Qt::Key_Escape &&
            (pEvent->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
        setText(m_keys.toString(QKeySequence::NativeText));
        emit captureCancelled();
        return;
    }
    const QKeySequence keys = KeyboardEventFilter::getKeySeq(pEvent);
    if (keys.isEmpty()) {
        // A modifier alone: wait for the key.
        return;
    }
    m_keys = keys;
    setText(keys.toString(QKeySequence::NativeText));
    emit keyCaptured(keys);
}

// End of AI-generated text.
