#include "widgetshoverbuttonattachment.h"

#include <QCursor>
#include <QEvent>
#include <QWidget>

WidgetsHoverButtonAttachment::WidgetsHoverButtonAttachment(const FPaneCreator& paneCreator, Qt::Alignment alignment, const QPoint& offset)
    : m_paneCreator(paneCreator)
    , m_alignment(alignment)
    , m_offset(offset)
{
    Q_ASSERT(m_paneCreator != nullptr);
}

void WidgetsHoverButtonAttachment::Attach(QWidget* target, const FCanShow& canShow)
{
    Q_ASSERT(target != nullptr);
    Q_ASSERT(!m_targets.contains(target));
    m_targets.insert(target, canShow);
    target->installEventFilter(this);
    // Context this: dropped if the attachment goes first. The target leaves the hash; the pane (a child of the
    // target's parent) is hidden if it was on this target.
    connect(target, &QObject::destroyed, this, [this](QObject* object) {
        m_targets.remove(object);
        if(m_current == nullptr) { // QPointer is already null for the destroyed target
            hidePane();
        }
    });
}

void WidgetsHoverButtonAttachment::Detach(QWidget* target)
{
    if(target == nullptr || !m_targets.contains(target)) {
        return;
    }
    target->removeEventFilter(this);
    disconnect(target, &QObject::destroyed, this, nullptr);
    m_targets.remove(target);
    if(m_current == target) {
        hidePane();
    }
}

void WidgetsHoverButtonAttachment::Update()
{
    QWidget* target = hoveredTarget();
    if(target != nullptr && canShow(target)) {
        showOn(target);
    } else {
        hidePane();
    }
}

bool WidgetsHoverButtonAttachment::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_pane.data()) {
        if(event->type() == QEvent::Leave) {
            // From the pane back to its target: stays; elsewhere: hidden.
            if(m_current == nullptr || !isUnderCursor(m_current)) {
                hidePane();
            }
        }
        return false;
    }
    auto foundIt = m_targets.constFind(watched);
    if(foundIt == m_targets.cend()) {
        return false;
    }
    auto* target = static_cast<QWidget*>(watched);
    switch(event->type()) {
    case QEvent::Enter:
        if(canShow(target)) {
            showOn(target);
        } else if(m_current == target) {
            hidePane();
        }
        break;
    case QEvent::Leave:
        // From the target onto the pane: stays.
        if(m_current == target && (m_pane == nullptr || !m_pane->isVisible() || !isUnderCursor(m_pane))) {
            hidePane();
        }
        break;
    case QEvent::Move:
    case QEvent::Resize:
        if(m_current == target) {
            place();
        }
        break;
    case QEvent::Hide:
    case QEvent::ParentChange:
        if(m_current == target) {
            hidePane();
        }
        break;
    default:
        break;
    }
    return false;
}

QWidget* WidgetsHoverButtonAttachment::ensurePane()
{
    if(m_pane == nullptr) {
        m_pane = m_paneCreator(this);
        Q_ASSERT(m_pane != nullptr && m_pane->parent() == nullptr);
        m_pane->installEventFilter(this);
    }
    return m_pane.data();
}

void WidgetsHoverButtonAttachment::showOn(QWidget* target)
{
    QWidget* parent = target->parentWidget();
    if(parent == nullptr || target->isWindow()) {
        hidePane();
        return;
    }
    auto* pane = ensurePane();
    m_current = target;
    if(pane->parentWidget() != parent) {
        pane->setParent(parent); // hides the pane
    }
    pane->adjustSize();
    place();
    pane->show();
    pane->raise();
}

void WidgetsHoverButtonAttachment::hidePane()
{
    m_current = nullptr;
    if(m_pane != nullptr && !m_pane->isHidden()) {
        m_pane->hide();
    }
}

void WidgetsHoverButtonAttachment::place()
{
    QWidget* target = m_current.data();
    QWidget* pane = m_pane.data();
    if(target == nullptr || pane == nullptr) {
        return;
    }
    const QRect rect = target->geometry(); // in the parent, the pane's parent too
    const QSize size = pane->size();
    qint32 x;
    if(m_alignment.testFlag(Qt::AlignLeft)) {
        x = rect.left() + m_offset.x();
    } else if(m_alignment.testFlag(Qt::AlignHCenter)) {
        x = rect.left() + (rect.width() - size.width()) / 2 + m_offset.x();
    } else {
        x = rect.left() + rect.width() - size.width() - m_offset.x();
    }
    qint32 y;
    if(m_alignment.testFlag(Qt::AlignBottom)) {
        y = rect.top() + rect.height() - size.height() - m_offset.y();
    } else if(m_alignment.testFlag(Qt::AlignVCenter)) {
        y = rect.top() + (rect.height() - size.height()) / 2 + m_offset.y();
    } else {
        y = rect.top() + m_offset.y();
    }
    if(pane->pos() != QPoint(x, y)) {
        pane->move(x, y);
    }
}

bool WidgetsHoverButtonAttachment::canShow(QWidget* target) const
{
    auto foundIt = m_targets.constFind(target);
    if(foundIt == m_targets.cend() || !target->isVisible()) {
        return false;
    }
    return foundIt.value() == nullptr || foundIt.value()();
}

QWidget* WidgetsHoverButtonAttachment::hoveredTarget() const
{
    if(m_current != nullptr && (isUnderCursor(m_current) || (m_pane != nullptr && m_pane->isVisible() && isUnderCursor(m_pane)))) {
        return m_current.data();
    }
    for(auto it = m_targets.cbegin(); it != m_targets.cend(); ++it) {
        auto* target = static_cast<QWidget*>(it.key());
        if(target->isVisible() && isUnderCursor(target)) {
            return target;
        }
    }
    return nullptr;
}

bool WidgetsHoverButtonAttachment::isUnderCursor(const QWidget* widget)
{
    return widget->rect().contains(widget->mapFromGlobal(QCursor::pos()));
}
