#include "gtrenderer.h"

#include <QOpenGLFramebufferObject>
#include <QDirIterator>

#include "GraphicsToolsModule/internal.hpp"
#include "GraphicsToolsModule/gtdepthbuffer.h"
#include "GraphicsToolsModule/gtplayercontrollercamera.h"

#include "GraphicsToolsModule/Objects/gtshaderprogram.h"
#include "gtrenderercontroller.h"
#include "gtrenderpath.h"

GtRendererSharedData::GtRendererSharedData(GtRenderer* base)
    : BaseRenderer(base)
{
}

GtRenderer::GtRenderer(GtRenderer* baseRenderer)
    : Super(baseRenderer)
    , m_sharedData(baseRenderer->m_sharedData)
    , m_updateRequested(true)
{
    construct();
}

void GtRenderer::UpdateFrame()
{
    m_updateRequested = true;
}

void GtRenderer::CreateShaderProgramAlias(const Name& aliasName, const Name& sourceName)
{
    Q_ASSERT(m_sharedData->ShaderPrograms.contains(sourceName) && !m_sharedData->ShaderPrograms.contains(aliasName));
    m_sharedData->ShaderPrograms[aliasName] = m_sharedData->ShaderPrograms[sourceName];
}

void GtRenderer::construct()
{
    m_scene = new GtScene();
    m_queueNumber = 0;
    m_resourceSystem = ::make_shared<ResourcesSystem>();
    m_standardMeshs = new GtStandardMeshs();

    m_threadHandler = ([this](const FAction& action) -> AsyncResult {
        if(QThread::currentThread() == this) {
            action();
            return AsyncSuccess();
        } else {
            return Asynch([action]{
                action();
            });
        }
    });

    m_threadHandlerNoCheck = [this](const FAction& action) -> AsyncResult {
        return Asynch([action]{
            action();
        });
    };

    OnAboutToBeDestroyed.SetAutoThreadSafe();

    m_mvp = m_resourceSystem->RegisterResourceAndGet<Matrix4>(GtNames::mvp);
    m_screenSize = m_resourceSystem->RegisterResourceAndGet<Vector2F>(GtNames::screenSize);
    m_invertedMv = m_resourceSystem->RegisterResourceAndGet<Matrix4>(GtNames::invertedMVP);
    m_eye = m_resourceSystem->RegisterResourceAndGet<Vector3F>(GtNames::eye);
    m_side = m_resourceSystem->RegisterResourceAndGet<Vector3F>(GtNames::side);
    m_up = m_resourceSystem->RegisterResourceAndGet<Vector3F>(GtNames::up);
    m_forward = m_resourceSystem->RegisterResourceAndGet<Vector3F>(GtNames::forward);
    m_view = m_resourceSystem->RegisterResourceAndGet<Matrix4>(GtNames::view);
    m_projection = m_resourceSystem->RegisterResourceAndGet<Matrix4>(GtNames::projection);
    m_rotation = m_resourceSystem->RegisterResourceAndGet<Matrix4>(GtNames::rotation);
    m_viewport = m_resourceSystem->RegisterResourceAndGet<Matrix4>(GtNames::viewportProjection);
    m_camera = m_resourceSystem->RegisterResourceAndGet<GtCamera*>(GtNames::camera);
    m_normalMatrix = m_resourceSystem->RegisterResourceAndGet<Matrix3>(GtNames::normalMatrix);
}

void GtRenderer::setUpCamera(const GtCamera* ccamera)
{
    auto* camera = const_cast<GtCamera*>(ccamera);
    m_viewport = camera->GetViewportProjection();
    m_rotation = camera->GetRotation();
    m_projection = camera->GetProjection();
    m_view = camera->GetView();
    m_mvp = camera->GetWorld();
    m_eye = camera->GetEye();
    m_up = camera->GetUp();
    m_forward = camera->GetForward();
    m_invertedMv = camera->GetView().inverted().transposed();
    m_side = camera->GetSideCalculated();
    auto camSize = camera->GetViewport();
    m_screenSize = Point2F(camSize.width(), camSize.height());
    m_camera = camera;
}

