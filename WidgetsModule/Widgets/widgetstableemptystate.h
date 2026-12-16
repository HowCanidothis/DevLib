#ifndef WIDGETSTABLEEMPTYSTATE_H
#define WIDGETSTABLEEMPTYSTATE_H

#include <QFrame>
#include <QPointer>

#include <PropertiesModule/internal.hpp>

class QAbstractItemModel;
class QAbstractItemView;
class QLabel;

// The empty state of a table / tree / list (the web Skeleton of the tables, "no_data_available.svg"): the picture (96px) and
// the text ("No data available", 11px secondary) in the middle of the view, while its model has no rows under the root
// index (no model, an empty model, a filter that hides every row; the only row is the "new" last row of an editable table,
// LastEditRowRole). Lies over the viewport (under the header), transparent
// for the mouse; follows the model changes and a model set later (setModel). Looks: style/widgets.qss (QFrame#TableEmptyState,
// QLabel#TableEmptyStateImage / #TableEmptyStateText). A view lower than the picture with the text shows the text only.
class WidgetsTableEmptyState : public QFrame
{
    using Super = QFrame;
public:
    // Once per view (a second call does nothing). text: the text instead of "No data available" (retranslated).
    static void Attach(QAbstractItemView* view, const FTranslationHandler& text = nullptr);

private:
    WidgetsTableEmptyState(QAbstractItemView* view, const FTranslationHandler& text);

    bool eventFilter(QObject* watched, QEvent* event) override;
    void fitViewport();
    void setModel(QAbstractItemModel* model);
    void updateState();

    QAbstractItemView* m_view;
    QLabel* m_image;
    QLabel* m_text;
    QPointer<QAbstractItemModel> m_model;
    QVector<QMetaObject::Connection> m_modelConnections;
    bool m_updateQueued = false;
};

#endif // WIDGETSTABLEEMPTYSTATE_H
