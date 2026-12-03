#include "notifywidget.h"
#include "ui_notifywidget.h"

#include <QDesktopServices>
#include <QApplication>
#include <QPropertyAnimation>

#include "WidgetsModule/Utils/widgethelpers.h"

#include "notifymanager.h"

static QString typeToText(qint32 type)
{
    switch (type) {
    case NotifyManager::Error: return "error";
    case NotifyManager::Warning: return "warning";
    case NotifyManager::Info: return "info";
    default: return "info"; // never without a background
    }
}

NotifyWidget::NotifyWidget(const NotifyDataPtr& data, QWidget *parent)
    : Super(parent)
    , ui(new Ui::NotifyWidget)
    , m_data(data)
{
    ui->setupUi(this);

    setWindowFlags(Qt::FramelessWindowHint|Qt::WindowSystemMenuHint| Qt::Tool | Qt::WindowStaysOnTopHint);
    // Transparent window corners: the rounded background comes from QSS (notify.qss), no window mask.
    setAttribute(Qt::WA_TranslucentBackground);
    // With a translucent window Qt no longer fills it: the QSS background is painted by the widget itself.
    setAttribute(Qt::WA_StyledBackground);

    QString typeStr = typeToText(data->Type);

    setObjectName(typeStr + "notify-background");
    setProperty("a_type", typeStr); // notify.qss: NotifyWidget[a_type="info|error|warning"]
    ui->Body->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    ui->Body->setTextFormat(Qt::RichText);
    ui->Body->setWordWrap(true);
    ui->Body->setText(data->Body);

    connect(ui->Body, &QLabel::linkActivated, [this](const QString& link){
        bool accepted = false;
        OnLinkActivated(link, accepted);
        if(!accepted) {
            QDesktopServices::openUrl(QUrl(link));
            hide();
        }
    });

    WidgetWrapper(this).AddEventFilter([this](QObject*, QEvent* event){
        if(event->type() == QEvent::Show) {
            adjustSize();
        }
        return false;
    });
}

NotifyWidget::~NotifyWidget()
{
    delete ui;
}

void NotifyWidget::ShowGriant(qint32 displayTime)
{
    QPropertyAnimation* animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setStartValue(0);
    animation->setEndValue(1);
    animation->setDuration(200);
    animation->start();

    connect(animation, &QPropertyAnimation::finished, this, [animation, this, displayTime](){
        animation->deleteLater();
        QTimer::singleShot(displayTime, this, [this](){
            this->hideGriant();
        });
    });

    this->show();
}

void NotifyWidget::hideGriant()
{
    QPropertyAnimation* animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setStartValue(this->windowOpacity());
    animation->setEndValue(0);
    animation->setDuration(200);
    animation->start();

    connect(animation, &QPropertyAnimation::finished, this, [animation, this](){
        this->hide();
        animation->deleteLater();
        OnDisappeared();
    });
}