void GtRenderer::enableDepthTest()
{
    if(!m_renderProperties[RENDER_PROPERTY_FORCE_DISABLE_DEPTH_TEST].toBool() || m_renderProperties[RENDER_PROPERTY_DRAWING_DEPTH_STAGE].toBool()) {
        glEnable(GL_DEPTH_TEST);
    }
}

void GtRenderer::disableDepthTest()
{
    glDisable(GL_DEPTH_TEST);
}

void GtRenderer::addDelayedDraw(const FAction& drawAction)
{
    m_delayedDraws.append(drawAction);
}

GtRenderer::GtRenderer(const QString& defaultShadersPath)
    : Super(nullptr)
    , m_sharedData(new GtRendererSharedData(this))
{   
    construct();
    CreateShaderProgram("DefaultTextShaderProgram")->SetShaders(defaultShadersPath + "sdf/", "sdftext.vert", "sdftext.geom", "sdftext.frag");
    CreateShaderProgram("DefaultText3DShaderProgram")->SetShaders(defaultShadersPath + "sdf/", "sdftext.vert", "sdftext3d.geom", "sdftext.frag");
    CreateShaderProgram("DefaultScreenTextShaderProgram")->SetShaders(defaultShadersPath + "sdf/", "sdfscreentext.vert", "sdfscreentext.geom", "sdfscreentext.frag");
}

GtRenderer::~GtRenderer()
{
    OnAboutToBeDestroyed();
    Quit();
}

GtRendererControllerPtr GtRenderer::CreateDefaultController()
{
    auto* container = new ControllersContainer();
    new GtPlayerControllerCamera(Name("GtPlayerControllerCamera"), container);
    auto controller = ::make_shared<GtRendererController>(this, container, new GtControllersContext());
    AddController(controller);
    return controller;
}

void GtRenderer::LoadFont(const Name& fontName, const QString& fntFilePath, const QString& texturePath)
{
    Q_ASSERT(!m_sharedData->Fonts.contains(fontName));
    GtFontPtr font(new GtFont(fontName, fntFilePath));
    m_sharedData->Fonts.insert(fontName, font);
    CreateTexture(fontName, texturePath);
}

void GtRenderer::CreateFrameBuffer(const Name& frameBufferId, const std::function<GtFramebufferObject* (OpenGLFunctions*f)>& frameBufferBinder)
{
    m_resourceSystem->RegisterResource<GtFramebufferObject>(frameBufferId, [this, frameBufferBinder]{
        return frameBufferBinder(this);
    });
}

void GtRenderer::CreateTexture(const Name& textureName, const std::function<GtTexture* (OpenGLFunctions*)>& textureLoader)
{
    m_sharedData->SharedResourcesSystem.RegisterResource<GtTexture>(textureName, [this, textureLoader]{
        return textureLoader(this);
    });
}

void GtRenderer::CreateTexture(const Name& textureName, const QString& fileName, const GtTextureFormat& format)
{
    CreateTexture(textureName, [fileName, format](OpenGLFunctions* f) {
        auto* result = new GtTexture2D(f);
        result->SetFormat(format);
        result->LoadImg(fileName);
        return result;
    });
}

void GtRenderer::CreateTexture3D(const Name& textureName, const GtTextureFormat& format, const QString& path)
{
    CreateTexture(textureName, [path, format](OpenGLFunctions* f) {
        auto* result = new GtTexture3D(f, GL_TEXTURE_2D_ARRAY);

        result->SetFormat(format);
        result->SetInternalFormat(GL_RGBA8);

        result->LoadImages(path);
        return result;
    });
}

void GtRenderer::CreateTexture(const Name& textureName, const QString& fileName)
{
    GtTextureFormat format;
    format.MagFilter = GL_LINEAR;
    format.MinFilter = GL_LINEAR;
    format.WrapS = GL_CLAMP_TO_EDGE;
    format.WrapT = GL_CLAMP_TO_EDGE;
    format.MipMapLevels = 0;

    CreateTexture(textureName, fileName, format);
}

