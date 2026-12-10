#include "gtrenderercontroller.h"

#include <QWheelEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QOpenGLFramebufferObject>
#include <QParallelAnimationGroup>
#include <QVariantAnimation>

#include <ControllersModule/internal.hpp>

#include "gtframebufferobject.h"
#include "Objects/gtobjectbase.h"
#include "gtdepthbuffer.h"
#include "gtcamera.h"
#include "decl.h"
#include "gtrenderer.h"
#include "gtrenderpath.h"
#include "gtscene.h"

GtCameraAnimationEngine::GtCameraAnimationEngine(GtRenderer* renderer, GtCamera* camera)
    : m_camera(camera)
    , m_renderer(renderer)
    , m_rotationDuration(1000)
    , m_movementDuration(1000)
    , m_rotationCurve(QEasingCurve::InOutCubic)
    , m_movementCurve(QEasingCurve::OutCubic)
{
    m_renderer->OnAboutToBeDestroyed.Connect(CONNECTION_DEBUG_LOCATION,[this]{
        m_animation = nullptr;
        m_renderer = nullptr;
    }).MakeSafe(m_connections);
}

void GtCameraAnimationEngine::MoveDelta(float deltaX, float deltaY, float deltaZ)
{
    {
        QMutexLocker locker(&m_mutex);
        m_animation = new QParallelAnimationGroup();
    }
    Point3F newEye = m_camera->GetEye() + Vector3F(deltaX, deltaY, deltaZ);
    auto eyeAnimation = new QVariantAnimation(m_animation.get());
    eyeAnimation->setStartValue(m_camera->GetEye());
    eyeAnimation->setEasingCurve(m_movementCurve);
    eyeAnimation->setDuration(m_movementDuration);
    eyeAnimation->setEndValue(newEye);

    QObject::connect(eyeAnimation, &QVariantAnimation::valueChanged, [this](const QVariant& value){
        m_renderer->Asynch([this, value]{
            m_camera->SetEye(value.value<QVector3D>());
        });
    });

    m_animation->addAnimation(eyeAnimation);

    m_animation->start();
}

void GtCameraAnimationEngine::Move(const Point3F& center, const Vector3F& forward, const Vector3F& up, float distance){
    if(m_renderer == nullptr) {
        return;
    }
    auto normalizedUp = up.normalized();
    auto normalizedForward = forward.normalized();
    {
        QMutexLocker locker(&m_mutex);
        m_animation = new QParallelAnimationGroup();
    }
    auto eyeAnimation = new QVariantAnimation(m_animation.get());
    auto forwardAnimation = new QVariantAnimation(m_animation.get());
    auto upAnimation = new QVariantAnimation(m_animation.get());
    eyeAnimation->setStartValue(m_camera->GetEye());
    eyeAnimation->setEasingCurve(m_movementCurve);
    eyeAnimation->setDuration(m_movementDuration);
    eyeAnimation->setEndValue(center - normalizedForward * distance);

    QObject::connect(eyeAnimation, &QVariantAnimation::valueChanged, [this](const QVariant& value){
        m_renderer->Asynch([this, value]{
            m_camera->SetEye(value.value<QVector3D>());
        });
    });

    forwardAnimation->setStartValue(m_camera->GetForward());
    forwardAnimation->setEasingCurve(m_rotationCurve);
    forwardAnimation->setDuration(m_rotationDuration);
    forwardAnimation->setEndValue(normalizedForward);

    QObject::connect(forwardAnimation, &QVariantAnimation::valueChanged, [this](const QVariant& value){
        m_renderer->Asynch([this, value]{
            m_camera->SetForward(value.value<QVector3D>());
        });
    });

    upAnimation->setStartValue(m_camera->GetUp());
    upAnimation->setEasingCurve(m_rotationCurve);
    upAnimation->setDuration(m_rotationDuration);
    upAnimation->setEndValue(normalizedUp);

    QObject::connect(upAnimation, &QVariantAnimation::valueChanged, [this](const QVariant& value){
        m_renderer->Asynch([this, value]{
            m_camera->SetUp(value.value<QVector3D>());
        });
    });

    m_animation->addAnimation(eyeAnimation);
    m_animation->addAnimation(forwardAnimation);
    m_animation->addAnimation(upAnimation);

    m_animation->start();
}

