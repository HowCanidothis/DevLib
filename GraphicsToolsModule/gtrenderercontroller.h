#ifndef GTRENDERERCONTROLLER_H
#define GTRENDERERCONTROLLER_H

#include <SharedModule/internal.hpp>
#include <SharedGuiModule/internal.hpp>
#include <PropertiesModule/internal.hpp>

#include "decl.h"

class GtCameraAnimationEngine
{
    template<class ValueType> friend class GtCameraPointsPathEngineBase;
public:
    GtCameraAnimationEngine(class GtRenderer* renderer, class GtCamera* camera);
    virtual ~GtCameraAnimationEngine() = default;

    void SetRotationCurve(const QEasingCurve& curve) { m_rotationCurve = curve; }
    void SetMovementCurve(const QEasingCurve& curve) { m_movementCurve = curve; }
    void SetRotationDuration(qint32 msecs) { m_rotationDuration = msecs; }
    void SetMovementDuration(qint32 msecs) { m_movementDuration = msecs; }

    void Move(const Point3F& center, const Vector3F& forward, const Vector3F& up, float distance);
    void Move(const Point3F& center, float distance);
    void Move(const Point3F& newEye);
    void MoveDelta(float deltaX, float deltaY, float deltaZ);

    bool IsRunning() const;

private:
    GtCamera* m_camera;
    GtRenderer* m_renderer;
    ScopedPointer<class QParallelAnimationGroup> m_animation;
    DispatcherConnectionsSafe m_connections;
    qint32 m_rotationDuration;
    qint32 m_movementDuration;
    QEasingCurve m_rotationCurve;
    QEasingCurve m_movementCurve;
    mutable QMutex m_mutex;
};

template<class Container>
class GtCameraPointsPathEngineBase
{
public:
    using Extractor = std::function<Point3F (const typename Container::value_type& valueType)>;
    GtCameraPointsPathEngineBase(GtCameraAnimationEngine* animationEngine,  const Extractor& pointExtractor)
        : CurrentIndex(-1)
        , m_animationEngine(animationEngine)
        , m_pointExtractor(pointExtractor)
    {
        CurrentIndex.SetMinMax(-1, -1);
        m_previousIndex.ConnectFrom(CONNECTION_DEBUG_LOCATION, CurrentIndex);
    }
    virtual ~GtCameraPointsPathEngineBase() = default;

    void Clear()
    {
        m_points.clear();
        CurrentIndex.SetMinMax(-1,-1);
    }

    void SetPoints(const Container& points)
    {
        m_points = points;
        CurrentIndex.SetMinMax(points.isEmpty() ? -1 : 0, points.size() - 1);
        CurrentIndex = 0;
    }
    const Container& GetPoints() const { return m_points; }
    Point3F GetCurrentPoint() const { return CurrentIndex == -1 ? Point3F() : extractPoint(CurrentIndex); }
    GtCameraAnimationEngine* GetAnimationEngine() const { return m_animationEngine; }

    LocalPropertyInt CurrentIndex;

protected:
    Point3F extractPoint(qint32 index) const
    {
        const auto& value = m_points.at(index);
        return m_pointExtractor(value);
    }
    GtCamera* getCamera() const { return m_animationEngine->m_camera; }

protected:
    GtCameraAnimationEngine* m_animationEngine;
    Container m_points;
    LocalPropertyInt m_previousIndex;
    Extractor m_pointExtractor;
};

template<class Container>
class GtCameraPointsPathEngine : public GtCameraPointsPathEngineBase<Container>
{
    using Super = GtCameraPointsPathEngineBase<Container>;
public:
    using Extractor = typename Super::Extractor;
    GtCameraPointsPathEngine(GtCameraAnimationEngine* animationEngine,  const Extractor& extractor, float defaultDistance = 100.f)
        : Super(animationEngine, extractor)
        , m_defaultDistance(defaultDistance)
    {
        Super::CurrentIndex.Subscribe([this]{
            if(Super::CurrentIndex != -1) {
                float currentDistance = m_defaultDistance;
                if(Super::m_previousIndex != -1) {
                    currentDistance = extractPoint(Super::m_previousIndex).distanceToPoint(Super::m_animationEngine->m_camera->GetEye());
                }
                Super::m_animationEngine->Move(extractPoint(Super::CurrentIndex), currentDistance);
            }
        });
    }

