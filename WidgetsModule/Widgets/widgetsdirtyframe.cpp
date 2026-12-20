#include "widgetsdirtyframe.h"

#include <QEvent>
#include <QPointer>

#include <WidgetsModule/internal.hpp>

namespace {
const char* const RingProperty = "a_ring";
}

WidgetsDirtyFrame* WidgetsDirtyFrame::find(QWidget* card)
{
    return dynamic_cast<WidgetsDirtyFrame*>(card->findChild<QFrame*>(QStringLiteral("DirtyFrameBorder"), Qt::FindDirectChildrenOnly));
}

void WidgetsDirtyFrame::Bind(QWidget* frame, LocalPropertyBool* dirty, const DispatcherConnectionsSafe& connections)
{
    Q_ASSERT(frame != nullptr && dirty != nullptr);
    QPointer<WidgetsDirtyFrame> guard(Install(frame));
    // MakeSafe only appends to the container: const in the signature so that any owner container can be passed
    dirty->ConnectAndCall(CDL, [guard](bool isDirty) {
        if(guard.isNull()) {
            return;
        }
        guard->setDirty(isDirty);
    }).MakeSafe(const_cast<DispatcherConnectionsSafe&>(connections));
}

WidgetsDirtyFrame* WidgetsDirtyFrame::Install(QWidget* card)
{
    Q_ASSERT(card != nullptr);
    auto* ring = find(card);
    if(ring == nullptr) {
        ring = new WidgetsDirtyFrame(card);
    }
    return ring;
}

WidgetsDirtyFrame::WidgetsDirtyFrame(QWidget* target)
    : Super(target)
    , m_target(target)
{
    setObjectName(QStringLiteral("DirtyFrameBorder"));
    setProperty("a_ringFrame", true);
    setProperty(RingProperty, QStringLiteral("none"));
    setProperty("a_dirty", false);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    setGeometry(target->rect());
    hide();
    target->installEventFilter(this);
    // The owner may have written a_ring before the frame existed (DockWidgetsContainer creates it on the first ring)
    takeRequest();
    apply();
}

void WidgetsDirtyFrame::setDirty(bool dirty)
{
    if(dirty == m_dirty) {
        return;
    }
    m_dirty = dirty;
    apply();
}

void WidgetsDirtyFrame::takeRequest()
{
    const auto request = m_target->property(RingProperty).toString();
    if(request == QStringLiteral("drawer")) {
        m_drawer = true;
    } else if(request == QStringLiteral("dirty")) {
        m_external = true;
    } else {
        m_drawer = false;
        m_external = false;
    }
}

void WidgetsDirtyFrame::apply()
{
    const bool dirty = m_dirty || m_external;
    const QString ring = dirty ? QStringLiteral("dirty") : m_drawer ? QStringLiteral("drawer") : QStringLiteral("none");
    if(m_target->property(RingProperty).toString() != ring) {
        // The readout of the card: the shown ring (dirty wins over the drawer request, which is kept)
        m_applying = true;
        m_target->setProperty(RingProperty, ring);
        m_applying = false;
    }
    if(property(RingProperty).toString() != ring || property("a_dirty").toBool() != dirty) {
        setProperty("a_dirty", dirty);
        WidgetWrapper(this).ApplyStyleProperty(RingProperty, ring);
    }
    const bool shown = ring != QStringLiteral("none");
    setVisible(shown);
    if(shown) {
        raise();
    }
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
        case QEvent::DynamicPropertyChange:
            if(!m_applying && static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == RingProperty) {
                takeRequest();
                apply();
            }
            break;
        default:
            break;
        }
    }
    return Super::eventFilter(watched, event);
}