void GtCameraAnimationEngine::Move(const Point3F& center, float distance)
{
    Move(center, m_camera->GetForward(), m_camera->GetUp(), distance);
}

void GtCameraAnimationEngine::Move(const Point3F& newEye)
{
    {
        QMutexLocker locker(&m_mutex);
        m_animation = new QParallelAnimationGroup();
    }
    auto eyeAnimation = new QVariantAnimation(m_animation.get());
    eyeAnimation->setStartValue(m_camera->GetEye());
    eyeAnimation->setEasingCurve(m_movementCurve);
    eyeAnimation->setDuration(m_movementDuration);
    eyeAnimation->setEndValue(newEye);

    QObject::connect(eyeAnimation, &QVariantAnimation::valueChanged, [this](const QVariant& value){
        m_renderer->Asynch([this, value]{
            m_camera->SetEye(value.value<QVector3D>());
        });
    });

    m_animation->addAnimation(eyeAnimation);

    m_animation->start();
}

bool GtCameraAnimationEngine::IsRunning() const
{
    QMutexLocker locker(&m_mutex);
    if(m_animation == nullptr) {
        return false;
    }
    return m_animation->state() == QAbstractAnimation::Running;
}

GtRendererController::GtRendererController(GtRenderer* renderer, ControllersContainer* controllersContainer, GtControllersContext* context)
    : SpaceColor("1e1e1e")
    , Enabled(true)
    , m_renderer(renderer)
    , m_camera(new GtCamera())
    , m_controllerScene(new GtScene())
    , m_controllersContext(context)
    , m_controllers(controllersContainer)
    , m_renderTime(0)    
    , m_cameraAnimationEngine(renderer, m_camera.get())
    , m_resize(DelayedCallObjectParams(100, renderer->GetThreadHandlerNoCheck()))
    , m_dirty(true)
    , m_renderPath(::make_shared<GtDefaultRenderPath>(renderer))
    , m_scaleFactor(1.f)
{
    m_controllersContext->Camera = m_camera.get();
    m_controllersContext->Renderer = renderer;
    m_controllers->SetContext(m_controllersContext.get());

    m_camera->SetProjectionProperties(45.f, 1.0f, 100000.f);
    m_camera->SetPosition({0.f,0.f,1000.f}, { 0.f, 0.f, -1.f }, { 0.f, 1.f, 0.f });

    m_renderer->MoveToThread(SpaceColor);
}

void GtRendererController::SetScaleFactor(float scaleFactor)
{
    m_scaleFactor = scaleFactor;
}

bool GtRendererController::isDirtyReset()
{
    auto result = m_dirty | GetCamera()->IsFrameChangedReset();
    m_dirty = false;
    return result;
}

void GtRendererController::drawSpace(OpenGLFunctions* f)
{
    const auto& color = SpaceColor.Native();
    f->glClearColor(color.redF(), color.greenF(), color.blueF(), 1.f);
    calculateVisibleSize();
}

void GtRendererController::UpdateFrame()
{
    m_dirty = true;
}

GtRendererController::~GtRendererController()
{
    OnAboutToBeDestroyed();
    m_onDeleted.Interrupt();
}

void GtRendererController::RemoveDrawable(qint32 queueNumber, GtDrawableBase* drawable)
{
    m_renderer->Asynch([this, queueNumber, drawable]{
        m_controllerScene->RemoveDrawable(queueNumber, drawable);
    });
}

void GtRendererController::ClearQueue(qint32 queueNumber)
{
    m_renderer->Asynch([this, queueNumber]{
        m_controllerScene->Clear(queueNumber);
    });
}

#include <private/qhighdpiscaling_p.h>

AsyncResult GtRendererController::MapToScreen(const Point3F& point, Point2I& pointResult) const
{
    auto* c = const_cast<GtRendererController*>(this);
    auto onDeleted = m_onDeleted;
    auto result = m_renderer->Asynch([this, c, point, &pointResult, onDeleted]{
        if(onDeleted.IsInterrupted()) {
            return;
        }
        auto projected = c->GetCamera()->Project(point);
        pointResult = Point2I(projected.x(), projected.y());
        pointResult /= m_scaleFactor;
    });
    return result;
}