GtRenderer*& GtRenderer::currentRenderer()
{
    static thread_local GtRenderer* renderer = nullptr;
    return renderer;
}

void GtRenderer::CreateFontAlias(const Name& aliasName, const Name& sourceName)
{
    Q_ASSERT(m_sharedData->Fonts.contains(sourceName) && !m_sharedData->Fonts.contains(aliasName));
    m_sharedData->Fonts[aliasName] = m_sharedData->Fonts[sourceName];
}

const GtFontPtr& GtRenderer::GetFont(const Name& fontName) const
{
    Q_ASSERT(m_sharedData->Fonts.contains(fontName));
    return m_sharedData->Fonts[fontName];
}

namespace {
// Controller reference inside a render thread task: every copy gives it back to the main thread in its destructor.
// The controllers container deletes QObjects of the main thread, so the last reference must not go in the render thread:
// neither after the task ran nor when the task is dropped un-run (Quit clears the queue in the render thread).
struct MainThreadControllerRef
{
    GtRendererControllerPtr Controller;

    MainThreadControllerRef(const GtRendererControllerPtr& controller)
        : Controller(controller)
    {}
    MainThreadControllerRef(const MainThreadControllerRef& another)
        : Controller(another.Controller)
    {}
    ~MainThreadControllerRef()
    {
        if(Controller != nullptr) {
            ThreadsBase::FreeAtMainThread(Controller);
        }
    }
};
} // namespace

void GtRenderer::AddController(const GtRendererControllerPtr& controller)
{
    if(IsRunning()) {
        Asynch([this, ref = MainThreadControllerRef(controller)]{
            ref.Controller->onInitialize();
            m_controllers.insert(ref.Controller.get(), ref.Controller);
        });
    } else {
        m_controllers.insert(controller.get(), controller);
    }

    OnAboutToBeDestroyed.Connect(CONNECTION_DEBUG_LOCATION, [this, controller]{
        RemoveController(controller);
    }).MakeSafe(controller->m_connections);
}

void GtRenderer::RemoveController(const GtRendererControllerPtr& controller)
{
    if(IsRunning()) {
        Asynch([this, ref = MainThreadControllerRef(controller)]{
            ref.Controller->onDestroy();
            m_controllers.remove(ref.Controller.get());
        });
    } else {
        m_controllers.remove(controller.get());
    }
}

void GtRenderer::AddDrawable(GtDrawableBase* drawable, qint32 queueNumber)
{
    Q_ASSERT(drawable->m_renderer == this);

    Asynch([this, drawable, queueNumber]{
        drawable->initialize(this);
        m_scene->AddDrawable(drawable, queueNumber);
    });
}

void GtRenderer::RemoveDrawable(GtDrawableBase* drawable)
{
    Asynch([this, drawable]{
        m_scene->RemoveDrawable(drawable);
    });
}

void GtRenderer::Update(const std::function<void (OpenGLFunctions*)>& handler)
{
    Asynch([this, handler]{
        handler(this);
    });
}

GtShaderProgramPtr GtRenderer::CreateShaderProgram(const Name& name)
{
    Q_ASSERT(m_sharedData->BaseRenderer == this);
    auto result = GtShaderProgramPtr(new GtShaderProgram(this));
    m_sharedData->ShaderPrograms.insert(name, result);
    return result;
}

GtFramebufferObjectResource GtRenderer::GetFrameBuffer(const Name& name) const
{
    return m_resourceSystem->GetResource<GtFramebufferObject>(name);
}

GtShaderProgramPtr GtRenderer::GetShaderProgram(const Name& name) const
{
    auto foundIt = m_sharedData->ShaderPrograms.find(name);
    if(foundIt != m_sharedData->ShaderPrograms.end()) {
        return foundIt.value();
    }
    return nullptr;
}

void GtRenderer::RegisterMaterialMesh(const Name& name, const std::function<GtMeshLoader::Mesh ()>& resourceGetter)
{
    m_sharedData->SharedResourcesSystem.RegisterResource<GtMeshLoader::Mesh>(name, [resourceGetter]{
        auto res = resourceGetter();
        if(res.Buffer != nullptr) {
            res.Buffer->SetShared();
        }
        for(const auto& buffer : res.MaterialIndicesBuffer) {
            buffer->SetShared();
        }
        return new GtMeshLoader::Mesh(res);
    }, true);
}

