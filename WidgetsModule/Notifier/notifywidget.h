#ifndef NOTIFYWIDGET_H
#define NOTIFYWIDGET_H

#include <QFrame>

#include "notifydeclarations.h"

namespace Ui {
class NotifyWidget;
}

class NotifyWidget : public QFrame
{
    Q_OBJECT
    using Super = QFrame;
    // Radius of the window corners (QSS qproperty-cornerRadius): the window is cut by a mask of this radius.
    Q_PROPERTY(qint32 cornerRadius MEMBER m_cornerRadius)
public:
    explicit NotifyWidget(const NotifyDataPtr& data, QWidget* parent = 0);
    ~NotifyWidget();

    void ShowGriant(qint32 displayTime);

    CommonDispatcher<const QString&, bool&> OnLinkActivated;
    Dispatcher OnDisappeared;

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    Ui::NotifyWidget *ui;
    NotifyDataPtr m_data;
    qint32 m_cornerRadius = 0;

    void updateMask();

private:
    void hideGriant();
};

#endif // NOTIFYWIDGET_H
