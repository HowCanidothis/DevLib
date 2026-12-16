#ifndef THREADCALCULATOR_H
#define THREADCALCULATOR_H

#include "SharedModule/dispatcher.h"
#include "threadsbase.h"

template<class T>
struct ThreadCalculatorData
{
    using Calculator = std::function<T ()>;
    using Preparator = FAction;
    using Releaser = FAction;

    std::atomic_bool Destroyed = false;
    bool NeedRecalculate = false;
    bool Calculating = false;
    bool Canceled = false;
    ThreadHandler Handler;
    Calculator CalculatorHandler = []{ return T(); };
    Preparator PreparatorHandler = []{};
    Releaser ReleaserHandler = []{};
    std::exception_ptr Exception;

    ThreadCalculatorData(const ThreadHandler& handler)
        : Handler(handler)
    {}
};

template<class T>
using ThreadCalculatorDataPtr = SharedPointer<ThreadCalculatorData<T>>;

template<class T>
class ThreadCalculator
{
    class CurrentData
    {
    public:
        ThreadCalculatorDataPtr<T> Data;
        typename ThreadCalculatorData<T>::Calculator CurrentCalculator;

        
        CurrentData(const ThreadCalculatorDataPtr<T>& data)
            : Data(data)
            , CurrentCalculator(data->CalculatorHandler)
            , m_currentReleaser(data->ReleaserHandler)
            , m_released(false)
        {
            
        }
        
        ~CurrentData()
        {
            Q_ASSERT(ThreadsBase::IsTerminated() || m_released);
            auto data = Data;
            auto currentCalculator = CurrentCalculator;
            auto currentReleaser = m_currentReleaser;
            data->Handler([data, currentCalculator, currentReleaser]{});
        }

        void Release() {
            if(!m_released) {
                m_released = true;
                m_currentReleaser();
            }
        }

    private:
        typename ThreadCalculatorData<T>::Releaser m_currentReleaser;
        bool m_released;
    };
    
public:
    template<typename ... Args> using CalculationData = SharedPointer<std::tuple<Args...>>;

    template<typename ... Args> CalculationData<Args...> PreparationData() { return ::make_shared<std::tuple<Args...>>();  }

    ThreadCalculator(const ThreadHandler& threadHandler)
        : m_data(::make_shared<ThreadCalculatorData<T>>(threadHandler))
    {}
    virtual ~ThreadCalculator()
    {
        m_latestTask.Resolve(false);
        SafeQuit();
    }

    void Cancel()
    {
        m_data->Handler([this]{
            m_data->Canceled = true;
        });
    }

    void Calculate(const typename ThreadCalculatorData<T>::Calculator& calculator, const typename ThreadCalculatorData<T>::Preparator& preparator = []{},
                   const typename ThreadCalculatorData<T>::Releaser& releaser = []{})
    {
        m_data->Handler([this, calculator, preparator, releaser]{
            m_data->PreparatorHandler = preparator;
            m_data->CalculatorHandler = calculator;
            m_data->ReleaserHandler = releaser;
            
            if(m_data->Calculating && !m_latestTask.IsResolved()) {
                bool resetedInThisThread = false;
                m_latestTask.Resolve([&resetedInThisThread]{ resetedInThisThread = true; return false; });
                if(!resetedInThisThread) {
                    m_data->NeedRecalculate = true;
                    return;
                }
                m_data->NeedRecalculate = false;
            }

            if(m_prevData != nullptr) {
                m_prevData->Release();
            }
            
            m_data->Canceled = false;
            m_data->Calculating = true;
            m_data->PreparatorHandler();
            OnAboutToCalculate();
            onPreRecalculate();
            
            auto currentData = m_prevData = ::make_shared<CurrentData>(m_data);
            m_latestTask = ThreadsBase::Async([this, currentData]{
                auto result = currentData->CurrentCalculator();
                currentData->Data->Handler([this, result, currentData]{
                    currentData->Release();
                    currentData->Data->Exception = nullptr;
                    const auto& data = currentData->Data;
                    if(data->Destroyed || isStale(currentData)) {
                        return;
                    }
                    data->Calculating = false;
                    if(data->NeedRecalculate) {
                        data->NeedRecalculate = false;
                        Calculate(data->CalculatorHandler, data->PreparatorHandler, data->ReleaserHandler);
                    } else if(!data->Canceled){
                        if(acceptResult()) {
                            OnCalculated(result);
                            onPostRecalculate();
                        }
                    }
                });
            }, EPriority::Low);
            m_latestTask.ThenException([this, currentData](const std::exception_ptr& exception){
                currentData->Data->Handler([this, exception, currentData]{
                    // Always called (exception is nullptr on success): releases the data of a task canceled before start.
                    // A finished task is handled by its result handler queued before this one: on success nothing to do.
                    currentData->Release();
                    const auto& data = currentData->Data;
                    if(exception == nullptr || data->Destroyed || isStale(currentData)) {
                        return;
                    }
                    data->Calculating = false;
                    onExceptionCaught(exception);
                });
            });
        });
    }
    
    bool IsCalculating() const {return m_data->Calculating; }

private:
    // The handler of a finished task runs later on the handler thread: a newer task may have started in between (the
    // finished task was resolved, so Calculate did not wait for it). The finished task must not touch the state of the
    // newer one: it would reset Calculating and the next Calculate would run a third task in parallel with the newer one
    // over the same calculator data (WPSCalculator: heap corruption, 16.12.2026). Its result is dropped, the newer comes.
    bool isStale(const SharedPointer<CurrentData>& currentData) const
    {
        return currentData != m_prevData;
    }

public:
    const std::exception_ptr& GetException() const { return m_data->Exception; }
    void SafeQuit()
    {
        m_data->Destroyed = true;
    }

    Dispatcher OnAboutToCalculate;
    CommonDispatcher<const T&> OnCalculated;

protected:
    virtual bool acceptResult() { return true; }
    virtual void onPostRecalculate() {}
    virtual void onPreRecalculate() {}
    virtual void onExceptionCaught(const std::exception_ptr&) {}

protected:
    ThreadCalculatorDataPtr<T> m_data;
    SharedPointer<CurrentData> m_prevData;
    AsyncResult m_latestTask;
    std::exception_ptr m_lastException;
};

#endif // THREADCALCULATOR_H
