#include "widgetstableemptystate.h"

#include <QAbstractItemView>
#include <QBoxLayout>
#include <QEvent>
#include <QLabel>

#include <WidgetsModule/internal.hpp>

namespace {
const qint32 ImageSize = 96; // the web skeleton picture (max-height 96)
const qint32 Spacing = 8;    // the web picture - text gap and the body padding (spacer * 2)
}

void WidgetsTableEmptyState::Attach(QAbstractItemView* view, const FTranslationHandler& text)
{
    Q_ASSERT(view != nullptr);
    if(view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly) != nullptr) {
        return;
    }
    new WidgetsTableEmptyState(view, text);
}

WidgetsTableEmptyState::WidgetsTableEmptyState(QAbstractItemView* view, const FTranslationHandler& text)
    : Super(view->viewport())
    , m_view(view)
    , m_image(new QLabel())
    , m_text(new QLabel())
{
    setObjectName(QStringLiteral("TableEmptyState"));
    setAttribute(Qt::WA_TransparentForMouseEvents); // the clicks and the context menu go to the view
    setFocusPolicy(Qt::NoFocus);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(Spacing, Spacing, Spacing, Spacing);
    layout->setSpacing(Spacing);
    layout->addStretch(1);
    m_image->setObjectName(QStringLiteral("TableEmptyStateImage")); // the picture: style/widgets.qss (image)
    m_image->setFixedSize(ImageSize, ImageSize);
    layout->addWidget(m_image, 0, Qt::AlignHCenter);
    m_text->setObjectName(QStringLiteral("TableEmptyStateText"));
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setWordWrap(true);
    WidgetLabelWrapper(m_text).SetText(text != nullptr ? text : TR(QObject::tr("No data available")));
    layout->addWidget(m_text, 0, Qt::AlignHCenter);
    layout->addStretch(1);

    view->viewport()->installEventFilter(this);
    fitViewport();
    setModel(view->model());
}

void WidgetsTableEmptyState::fitViewport()
{
    setGeometry(m_view->viewport()->rect());
    m_image->setVisible(height() >= ImageSize + m_text->sizeHint().height() + 4 * Spacing);
}

bool WidgetsTableEmptyState::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_view->viewport()) {
        switch(event->type()) {
        case QEvent::Resize:
            fitViewport();
            break;
        case QEvent::Paint:
            // The viewport scroll (QWidget::scroll) moves the children: the state stays over the whole viewport
            if(pos() != QPoint(0, 0)) {
                move(0, 0);
            }
            // The view has no signal for setModel: a new model is noticed at the next paint of the viewport
            if(m_view->model() != m_model.data() && !m_updateQueued) {
                m_updateQueued = true;
                QMetaObject::invokeMethod(this, [this]{
                    m_updateQueued = false;
                    setModel(m_view->model());
                }, Qt::QueuedConnection);
            }
            break;
        default:
            break;
        }
    }
    return Super::eventFilter(watched, event);
}

void WidgetsTableEmptyState::setModel(QAbstractItemModel* model)
{
    for(const auto& connection : m_modelConnections) {
        disconnect(connection);
    }
    m_modelConnections.clear();
    m_model = model;
    if(model != nullptr) {
        auto update = [this]{ updateState(); };
        m_modelConnections.append(connect(model, &QAbstractItemModel::rowsInserted, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::rowsRemoved, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::modelReset, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::layoutChanged, this, update));
    }
    updateState();
}

void WidgetsTableEmptyState::updateState()
{
    bool empty = true;
    if(!m_model.isNull()) {
        const auto root = m_view->rootIndex();
        const qint32 rows = m_model->rowCount(root);
        // An editable table (TViewModelsEditTable) always has the "new" last row: with it alone the table is empty
        empty = rows == 0 || (rows == 1 && m_model->index(0, 0, root).data(LastEditRowRole).toBool());
    }
    setVisible(empty);
    if(empty) {
        raise();
    }
}