GtMaterialMeshResource GtRenderer::GetMaterialMesh(const Name &name) const
{
    return m_sharedData->SharedResourcesSystem.GetResource<GtMeshLoader::Mesh>(name);
}

/*Point3F GtRenderer::Project(const Point3F& position) const
{
    THREAD_ASSERT_IS_THREAD(this);
    auto result = m_controllersContext->Camera->Project(position);
    return result;
}*/

GtRendererPtr GtRenderer::CreateSharedRenderer()
{
    Q_ASSERT(IsBaseRenderer());

    QMutexLocker locker(&initializationMutex());

    return GtRendererPtr(new GtRenderer(this));
}

bool GtRenderer::onInitialize()
{
    QOpenGLContext* currentContext = QOpenGLContext::currentContext();

    // 2. Verify that a valid context exists and is actively current
    if (!currentContext || !currentContext->isValid()) {
        qCInfo(LC_SYSTEM) << "Cannot initialize: No active or valid QOpenGLContext exists.";
        return false;
    }

    initializeOpenGLFunctions();

    currentRenderer() = this;

    if(m_sharedData->BaseRenderer == this) {
        for(const auto& shaderProgram : m_sharedData->ShaderPrograms) {
            shaderProgram->Update();
        }
    }

    /*if(m_params->DebugMode) {
        auto* logger = new QOpenGLDebugLogger(this);
        if(logger->initialize()) {
            logger->startLogging();
        }
    }*/

    // TODO. Must have state machine feather
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glCullFace(GL_FRONT);
    glClearStencil(0x00);
    glEnable(GL_POINT_SPRITE);

    glDepthFunc(GL_LEQUAL);
    glLineWidth(1.f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_standardMeshs->initialize(this);

    for(const auto& controller : m_controllers) {
        controller->onInitialize();
    }

    OnInitialized.Resolve(true);

    return true;
}

SharedPointer<guards::LambdaGuard> GtRenderer::SetDefaultQueueNumber(qint32 queueNumber)
{
    auto old = m_queueNumber;
    m_queueNumber = queueNumber;
    return ::make_shared<guards::LambdaGuard>([this, old]{ m_queueNumber = old; });
}

const GtMeshLoader::Material* GtRenderer::GetShadingMaterial(const Name& materialId) const
{
    auto foundIt = m_sharedData->ShadingMaterials.constFind(materialId);
    if(foundIt == m_sharedData->ShadingMaterials.cend()) {
        return nullptr;
    }
    return &foundIt.value();
}

const GtMeshLoader::Material& GtRenderer::GetDefaultShadingMaterial() const
{
    thread_local static const GtMeshLoader::Material result;
    return result;
}

void GtRenderer::RegisterShadingMaterial(const Name& id, const GtMeshLoader::Material& material)
{
    Q_ASSERT(!m_isInitialized);
    m_sharedData->ShadingMaterials[id] = material;
}

void GtRenderer::RegisterShadingMaterials(const QString& folderPath)
{
    Q_ASSERT(!m_isInitialized);
    QDir targetDir(folderPath);
    if (!targetDir.exists()) {
        qCWarning(LC_SYSTEM) << "Target material folder does not exist:" << folderPath;
        return;
    }

    QStringList nameFilters;
    nameFilters << "*.mtl"; // Filter explicitly for standard Wavefront material configuration assets

    QDirIterator it(folderPath, nameFilters, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);

    while (it.hasNext()) {
        QString currentFilePath = it.next();

        QHash<Name, GtMeshLoader::Material> rawMtlPool = GtMeshLoader::LoadMaterials(currentFilePath);

        for (auto mapIt = rawMtlPool.cbegin(); mapIt != rawMtlPool.cend(); ++mapIt) {
            auto* first = &mapIt.value().MapKaFileName;
            auto* last = &mapIt.value().MapKnFileName + 1;
            while(first != last) {
                if(first->IsNull()) {
                    ++first;
                    continue;
                }
                auto texturePath = targetDir.filePath(first->AsString());
                GtTextureFormat format;
                format.MagFilter = GL_LINEAR;
                format.MinFilter = GL_LINEAR;
                format.WrapS = GL_REPEAT;
                format.WrapT = GL_REPEAT;
                format.MipMapLevels = 0;

                CreateTexture(Name(*first), texturePath, format);
                ++first;
            }
            m_sharedData->ShadingMaterials.insert(mapIt.key(), mapIt.value());
        }
    }
}

void GtRenderer::onDraw()
{
    if(!m_isInitialized) {
        return;
    }

    for(const auto& controller : m_controllers) {
        controller->m_controllers->Input();
        auto* fbo = controller->m_fbo.get();
        if(fbo == nullptr || !controller->Enabled) {
            continue;
        }

        auto* camera = controller->m_camera.get();
        auto cameraStateChanged = camera->IsFrameChanged();

        if(!controller->isDirtyReset() && !m_updateRequested) {
            continue;
        }
        m_delayedDraws.clear();
        auto* depthFbo = controller->m_depthFbo.get();
        m_renderProperties = controller->m_renderProperties;
        m_currentVisibilityMask = controller->m_controllers->GetVisibilityMask();
        m_currentShowFlags = controller->m_showFlags;
        m_currentRenderController = controller.get();
        m_renderProperties[RENDER_PROPERTY_CAMERA_STATE_CHANGED] = cameraStateChanged;

        { // TODO. Fixing binding issues with shared resources
            QMutexLocker locker(&m_sharedData->Mutex);

            if(controller->GetScene() != nullptr) {
                controller->m_renderPath->Prerender(controller->GetScene().get());
            } else {
                controller->m_renderPath->Prerender(m_scene.get());
            }

            controller->drawSpace(this);

            glViewport(0,0, fbo->width(), fbo->height());

            setUpCamera(controller->GetCamera());
            m_screenSize = Vector2F(fbo->size().width(), fbo->size().height());

            fbo->bind();

            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

            if(m_renderProperties.contains(RENDER_PROPERTY_FORCE_DISABLE_DEPTH_TEST)) {
                glDisable(GL_DEPTH_TEST);
            } else {
                glEnable(GL_DEPTH_TEST);
            }

            if(controller->GetScene() != nullptr) {
                controller->m_renderPath->Render(controller->GetScene().get(), fbo->handle());
            } else {
                controller->m_renderPath->Render(m_scene.get(), fbo->handle());
            }
            //m_scene->DrawAll(this);
            controller->draw(this);
            for(const auto& draws : m_delayedDraws) {
                draws();
            }

            fbo->release();

            depthFbo->Bind();

            glClear(GL_DEPTH_BUFFER_BIT);

            m_renderProperties[RENDER_PROPERTY_DRAWING_DEPTH_STAGE] = true;
            glEnable(GL_DEPTH_TEST);

            m_scene->DrawDepth(this);
            if(controller->GetScene() != nullptr) {
                controller->GetScene()->DrawDepth(this);
            }
            controller->drawDepth(this);

            m_renderProperties[RENDER_PROPERTY_DRAWING_DEPTH_STAGE] = false;

            depthFbo->Release();

            auto* image = new QImage(fbo->toImage());
            controller->setCurrentImage(image, GetComputeTime());
        }       
    }

    m_updateRequested = false;
}

void GtRenderer::onDestroy()
{
    m_standardMeshs = nullptr;
    m_scene = nullptr;
    for(const auto& controller : m_controllers) {
        controller->onDestroy();
    }
}

IMPLEMENT_GLOBAL_NAME_1(RENDER_PROPERTY_CAMERA_STATE_CHANGED)
IMPLEMENT_GLOBAL_NAME_1(RENDER_PROPERTY_FORCE_DISABLE_DEPTH_TEST)
IMPLEMENT_GLOBAL_NAME_1(RENDER_PROPERTY_DRAWING_DEPTH_STAGE)
