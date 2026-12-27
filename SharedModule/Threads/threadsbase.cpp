#include "threadsbase.h"

#include <algorithm>
#include <atomic>

#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QEventLoop>
#include <QQueue>
#include <QDebug>

#include "SharedModule/External/qtinlineevent.h"
#include "ThreadFunction/threadfunction.h"
#include "ThreadFunction/threadpool.h"
#include "threads_declarations.h"
#include "SharedModule/ImportExport/importexport.h"

// Main thread tasks (DoMain*) go through MainThreadTaskContainer.
// ProcessUiOnly blocks the container while pumping, so deferred tasks do not run in the middle of a main thread operation.
// Comment out to post tasks directly as QtInlineEvent (old behaviour).
#define ENABLE

struct TaskInfo
{
    const char* Location;
    AsyncResult Result;
    FAction Task;
};

class MainThreadTaskContainer
{
    enum PriorityIndex
    {
        PriorityIndex_High,
        PriorityIndex_Normal,
        PriorityIndex_Low,
        PriorityIndex_Count
    };

public:
    MainThreadTaskContainer()
        : m_isTerminated(false)
        , m_blockCounter(0)
        , m_deferredEvents(0)
    {}

    // Any thread. One posted event per task: the event runs the first task of the highest priority queue.
    AsyncResult Push(const char* cdl, const FAction& task, Qt::EventPriority priority)
    {
        if(m_isTerminated) {
            return AsyncError();
        }
        AsyncResult result;
        {
            QMutexLocker locker(&m_mutex);
            if(m_isTerminated) {
                return AsyncError();
            }
            m_tasks[priorityIndex(priority)].append({cdl, result, task});
        }
        postProcessEvent(priority);
        return result;
    }

    // Main thread only. Nested calls are counted.
    void Block()
    {
        ++m_blockCounter;
    }

    // Main thread only. The last Unblock posts the events deferred while blocked.
    void Unblock()
    {
        Q_ASSERT(m_blockCounter > 0);
        if(m_blockCounter > 0 && --m_blockCounter == 0) {
            flushDeferred();
        }
    }

    // Main thread only. Removes the block for a full pump (ProcessMainEvents) and returns the previous block counter.
    qint32 SuspendBlock()
    {
        qint32 result = m_blockCounter;
        m_blockCounter = 0;
        flushDeferred();
        return result;
    }

    // Main thread only.
    void ResumeBlock(qint32 blockCounter)
    {
        m_blockCounter = blockCounter;
    }

    void Terminate()
    {
        QMutexLocker locker(&m_mutex);
        m_isTerminated = true;
        for(auto& tasks : m_tasks) {
            tasks.clear();
        }
    }

private:
    static qint32 priorityIndex(Qt::EventPriority priority)
    {
        if(priority > Qt::NormalEventPriority) {
            return PriorityIndex_High;
        }
        if(priority < Qt::NormalEventPriority) {
            return PriorityIndex_Low;
        }
        return PriorityIndex_Normal;
    }

    void postProcessEvent(Qt::EventPriority priority)
    {
        QtInlineEvent::Post(CDL, [this]{
            processEvent();
        }, priority);
    }

    void flushDeferred()
    {
        auto count = m_deferredEvents;
        m_deferredEvents = 0;
        for(qint32 i(0); i < count; ++i) {
            postProcessEvent(Qt::NormalEventPriority);
        }
    }

    // Main thread, one task per posted event.
    void processEvent()
    {
        if(m_isTerminated) {
            return;
        }

        if(m_blockCounter > 0) {
            ++m_deferredEvents;
            return;
        }

        TaskInfo task;
        {
            QMutexLocker locker(&m_mutex);
            auto foundIt = std::find_if(std::begin(m_tasks), std::end(m_tasks), [](const QQueue<TaskInfo>& tasks){ return !tasks.isEmpty(); });
            if(foundIt == std::end(m_tasks)) {
                return;
            }
            task = foundIt->dequeue();
        }
        try {
            task.Task();
            task.Result.Resolve(true);
        } catch (...) {
            qWarning() << "ThreadsBase: main thread task threw an exception:" << (task.Location != nullptr ? task.Location : "");
            task.Result.Resolve(false);
        }
    }

private:
    std::atomic_bool m_isTerminated;
    qint32 m_blockCounter; // main thread only
    qint32 m_deferredEvents; // main thread only
    QMutex m_mutex;
    QQueue<TaskInfo> m_tasks[PriorityIndex_Count];
};

