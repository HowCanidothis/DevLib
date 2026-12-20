#include "widgetsdrawerhost.h"

#include <QApplication>
#include <QBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QSplitter>
#include <QTimer>
#include <QWheelEvent>
#include <QtMath>

#include <algorithm>
#include <cmath>

#include "WidgetsModule/Managers/widgetsthememanager.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/widgetsdrawer.h"

namespace {

const char* const HomeProperty = "w_drawerHome"; // the slot of a drawer (WidgetsDrawerHomeSlot::Of)
const char* const PinnedKey = "Drawer/Pinned";
const char* const WidthKey = "Drawer/Width";

bool layoutContainsWidget(QLayout* layout, const QWidget* widget)
{
    if(layout == nullptr) {
        return false;
    }
    for(qint32 i = 0; i < layout->count(); ++i) {
        QLayoutItem* item = layout->itemAt(i);
        if(item->widget() == widget || (item->layout() != nullptr && layoutContainsWidget(item->layout(), widget))) {
            return true;
        }
    }
    return false;
}

// Hidden by setVisible(false) / hide() (a layout and a reparent never show it): the decision of the view, kept by the host
bool isExplicitlyHidden(const QWidget* widget)
{
    return widget->isHidden() && widget->testAttribute(Qt::WA_WState_ExplicitShowHide);
}

// Puts replacement in the place of widget: a splitter part or a layout item (also nested) of its parent. false - neither.
bool replaceInParent(QWidget* widget, QWidget* replacement)
{
    QWidget* parent = widget->parentWidget();
    if(auto* splitter = qobject_cast<QSplitter*>(parent)) {
        const qint32 index = splitter->indexOf(widget);
        if(index < 0) {
            return false;
        }
        splitter->replaceWidget(index, replacement); // replacement must not be a child of the splitter yet
        return true;
    }
    if(parent != nullptr && layoutContainsWidget(parent->layout(), widget)) {
        delete parent->layout()->replaceWidget(widget, replacement);
        return true;
    }
    return false;
}

struct ExclusiveDrawer
{
    QPointer<QWidget> Drawer;
    std::function<bool ()> IsOpen;
    std::function<void ()> Close;
};

QVector<ExclusiveDrawer>& exclusiveDrawers()
{
    static QVector<ExclusiveDrawer> result;
    return result;
}

void pruneExclusiveDrawers()
{
    auto& drawers = exclusiveDrawers();
    drawers.erase(std::remove_if(drawers.begin(), drawers.end(), [](const ExclusiveDrawer& drawer){
        return drawer.Drawer.isNull();
    }), drawers.end());
}

// Cloud radius-sheet: min(widgetRadius * 2.75, 32) (WidgetsThemeManager::ResolveTokens cAppearance.radiusSheet)
qint32 sheetRadius()
{
    const qint32 radius = WidgetsThemeManager::GetInstance().Radius.Native();
    return std::min(qint32(std::lround(radius * 2.75)), 32);
}

}

// ---- WidgetsDrawerHomeSlot ----

WidgetsDrawerHomeSlot::WidgetsDrawerHomeSlot(WidgetsDrawer* drawer)
    : Super(nullptr)
    , m_drawer(drawer)
{
    setObjectName(QStringLiteral("DrawerHomeSlot"));
    setSizePolicy(drawer->sizePolicy());
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
}

WidgetsDrawerHomeSlot::~WidgetsDrawerHomeSlot()
{
    // A borrowed drawer dies with its view, synchronously (as before the host: it was a child of the view)
    WidgetsDrawer* drawer = m_drawer.data();
    if(drawer != nullptr && drawer->parentWidget() != this) {
        if(m_host != nullptr) {
            m_host->detach(drawer);
        }
        delete drawer;
    }
}

WidgetsDrawerHomeSlot* WidgetsDrawerHomeSlot::Of(const WidgetsDrawer* drawer)
{
    return drawer != nullptr ? qobject_cast<WidgetsDrawerHomeSlot*>(drawer->property(HomeProperty).value<QObject*>()) : nullptr;
}

WidgetsDrawerHomeSlot* WidgetsDrawerHomeSlot::Ensure(WidgetsDrawer* drawer)
{
    Q_ASSERT(drawer != nullptr);
    if(auto* existing = Of(drawer)) {
        return existing;
    }
    QWidget* parent = drawer->parentWidget();
    Q_ASSERT(parent != nullptr);
    const bool hidden = isExplicitlyHidden(drawer);
    auto* slot = new WidgetsDrawerHomeSlot(drawer);
    if(!replaceInParent(drawer, slot)) {
        // A drawer over its view (not in a splitter / layout): the slot is a free child of the same parent
        slot->setParent(parent);
        slot->m_free = true;
    }
    slot->hide();
    slot->m_moving = true;
    drawer->setParent(slot);
    slot->layout()->addWidget(drawer);
    drawer->setVisible(!hidden); // the hidden slot keeps it invisible; hidden by its view - stays hidden
    slot->m_moving = false;
    drawer->setProperty(HomeProperty, QVariant::fromValue<QObject*>(slot));
    drawer->installEventFilter(slot);
    if(slot->m_free) {
        parent->installEventFilter(slot); // inline: the right edge of the parent
    }
    return slot;
}

