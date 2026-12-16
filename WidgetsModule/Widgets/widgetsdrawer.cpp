#include "widgetsdrawer.h"

#include <QBoxLayout>
#include <QButtonGroup>
#include <QCheckBox>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStyle>

#include "WidgetsModule/Bars/widgetstoolbar.h"
#include "WidgetsModule/Utils/widgethelpers.h"

WidgetsDrawer::WidgetsDrawer(QWidget* parent)
    : Super(parent)
    , m_title(new QLabel())
    , m_close(new QPushButton())
{
    // Before the children: a child polished without a_drawer keeps the rules matched then (Qt caches them per widget).
    setProperty("a_drawer", true); // drawer.qss / web.qss: the drawer look
    setAttribute(Qt::WA_StyledBackground); // a QFrame subclass paints the QSS background only with it

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0); // the drawer padding - the style sheet (12px)
    layout->setSpacing(8); // the title row - the rows (the web title row "mb-2")

    auto* header = new QFrame();
    header->setObjectName(QStringLiteral("DrawerHeader"));
    m_header = new QHBoxLayout(header);
    m_header->setContentsMargins(0, 0, 0, 0);
    m_header->setSpacing(0);
    m_title->setProperty("Title", true);
    m_header->addWidget(m_title, 1);
    m_close->setObjectName(QStringLiteral("BtnCloseMinor")); // the close image: widgets.qss
    WidgetAbstractButtonWrapper(m_close).SetControl(ButtonRole::Icon);
    m_header->addWidget(m_close, 0, Qt::AlignVCenter);
    layout->addWidget(header);

    m_scroll = new QScrollArea();
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body = new QWidget();
    body->setObjectName(QStringLiteral("DrawerBody"));
    m_body = new QVBoxLayout(body);
    m_body->setContentsMargins(0, 0, 0, 0);
    m_body->setSpacing(0);
    m_scroll->setWidget(body);
    layout->addWidget(m_scroll, 1);

    connect(m_close, &QPushButton::clicked, this, [this]{
        if(m_closeHandler != nullptr) {
            m_closeHandler();
        } else {
            WidgetWrapper(this).WidgetVisibility() = false;
        }
    });
}

void WidgetsDrawer::SetTitle(const QString& text)
{
    m_title->setText(text);
}

void WidgetsDrawer::AddHeaderWidget(QWidget* widget, bool beforeClose)
{
    Q_ASSERT(widget != nullptr);
    if(beforeClose) {
        m_header->insertWidget(m_header->indexOf(m_close), widget, 0, Qt::AlignVCenter);
    } else {
        m_header->insertWidget(m_header->indexOf(m_title), widget, 0, Qt::AlignVCenter);
    }
}

QVBoxLayout* WidgetsDrawer::rows()
{
    if(m_rows == nullptr) {
        auto* container = new QWidget(); // a child of the drawer (a_drawer is set): polished with the drawer rules
        container->setObjectName(QStringLiteral("DrawerRows"));
        m_rows = new QVBoxLayout(container);
        m_rows->setContentsMargins(0, 0, 0, 0);
        m_rows->setSpacing(0); // the row gaps are the style margins of the controls, as in an adopted form
        m_body->addWidget(container, 1);
    }
    return m_rows;
}

QCheckBox* WidgetsDrawer::AddSwitch(const QString& text)
{
    auto* checkBox = new QCheckBox(text);
    rows()->addWidget(checkBox);
    return checkBox;
}

QCheckBox* WidgetsDrawer::AddSwitchField(const QString& text, QWidget* field, bool disableWhenOff, qint32 switchStretch, qint32 fieldStretch)
{
    Q_ASSERT(field != nullptr);
    auto* row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(12);
    auto* checkBox = new QCheckBox(text);
    row->addWidget(checkBox, switchStretch, Qt::AlignVCenter);
    row->addWidget(field, fieldStretch, Qt::AlignVCenter);
    rows()->addLayout(row);
    if(disableWhenOff) {
        field->setEnabled(checkBox->isChecked());
        connect(checkBox, &QCheckBox::toggled, field, &QWidget::setEnabled);
    }
    return checkBox;
}

QLabel* WidgetsDrawer::AddField(const QString& caption, QWidget* field)
{
    Q_ASSERT(field != nullptr);
    auto* label = new QLabel(caption);
    label->setProperty("a_label", true); // web.qss: the small caption above the value
    rows()->addWidget(label);
    rows()->addWidget(field);
    return label;
}

void WidgetsDrawer::AddPair(QWidget* left, QWidget* right)
{
    auto* row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(12);
    row->addWidget(left, 1);
    row->addWidget(right, 1);
    rows()->addLayout(row);
}

QFrame* WidgetsDrawer::AddDivider()
{
    auto* line = new QFrame();
    line->setFrameShape(QFrame::HLine); // web.qss: the drawer section line
    rows()->addWidget(line);
    return line;
}

QLabel* WidgetsDrawer::AddSection(const QString& text)
{
    auto* label = new QLabel(text);
    label->setProperty("a_section", true); // web.qss: the 14px section caption
    rows()->addWidget(label);
    return label;
}

