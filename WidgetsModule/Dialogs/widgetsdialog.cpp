#include "widgetsdialog.h"
#include "ui_widgetsdialog.h"

#include <QPushButton>
#include <QCheckBox>
#include <QKeyEvent>
#include <QLabel>
#include <QBoxLayout>

#include "WidgetsModule/Utils/widgethelpers.h"

WidgetsDialog::WidgetsDialog(QWidget *parent) :
    Super(parent),
    ui(new Ui::WidgetsDialog),
    m_content(nullptr)
{
    ui->setupUi(this);
    WidgetWrapper(ui->widget_2).WidgetVisibility().ConnectFrom(CDL, [](const QString& t) {
        return !t.isEmpty();
    }, *WidgetLabelWrapper(ui->label).WidgetText());

    setAttribute(Qt::WA_OpaquePaintEvent);
}

WidgetsDialog::~WidgetsDialog()
{
    delete ui;
}

void WidgetsDialog::Initialize(const std::function<bool (qint32)>& onDone, const std::function<void (const QVector<QAbstractButton*>&)>& handler, const std::function<void (bool)>& dontShowHandler)
{    
    ui->widget->setVisible(m_buttons.size() > 0);

    auto sortedByRole = m_buttons;
    // Order: Cancel / Discard / Save / Action (Action buttons are then moved to the left edge).
    auto priority = [](QDialogButtonBox::ButtonRole role) {
        switch(role) {
        case QDialogButtonBox::NoRole:
        case QDialogButtonBox::ResetRole:
        case QDialogButtonBox::RejectRole: return 0;
        case QDialogButtonBox::DestructiveRole: return 1;
        case QDialogButtonBox::ActionRole: return 3;
        default: return 2;
        }
    };
    std::sort(sortedByRole.begin(), sortedByRole.end(), [this, priority](auto* f, auto* s) {
        return priority(m_roles.value(f, QDialogButtonBox::AcceptRole)) < priority(m_roles.value(s, QDialogButtonBox::AcceptRole));
    });
    for(auto* button : sortedByRole) {
        if(m_roles.value(button, QDialogButtonBox::AcceptRole) == QDialogButtonBox::ActionRole) {
            ui->horizontalLayout->insertWidget(0, button);
        } else {
            ui->horizontalLayout->addWidget(button);
        }
    }
    if(handler != nullptr) {
        handler(m_buttons);
    }
    m_onDone = onDone;
    if(dontShowHandler != nullptr) {
        auto* checkBox = new QCheckBox(tr("Do not show this message again"));
        WidgetCheckBoxWrapper(checkBox).WidgetChecked().Connect(CDL, dontShowHandler);
        if(m_content == nullptr) {
            ui->verticalLayout->insertWidget(1, checkBox);
        } else {
            ui->verticalLayout->insertWidget(2, checkBox);
        }
    }
    m_roles.clear();
}

void WidgetsDialog::SetHeaderText(const FTranslationHandler& text)
{
    WidgetLabelWrapper(ui->label).WidgetText()->SetTranslationHandler(text);
}

