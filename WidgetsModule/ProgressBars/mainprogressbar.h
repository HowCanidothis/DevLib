#ifndef MAINPROGRESSBAR_H
#define MAINPROGRESSBAR_H

#include <QFrame>

#include <SharedModule/internal.hpp>
#include <PropertiesModule/internal.hpp>

namespace Ui {
class MainProgressBar;
}

class MainProgressBar : public QFrame
{
    Q_OBJECT
    using Super = QFrame;

public:
    explicit MainProgressBar(const QSet<Name>& processIds = QSet<Name>(), QWidget* parent = 0, Qt::WindowFlags windowFlags = 0);
    ~MainProgressBar();

    void SetProcessIds(const QSet<Name>& processIds);

    template<class T>
    void SetProcessIds(const QHash<Name, T>& processIds)
    {
        QSet<Name> res;
        for(const auto& id : adapters::range(processIds.keyBegin(), processIds.keyEnd())) {
            res.insert(id);
        }
        SetProcessIds(res);
    }

private:
    Ui::MainProgressBar *ui;
    DispatcherConnectionsSafe m_connections;
    QHash<size_t, Name> m_activeProcesses; // indeterminate processes (by their value) started and not finished yet, with their ids
    QSet<Name> m_processIds;
};

#endif // MAINPROGRESSBAR_H
