#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// The message boxes and input dialogs of the library. Each one gets its
// object name before Qt makes and styles its buttons, and a parent in the
// skin's widget tree, so the skin's style sheet gives it its colours (dark
// in LateNight). Use these instead of the static QMessageBox and
// QInputDialog functions.

#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QString>
#include <memory>

namespace librarydialogs {

/// The object name the skin styles when the caller gives none.
inline const QString kObjectName = QStringLiteral("LibraryDialog");

/// `pParent`, or without one the library widget of the active window (or
/// the active window): the skin's style sheet reaches a dialog through its
/// parent.
QWidget* dialogParent(QWidget* pParent);

/// A message box with `objectName` set before its buttons are made. The
/// arguments are those of the QMessageBox constructor.
std::unique_ptr<QMessageBox> makeMessageBox(QMessageBox::Icon icon = QMessageBox::NoIcon,
        const QString& title = QString(),
        const QString& text = QString(),
        QMessageBox::StandardButtons buttons = QMessageBox::NoButton,
        QWidget* pParent = nullptr,
        const QString& objectName = kObjectName);

/// An input dialog with `objectName` set before it makes its widgets.
std::unique_ptr<QInputDialog> makeInputDialog(QWidget* pParent,
        const QString& objectName = kObjectName);

// The same arguments as the static QMessageBox functions.
QMessageBox::StandardButton information(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons = QMessageBox::Ok,
        QMessageBox::StandardButton defaultButton = QMessageBox::NoButton);
QMessageBox::StandardButton question(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons = QMessageBox::StandardButtons(
                QMessageBox::Yes | QMessageBox::No),
        QMessageBox::StandardButton defaultButton = QMessageBox::NoButton);
QMessageBox::StandardButton warning(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons = QMessageBox::Ok,
        QMessageBox::StandardButton defaultButton = QMessageBox::NoButton);
QMessageBox::StandardButton critical(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons = QMessageBox::Ok,
        QMessageBox::StandardButton defaultButton = QMessageBox::NoButton);

/// The same arguments as QInputDialog::getText().
QString getText(QWidget* pParent,
        const QString& title,
        const QString& label,
        QLineEdit::EchoMode mode = QLineEdit::Normal,
        const QString& text = QString(),
        bool* pOk = nullptr,
        Qt::WindowFlags flags = Qt::WindowFlags(),
        Qt::InputMethodHints hints = Qt::ImhNone);

} // namespace librarydialogs
// End of AI-generated text.