QButtonGroup* WidgetsDrawer::AddRadioRow(const QStringList& texts)
{
    auto* plate = new QFrame();
    plate->setProperty("a_radioRow", true); // web.qss: the nested card plate, pa-2
    plate->setAttribute(Qt::WA_StyledBackground);
    auto* row = new QHBoxLayout(plate);
    row->setContentsMargins(8, 8, 8, 8); // pa-2
    row->setSpacing(32); // mr-8 of the web radios
    auto* group = new QButtonGroup(plate);
    group->setExclusive(true);
    qint32 id = 0;
    for(const auto& text : texts) {
        auto* button = new QRadioButton(text);
        button->setObjectName(QString(text).remove(QLatin1Char(' ')));
        row->addWidget(button);
        group->addButton(button, id++);
    }
    row->addStretch(1);
    rows()->addWidget(plate);
    return group;
}

QGridLayout* WidgetsDrawer::AddFieldGrid(qint32 columns)
{
    Q_ASSERT(columns > 0);
    auto* container = new QWidget(); // a child of the drawer (a_drawer is set): polished with the drawer rules
    container->setObjectName(QStringLiteral("DrawerFieldGrid")); // web.qss: no bottom margin of the fields inside
    auto* grid = new QGridLayout(container);
    grid->setContentsMargins(0, 0, 0, 16); // the next row 16px under the grid, as under a drawer field (the 56px pitch)
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(12);
    for(qint32 column = 0; column < columns; ++column) {
        grid->setColumnStretch(column, 1); // equal columns
    }
    rows()->addWidget(container);
    return grid;
}

void WidgetsDrawer::AddRow(QWidget* widget, qint32 stretch)
{
    rows()->addWidget(widget, stretch);
}

QSize WidgetsDrawer::sizeHint() const
{
    const QSize hint = Super::sizeHint();
    return QSize(qMax(hint.width(), WidgetsDrawerWidth()), hint.height());
}

void WidgetsDrawer::AddStretch()
{
    rows()->addStretch(1);
}

WidgetsDrawer* WidgetsDrawer::Wrap(QWidget* form, QLabel* formTitle)
{
    Q_ASSERT(form != nullptr);
    QWidget* parent = form->parentWidget();
    auto* drawer = new WidgetsDrawer(parent);
    if(auto* splitter = qobject_cast<QSplitter*>(parent)) {
        splitter->replaceWidget(splitter->indexOf(form), drawer);
    } else if(parent != nullptr && parent->layout() != nullptr) {
        delete parent->layout()->replaceWidget(form, drawer, Qt::FindDirectChildrenOnly);
    }
    drawer->Adopt(form, formTitle);
    return drawer;
}

void WidgetsDrawer::Adopt(QWidget* form, QLabel* formTitle)
{
    Q_ASSERT(form != nullptr);
    if(formTitle != nullptr && formTitle != m_title) {
        // The form title takes the place of the drawer title: the code that sets its text keeps working.
        delete m_header->replaceWidget(m_title, formTitle);
        m_title->deleteLater();
        m_title = formTitle;
        m_title->setProperty("Title", true);
        m_title->show();
    }
    m_body->addWidget(form, 1); // reparents the form
    // The drawer gives the margins: none of the form, its rows touch each other (their gaps are their style margins).
    for(QLayout* layout : form->findChildren<QLayout*>()) {
        layout->setContentsMargins(0, 0, 0, 0);
        if(auto* grid = qobject_cast<QGridLayout*>(layout)) {
            grid->setVerticalSpacing(0);
        } else if(auto* box = qobject_cast<QBoxLayout*>(layout); box != nullptr && (box->direction() == QBoxLayout::TopToBottom || box->direction() == QBoxLayout::BottomToTop)) {
            box->setSpacing(0);
        }
    }
    // Its own close buttons (the drawer has one in the title row) and the empty title rows go away.
    for(auto* button : form->findChildren<QPushButton*>(QStringLiteral("BtnCloseMinor"))) {
        button->hide();
    }
    for(auto* scrollArea : form->findChildren<QScrollArea*>()) {
        scrollArea->setFrameShape(QFrame::NoFrame);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
    WidgetsToolBar::StackDrawerFields(this);
    if(auto* layout = qobject_cast<QBoxLayout*>(this->layout())) {
        layout->setSpacing(8); // StackDrawerFields joins the rows of the top layout; the title row keeps its 8px
    }
    // The form was built (and may be polished) without a_drawer: the plain controls take the drawer rules now. Only them:
    // repolishing a whole subtree (GL / QML views) crashes.
    for(auto* child : form->findChildren<QWidget*>()) {
        if(qobject_cast<QAbstractButton*>(child) || qobject_cast<QLabel*>(child) || (qobject_cast<QFrame*>(child) && !qobject_cast<QAbstractScrollArea*>(child))) {
            child->style()->unpolish(child);
            child->style()->polish(child);
        }
    }
    m_title->style()->unpolish(m_title);
    m_title->style()->polish(m_title);
}
