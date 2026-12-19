#ifndef PROGRESSBAR_H
#define PROGRESSBAR_H

#include <QProgressBar>
#include <QSet>
#include <PropertiesModule/internal.hpp>

class ProgressBar : public QObject
{
    using Super = QObject;
public:
    ProgressBar(const Name& processId, QProgressBar* parent);

    DispatcherConnectionsSafe m_connections;
    QSet<size_t> m_activeProcesses; // indeterminate processes started and not finished (as MainProgressBar)
};

#endif // PROGRESSBAR_H
