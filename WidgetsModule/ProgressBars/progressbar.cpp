#include "progressbar.h"

ProgressBar::ProgressBar(const Name& processId, QProgressBar* parent)
    : Super(parent)
{
    parent->hide();

    ProcessFactory::Instance().OnDeterminate.Connect(CONNECTION_DEBUG_LOCATION, [parent, processId](size_t, const DescProcessDeterminateValueState& value){
        if(!processId.IsNull() && value.Id != processId) {
            return;
        }
        parent->setVisible(value.IsShouldStayVisible());
        parent->setMaximum(value.StepsCount);
        parent->setValue(value.CurrentStep);
        parent->setToolTip(value.Title);
    }).MakeSafe(m_connections);

    // Counted by process, not by notification (a title change notifies too; the counter was also uninitialized): R3-15.
    ProcessFactory::Instance().OnIndeterminate.Connect(CONNECTION_DEBUG_LOCATION, [this, parent, processId](size_t process, const DescProcessValueState& value){
        if(!processId.IsNull() && value.Id != processId) {
            return;
        }
        if(value.IsShouldStayVisible()) {
            m_activeProcesses.insert(process);
        } else {
            m_activeProcesses.remove(process);
        }
        parent->setVisible(!m_activeProcesses.isEmpty());
        parent->setMaximum(0);
        parent->setToolTip(value.Title);
    }).MakeSafe(m_connections);
}