    void SetPoints(const Container& points)
    {
        float currentDistance = m_defaultDistance;
        if(Super::CurrentIndex != -1) {
            currentDistance = extractPoint(Super::CurrentIndex).distanceToPoint(Super::m_animationEngine->m_camera->GetEye());
        }

        Super::m_points = points;
        Super::CurrentIndex.SetMinMax(points.isEmpty() ? -1 : 0, points.size() - 1);
        Super::CurrentIndex = 0;
        if(Super::CurrentIndex != -1) {
            Super::m_animationEngine->Move(extractPoint(Super::CurrentIndex), currentDistance);
        }
    }

private:
    float m_defaultDistance;
};

template<class Container>
class GtCameraPointsPathFixedDistanceEngine : public GtCameraPointsPathEngineBase<Container>
{
    using Super = GtCameraPointsPathEngineBase<Container>;
public:
    using Extractor = typename Super::Extractor;
    GtCameraPointsPathFixedDistanceEngine(GtCameraAnimationEngine* animationEngine,  const Extractor& extractor)
        : Super(animationEngine, extractor)
    {
        Super::CurrentIndex.Subscribe([this]{
            if(Super::CurrentIndex != -1) {
                Super::m_animationEngine->Move(extractPoint(Super::CurrentIndex) - m_direction);
            }
        });
    }

    void UpdateDirection()
    {
        if(Super::CurrentIndex != -1) {
            m_direction = extractPoint(Super::CurrentIndex) - Super::getCamera()->GetEye();
        }
    }

    void SetPoints(const Container& points, qint32 currentIndex)
    {
        Q_ASSERT(currentIndex != -1 && !points.isEmpty());
        Super::m_points = points;
        m_direction = Super::extractPoint(currentIndex) - Super::getCamera()->GetEye();
        Super::CurrentIndex.SetMinMax(0, points.size() - 1);
        Super::CurrentIndex = currentIndex;
    }

private:
    Vector3F m_direction;
};

class GtRendererController : public QObject
{
    Q_OBJECT
public:
    GtRendererController(GtRenderer* renderer, class ControllersContainer* controllersContainer, struct GtControllersContext* context);
    ~GtRendererController();

    void SetScene(const SP<class GtScene>& scene);

    void UpdateFrame();

    template<class T, typename ...Args>
    T* CreateDrawable(Args... args)
    {
        return CreateDrawableQueued<T, Args...>(0, args...);
    }

    template<class T, typename ...Args>
    T* CreateDrawableQueued(qint32 queueNumber, Args... args)
    {
        auto result = new T(GtViewContext(m_renderer, m_controllerScene), args...);
        result->m_rendererDrawable = true;
        m_renderer->Asynch([this, result, queueNumber]{
            result->initialize(m_renderer);
            m_controllerScene->AddDrawable(result, queueNumber);
        });        
        return result;
    }

    float GetScaleFactor() const { return m_scaleFactor; }
    void SetScaleFactor(float scaleFactor);
    void RemoveDrawable(qint32 queueNumber, GtDrawableBase* drawable);
    void ClearQueue(qint32 queueNumber);

    void SetVisibilityMask(qint32 mask);
    // Show flags of this view (WPS: WPSVisualizationShowFlag); a drawable tests its flag with isShown. Default: all.
    void SetShowFlags(qint32 flags);
    qint32 GetShowFlags() const { return m_showFlags; } // render thread
    // Identity of this view (not a bit, no limit): drawables with an owner view are drawn only in it (SetOwnerView).
    void SetViewId(qint64 viewId);
    qint64 GetViewId() const { return m_viewId; } // render thread
    // Visibility keys hidden in this view (GtDrawableBase::SetVisibilityKey). Default: none.
    void SetHiddenKeys(const QSet<Name>& keys);
    // Show flags, owner view and visibility key of the drawable against this view. Render thread.
    bool IsShown(const GtDrawableBase* drawable) const;
    // Visibility keys whose projections (WPS: trajectory projections on the cube walls) this view does not draw; the drawable
    // itself is drawn. Default: none.
    void SetProjectionHiddenKeys(const QSet<Name>& keys);
    // The projection of the drawable is drawn in this view (its visibility key is not in SetProjectionHiddenKeys). Render thread.
    bool IsProjectionShown(const GtDrawableBase* drawable) const;
    void SetRenderPath(const GtRenderPathPtr& renderPath);
    void SetRenderProperties(const GtRenderProperties& renderProperties);
    void SetRenderProperty(const Name& name, const QVariant& value);
    void SetProjectionProperties(float angle, float nearValue, float farValue);

