#include "qmlwidget.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFocusEvent>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QShowEvent>
#include <QTimer>
#include <QWindow>
#include <QThread>
#include <QtMath>

#include "qmlengine.h"
#include "qmlproperties.h"

const QString QmlWidget::PropsName = QStringLiteral("props");

QmlWidget::QmlWidget(const QUrl& source, QObject* props, QWidget* parent)
    : Super(QmlEngine::acquire(), parent)
    , m_source(source)
    , m_frameScale(devicePixelRatioF())
{
    THREAD_ASSERT_IS_MAIN();
    Q_ASSERT(!source.isEmpty());

    setResizeMode(QQuickWidget::SizeRootObjectToView);
    // Transparency of a QQuickWidget needs WA_AlwaysStackOnTop: without it the widgets under it are not drawn
    // there (Qt docs, QQuickWidget limitations). Side effect: it is drawn over sibling widgets that overlap it.
    setAttribute(Qt::WA_AlwaysStackOnTop);
    setClearColor(Qt::transparent);

    connect(this, &QQuickWidget::statusChanged, this, [this](QQuickWidget::Status status){
        onStatusChanged(status);
    });

    m_context = new QQmlContext(engine()->rootContext(), this);
    m_context->setContextProperty(PropsName, props);

    auto* qmlProperties = qobject_cast<QmlProperties*>(props);
    if(qmlProperties != nullptr) {
        qmlProperties->OnAboutToBeDestroyed.Connect(CDL, [this]{
            releaseContent();
        }).MakeSafe(m_connections);
        // Setting an existing context property again notifies every binding that reads it: bindings to a key
        // created after loading (props.azm before SetProjection) are evaluated again and see the key
        qmlProperties->OnKeyAdded.Connect(CDL, [this, qmlProperties]{
            if(m_context != nullptr && rootObject() != nullptr) {
                m_context->setContextProperty(PropsName, qmlProperties);
            }
        }).MakeSafe(m_connections);
    }

    m_component = new QQmlComponent(engine(), source, this);
    if(m_component->isLoading()) {
        m_loadingConnection = connect(m_component.data(), &QQmlComponent::statusChanged, this, [this]{
            continueLoading();
        });
    } else {
        continueLoading();
    }
}

QmlWidget::~QmlWidget()
{
    releaseContent();
    delete m_context.data(); // made on the shared engine: gone before the engine may be deleted below
    QmlEngine::release(); // may delete the engine on application exit: the QML of this widget is gone already
}

QSize QmlWidget::sizeHint() const
{
    auto size = implicitSize();
    return size.isEmpty() ? Super::sizeHint() : size;
}

bool QmlWidget::focusNextPrevChild(bool next)
{
    // QQuickWidget sends Tab to the scene, whose focus chain is a loop: the focus would never leave the widget.
    // The scene moves the focus up to the end of its chain, then the window moves it to the next widget.
    auto* end = focusChainEnd(!next); // the last item for Tab, the first one for Backtab
    if(end == nullptr) {
        return focusNextPrevWidget(next);
    }
    auto* current = quickWindow()->activeFocusItem();
    if(current == nullptr || current == quickWindow()->contentItem()) {
        // Nothing is focused in the QML yet: its first item for Tab, the last one for Backtab
        auto* start = focusChainEnd(next);
        Q_ASSERT(start != nullptr); // the chain has an end
        start->forceActiveFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
        return true;
    }
    if(current == end || end->isAncestorOf(current)) {
        return focusNextPrevWidget(next);
    }
    return Super::focusNextPrevChild(next);
}

void QmlWidget::showEvent(QShowEvent* event)
{
    Super::showEvent(event);
    // The top-level window handle exists once the window is shown; it changes when the widget is reparented
    auto* handle = window()->windowHandle();
    if(handle != m_screenWindow) {
        disconnect(m_screenConnection);
        m_screenWindow = handle;
        if(handle != nullptr) {
            m_screenConnection = connect(handle, &QWindow::screenChanged, this, [this]{ refreshScreen(); });
        }
    }
    // Deferred: the window gets its final geometry and scale after the first show
    QTimer::singleShot(0, this, [this]{ refreshScreen(); });
}

void QmlWidget::resizeEvent(QResizeEvent* event)
{
    Super::resizeEvent(event); // creates the frame buffer for the current scale
    m_frameScale = devicePixelRatioF();
}

void QmlWidget::paintEvent(QPaintEvent* event)
{
    Super::paintEvent(event);
    if(!qFuzzyCompare(m_frameScale, devicePixelRatioF())) {
        m_frameScale = devicePixelRatioF(); // one refresh per change of the scale
        QTimer::singleShot(0, this, [this]{ refreshScreen(); });
    }
}

