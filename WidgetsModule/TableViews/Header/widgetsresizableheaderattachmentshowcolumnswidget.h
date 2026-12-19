#ifndef WIDGETSRESIZABLEHEADERATTACHMENTSHOWCOLUMNSWIDGET_H
#define WIDGETSRESIZABLEHEADERATTACHMENTSHOWCOLUMNSWIDGET_H

#include <QFrame>
#include <QPointer>
#include <QHeaderView>
#include <PropertiesModule/internal.hpp>

namespace Ui {
class WidgetsResizableHeaderAttachmentShowColumnsWidget;
}

class WidgetsResizableHeaderAttachmentShowColumnsWidget : public QFrame
{
    Q_OBJECT

public:
    explicit WidgetsResizableHeaderAttachmentShowColumnsWidget(QWidget *parent = nullptr);
    ~WidgetsResizableHeaderAttachmentShowColumnsWidget();

    // logicalIndex: the column the menu was opened on ("Autosize column"), -1 - none
    void SetHeaderView(QHeaderView* hv, const struct DescTableViewParams& params, qint32 logicalIndex = -1);

private:
    void closeMenu();

    Ui::WidgetsResizableHeaderAttachmentShowColumnsWidget *ui;
    class QPushButton* m_autosizeButton;
    class QPushButton* m_resetButton;
    QPointer<QHeaderView> m_header;
    qint32 m_logicalIndex = -1;
    LocalPropertiesWidgetConnectorsContainer m_connectors;
    QAbstractItemModel* m_viewModel;
    QAbstractItemModel* m_proxy;
};

#endif // WIDGETSRESIZABLEHEADERATTACHMENTSHOWCOLUMNSWIDGET_H