WidgetsDrawer* WidgetsDrawerHomeSlot::Drawer() const
{
    return m_drawer.data();
}

bool WidgetsDrawerHomeSlot::IsHome() const
{
    return m_drawer != nullptr && m_drawer->parentWidget() == this;
}

WidgetsDrawerHost* WidgetsDrawerHomeSlot::Host() const
{
    return m_host.data();
}

void WidgetsDrawerHomeSlot::SetInlineOpen(bool open, qint32 width)
{
    m_inlineOpen = open;
    m_inlineWidth = width;
    updateInline();
}

void WidgetsDrawerHomeSlot::lend(WidgetsDrawerHost* host)
{
    Q_ASSERT(host != nullptr && IsHome());
    m_inlineOpen = false;
    m_host = host;
    m_minimumSize = m_drawer->minimumSize();
    m_maximumSize = m_drawer->maximumSize();
    m_forceDisabled = m_drawer->testAttribute(Qt::WA_ForceDisabled);
    layout()->removeWidget(m_drawer);
    setVisible(false);
    // FindComponent from the view finds the drawer while it is open in the host (ApiUiComponent::externalFindChild)
    setProperty("ApiExternalChildren", QVariantList({ QVariant::fromValue<QObject*>(m_drawer.data()) }));
}

void WidgetsDrawerHomeSlot::takeBack()
{
    m_host = nullptr;
    setProperty("ApiExternalChildren", QVariant());
    WidgetsDrawer* drawer = m_drawer.data();
    if(drawer == nullptr) {
        return;
    }
    const bool hidden = isExplicitlyHidden(drawer);
    m_moving = true;
    drawer->setParent(this);
    layout()->addWidget(drawer);
    drawer->setMinimumSize(m_minimumSize);
    drawer->setMaximumSize(m_maximumSize);
    drawer->setEnabled(!m_forceDisabled);
    drawer->setVisible(!hidden);
    m_moving = false;
    drawer->SetHostState(QStringLiteral("inline"), 0, QString(), 0, 0, false, false);
    updateInline();
}

void WidgetsDrawerHomeSlot::updateInline()
{
    if(m_moving) {
        return;
    }
    WidgetsDrawer* drawer = m_drawer.data();
    const bool show = m_inlineOpen && drawer != nullptr && IsHome() && !drawer->isHidden();
    if(show) {
        if(m_free) {
            QWidget* parent = parentWidget();
            setGeometry(parent->width() - m_inlineWidth, 0, m_inlineWidth, parent->height());
            raise();
        } else {
            setMaximumWidth(m_inlineWidth); // as the former collapsing binding: the drawer width in the splitter / layout
        }
        drawer->SetHostState(QStringLiteral("inline"), 0, QString(), m_inlineWidth, m_inlineWidth, false, false);
    }
    if(isHidden() == show) {
        setVisible(show);
    }
}

bool WidgetsDrawerHomeSlot::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_drawer.data()) {
        // The view hides / shows its drawer (WidgetVisibility of the shell, WidgetsDrawer::Adopt mirroring the form): an open
        // drawer is shown only while its view does not hide it
        if(!m_moving && (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent)) {
            if(m_host != nullptr) {
                m_host->relayout();
            } else {
                updateInline();
            }
        }
    } else if(m_free && watched == parentWidget() && event->type() == QEvent::Resize && m_inlineOpen) {
        updateInline();
    }
    return Super::eventFilter(watched, event);
}

// ---- WidgetsDrawerScrim ----

WidgetsDrawerScrim::WidgetsDrawerScrim(WidgetsDrawerHost* host)
    : Super(host)
    , m_host(host)
{
    setObjectName(QStringLiteral("DrawerScrim"));
    setFrameShape(QFrame::NoFrame);
    setAttribute(Qt::WA_StyledBackground);
    hide();
}

void WidgetsDrawerScrim::mousePressEvent(QMouseEvent* event)
{
    // Cloud: a click on the scrim closes the drawer; the card under it does not get the click
    event->accept();
    m_host->CloseAll();
}

void WidgetsDrawerScrim::mouseReleaseEvent(QMouseEvent* event)
{
    event->accept();
}

void WidgetsDrawerScrim::mouseDoubleClickEvent(QMouseEvent* event)
{
    event->accept();
}

