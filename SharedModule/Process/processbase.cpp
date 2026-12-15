#include "processbase.h"

#include "processfactory.h"

#include <QElapsedTimer>
#include <QThread>
#include <QCoreApplication>

#include "SharedModule/Threads/threadsbase.h"

namespace {
// Interval between UI pumps while a process runs on the main thread (about 30 frames per second).
const qint64 UiPumpIntervalMsecs = 33;

QElapsedTimer& uiPumpTimer()
{
    static QElapsedTimer result;
    return result;
}

bool isMainThread()
{
    return qApp != nullptr && QThread::currentThread() == qApp->thread();
}
}

// Lets the progress bar paint and animate while the work runs on the main thread.
// Only processes with Id are shown in the modal progress bars, so others are not pumped.
static void pumpUi(const Name& id, bool force)
{
    if(id.IsNull() || !isMainThread()) {
        return;
    }
    auto& timer = uiPumpTimer();
    if(!force && timer.isValid() && timer.elapsed() < UiPumpIntervalMsecs) {
        return;
    }
    ThreadsBase::ProcessUiOnly();
    timer.restart();
}

ProcessBase::ProcessBase()
    : m_interruptor(nullptr)
    , m_silentIfOneStep(true)
{

}

ProcessBase::~ProcessBase()
{
    if(m_interruptor != nullptr) {
        m_interruptor->OnInterrupted() -= this;
    }
}

void ProcessBase::SetInterruptor(const Interruptor& interruptor)
{
    Q_ASSERT(m_interruptor == nullptr);
    m_interruptor = ::make_scoped<Interruptor>(interruptor);
    m_interruptor->OnInterrupted() += { this, [this]{
        m_processValue->finish();
    }};
}

const QString& ProcessBase::GetTitle() const
{
    return m_processValue->GetTitle();
}

void ProcessBase::BeginProcess(const ProcessBaseIndeterminateParams& params)
{
    m_processValue = nullptr;
    m_processValue.reset(ProcessFactory::Instance().createIndeterminate());
    m_processValue->SetId(m_id);
    m_processValue->init(m_interruptor.get(), params.Title);
    pumpUi(m_id, true);
}

void ProcessBase::BeginProcess(const ProcessBaseDeterminateParams& params)
{
    auto stepsCount = params.StepsCount;
    auto wantedCount = params.WantedCount;

    if((stepsCount != 0) && (wantedCount != 0) && (stepsCount > wantedCount)) {
        m_divider = stepsCount / wantedCount;
    } else {
        m_divider = 0;
    }
    m_processValue = nullptr;
    auto value = ProcessFactory::Instance().createDeterminate();
    value->SetDummy(m_silentIfOneStep && stepsCount < 2);
    value->SetId(m_id);
    value->init(m_interruptor.get(), params.Title, stepsCount);
    m_processValue.reset(value);
    if(!(m_silentIfOneStep && stepsCount < 2)) {
        pumpUi(m_id, true);
    }
}

void ProcessBase::SetProcessTitle(const QString& title)
{
    m_processValue->setTitle(title);
    pumpUi(m_id, false);
}

void ProcessBase::SetId(const Name& id)
{
    m_id = id;
}

void ProcessBase::BeginProcess(const QString& title)
{
    BeginProcess(ProcessBaseIndeterminateParams(title));
}

void ProcessBase::BeginProcess(const QString& title, int stepsCount, int wantedCount)
{
    BeginProcess(ProcessBaseDeterminateParams(title, stepsCount).SetWantedCount(wantedCount));
}

void ProcessBase::IncreaseProcessStepsCount(int stepsCount)
{
    if(auto determinate = m_processValue->AsDeterminate()) {
        determinate->increaseStepsCount(stepsCount);
    }
}

void ProcessBase::IncrementProcess()
{
    m_processValue->incrementStep(m_divider);
    pumpUi(m_id, false);
}

bool ProcessBase::IsProcessCanceled() const
{
    return m_processValue->IsFinished();
}