void QmlWidget::refreshScreen()
{
    if(!isVisible() || size().isEmpty()) {
        return;
    }
    // QEvent::ScreenChangeInternal (211): what QQuickWidget::event handles in Qt 5 to move its offscreen window to the
    // current screen and recreate the frame buffer for the current device pixel ratio
    QEvent screenChange(static_cast<QEvent::Type>(211));
    QCoreApplication::sendEvent(this, &screenChange);
    QResizeEvent resizeEvent(size(), size());
    QCoreApplication::sendEvent(this, &resizeEvent);
    update();
}

void QmlWidget::focusInEvent(QFocusEvent* event)
{
    Super::focusInEvent(event); // the scene gives the focus back to the item focused last
    // Coming by Tab (Backtab) from another widget: the first (last) item, as the next widget of a widget window
    const auto reason = event->reason();
    if(reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason) {
        auto* start = focusChainEnd(reason == Qt::TabFocusReason);
        if(start != nullptr) {
            start->forceActiveFocus(reason);
        }
    }
}

QQuickItem* QmlWidget::focusChainEnd(bool first) const
{
    auto* window = quickWindow();
    auto* content = window != nullptr ? window->contentItem() : nullptr;
    if(content == nullptr || rootObject() == nullptr) {
        return nullptr;
    }
    // From the content item forward - the first item, backward - the last one; the content item itself - none
    auto* item = content->nextItemInFocusChain(first);
    return item != content ? item : nullptr;
}

bool QmlWidget::focusNextPrevWidget(bool next)
{
    QWidget::focusNextPrevChild(next); // QWidget: the next widget in the focus chain of the window
    if(hasFocus()) {
        // No other widget takes the focus: round inside the QML
        auto* start = focusChainEnd(next);
        if(start != nullptr) {
            start->forceActiveFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
        }
    }
    return true;
}

void QmlWidget::continueLoading()
{
    if(m_component == nullptr || m_component->isLoading()) {
        return;
    }
    disconnect(m_loadingConnection);

    QObject* root = nullptr;
    if(!m_component->isError()) {
        root = m_component->create(m_context);
    }
    // QQuickWidget::setSource() would create the root in the root context of the engine; setContent() takes our
    // component and root. It reports Error itself if the component has errors or the root is not a QQuickItem
    // (then it deletes the root), and emits statusChanged.
    setContent(m_source, m_component, root);
}

void QmlWidget::onStatusChanged(QQuickWidget::Status status)
{
    switch(status) {
    case QQuickWidget::Ready:
        attachRoot();
        break;
    case QQuickWidget::Error: {
        detachRoot();
        const auto qmlErrors = errors();
        for(const auto& error : qmlErrors) {
            qWarning().noquote() << "QmlWidget:" << m_source.toString() << error.toString();
        }
        Q_ASSERT_X(false, "QmlWidget", "QML loading failed, see the log");
        break;
    }
    default:
        detachRoot();
        break;
    }
}

void QmlWidget::attachRoot()
{
    detachRoot();
    auto* root = rootObject();
    if(root == nullptr) {
        return;
    }
    if(root->objectName().isEmpty() && !objectName().isEmpty()) {
        root->setObjectName(objectName());
    }
    // The implicit size changes after loading too (texts, translations, visibility rules in QML)
    m_rootConnections.append(connect(root, &QQuickItem::implicitWidthChanged, this, [this]{ updateSizeHints(); }));
    m_rootConnections.append(connect(root, &QQuickItem::implicitHeightChanged, this, [this]{ updateSizeHints(); }));
    updateSizeHints();
}

void QmlWidget::detachRoot()
{
    for(const auto& connection : ::make_const(m_rootConnections)) {
        disconnect(connection);
    }
    m_rootConnections.clear();
}

void QmlWidget::updateSizeHints()
{
    setMinimumSize(implicitSize());
    updateGeometry();
}

void QmlWidget::releaseContent()
{
    disconnect(m_loadingConnection);
    detachRoot();
    if(rootObject() != nullptr || source().isValid()) {
        setSource(QUrl()); // deletes the root object and the component given to setContent()
    }
    if(m_component != nullptr) {
        delete m_component.data(); // still loading: was not given to setContent()
    }
    if(m_context != nullptr) {
        m_context->setContextProperty(PropsName, static_cast<QObject*>(nullptr));
    }
}

QSize QmlWidget::implicitSize() const
{
    auto* root = rootObject();
    if(root == nullptr) {
        return QSize(0, 0);
    }
    return QSize(qCeil(root->implicitWidth()), qCeil(root->implicitHeight()));
}