void GtRendererController::SetVisibilityMask(qint32 mask)
{
    m_controllers->SetVisibilityMask(mask);
}

void GtRendererController::SetShowFlags(qint32 flags)
{
    m_renderer->Asynch([this, flags]{
        m_showFlags = flags;
        m_dirty = true;
    });
}

void GtRendererController::SetViewId(qint64 viewId)
{
    m_renderer->Asynch([this, viewId]{
        m_viewId = viewId;
        m_dirty = true;
    });
}

void GtRendererController::SetHiddenKeys(const QSet<Name>& keys)
{
    QSet<qint64> values;
    for(const Name& key : keys) {
        values.insert(qint64(key));
    }
    m_renderer->Asynch([this, values]{
        m_hiddenKeys = values;
        m_dirty = true;
    });
}

void GtRendererController::SetProjectionHiddenKeys(const QSet<Name>& keys)
{
    QSet<qint64> values;
    for(const Name& key : keys) {
        values.insert(qint64(key));
    }
    m_renderer->Asynch([this, values]{
        m_projectionHiddenKeys = values;
        m_dirty = true;
    });
}

bool GtRendererController::IsProjectionShown(const GtDrawableBase* drawable) const
{
    const qint64 key = drawable->m_visibilityKey;
    return key == 0 || !m_projectionHiddenKeys.contains(key);
}

bool GtRendererController::IsShown(const GtDrawableBase* drawable) const
{
    const qint32 flags = drawable->m_showFlag;
    if((m_showFlags & flags) != flags) {
        return false;
    }
    const qint64 owner = drawable->m_ownerView;
    if(owner != 0 && owner != m_viewId) {
        return false;
    }
    const qint64 key = drawable->m_visibilityKey;
    return key == 0 || !m_hiddenKeys.contains(key);
}

void GtRendererController::calculateVisibleSize()
{
    m_visibleSize = m_camera->CalculateVisibleSize();
}

void GtRendererController::SetRenderProperties(const GtRenderProperties& renderProperties)
{
    m_renderer->Asynch([this, renderProperties]{
        m_renderProperties = renderProperties;
    });
}

void GtRendererController::SetRenderProperty(const Name& name, const QVariant& value)
{
    m_renderer->Asynch([this, name, value]{
        m_renderProperties.insert(name, value);
    });
}

void GtRendererController::SetProjectionProperties(float angle, float nearValue, float farValue)
{
    m_renderer->Asynch([this, angle, nearValue, farValue]{
        m_camera->SetProjectionProperties(angle,nearValue,farValue);
    });
}

void GtRendererController::MouseMoveEvent(QMouseEvent* event)
{
    auto cevent = new QMouseEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_dirty = true;
        m_controllers->MouseMoveEvent(cevent);
        delete cevent;
    });
}

void GtRendererController::MouseClickedEvent(QMouseEvent* event)
{
    auto cevent = new QMouseEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_dirty = true;
        m_controllers->OnClicked(cevent);
        delete cevent;
    });
}

void GtRendererController::MousePressEvent(QMouseEvent* event)
{
    auto cevent = new QMouseEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_controllers->MousePressEvent(cevent);
        delete cevent;
    });
}

void GtRendererController::MouseReleaseEvent(QMouseEvent* event)
{
    auto cevent = new QMouseEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_controllers->MouseReleaseEvent(cevent);
        delete cevent;
    });
}

void GtRendererController::MouseDoubleClickEvent(QMouseEvent *event)
{
    auto cevent = new QMouseEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_controllers->MouseDoubleClickEvent(cevent);
        delete cevent;
    });
}

void GtRendererController::WheelEvent(QWheelEvent* event)
{
    auto cevent = new QWheelEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_controllers->WheelEvent(cevent);
        delete cevent;
    });
}

void GtRendererController::KeyPressEvent(QKeyEvent* event)
{
    auto cevent = new QKeyEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_controllers->KeyPressEvent(cevent);
        delete cevent;
    });
}