void WidgetsDrawerScrim::wheelEvent(QWheelEvent* event)
{
    event->accept();
}

// ---- WidgetsDrawerShadow ----

WidgetsDrawerShadow::WidgetsDrawerShadow(QWidget* parent)
    : Super(parent)
{
    setObjectName(QStringLiteral("DrawerShadow"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    hide();
}

void WidgetsDrawerShadow::SetSheet(const QRect& sheet, qint32 radius)
{
    const QRect area = sheet.translated(0, OffsetY).adjusted(-Blur, -Blur, Blur, Blur);
    const QRect local = sheet.translated(-area.topLeft());
    if(geometry() != area) {
        setGeometry(area);
    }
    if(local != m_sheet || radius != m_radius) {
        m_sheet = local;
        m_radius = radius;
        update();
    }
}

void WidgetsDrawerShadow::paintEvent(QPaintEvent*)
{
    if(m_sheet.isEmpty()) {
        return;
    }
    QColor color = WidgetsThemeManager::GetInstance().Token(QStringLiteral("sheetShadow"));
    if(!color.isValid()) {
        color = QColor(0, 0, 0, WidgetsThemeManager::GetInstance().IsDark() ? 115 : 36); // Cloud sheet-shadow .45 / .14
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    // As box-shadow: nothing under the sheet itself
    QPainterPath clip;
    clip.addRect(rect());
    QPainterPath sheet;
    sheet.addRoundedRect(QRectF(m_sheet), m_radius, m_radius);
    painter.setClipPath(clip.subtracted(sheet));
    // The blur (no QGraphicsEffect): rounded rectangles from blur / 2 outside to blur / 2 inside the shadow edge, each a step of
    // alpha; together they give the token alpha inside and fade out to the blur edge
    const qint32 steps = 20;
    const double base = color.alphaF();
    QColor stepColor = color;
    stepColor.setAlphaF(1.0 - qPow(1.0 - base, 1.0 / steps));
    painter.setBrush(stepColor);
    const QRectF shadow = QRectF(m_sheet.translated(0, OffsetY));
    for(qint32 i = 0; i < steps; ++i) {
        const double grow = Blur / 2.0 * (1.0 - 2.0 * i / (steps - 1));
        const QRectF layer = shadow.adjusted(-grow, -grow, grow, grow);
        if(layer.width() <= 0 || layer.height() <= 0) {
            continue;
        }
        const double radius = qMax(0.0, m_radius + grow);
        painter.drawRoundedRect(layer, radius, radius);
    }
}

// ---- WidgetsDrawerResizeHandle ----

WidgetsDrawerResizeHandle::WidgetsDrawerResizeHandle(WidgetsDrawerHost* host)
    : Super(host)
    , m_host(host)
{
    setObjectName(QStringLiteral("DrawerResizeHandle"));
    setAttribute(Qt::WA_StyledBackground);
    setAttribute(Qt::WA_Hover);
    setCursor(Qt::SplitHCursor);
    setProperty("a_hovered", false);
    hide();
}

void WidgetsDrawerResizeHandle::setHovered(bool hovered)
{
    if(property("a_hovered").toBool() != hovered) {
        WidgetWrapper(this).ApplyStyleProperty("a_hovered", hovered);
    }
}

bool WidgetsDrawerResizeHandle::event(QEvent* event)
{
    switch(event->type()) {
    case QEvent::Enter: setHovered(true); break;
    case QEvent::Leave:
        if(!m_dragging) {
            setHovered(false);
        }
        break;
    default: break;
    }
    return Super::event(event);
}

void WidgetsDrawerResizeHandle::mousePressEvent(QMouseEvent* event)
{
    if(event->button() != Qt::LeftButton) {
        Super::mousePressEvent(event);
        return;
    }
    m_dragging = true;
    m_startX = event->globalPos().x();
    m_startWidth = m_host->DrawerWidth();
    setHovered(true);
    event->accept();
}

void WidgetsDrawerResizeHandle::mouseMoveEvent(QMouseEvent* event)
{
    if(!m_dragging) {
        Super::mouseMoveEvent(event);
        return;
    }
    // Live (Cloud useHorizontalResize): the right edge stays, the left edge follows the cursor
    const qint32 width = qBound(WidgetsDrawerHost::MinimumWidth(), m_startWidth + (m_startX - event->globalPos().x()), m_host->MaximumWidth());
    if(WidgetsDrawerHost::Width().Native() != width) {
        WidgetsDrawerHost::Width() = width;
    }
    event->accept();
}

void WidgetsDrawerResizeHandle::mouseReleaseEvent(QMouseEvent* event)
{
    if(!m_dragging || event->button() != Qt::LeftButton) {
        Super::mouseReleaseEvent(event);
        return;
    }
    m_dragging = false;
    WidgetsDrawerHost::SaveWidth(); // stored on release (spec D 3.5)
    m_host->relayout();             // a docked relayout pending in the 16 ms timer: now
    setHovered(rect().contains(event->pos()));
    event->accept();
}

// ---- WidgetsDrawerHost ----

WidgetsDrawerHost::WidgetsDrawerHost()
    : Super(nullptr)
    , m_scrim(new WidgetsDrawerScrim(this))
    , m_shadow(new WidgetsDrawerShadow(this))
    , m_stage(new QWidget(this))
    , m_handle(new WidgetsDrawerResizeHandle(this))
    , m_relayoutTimer(new QTimer(this))
{
    setObjectName(QStringLiteral("DrawerHost"));
    m_stage->setObjectName(QStringLiteral("DrawerStage")); // the open drawers (transparent: the sheet corners show the shadow)
    m_stage->hide();
    // The docked drag: the work area relayouts (cards, GL charts) at most once in 16 ms
    m_relayoutTimer->setSingleShot(true);
    m_relayoutTimer->setInterval(16);
    connect(m_relayoutTimer, &QTimer::timeout, this, [this]{ relayout(); });
    m_sheetRadius = sheetRadius();

    setProperty("a_drawerPinned", Pinned().Native());
    Pinned().OnChanged.Connect(CDL, [this]{
        setProperty("a_drawerPinned", Pinned().Native());
        relayout(); // the mode changes in place: the work area relayouts once, the scrim comes or goes
    }).MakeSafe(m_connections);
    Width().OnChanged.Connect(CDL, [this]{
        if(m_stack.isEmpty()) {
            return;
        }
        if(Pinned().Native()) {
            scheduleRelayout();
        } else {
            relayout();
        }
    }).MakeSafe(m_connections);
    WidgetsThemeManager::GetInstance().OnApplied.Connect(CDL, [this]{
        m_sheetRadius = sheetRadius();
        relayout();
        m_shadow->update();
    }).MakeSafe(m_connections);
}

WidgetsDrawerHost::~WidgetsDrawerHost()
{
    // The window closes: the drawers go home before the work area (and the views with their slots) is deleted
    setOutsideFilter(false);
    setRingCard(nullptr);
    m_moving = true;
    auto stack = m_stack;
    m_stack.clear();
    for(qint32 i = stack.size() - 1; i >= 0; --i) {
        release(stack[i], true);
    }
}

WidgetsDrawerHost* WidgetsDrawerHost::Install(QWidget* content)
{
    Q_ASSERT(content != nullptr && content->parentWidget() != nullptr);
    if(auto* existing = qobject_cast<WidgetsDrawerHost*>(content->parentWidget())) {
        return existing;
    }
    QWidget* parent = content->parentWidget();
    const bool hidden = isExplicitlyHidden(content);
    auto* host = new WidgetsDrawerHost();
    host->setSizePolicy(content->sizePolicy());
    if(!replaceInParent(content, host)) {
        host->setParent(parent);
        host->setGeometry(content->geometry());
    }
    host->m_content = content;
    content->setParent(host);
    content->lower(); // under the scrim, the shadow, the drawers and the handle
    content->setVisible(true);
    host->setVisible(!hidden);
    host->relayout();
    return host;
}

WidgetsDrawerHost* WidgetsDrawerHost::For(const QWidget* widget)
{
    for(const QWidget* current = widget; current != nullptr; current = current->parentWidget()) {
        if(auto* host = qobject_cast<const WidgetsDrawerHost*>(current)) {
            return const_cast<WidgetsDrawerHost*>(host);
        }
        if(current->isWindow()) {
            break; // a dialog of a card does not open its drawers in the window under it
        }
    }
    return nullptr;
}

WidgetsDrawerHost* WidgetsDrawerHost::HostOf(const WidgetsDrawer* drawer)
{
    auto* slot = WidgetsDrawerHomeSlot::Of(drawer);
    return slot != nullptr ? slot->Host() : nullptr;
}

LocalPropertyBool& WidgetsDrawerHost::Pinned()
{
    // Not destroyed: the static destruction order of the application is not known
    static LocalPropertyBool* result = []{
        auto* property = new LocalPropertyBool(QSettings().value(PinnedKey, false).toBool());
        property->OnChanged.Connect(CDL, [property]{
            QSettings().setValue(PinnedKey, property->Native());
        });
        return property;
    }();
    return *result;
}

LocalPropertyInt& WidgetsDrawerHost::Width()
{
    // 0 - not set: the minimum (WidgetsDrawerWidth() is a theme token, not known before the style is applied)
    static LocalPropertyInt* result = new LocalPropertyInt(QSettings().value(WidthKey, 0).toInt());
    return *result;
}

void WidgetsDrawerHost::SaveWidth()
{
    QSettings().setValue(WidthKey, Width().Native());
}

qint32 WidgetsDrawerHost::MinimumWidth()
{
    return WidgetsDrawerWidth();
}

qint32 WidgetsDrawerHost::MaximumWidth() const
{
    const qint32 minimum = MinimumWidth();
    return qMax(minimum, qMin(2 * minimum, width() / 2));
}

qint32 WidgetsDrawerHost::DrawerWidth() const
{
    const qint32 stored = Width().Native();
    return qBound(MinimumWidth(), stored > 0 ? stored : MinimumWidth(), MaximumWidth());
}

bool WidgetsDrawerHost::Open(WidgetsDrawer* drawer, QWidget* owner, const FClosed& onClosed, QWidget* focusBack)
{
    Q_ASSERT(drawer != nullptr && owner != nullptr);
    const qint32 level = Level(drawer);
    if(level >= 0) {
        closeFrom(level + 1, true); // already open here: its nested drawers close
        return true;
    }
    closeFrom(0, true); // one root drawer in the host
    return push(drawer, owner, onClosed, focusBack);
}

bool WidgetsDrawerHost::OpenChild(WidgetsDrawer* parent, WidgetsDrawer* child, const FClosed& onClosed)
{
    Q_ASSERT(parent != nullptr && child != nullptr && parent != child);
    const qint32 level = Level(parent);
    Q_ASSERT(level >= 0);
    if(level < 0) {
        return false;
    }
    if(Level(child) == level + 1) {
        closeFrom(level + 2, true);
        return true;
    }
    closeFrom(level + 1, true);
    auto* slot = WidgetsDrawerHomeSlot::Ensure(child);
    return push(child, slot->Home(), onClosed, nullptr);
}

bool WidgetsDrawerHost::push(WidgetsDrawer* drawer, QWidget* owner, const FClosed& onClosed, QWidget* focusBack)
{
    auto* slot = WidgetsDrawerHomeSlot::Ensure(drawer);
    if(WidgetsDrawerHost* other = slot->Host()) {
        // Open in another window (its card moved there): it moves here, its binding stays open
        Q_ASSERT(other != this);
        other->closeFrom(other->Level(drawer), false);
    }
    Q_ASSERT(slot->IsHome());
    if(!slot->IsHome()) {
        return false;
    }
    Entry entry;
    entry.Drawer = drawer;
    entry.Raw = drawer;
    entry.Owner = owner;
    entry.FocusBack = focusBack;
    entry.OnClosed = onClosed;
    entry.OwnerName = ownerNameOf(owner);
    slot->lend(this);
    // The focus is not moved (Cloud); the window shortcut Esc of the drawer keeps working: the same window
    const bool hidden = isExplicitlyHidden(drawer);
    m_moving = true;
    drawer->setParent(m_stage);
    drawer->setMinimumSize(0, 0);
    drawer->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    drawer->setVisible(!hidden);
    m_moving = false;
    entry.Destroyed = connect(drawer, &QObject::destroyed, this, [this, drawer]{ detachRaw(drawer); });
    owner->installEventFilter(this);
    m_stack.append(entry);
    applyEnabled(m_stack.last());
    relayout();
    return true;
}

void WidgetsDrawerHost::Close(WidgetsDrawer* drawer)
{
    const qint32 level = Level(drawer);
    if(level >= 0) {
        closeFrom(level, true);
    }
}

void WidgetsDrawerHost::CloseAll()
{
    closeFrom(0, true);
}

bool WidgetsDrawerHost::Back()
{
    if(m_stack.size() < 2) {
        return false;
    }
    closeFrom(m_stack.size() - 1, true);
    return true;
}

WidgetsDrawer* WidgetsDrawerHost::Current() const
{
    return m_stack.isEmpty() ? nullptr : m_stack.last().Drawer.data();
}

WidgetsDrawer* WidgetsDrawerHost::Root() const
{
    return m_stack.isEmpty() ? nullptr : m_stack.first().Drawer.data();
}

qint32 WidgetsDrawerHost::Level(const WidgetsDrawer* drawer) const
{
    if(drawer == nullptr) {
        return -1;
    }
    for(qint32 i = 0; i < m_stack.size(); ++i) {
        if(m_stack.at(i).Raw == drawer) {
            return i;
        }
    }
    return -1;
}

QWidget* WidgetsDrawerHost::Owner() const
{
    return m_stack.isEmpty() ? nullptr : m_stack.first().Owner.data();
}

QString WidgetsDrawerHost::Mode() const
{
    return Pinned().Native() ? QStringLiteral("docked") : QStringLiteral("overlay");
}

void WidgetsDrawerHost::closeFrom(qint32 index, bool callbacks)
{
    if(index < 0 || index >= m_stack.size()) {
        return;
    }
    const QVector<Entry> removed = m_stack.mid(index);
    m_stack.resize(index);
    // The focus inside a closing drawer goes back to the gear of the owner (the parent drawer for a nested one)
    QWidget* focus = QApplication::focusWidget();
    bool focusInside = false;
    for(const Entry& entry : removed) {
        if(focus != nullptr && entry.Drawer != nullptr && (entry.Drawer.data() == focus || entry.Drawer->isAncestorOf(focus))) {
            focusInside = true;
        }
    }
    m_moving = true;
    for(qint32 i = removed.size() - 1; i >= 0; --i) {
        Entry entry = removed.at(i);
        release(entry, true);
    }
    m_moving = false;
    relayout();
    if(focusInside) {
        QWidget* target = index > 0 ? static_cast<QWidget*>(m_stack.last().Drawer.data()) : removed.first().FocusBack.data();
        if(target != nullptr && target->isVisible()) {
            target->setFocus(Qt::OtherFocusReason);
        }
    }
    if(callbacks) {
        for(qint32 i = removed.size() - 1; i >= 0; --i) {
            if(removed.at(i).OnClosed != nullptr) {
                removed.at(i).OnClosed();
            }
        }
    }
}

void WidgetsDrawerHost::release(Entry& entry, bool giveBack)
{
    QObject::disconnect(entry.Destroyed);
    if(entry.Owner != nullptr) {
        bool used = false;
        for(const Entry& other : qAsConst(m_stack)) {
            used = used || other.Owner == entry.Owner;
        }
        if(!used) {
            entry.Owner->removeEventFilter(this);
        }
    }
    if(giveBack && entry.Drawer != nullptr) {
        if(auto* slot = WidgetsDrawerHomeSlot::Of(entry.Drawer)) {
            slot->takeBack();
        }
    }
}

void WidgetsDrawerHost::detach(WidgetsDrawer* drawer)
{
    detachRaw(drawer);
}

void WidgetsDrawerHost::detachRaw(WidgetsDrawer* raw)
{
    const qint32 level = Level(raw);
    if(level < 0) {
        return;
    }
    // The drawers over it go home quietly, the drawer itself is being deleted (no callbacks: its view is going away)
    m_moving = true;
    auto stack = m_stack;
    m_stack.resize(level);
    for(qint32 i = stack.size() - 1; i > level; --i) {
        release(stack[i], true);
    }
    release(stack[level], false);
    m_moving = false;
    relayout();
}

void WidgetsDrawerHost::scheduleRelayout()
{
    if(!m_relayoutTimer->isActive()) {
        m_relayoutTimer->start();
    }
}

void WidgetsDrawerHost::relayout()
{
    if(m_moving || m_content == nullptr) {
        return;
    }
    m_relayoutTimer->stop();
    const QRect area = rect();
    // The top shown drawer: a drawer its view hides (WidgetVisibility of the shell, Adopt) stays open without being shown
    qint32 top = -1;
    for(qint32 i = m_stack.size() - 1; i >= 0; --i) {
        if(m_stack.at(i).Drawer != nullptr && !m_stack.at(i).Drawer->isHidden()) {
            top = i;
            break;
        }
    }
    QWidget* owner = Owner();
    const bool shown = top >= 0 && owner != nullptr && owner->isVisible() && owner->window() == window();
    const bool docked = Pinned().Native();
    const qint32 drawerWidth = DrawerWidth();
    QRect sheet;
    if(!shown) {
        m_content->setGeometry(area);
    } else if(docked) {
        // A column at the right edge: the work area is narrower (the dock area relayouts its cards: Fixed shares, Scroll fits)
        m_content->setGeometry(0, 0, qMax(0, area.width() - drawerWidth), area.height());
        sheet = QRect(area.width() - drawerWidth, m_dockedGapTop, drawerWidth, qMax(0, area.height() - m_dockedGapTop - m_gapBottom));
    } else {
        // A sheet over the work area: the work area keeps its geometry
        m_content->setGeometry(area);
        sheet = QRect(area.width() - m_inset - drawerWidth, m_inset, drawerWidth, qMax(0, area.height() - m_inset - m_gapBottom));
    }
    const bool overlay = shown && !docked;
    m_scrim->setGeometry(area);
    m_scrim->setVisible(overlay);
    if(overlay) {
        m_shadow->SetSheet(sheet, m_sheetRadius);
    }
    m_shadow->setVisible(overlay);
    if(shown) {
        m_stage->setGeometry(sheet);
    }
    m_stage->setVisible(shown);
    const QString mode = Mode();
    const qint32 minimum = MinimumWidth();
    const qint32 maximum = MaximumWidth();
    for(qint32 i = 0; i < m_stack.size(); ++i) {
        WidgetsDrawer* drawer = m_stack.at(i).Drawer.data();
        if(drawer == nullptr) {
            continue;
        }
        // A nested drawer lies exactly over its parent (same place, same width)
        drawer->setGeometry(0, 0, sheet.width(), sheet.height());
        drawer->raise();
        drawer->SetHostState(mode, i, m_stack.at(i).OwnerName, minimum, maximum, overlay, i < top);
    }
    m_handle->setGeometry(sheet.x() - WidgetsDrawerResizeHandle::GrabWidth / 2, sheet.y(), WidgetsDrawerResizeHandle::GrabWidth, sheet.height());
    m_handle->setVisible(shown);
    m_scrim->raise();
    m_shadow->raise();
    m_stage->raise();
    m_handle->raise();
    setOutsideFilter(overlay);
    setRingCard(shown ? cardOf(owner) : nullptr);
    updateUiState(shown, sheet);
}

void WidgetsDrawerHost::checkOwners()
{
    m_ownersCheckQueued = false;
    // Cloud closes the drawer on a route change and on fullscreen: here the owner hidden (a tab of the container switched, the
    // card closed, another page / space) or moved to another window
    for(qint32 i = 0; i < m_stack.size(); ++i) {
        QWidget* owner = m_stack.at(i).Owner.data();
        if(owner == nullptr || !owner->isVisible() || owner->window() != window()) {
            closeFrom(i, true);
            return;
        }
    }
}

void WidgetsDrawerHost::applyEnabled(const Entry& entry)
{
    // In the host the drawer does not inherit the enabled state of its view: it follows the owner
    if(entry.Drawer == nullptr || entry.Owner == nullptr) {
        return;
    }
    auto* slot = WidgetsDrawerHomeSlot::Of(entry.Drawer);
    const bool forceDisabled = slot != nullptr && slot->m_forceDisabled;
    const bool enabled = entry.Owner->isEnabled() && !forceDisabled;
    if(entry.Drawer->isEnabled() != enabled || entry.Drawer->testAttribute(Qt::WA_ForceDisabled) == enabled) {
        entry.Drawer->setEnabled(enabled);
    }
}

QWidget* WidgetsDrawerHost::cardOf(QWidget* owner)
{
    for(QWidget* current = owner; current != nullptr; current = current->parentWidget()) {
        if(current->property("a_card").toBool()) {
            return current;
        }
        if(current->isWindow()) {
            break;
        }
    }
    return nullptr;
}

QString WidgetsDrawerHost::ownerNameOf(QWidget* owner)
{
    // The view of the card: the nearest widget of an own (not Qt) class on the way up from the owner. The walk stops at the
    // content of the card window (the child of DockWidget): its scroll area (dockWidgetScrollArea) and viewport and a wrapper
    // above the view (WPSCDynamicToStaticWidgetView) are not the view
    if(owner == nullptr) {
        return QString();
    }
    auto isQtClass = [](const QWidget* widget) {
        const char* name = widget->metaObject()->className();
        return name[0] == 'Q' && name[1] >= 'A' && name[1] <= 'Z';
    };
    auto usableName = [](const QWidget* widget) {
        return !widget->objectName().isEmpty() && !widget->objectName().startsWith(QStringLiteral("qt_"));
    };
    QWidget* named = nullptr;
    for(QWidget* current = owner; current != nullptr && !current->isWindow(); current = current->parentWidget()) {
        if(current->inherits("DockWidget")) {
            break;
        }
        QWidget* parent = current->parentWidget();
        const bool cardContent = parent != nullptr && parent->inherits("DockWidget");
        if(cardContent && current->inherits("QAbstractScrollArea")) {
            break;
        }
        if(!isQtClass(current)) {
            return usableName(current) ? current->objectName() : QString::fromLatin1(current->metaObject()->className());
        }
        if(named == nullptr && usableName(current)) {
            named = current;
        }
        if(cardContent) {
            break;
        }
    }
    if(named == nullptr) {
        named = owner;
    }
    return usableName(named) ? named->objectName() : QString::fromLatin1(named->metaObject()->className());
}

void WidgetsDrawerHost::setRingCard(QWidget* card)
{
    // spec D 3.8: the card of the owner shows the accent ring (WidgetsDirtyFrame keeps dirty over drawer)
    if(m_ringCard.data() == card) {
        return;
    }
    if(m_ringCard != nullptr) {
        m_ringCard->setProperty("a_ring", QStringLiteral("none"));
    }
    m_ringCard = card;
    if(card != nullptr) {
        card->setProperty("a_ring", QStringLiteral("drawer"));
    }
}

void WidgetsDrawerHost::setOutsideFilter(bool on)
{
    if(m_outsideFilter == on) {
        return;
    }
    m_outsideFilter = on;
    if(on) {
        qApp->installEventFilter(this);
    } else {
        qApp->removeEventFilter(this);
    }
}

void WidgetsDrawerHost::updateUiState(bool open, const QRect& sheet)
{
    const QRect content = m_content->geometry();
    const QString state = QStringLiteral("open=%1 mode=%2 width=%3 content=%4,%5,%6,%7")
                              .arg(open ? 1 : 0).arg(Mode()).arg(open ? sheet.width() : 0)
                              .arg(content.x()).arg(content.y()).arg(content.width()).arg(content.height());
    if(state != m_uiState) {
        m_uiState = state;
        setProperty("a_uiState", state);
    }
}

void WidgetsDrawerHost::RegisterExclusive(QWidget* drawer, const std::function<bool ()>& isOpen, const std::function<void ()>& close)
{
    Q_ASSERT(drawer != nullptr && isOpen != nullptr && close != nullptr);
    pruneExclusiveDrawers();
    exclusiveDrawers().append({ drawer, isOpen, close });
}

void WidgetsDrawerHost::CloseOthers(const QWidget* opened)
{
    pruneExclusiveDrawers();
    const auto drawers = exclusiveDrawers(); // a copy: closing may register or destroy drawers
    for(const ExclusiveDrawer& drawer : drawers) {
        if(drawer.Drawer != nullptr && drawer.Drawer.data() != opened && drawer.IsOpen()) {
            drawer.Close();
        }
    }
}

void WidgetsDrawerHost::CloseRegistered(const QWidget* drawer)
{
    pruneExclusiveDrawers();
    const auto drawers = exclusiveDrawers();
    for(const ExclusiveDrawer& registered : drawers) {
        if(registered.Drawer != nullptr && registered.Drawer.data() == drawer && registered.IsOpen()) {
            registered.Close();
        }
    }
}

QSize WidgetsDrawerHost::sizeHint() const
{
    return m_content != nullptr ? m_content->sizeHint() : Super::sizeHint();
}

QSize WidgetsDrawerHost::minimumSizeHint() const
{
    return m_content != nullptr ? m_content->minimumSizeHint() : Super::minimumSizeHint();
}

void WidgetsDrawerHost::setInset(int inset)
{
    if(m_inset != inset) {
        m_inset = inset;
        relayout();
    }
}

void WidgetsDrawerHost::setDockedGapTop(int gap)
{
    if(m_dockedGapTop != gap) {
        m_dockedGapTop = gap;
        relayout();
    }
}

void WidgetsDrawerHost::setGapBottom(int gap)
{
    if(m_gapBottom != gap) {
        m_gapBottom = gap;
        relayout();
    }
}

bool WidgetsDrawerHost::event(QEvent* event)
{
    switch(event->type()) {
    case QEvent::LayoutRequest:
        updateGeometry(); // the hints of the work area (no layout of our own) reach the layout of the parent
        break;
    default: break;
    }
    return Super::event(event);
}

void WidgetsDrawerHost::resizeEvent(QResizeEvent* event)
{
    Super::resizeEvent(event);
    relayout(); // the width is clamped to the new half of the host (the stored width does not change)
}

bool WidgetsDrawerHost::eventFilter(QObject* watched, QEvent* event)
{
    if(event->type() == QEvent::MouseButtonPress && m_outsideFilter && watched->isWidgetType()) {
        // Overlay: a press outside the work area (the tree, the header) closes the drawer and goes on (the scrim takes the
        // presses over the work area). Popups of the drawer (combo lists, menus, calendars) and modal dialogs do not count.
        auto* widget = static_cast<QWidget*>(watched);
        if(QApplication::activePopupWidget() == nullptr && QApplication::activeModalWidget() == nullptr
           && widget->window() == window() && widget != this && !isAncestorOf(widget)) {
            CloseAll();
        }
        return false;
    }
    bool isOwner = false;
    for(const Entry& entry : qAsConst(m_stack)) {
        isOwner = isOwner || entry.Owner.data() == watched;
    }
    if(isOwner) {
        switch(event->type()) {
        case QEvent::Hide:
            if(event->spontaneous()) {
                break; // the window minimized
            }
            Q_FALLTHROUGH();
        case QEvent::ParentChange:
            // Queued: the owner may be hidden for a moment (a relayout of the dock area), and it may be in its destructor
            if(!m_ownersCheckQueued) {
                m_ownersCheckQueued = true;
                QTimer::singleShot(0, this, [this]{ checkOwners(); });
            }
            break;
        case QEvent::Show:
            relayout(); // an owner shown after the drawer was opened (a view opening its drawer before it is shown)
            break;
        case QEvent::EnabledChange:
            for(const Entry& entry : qAsConst(m_stack)) {
                if(entry.Owner.data() == watched) {
                    applyEnabled(entry);
                }
            }
            break;
        default: break;
        }
    }
    return Super::eventFilter(watched, event);
}
