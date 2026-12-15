#ifndef WIDGETSREACTIVESTRIPBUTTONS_H
#define WIDGETSREACTIVESTRIPBUTTONS_H

#include <functional>

#include <QHash>
#include <QObject>
#include <QPointer>

#include <PropertiesModule/Models/wrappers.h>
#include <SharedModule/dispatcher.h>

#include "../Layouts/horizontalscrollstrip.h"

// Strip data row. The container stores only such rows, the buttons live separately.
struct WidgetsStripItem
{
    Name Id;
    QString Text;
    QString ToolTip;
    bool Enabled = true;

    bool operator==(const WidgetsStripItem& other) const
    {
        return Id == other.Id && Text == other.Text && ToolTip == other.ToolTip && Enabled == other.Enabled;
    }
    bool operator!=(const WidgetsStripItem& other) const { return !(*this == other); }
};
DECLARE_MODEL_BY_TYPE(WidgetsStripItem)

// Reactively syncs HorizontalScrollStrip buttons with WidgetsStripItemModel rows by Id.
// A black box from the outside: model and strip as input, ButtonClicked(Id) dispatcher as output.
// The model is held by SharedPointer (external owner), the strip is the wrapper's parent or outlives it.
class WidgetsReactiveStripButtons : public QObject
{
    using Super = QObject;

public:
    // Click on a row button: the row Id.
    CommonDispatcher<const Name&> ButtonClicked;
    // Id of the pressed (checked) button; the others are released. A click does not change the state itself - the owner sets it via CheckedId.
    LocalPropertyName CheckedId;

    using FButtonFactory = std::function<QPushButton* (const WidgetsStripItem&)>;

    // factory == nullptr -> new QPushButton (checkable) with Text / ToolTip / Enabled from the row.
    WidgetsReactiveStripButtons(HorizontalScrollStrip* strip, const WidgetsStripItemModelPtr& model,
                         const FButtonFactory& factory = nullptr, QObject* parent = nullptr);
    ~WidgetsReactiveStripButtons() override = default;

private:
    QPushButton* getButton(const Name& id);
    const WidgetsStripItem& itemAt(qint32 row) const;
    void onRowsInserted(qint32 first, qint32 count);
    void onAboutToRemoveRows(qint32 first, qint32 count);
    void onRowsChanged(qint32 first, qint32 count);
    void rebuild();
    void updateChecked();

    void createButton(const WidgetsStripItem& item, qint32 index);
    void removeButton(const Name& id);
    void detachButton(const QPointer<QPushButton>& button);
    void removeAllButtons();

private:
    QPointer<HorizontalScrollStrip> m_strip;
    FButtonFactory m_factory;
    WidgetsStripItemModelPtr m_model;
    QHash<Name, QPointer<QPushButton>> m_buttons;
    DispatcherConnectionsSafe m_connections; // last: lambdas refer to the members above
};

#endif // WIDGETSREACTIVESTRIPBUTTONS_H
