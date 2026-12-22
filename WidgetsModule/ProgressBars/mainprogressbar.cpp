#include "mainprogressbar.h"
#include "ui_mainprogressbar.h"

#include <QResizeEvent>

#include <SharedModule/internal.hpp>

#include "WidgetsModule/Utils/widgethelpers.h"

MainProgressBar::MainProgressBar(const QSet<Name>& processIds, QWidget* parent, Qt::WindowFlags windowFlags)
    : Super(parent, windowFlags)
    , ui(new Ui::MainProgressBar)
    , m_processIds(processIds)
{
    ui->setupUi(this);

    hide();

    ProcessFactory::Instance().OnDeterminate.Connect(CONNECTION_DEBUG_LOCATION, [this](size_t, const DescProcessDeterminateValueState& value){
        if(!m_processIds.contains(value.Id)) {
            return;
        }
        setVisible(value.IsShouldStayVisible());
        ui->ProgressBar->SetMaximum(value.StepsCount);
        ui->ProgressBar->Value = value.CurrentStep;
        ui->ProgressBar->Text = value.Title;
        if(value.IsFromMain) {
            ThreadsBase::ProcessUiOnly();
        }
    }).MakeSafe(m_connections);

    // R3-15: the processes are counted by their value, not by notifications. A process notifies at start, on every title change
    // (ProcessValue::setTitle) and at the end, so a counter of notifications never came back to 0 after a process that changed
    // its title: the spinner stayed forever. A finish of a process started before this bar existed changes nothing.
    ProcessFactory::Instance().OnIndeterminate.Connect(CONNECTION_DEBUG_LOCATION, [this](size_t process, const DescProcessValueState& value){
        if(!m_processIds.contains(value.Id)) {
            return;
        }
        if(value.IsShouldStayVisible()) {
            m_activeProcesses.insert(process, value.Id);
        } else {
            m_activeProcesses.remove(process);
        }
        setVisible(!m_activeProcesses.isEmpty());
        ui->ProgressBar->SetMaximum(0);
        ui->ProgressBar->Text = value.Title;
        if(value.IsFromMain) {
            ThreadsBase::ProcessUiOnly();
        }
    }).MakeSafe(m_connections);

    WidgetWrapper(parentWidget()).AddEventFilter([this, parent](QObject*, QEvent* e){
        switch(e->type()) {
        case QEvent::Resize: {
            auto* resizeEvent = reinterpret_cast<QResizeEvent*>(e);
            resize(resizeEvent->size());
            raise();
        } break;
        case QEvent::Show:
        case QEvent::ShowToParent:
            resize(parent->size());
            raise();
            break;
        default: break;
        }
        return false;
    });
    WidgetWrapper(this).AddEventFilter([this, parent](QObject*, QEvent* e) {
        if(e->type() == QEvent::ShowToParent || e->type() == QEvent::Show) {
            resize(parent->size());
            raise();
        }
        return false;
    });
}

MainProgressBar::~MainProgressBar()
{
    delete ui;
}

void MainProgressBar::SetProcessIds(const QSet<Name>& processIds)
{
    m_processIds = processIds;
    // The processes of the former ids are not shown any more: their end comes under an id this bar no longer listens to, so
    // kept in the count they held the spinner forever (a view rebound to another source while that source was calculating).
    bool removed = false;
    for(auto it = m_activeProcesses.begin(); it != m_activeProcesses.end();) {
        if(m_processIds.contains(it.value())) {
            ++it;
        } else {
            it = m_activeProcesses.erase(it);
            removed = true;
        }
    }
    if(removed) {
        setVisible(!m_activeProcesses.isEmpty());
    }
}
