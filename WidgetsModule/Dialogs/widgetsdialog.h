#ifndef WIDGETSDIALOG_H
#define WIDGETSDIALOG_H

#include <QWidget>
#include <QDialog>
#include <QDialogButtonBox>

#include "WidgetsModule/widgetsdeclarations.h"

namespace Ui {
class WidgetsDialog;
}

class WidgetsDialog : public QDialog
{
    Q_OBJECT
    using Super = QDialog;
public:
    explicit WidgetsDialog(QWidget *parent = nullptr);
    ~WidgetsDialog();

    static constexpr qint32 MessageWidth = 392; // the text of a message: a 440px window

    template<class T>
    T* GetView() const { return reinterpret_cast<T*>(m_content); }
    QAbstractButton* GetButton(qint32 i) const { return m_buttons.at(i); }

    void Initialize(const std::function<bool (qint32)>& onDone = nullptr, const std::function<void (const QVector<QAbstractButton*>&)>& handler = nullptr, const std::function<void (bool)>& dontShowHandler = nullptr);
    void SetHeaderText(const FTranslationHandler& text);
    // Frameless dialog (WidgetsDialogsManager::MakeFrameless): the header row goes into the title bar, next to titleBarLabel.
    // A message keeps its title over the text: its title bar is empty, only the close button.
    void MoveHeaderTo(class QLabel* titleBarLabel);
    // A question or a message: a text (the DialogMessage property of the content) or only a title, not a form.
    bool IsMessage() const;
    void SetContent(QWidget* view);
    QAbstractButton* AddButton(const WidgetsDialogsManagerButtonStruct& b);

private:
    void setupMessage();
    void applyButtonRoles(const QVector<QAbstractButton*>& sortedButtons);
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent* e) override;
    // QDialog interface
public slots:
    void done(int) override;

private:
    Ui::WidgetsDialog *ui;
    QVector<QAbstractButton*> m_buttons;
    QHash<QAbstractButton*, QDialogButtonBox::ButtonRole> m_roles; // dialog role of a button: order and place in the row
    QAbstractButton* m_cancelButton; // Esc: the first Reject / No button
    QAbstractButton* m_defaultButton; // Enter: the blue action; a delete confirmation (red action only) - Cancel
    std::function<bool (qint32)> m_onDone;
    QWidget* m_content;
};

#endif // WidgetsDialog_H