void WidgetsDialog::MoveHeaderTo(QLabel* titleBarLabel)
{
    // Cloud dialog layout (DR-19): the title in the title bar row with the window buttons, not in a row under an empty title bar.
    // A content with a title row of its own (a child named DialogHeader: "Select AC Offsets" with its info mark) moves it there too.
    // The labels do not take the mouse: a drag on the title still moves the window (MenuBarMovePane).
    if(titleBarLabel == nullptr || titleBarLabel->parentWidget() == nullptr) {
        return;
    }
    auto* barLayout = qobject_cast<QBoxLayout*>(titleBarLabel->parentWidget()->layout());
    const qint32 index = barLayout != nullptr ? barLayout->indexOf(titleBarLabel) : -1;
    if(index < 0) {
        return;
    }
    auto* header = new QWidget();
    header->setObjectName(QStringLiteral("DialogTitleBarHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(ui->verticalLayout->contentsMargins().left(), 0, 0, 0); // aligned with the content below
    headerLayout->setSpacing(8);
    ui->label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    WidgetWrapper(ui->label).WidgetVisibility().ConnectFrom(CDL, [](const QString& t) {
        return !t.isEmpty();
    }, *WidgetLabelWrapper(ui->label).WidgetText());
    headerLayout->addWidget(ui->label);
    auto* contentHeader = m_content != nullptr ? m_content->findChild<QWidget*>(QStringLiteral("DialogHeader")) : nullptr;
    if(contentHeader != nullptr) {
        headerLayout->addWidget(contentHeader);
    }
    // One title (CR2-04): the window title of the title bar only when the dialog has no header text and no content title row.
    const bool hasContentHeader = contentHeader != nullptr;
    WidgetWrapper(titleBarLabel).WidgetVisibility().ConnectFrom(CDL, [hasContentHeader](const QString& t) {
        return !hasContentHeader && t.isEmpty();
    }, *WidgetLabelWrapper(ui->label).WidgetText());
    headerLayout->addStretch(1);
    barLayout->insertWidget(index + 1, header, 1);
}

QAbstractButton* WidgetsDialog::AddButton(const WidgetsDialogsManagerButtonStruct& b)
{
    auto* button = new QPushButton();

    m_roles.insert(button, b.Role);
    auto setRole = [](QAbstractButton* button, ButtonRole role) {
         WidgetPushButtonWrapper((QPushButton*)button).SetControl(role, true);
    };

    switch(b.Role) {
    case QDialogButtonBox::ActionRole:
        if(!b.Icon.IsNull()) {
            WidgetAbstractButtonWrapper(button).SetIcon(b.Icon);
        }
        setRole(button, ButtonRole::IconWithText); break;
    case QDialogButtonBox::YesRole:
    case QDialogButtonBox::ApplyRole:
    case QDialogButtonBox::AcceptRole: setRole(button, ButtonRole::Save); break;
    case QDialogButtonBox::NoRole:
    case QDialogButtonBox::ResetRole:
    case QDialogButtonBox::RejectRole: setRole(button, ButtonRole::Cancel); break;
    case QDialogButtonBox::DestructiveRole: setRole(button, ButtonRole::Reset); break;
    default: Q_ASSERT(false); break;
    }
    if(b.Text != nullptr) {
        button->setText(b.Text());
    }
    auto index = m_buttons.size();
    m_buttons.append(button);
    if(b.Role == QDialogButtonBox::ActionRole) {
        WidgetAbstractButtonWrapper(button).SetOnClicked([this, index]{
            m_onDone(index);
        });
    } else {
        WidgetAbstractButtonWrapper(button).SetOnClicked([this, index]{
            done(index);
        });
    }
    button->setDefault(true);
    return button;
}

void WidgetsDialog::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Cancel)) {
        done(0);
    } else if (!e->modifiers() || (e->modifiers() & Qt::KeypadModifier && e->key() == Qt::Key_Enter)) {
        switch (e->key()) {
        case Qt::Key_Enter:
        case Qt::Key_Return: {
            for (auto* btn : m_buttons) {
                auto pb = qobject_cast<QPushButton*>(btn);
                if (pb->isDefault() && pb->isVisible()) {
                    if (pb->isEnabled())
                        pb->click();
                    return;
                }
            }
        }
        break;
        default:
            e->ignore();
            return;
        }
    } else {
        e->ignore();
    }
}

void WidgetsDialog::paintEvent(QPaintEvent* e)
{
    Super::paintEvent(e);
}

void WidgetsDialog::SetContent(QWidget* view)
{
    Q_ASSERT(m_content == nullptr);
    ui->verticalLayout->insertWidget(1, view);
    m_content = view;
    WidgetWrapper(m_content).AddEventFilter([this](QObject*, QEvent* e){
        if(e->type() == QEvent::KeyPress) {
            event(e);
            if(e->isAccepted()) {
                return true;
            }
        }
        return false;
    });
}

void WidgetsDialog::done(int v)
{
    if(m_onDone != nullptr) {
        if(!m_onDone(v)) {
            return;
        }
    }
    Super::done(v);
}
