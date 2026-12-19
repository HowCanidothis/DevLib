#ifndef WIDGETSCOMBOBOXLAYOUT_H
#define WIDGETSCOMBOBOXLAYOUT_H

#include <QComboBox>

#include "widgetsfieldtile.h"
#include "widgetslayoutcomponent.h"

namespace Ui {
class WidgetsComboBoxLayout;
}

class QLabel;
class QComboBox;
class QHBoxLayout;
class WidgetsComboBoxLayout : public WidgetsFieldTileBase
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle)
    Q_PROPERTY(bool editable READ editable WRITE setEditable)
    Q_PROPERTY(bool hasButton READ hasButton WRITE setHasButton)
    Q_PROPERTY(Qt::Orientation orientation READ orientation WRITE setOrientation)
    using Super = WidgetsFieldTileBase;

public:
    explicit WidgetsComboBoxLayout(QWidget *parent = nullptr);
    ~WidgetsComboBoxLayout();

    QPushButton* button() const { return m_button == nullptr ? nullptr : m_button->Widget; }
    QLabel* label() const;
    QLineEdit* lineEdit() const;
    QComboBox* comboBox() const;
    QHBoxLayout* valueLayout() const;
    QHBoxLayout* headerLayout() const;

    bool hasButton() const { return m_button != nullptr; }
    void setHasButton(bool has);

    Qt::Orientation orientation() const;
    void setOrientation(Qt::Orientation orientation);

    QString title() const;
    bool editable() const;


public slots:
    void setTitle(const QString& title);
    void setEditable(const bool& editable);

private:
    Ui::WidgetsComboBoxLayout *ui;
    ScopedPointer<WidgetsLayoutComponent<QPushButton>> m_button;
};

#endif // WIDGETSCOMBOBOXLAYOUT_H
