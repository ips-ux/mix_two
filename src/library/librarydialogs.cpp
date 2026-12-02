#include "library/librarydialogs.h"

#include <QApplication>

#include "widget/wlibrary.h"

// AI-generated (Claude Code). Start of AI-generated text.
namespace librarydialogs {

namespace {

QMessageBox::StandardButton execMessageBox(QMessageBox::Icon icon,
        QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons,
        QMessageBox::StandardButton defaultButton) {
    const auto pBox = makeMessageBox(icon, title, text, buttons, pParent);
    if (defaultButton != QMessageBox::NoButton) {
        pBox->setDefaultButton(defaultButton);
    }
    return static_cast<QMessageBox::StandardButton>(pBox->exec());
}

} // namespace

QWidget* dialogParent(QWidget* pParent) {
    if (pParent) {
        return pParent;
    }
    QWidget* pWindow = QApplication::activeWindow();
    if (!pWindow) {
        return nullptr;
    }
    auto* pLibrary = pWindow->findChild<WLibrary*>();
    return pLibrary ? static_cast<QWidget*>(pLibrary) : pWindow;
}

std::unique_ptr<QMessageBox> makeMessageBox(QMessageBox::Icon icon,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons,
        QWidget* pParent,
        const QString& objectName) {
    // The name first: the buttons get their style when they are made.
    auto pBox = std::make_unique<QMessageBox>(dialogParent(pParent));
    pBox->setObjectName(objectName);
    pBox->setIcon(icon);
    pBox->setWindowTitle(title);
    pBox->setText(text);
    pBox->setStandardButtons(buttons);
    return pBox;
}

std::unique_ptr<QInputDialog> makeInputDialog(QWidget* pParent, const QString& objectName) {
    auto pDialog = std::make_unique<QInputDialog>(dialogParent(pParent));
    pDialog->setObjectName(objectName);
    return pDialog;
}

QMessageBox::StandardButton information(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons,
        QMessageBox::StandardButton defaultButton) {
    return execMessageBox(
            QMessageBox::Information, pParent, title, text, buttons, defaultButton);
}

QMessageBox::StandardButton question(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons,
        QMessageBox::StandardButton defaultButton) {
    return execMessageBox(QMessageBox::Question, pParent, title, text, buttons, defaultButton);
}

QMessageBox::StandardButton warning(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons,
        QMessageBox::StandardButton defaultButton) {
    return execMessageBox(QMessageBox::Warning, pParent, title, text, buttons, defaultButton);
}

QMessageBox::StandardButton critical(QWidget* pParent,
        const QString& title,
        const QString& text,
        QMessageBox::StandardButtons buttons,
        QMessageBox::StandardButton defaultButton) {
    return execMessageBox(QMessageBox::Critical, pParent, title, text, buttons, defaultButton);
}

QString getText(QWidget* pParent,
        const QString& title,
        const QString& label,
        QLineEdit::EchoMode mode,
        const QString& text,
        bool* pOk,
        Qt::WindowFlags flags,
        Qt::InputMethodHints hints) {
    const auto pDialog = makeInputDialog(pParent);
    if (flags) {
        pDialog->setWindowFlags(flags);
    }
    pDialog->setWindowTitle(title);
    pDialog->setLabelText(label);
    pDialog->setTextValue(text);
    pDialog->setTextEchoMode(mode);
    pDialog->setInputMethodHints(hints);
    const bool accepted = pDialog->exec() == QDialog::Accepted;
    if (pOk) {
        *pOk = accepted;
    }
    return accepted ? pDialog->textValue() : QString();
}

} // namespace librarydialogs
// End of AI-generated text.
