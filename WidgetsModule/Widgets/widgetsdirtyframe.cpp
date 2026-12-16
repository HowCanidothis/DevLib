#include "widgetsdirtyframe.h"

#include <QEvent>
#include <QPointer>

#include <WidgetsModule/internal.hpp>

void WidgetsDirtyFrame::Bind(QWidget* frame, LocalPropertyBool* dirty, const DispatcherConnectionsSafe& connections)
{
    Q_ASSERT(frame != nullptr && dirty != nullptr);
    auto* border = frame->findChild<QFrame*>(QStringLiteral("DirtyFrameBorder"), Qt::FindDirectChildrenOnly);
    if(border == nullptr) {
        border = new WidgetsDirtyFrame(frame);
    }
    QPointer<QFrame> guard(border);
    // MakeSafe only appends to the container: const in the signature so that any owner container can be passed
    dirty->ConnectAndCall(CDL, [guard](bool isDirty) {
        if(guard.isNull()) {
            return;
        }
        WidgetWrapper(guard.data()).ApplyStyleProperty("a_dirty", isDirty);
        guard->setVisible(isDirty);
        if(isDirty) {
            guard->raise();
        }
    }).MakeSafe(const_cast<DispatcherConnectionsSafe&>(connections));
}

WidgetsDirtyFrame::WidgetsDirtyFrame(QWidget* target)
    : Super(target)
    , m_target(target)
{
    setObjectName(QStringLiteral("DirtyFrameBorder"));
    setProperty("a_dirty", false);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    setGeometry(target->rect());
    hide();
    target->installEventFilter(this);
}

bool WidgetsDirtyFrame::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_target) {
        switch(event->type()) {
        case QEvent::Resize:
            setGeometry(m_target->rect());
            break;
        case QEvent::ChildAdded:
            // A child added later must not cover the frame
            if(isVisible()) {
                raise();
            }
            break;
        default:
            break;
        }
    }
    return Super::eventFilter(watched, event);
}