    void Resize(qint32 w, qint32 h);
    void MouseMoveEvent(class QMouseEvent* event);
    void MouseClickedEvent(QMouseEvent* event);
    void MousePressEvent(QMouseEvent* event);
    void MouseReleaseEvent(QMouseEvent* event);
    void MouseDoubleClickEvent(QMouseEvent* event);
    void WheelEvent(class QWheelEvent* event);
    void KeyPressEvent(class QKeyEvent* event);
    void KeyReleaseEvent(QKeyEvent* event);
    void LeaveEvent(QEvent* event);

    LocalPropertyColor SpaceColor;
    LocalPropertyBool Enabled;

    const GtRenderPathPtr& GetRenderPath() const { return m_renderPath; }
    AsyncResult MapToScreen(const Point3F& point, Point2I& result) const;
    const ControllersContainer* GetContainer() const { return m_controllers.get(); }
    GtRenderer* GetRenderer() const { return m_renderer; }
    GtCameraAnimationEngine& GetCameraAnimationEngine() { return m_cameraAnimationEngine; }
    GtCamera* GetCamera() { return m_camera.get(); }
    const SP<GtScene>& GetScene() const { return m_scene; }
    QImage GetCurrentImage() const;
    double GetRenderTime() const { return m_renderTime; }
    const SizeF& GetVisibleSize() const { return m_visibleSize; }

    Dispatcher OnAboutToBeDestroyed;

signals:
    void imageUpdated();

private:
    bool isDirtyReset();
    void destroyDrawable(GtDrawableBase* drawable);
    void calculateVisibleSize();
    void drawSpace(OpenGLFunctions* f);
    void draw(OpenGLFunctions* f);
    void drawDepth(OpenGLFunctions* f);
    void setCurrentImage(QImage* image, double renderTime);
    void onInitialize();
    void onDestroy();
    const GtRenderProperties& getRenderProperties() const { return m_renderProperties; }

private:
    friend class GtRenderer;
    mutable QMutex m_outputImageMutex;
    GtRenderer* m_renderer;
    ScopedPointer<QImage> m_outputImage;
    ScopedPointer<GtCamera> m_camera;
    SP<GtScene> m_controllerScene;
    SP<GtScene> m_scene;
    ScopedPointer<GtControllersContext> m_controllersContext;
    ScopedPointer<ControllersContainer> m_controllers;

    ScopedPointer<class GtFramebufferObjectBase> m_depthFbo;
    ScopedPointer<class QOpenGLFramebufferObject> m_fbo;
    ScopedPointer<class QOpenGLFramebufferObject> m_nonTransparent;
    ScopedPointer<class QOpenGLFramebufferObject> m_transparent;
    ScopedPointer<class QOpenGLFramebufferObject> m_transparentAlpha;
    double m_renderTime;
    GtCameraAnimationEngine m_cameraAnimationEngine;
    GtRenderProperties m_renderProperties;
    qint32 m_showFlags = -1; // SetShowFlags; render thread
    qint64 m_viewId = 0; // SetViewId; render thread
    QSet<qint64> m_hiddenKeys; // SetHiddenKeys (Name values); render thread
    QSet<qint64> m_projectionHiddenKeys; // SetProjectionHiddenKeys (Name values); render thread
    DispatcherConnectionsSafe m_connections;
    SizeF m_visibleSize;
    DelayedCallObject m_resize;
    bool m_dirty;
    GtRenderPathPtr m_renderPath;
    bool m_initialized = false; // onInitialize done; render thread
    std::optional<std::pair<qint32, qint32>> m_renderPathSize; // the last Resize; render thread
    float m_scaleFactor;
    Interruptor m_onDeleted;
};

#endif // GTRENDERERCONTROLLER_H