void GtRendererController::LeaveEvent(QEvent* event)
{
    m_renderer->Asynch([this]{
        m_controllers->LeaveEvent();
    });
}

void GtRendererController::KeyReleaseEvent(QKeyEvent* event)
{
    auto cevent = new QKeyEvent(*event);
    m_renderer->Asynch([this, cevent]{
        m_controllers->KeyReleaseEvent(cevent);
        delete cevent;
    });
}

QImage GtRendererController::GetCurrentImage() const
{
    QMutexLocker locker(&m_outputImageMutex);
    if(m_outputImage != nullptr) {
        return *m_outputImage;
    }
    return QImage();
}

void GtRendererController::SetScene(const SP<GtScene>& scene)
{
    m_scene = scene;
}

void GtRendererController::setCurrentImage(QImage* image, double renderTime)
{
    QMutexLocker locker(&m_outputImageMutex);
    m_outputImage = image;
    m_renderTime = renderTime;
    imageUpdated();
}

void GtRendererController::draw(OpenGLFunctions* f)
{
    // Controller drawables go through the render path (as before 01.10.2026): a custom path draws queues its own way
    // (VisualizationSeriesPolarView clips queue -1 by the cylinder radius). GtDefaultRenderPath::Render(map) draws all queues.
    auto* renderPath = dynamic_cast<GtDefaultRenderPath*>(m_renderPath.get());
    if(renderPath != nullptr) {
        renderPath->Render(m_controllerScene->GetQueues());
    } else {
        m_controllerScene->DrawAll(f);
    }
}

void GtRendererController::drawDepth(OpenGLFunctions* f)
{
    m_controllerScene->DrawDepth(f);
}

void GtRendererController::SetRenderPath(const GtRenderPathPtr& renderPath)
{
    if(!m_renderer->IsRunning()) {
        m_renderPath = renderPath; // onInitialize initializes it when the renderer starts
        return;
    }
    // The render thread reads m_renderPath, and onInitialize may be done or queued there (AddController): swap the path
    // in the render thread after it, initialized and sized as the current one. A path swapped un-initialized crashed in Render.
    m_renderer->Asynch([this, renderPath]{
        if(m_renderer == nullptr) {
            return;
        }
        if(m_initialized) {
            renderPath->Initialize();
            if(m_renderPathSize.has_value()) {
                renderPath->Resize(m_renderPathSize->first, m_renderPathSize->second, m_renderer->m_surfaceFormat.samples());
            }
        }
        m_renderPath = renderPath;
    });
}

void GtRendererController::onInitialize()
{
    m_controllersContext->DepthBuffer = new GtDepthBuffer(m_renderer);
    m_renderPath->Initialize();
    m_initialized = true;
}

void GtRendererController::onDestroy()
{
    if(m_scene != nullptr) {
        m_scene->Clear();
    }
    m_controllerScene->Clear();
    m_connections.clear();
    m_renderPath = nullptr;
    m_depthFbo = nullptr;
    m_fbo = nullptr;
    m_renderer = nullptr;
}

void GtRendererController::Resize(qint32 w, qint32 h)
{
    m_resize.Call(CONNECTION_DEBUG_LOCATION, [this, w, h]{
        if(m_renderer == nullptr) {
            return;
        }
        m_renderPath->Resize(w, h, m_renderer->m_surfaceFormat.samples());
        m_renderPathSize = std::make_pair(w, h);
        GtFramebufferFormat depthFboFormat;
        depthFboFormat.SetDepthAttachment(GtFramebufferFormat::Texture);

        auto depthFbo = new GtFramebufferObject(m_renderer, {w,h});
        depthFbo->Create(depthFboFormat);
        m_depthFbo = depthFbo;

        QOpenGLFramebufferObjectFormat format;
        format.setSamples(m_renderer->m_surfaceFormat.samples());
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        m_fbo = new QOpenGLFramebufferObject(w, h, format);

        m_controllersContext->DepthBuffer->SetFrameBuffer(depthFbo, m_renderer->getContext());
        m_controllersContext->FrameBuffer = m_fbo.get();

        m_camera->Resize(w,h);
    });
}
