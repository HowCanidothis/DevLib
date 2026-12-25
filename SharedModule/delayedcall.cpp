#include "delayedcall.h"

#include <QUuid>

#include "SharedModule/Threads/threadtimer.h"

DelayedCallObject::DelayedCallObject(const DelayedCallObjectParams& params)
    : m_params(params)
    , m_id(generateId())
{
    OnDeleted.SetAutoThreadSafe();
}

DelayedCallObject::~DelayedCallObject()
{
    OnDeleted();
}

qint32 DelayedCallObject::generateId()
{
    static qint32 id = 0;
    return id++;
}

DelayedCall::DelayedCall(const FAction& action, QMutex* mutex, DelayedCallObject* object)
    : m_action(action)
    , m_mutex(mutex)
{
    m_connection = object->OnDeleted.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        FAction replaced; // destroyed without the mutex: see SetAction
        QMutexLocker locker(m_mutex);
        replaced = SetAction([]{});
    }).MakeSafe();
}

FAction DelayedCall::SetAction(const FAction& action)
{
    FAction result = action;
    std::swap(result, m_action);
    return result;
}

void DelayedCall::SetResult(const AsyncResult& result)
{
    m_resultConnection = result.Then([this](bool value){
        m_result.Resolve(value);
    }).MakeSafe();
}

AsyncResult DelayedCall::Invoke(const ThreadHandlerNoThreadCheck& threadHandler, const FAction& delayedCall, qint32)
{
    return threadHandler(delayedCall);
}

void DelayedCall::Call()
{
    FAction action;
    {
        QMutexLocker locker(m_mutex);
        action = m_action;
    }
    action();
}

DelayedCallDelayOnCall::DelayedCallDelayOnCall(const FAction& action, QMutex* mutex, DelayedCallObject* object)
    : Super(action, mutex, object)
    , m_counter(0)
{

}

void DelayedCallDelayOnCall::Call()
{
    Super::Call();
}

AsyncResult DelayedCallDelayOnCall::Invoke(const ThreadHandlerNoThreadCheck& threadHandler, const FAction& delayedCall, qint32 delay)
{
    m_counter++;
    AsyncResult result;
    ThreadTimer::SingleShot(delay, [this, threadHandler, delayedCall, result]{
        if(--m_counter == 0) {
            threadHandler(delayedCall).Then([result](bool value){
                result.Resolve(value);
            });
        }
    });
    return result;
}


QMutex* DelayedCallManager::mutex()
{
    static QMutex result;
    return &result;
}

QHash<qint32, DelayedCallPtr>& DelayedCallManager::cachedCalls()
{
    static QHash<qint32, DelayedCallPtr> result;
    return result;
}

QHash<Name, DelayedCallObjectPtr>& DelayedCallManager::namedObjects()
{
    static QHash<Name, DelayedCallObjectPtr> result;
    return result;
}

AsyncResult DelayedCallManager::CallDelayed(const char* connectionInfo, const Name& key, const FAction& action, const DelayedCallObjectParams& params)
{
    static QMutex mutex;
    DelayedCallObjectPtr target;
    {
        QMutexLocker locker(&mutex);
        auto foundIt = namedObjects().find(key);
        if(foundIt == namedObjects().end()) {
            foundIt = namedObjects().insert(key, ::make_shared<DelayedCallObject>(params));
        }
        target = foundIt.value();
    }
    return CallDelayed(connectionInfo, target.get(), action);
}

static bool TERMINATED = false;

void DelayedCallManager::Terminate()
{
    TERMINATED = true;
}

AsyncResult DelayedCallManager::CallDelayed(const char* connectionInfo, DelayedCallObject* object, const FAction& action)
{
    static thread_local bool locked = false;
    if(locked || TERMINATED) {
        return AsyncError();
    }
    FAction replaced; // destroyed after the mutex is released: see SetAction
    QMutexLocker locker(mutex());
    guards::LambdaGuard guard([]{ locked = false; }, []{ locked = true; });
    auto foundIt = cachedCalls().find(object->GetId());
    if(foundIt == cachedCalls().end()) {
        auto delayedCall = object->m_params.DelayMsecs != 0 ? ::make_shared<DelayedCallDelayOnCall>(action, mutex(), object) :
                                                                                   ::make_shared<DelayedCall>(action, mutex(), object);
        foundIt = cachedCalls().insert(object->GetId(), delayedCall);
        auto result = delayedCall->Invoke(object->m_params.Handler, [delayedCall, connectionInfo]{
            delayedCall->Call();
        }, object->m_params.DelayMsecs);
        qint32 id = object->GetId();
        delayedCall->GetResult().Then([id, connectionInfo](bool){
            if(locked || TERMINATED) {
                return;
            }
            DelayedCallPtr finished; // destroyed without the mutex: see SetAction
            QMutexLocker locker(mutex());
            finished = cachedCalls().take(id);
        });
        delayedCall->SetResult(result);
        return delayedCall->GetResult();
    } else {
        replaced = foundIt.value()->SetAction(action);
        if(object->m_params.DelayMsecs != 0) {
            auto delayedCall = foundIt.value();
            locker.unlock(); // dead lock preventing
            auto result = delayedCall->Invoke(object->m_params.Handler, [delayedCall, connectionInfo]{
                delayedCall->Call();
            }, object->m_params.DelayMsecs);
            delayedCall->SetResult(result);
            return delayedCall->GetResult();
        }
    }
    return foundIt.value()->GetResult();
}

AsyncResult DelayedCallObject::Call(const char* connectionInfo, const FAction& action)
{
    return DelayedCallManager::CallDelayed(connectionInfo, this, action);
}

FAction DelayedCallObject::Wrap(const char* connectionInfo, const FAction& action, const FAction& prepare) {
    return [this, action, prepare, connectionInfo]{ prepare(); Call(connectionInfo, action); };
}
