#include "gtscene.h"
#include "Objects/gtobjectbase.h"

GtScene::GtScene()
    : m_destroyed(::make_shared<std::atomic_bool>(false))
{
    m_initialized = false;
}

GtScene::~GtScene()
{
    *m_destroyed = true;
    Clear();
}

void GtScene::Clear()
{
    for(const auto& set : m_drawables){
        for(auto* drawable : set) {
            drawable->Destroy();
        }
    }
    m_drawables.clear();
}

void GtScene::PreDrawFilterCustomRenderStage(OpenGLFunctions* f, const Name& customRenderStage)
{
    for(const auto& set : m_drawables){
        for(auto* drawable : set) {
            if(drawable->isCustomRenderStageAccepted(customRenderStage)) {
                if(drawable->isShownInCurrentView()) {
                    drawable->preDraw(f);
                }
            }
        }
    }
}

void GtScene::DrawFilterCustomRenderStage(OpenGLFunctions* f, const Name& customRenderStage)
{
    for(const auto& set : m_drawables){
        for(auto* drawable : set) {
            if(drawable->isCustomRenderStageAccepted(customRenderStage)) {
                if(drawable->isShownInCurrentView()) {
                    drawable->draw(f);
                }
            }
        }
    }
}

void GtScene::RemoveDrawable(qint32 queue, GtDrawableBase* drawable)
{
    auto foundIt = m_drawables.find(queue);
    if(foundIt != m_drawables.end()) {
        foundIt.value().remove(drawable);
        drawable->Destroy();
    }
}

void GtScene::DrawFilter(OpenGLFunctions* f, const std::function<bool (qint32)>& filter)
{
    auto it = m_drawables.cbegin();
    while(it != m_drawables.cend()) {
        if(filter(it.key())) {
            for(auto* drawable : it.value()) {
                if(drawable->isShownInCurrentView()) {
                    drawable->draw(f);
                }
            }
        }
        it++;
    }
}

void GtScene::DrawAll(OpenGLFunctions* f)
{
    for(const auto& set : m_drawables){
        for(auto* drawable : set) {
            if(drawable->isShownInCurrentView()) {
                drawable->draw(f);
            }
        }
    }
}

QMap<qint32, QVector<GtDrawableBase*>> GtScene::GetQueues() const
{
    QMap<qint32, QVector<GtDrawableBase*>> result;
    for(auto it(m_drawables.cbegin()), e(m_drawables.cend()); it != e; ++it) {
        result.insert(it.key(), QVector<GtDrawableBase*>(it.value().cbegin(), it.value().cend()));
    }
    return result;
}

void GtScene::Draw(qint32 queue, OpenGLFunctions* f)
{
    auto foundIt = m_drawables.find(queue);
    if(foundIt != m_drawables.end()) {
        for(auto* drawable : *foundIt){
            if(drawable->isShownInCurrentView()) {
                drawable->draw(f);
            }
        }
    }
}

void GtScene::DrawDepth(OpenGLFunctions* f)
{
    for(const auto& set : m_drawables){
        for(auto* drawable : set) {
            if(drawable->isShownInCurrentView()) {
                drawable->drawDepth(f);
            }
        }
    }
}

void GtScene::Clear(qint32 queue)
{
    auto foundIt = m_drawables.find(queue);
    if(foundIt != m_drawables.end()) {
        for(auto* drawable : ::make_const(foundIt.value())) {
            drawable->Destroy();
        }
        m_drawables.erase(foundIt);
    }
}

void GtScene::AddDrawable(GtDrawableBase* drawable, qint32 queueNumber)
{
    auto foundIt = m_drawables.find(queueNumber);
    if(foundIt == m_drawables.end()) {
        foundIt = m_drawables.insert(queueNumber, {});
    }
    Q_ASSERT(!foundIt->contains(drawable));
    foundIt->insert(drawable);
}

void GtScene::RemoveDrawable(GtDrawableBase* drawable)
{
    for(auto& queue : m_drawables) {
        auto foundIt = queue.find(drawable);
        if(foundIt != queue.end()) {
            queue.erase(foundIt);
        }
    }

    delete drawable;
}
