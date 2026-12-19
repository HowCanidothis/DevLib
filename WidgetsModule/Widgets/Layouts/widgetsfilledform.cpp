#include "widgetsfilledform.h"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QStyle>
#include <QTextEdit>
#include <QVariant>
#include <QWidget>

#include "widgetslayoutcomponent.h"

#include "widgetsfieldtile.h"

QEvent::Type WidgetsFilledForm::ContainerChanged()
{
    static const QEvent::Type result = static_cast<QEvent::Type>(QEvent::registerEventType());
    return result;
}

void WidgetsFilledForm::Set(QWidget* container, bool filled)
{
    Q_ASSERT(container != nullptr);
    container->setProperty("a_filledForm", filled);
    // Also when the property was set already: tiles added since then (or polished before it) resolve again; a tile only acts on a
    // change of its variant
    for(auto* tile : container->findChildren<WidgetsFieldTileBase*>()) {
        QEvent event(ContainerChanged());
        QCoreApplication::sendEvent(tile, &event);
    }
}

bool WidgetsFilledForm::IsInFilledForm(const QWidget* widget)
{
    for(const QWidget* parent = widget != nullptr ? widget->parentWidget() : nullptr; parent != nullptr; parent = parent->parentWidget()) {
        if(parent->property("a_filledForm").toBool()) {
            return true;
        }
        if(parent->isWindow()) {
            break;
        }
    }
    return false;
}

bool WidgetsFilledForm::IsInsideFieldTile(const QWidget* widget, const QWidget* container)
{
    for(const QWidget* parent = widget; parent != nullptr && parent != container; parent = parent->parentWidget()) {
        if(qobject_cast<const WidgetsFieldTileBase*>(parent) != nullptr) {
            return true;
        }
    }
    return false;
}

void WidgetsFilledForm::AdoptBareControls(QWidget* container)
{
    Q_ASSERT(container != nullptr);
    for(auto* child : container->findChildren<QWidget*>()) {
        if(IsInsideFieldTile(child, container)) {
            continue;
        }
        if(qobject_cast<QAbstractButton*>(child) || qobject_cast<QLabel*>(child) || qobject_cast<QLineEdit*>(child)
           || qobject_cast<QAbstractSpinBox*>(child) || qobject_cast<QComboBox*>(child) || qobject_cast<QTextEdit*>(child)
           || qobject_cast<QPlainTextEdit*>(child) || (qobject_cast<QFrame*>(child) && !qobject_cast<QAbstractScrollArea*>(child))) {
            child->style()->unpolish(child);
            child->style()->polish(child);
            child->updateGeometry();
            child->update();
        }
        if(auto* comboBox = qobject_cast<QComboBox*>(child)) {
            WidgetsComboBoxElideText(comboBox); // a bare combo box: the tile binds its own
        }
    }
}