MainThreadTaskContainer tasks;

ThreadsBase::ThreadsBase()
{

}

void ThreadsBase::Initialize()
{
    ThreadFunction::threadPool();
    ImportExport::threadPool();
}

void ThreadsBase::ProcessUiOnly()
{
    if(qApp == nullptr) {
        return;
    }
    THREAD_ASSERT_IS_MAIN();
#ifdef ENABLE
    tasks.Block();
    qApp->processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::ExcludeSocketNotifiers);
    tasks.Unblock();
#endif
}

static void processMainEvents(QEventLoop::ProcessEventsFlags flags)
{
    if(qApp == nullptr) {
        return;
    }
#ifdef ENABLE
    if(QThread::currentThread() == qApp->thread()) {
        auto blockCounter = tasks.SuspendBlock();
        qApp->processEvents(flags);
        tasks.ResumeBlock(blockCounter);
        return;
    }
#endif
    qApp->processEvents(flags);
}

void ThreadsBase::ProcessMainEvents()
{
    processMainEvents(QEventLoop::AllEvents);
}

void ThreadsBase::ProcessMainEventsWithoutUserInput()
{
    processMainEvents(QEventLoop::ExcludeUserInputEvents);
}

AsyncResult ThreadsBase::DoMainWithResult(const char* location, const FAction& task, Qt::EventPriority priority)
{
#ifdef ENABLE
    return tasks.Push(location, task, priority);
#else
    return QtInlineEventWithResult::Post(location, task, priority);
#endif
}

void ThreadsBase::DoMain(const char* location, const FAction& task, Qt::EventPriority priority)
{
#ifdef ENABLE
    tasks.Push(location, task, priority);
#else
    QtInlineEvent::Post(location, task, priority);
#endif
}

void ThreadsBase::DoMainAwait(const char* location, const FAction &task, Qt::EventPriority priority)
{
    if(QCoreApplication::instance() == nullptr) {
        return;
    }
    if(QThread::currentThread() == qApp->thread()) {
        task();
    } else {
        FutureResult result;
#ifdef ENABLE
        result += tasks.Push(location, task, priority);
#else
        result += QtInlineEventWithResult::Post(location, task, priority);
#endif
        result.Wait();
    }
}

bool ThreadsBase::IsTerminated()
{
    return ThreadFunction::threadPool().IsTerminated();
}

void ThreadsBase::Terminate()
{
    ThreadFunction::threadPool().Terminate();
    ImportExport::threadPool().Terminate();
#ifdef ENABLE
    tasks.Terminate();
#endif
}
// Due to Qt arch we have to use threadWorker here
void ThreadsBase::DoQThreadWorker(const char* location, QObject* threadObject, const FAction& task, Qt::EventPriority priority)
{
    Q_ASSERT(!qobject_cast<QThread*>(threadObject));

    QtInlineEvent::Post(location, task, threadObject, priority);
}
// Due to Qt arch we have to use threadWorker here
AsyncResult ThreadsBase::DoQThreadWorkerWithResult(const char* location, QObject* threadObject, const FAction& task, Qt::EventPriority priority)
{
    Q_ASSERT(!qobject_cast<QThread*>(threadObject));

    return QtInlineEventWithResult::Post(location, task, threadObject, priority);
}

AsyncResult ThreadsBase::Async(const FAction& task, EPriority priority)
{
    return ThreadFunction::Async(task, priority);
}

void ThreadsBase::AsyncSemaphore(const SharedPointer<FutureResult>& result, const FAction& task)
{
    *result += Async([result, task]{
        task();
    });
}
