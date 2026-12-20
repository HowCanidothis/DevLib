#include "widgetsdrawer.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QGridLayout>
#include <QKeyEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStyle>
#include <QStyleOption>
#include <QStylePainter>
#include <QTextEdit>

#include "WidgetsModule/Bars/widgetstoolbar.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/Layouts/widgetscomboboxlayout.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfieldtile.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfilledform.h"
#include "WidgetsModule/Widgets/widgetsdrawerhost.h"

namespace {

bool layoutContainsWidget(QLayout* layout, const QWidget* widget)
{
    if(layout == nullptr) {
        return false;
    }
    for(qint32 i = 0; i < layout->count(); ++i) {
        QLayoutItem* item = layout->itemAt(i);
        if(item->widget() == widget || (item->layout() != nullptr && layoutContainsWidget(item->layout(), widget))) {
            return true;
        }
    }
    return false;
}

// The drawer padding (drawer.qss @cDrawer.padding, Cloud DrawerWithSettings pa-3)
const qint32 DrawerPadding = 12;

// The top layout of the drawer: the title row and the body span the horizontal drawer padding (the QSS padding is the contents
// rect of the drawer). Not negative layout margins: Qt takes a negative margin for "the style default" (QLayoutPrivate::getMargin),
// the padding then came twice (R5-01: the rows 34px from the drawer edge, 212px wide).
class WidgetsDrawerShellLayout : public QVBoxLayout
{
public:
    using QVBoxLayout::QVBoxLayout;

    void setGeometry(const QRect& rect) override
    {
        QVBoxLayout::setGeometry(rect.adjusted(-DrawerPadding, 0, DrawerPadding, 0));
    }
};

// The body of the drawer spans the drawer padding (the scroll viewport too: the scroll bar at the drawer edge, the rows 12px from
// it - Cloud pa-3 inside v-navigation-drawer__content) so that a divider row can run through the padding (v-divider in mx-n3,
// spec A 2.3: -12..W+12). The rows form (WidgetsDrawerForm) keeps the padding itself (its layout margins); every other item of
// the body (a block a view inserts through BodyLayout()) is inset by the padding here.
class WidgetsDrawerBodyLayout : public QVBoxLayout
{
public:
    using QVBoxLayout::QVBoxLayout;

    QPointer<QWidget> Form;

    void setGeometry(const QRect& rect) override
    {
        QVBoxLayout::setGeometry(rect);
        for(qint32 i = 0; i < count(); ++i) {
            QLayoutItem* item = itemAt(i);
            if(item->isEmpty() || (item->widget() != nullptr && item->widget() == Form.data())) {
                continue;
            }
            const QRect geometry = item->geometry();
            item->setGeometry(QRect(geometry.left() + DrawerPadding, geometry.top(), qMax(0, geometry.width() - 2 * DrawerPadding), geometry.height()));
        }
    }
};

}

WidgetsDrawer::WidgetsDrawer(QWidget* parent)
    : Super(parent)
    , m_title(new QLabel())
    , m_close(new QPushButton())
    , m_back(new QPushButton())
    , m_delete(new QPushButton())
    , m_pin(new QPushButton())
{
    // Before the children: a child polished without a_drawer keeps the rules matched then (Qt caches them per widget).
    setProperty("a_drawer", true); // drawer.qss / web.qss: the drawer look
    setProperty("a_filledForm", true); // web.qss: the fields are filled tiles (Cloud DrawerWithSettings in .ai-filled-form)
    setAttribute(Qt::WA_StyledBackground); // a QFrame subclass paints the QSS background only with it
    setProperty("a_drawerMode", m_mode); // drawer.qss: inline until a drawer host borrows it (spec D 3.4)
    setProperty("a_drawerLevel", 0);

    // The drawer padding is the style sheet (12px); the title row and the body span it horizontally (WidgetsDrawerShellLayout): the
    // title row keeps it inside, the body gives it to the rows (WidgetsDrawerBodyLayout, WidgetsDrawerForm) and lets the dividers
    // run through it
    auto* layout = new WidgetsDrawerShellLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8); // the title row - the rows (the web title row "mb-2")

    auto* header = new QFrame();
    header->setObjectName(QStringLiteral("DrawerHeader"));
    m_header = new QHBoxLayout(header);
    m_header->setContentsMargins(DrawerPadding, 0, DrawerPadding, 0);
    m_header->setSpacing(0);
    m_title->setProperty("Title", true);
    // The title row of Cloud DrawerHeader (spec D 3.6): [Go back - nested] Title [header widgets] [delete - nested] [Pin] [Close];
    // square icon buttons 36. The pin is hidden inline (no host); its name does not end with "Pin" (the filters drawer finds
    // its row pins by that suffix).
    m_back->setObjectName(QStringLiteral("DrawerBackButton")); // the image: drawer.qss
    m_back->setToolTip(tr("Go back"));
    WidgetAbstractButtonWrapper(m_back).SetControl(ButtonRole::Icon);
    m_back->hide();
    m_header->addWidget(m_back, 0, Qt::AlignVCenter);
    m_header->addWidget(m_title, 1);
    m_delete->setObjectName(QStringLiteral("DrawerDeleteButton")); // the image (error color): drawer.qss
    m_delete->setToolTip(tr("Delete"));
    WidgetAbstractButtonWrapper(m_delete).SetControl(ButtonRole::Icon);
    m_delete->hide();
    m_header->addWidget(m_delete, 0, Qt::AlignVCenter);
    m_pin->setObjectName(QStringLiteral("DrawerPinButton"));
    m_pin->setCheckable(true);
    WidgetAbstractButtonWrapper(m_pin).SetControl(ButtonRole::Icon);
    m_pin->hide();
    m_header->addWidget(m_pin, 0, Qt::AlignVCenter);
    m_close->setObjectName(QStringLiteral("BtnCloseMinor")); // the close image: widgets.qss
    m_close->setToolTip(tr("Close Drawer"));
    WidgetAbstractButtonWrapper(m_close).SetControl(ButtonRole::Icon);
    m_header->addWidget(m_close, 0, Qt::AlignVCenter);
    layout->addWidget(header);

    m_scroll = new QScrollArea();
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body = new QWidget();
    body->setObjectName(QStringLiteral("DrawerBody"));
    // The body takes the viewport width (there is no horizontal scroll bar): with its minimum width (a long caption or combo box
    // item) the rows ran past the 280px drawer and the combo box arrows were cut off. The rows share the width (a combo box elides
    // its value, a switch caption wraps).
    body->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    // Cloud: the drawer content (pa-3) scrolls inside v-navigation-drawer__content: the scroll bar lies at the drawer edge and the
    // rows keep 12px to it ("Manual + 2894.0000" ran up to the bar when the padding was outside the scroll area)
    auto* bodyLayout = new WidgetsDrawerBodyLayout(body);
    m_body = bodyLayout;
    m_body->setContentsMargins(0, 0, 0, 0);
    m_body->setSpacing(0);
    m_scroll->setWidget(body);
    layout->addWidget(m_scroll, 1);
    setFocusPolicy(Qt::ClickFocus); // a click on the drawer background keeps the focus in it: Esc closes it
    // Esc closes a drawer that was just opened by its gear (the focus still on the gear or the page, UT4-03): a window shortcut,
    // active only while the drawer is open, so no focus is taken from an editor. A focused control that uses Esc takes it first
    // (ShortcutOverride: a table cell editor, a field tile restoring its value); two open drawers of one window both close.
    m_escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    m_escape->setContext(Qt::WindowShortcut);
    m_escape->setEnabled(false);
    connect(m_escape, &QShortcut::activated, this, [this]{ escape(); });
    connect(m_escape, &QShortcut::activatedAmbiguously, this, [this]{ escape(); });

    connect(m_close, &QPushButton::clicked, this, [this]{ closeDrawer(); });
    connect(m_back, &QPushButton::clicked, this, [this]{
        if(auto* host = WidgetsDrawerHost::HostOf(this)) {
            host->Back();
        }
    });
    connect(m_delete, &QPushButton::clicked, this, [this]{
        if(m_deleteHandler != nullptr) {
            m_deleteHandler();
        }
    });
    // The pin is global (QSettings Drawer/Pinned): every drawer shows it, every host applies it at once
    connect(m_pin, &QPushButton::clicked, this, [this]{
        WidgetsDrawerHost::Pinned() = m_pin->isChecked();
    });
    WidgetsDrawerHost::Pinned().OnChanged.ConnectAndCall(CDL, [this]{
        const bool pinned = WidgetsDrawerHost::Pinned().Native();
        m_pin->setChecked(pinned);
        m_pin->setProperty("a_checked", pinned);
        m_pin->setToolTip(pinned ? tr("Unpin Sidebar") : tr("Pin Sidebar"));
        WidgetAbstractButtonWrapper(m_pin).SetIcon(pinned ? Name("Pinned") : Name("Unpinned")); // the app icons (pin2 / pin-off)
    }).MakeSafe(m_connections);
}

void WidgetsDrawer::closeDrawer()
{
    WidgetsDrawerHost* host = WidgetsDrawerHost::HostOf(this);
    if(host != nullptr && m_level > 0) {
        if(WidgetsDrawer* root = host->Root()) {
            host->Close(root); // Cloud close-all: the close button of a nested drawer closes the chain
        }
        return;
    }
    if(m_closeHandler != nullptr) {
        m_closeHandler(); // the gear binding (WidgetsToolBar::CreateDrawerCloseButton)
    } else if(host != nullptr) {
        host->Close(this);
    } else {
        WidgetWrapper(this).WidgetVisibility() = false;
    }
}

void WidgetsDrawer::escape()
{
    // A nested drawer goes back (a desktop decision, Cloud has no Esc), the root closes
    if(m_level > 0) {
        if(auto* host = WidgetsDrawerHost::HostOf(this)) {
            host->Back();
            return;
        }
    }
    if(m_close->isVisibleTo(this)) {
        m_close->click();
    }
}

void WidgetsDrawer::SetDeleteHandler(const std::function<void ()>& handler)
{
    m_deleteHandler = handler;
    updateHeader();
}

void WidgetsDrawer::SetHostState(const QString& mode, qint32 level, const QString& owner, qint32 minWidth, qint32 maxWidth, bool scrim, bool covered)
{
    Q_ASSERT(mode == QStringLiteral("overlay") || mode == QStringLiteral("docked") || mode == QStringLiteral("inline"));
    if(m_mode != mode) {
        m_mode = mode;
        WidgetWrapper(this).ApplyStyleProperty("a_drawerMode", mode); // the drawer itself only (its children keep their rules)
    }
    if(m_level != level) {
        m_level = level;
        setProperty("a_drawerLevel", level);
    }
    if(m_owner != owner) {
        m_owner = owner;
        setProperty("a_drawerOwner", owner);
    }
    m_minWidth = minWidth;
    m_maxWidth = maxWidth;
    m_scrim = scrim;
    m_covered = covered;
    updateHeader();
    updateEscape();
    updateUiState();
}

void WidgetsDrawer::updateHeader()
{
    const bool nested = m_level > 0;
    m_back->setVisible(nested);
    m_delete->setVisible(nested && m_deleteHandler != nullptr);
    m_pin->setVisible(m_mode != QStringLiteral("inline"));
}

void WidgetsDrawer::updateEscape()
{
    if(m_escape == nullptr) {
        return;
    }
    // The inline binding closes a drawer by its maximum width (0): open = shown and wider than a line, and not under a nested one
    const bool open = isVisible() && width() > 1 && !m_covered;
    if(m_escape->isEnabled() != open) {
        m_escape->setEnabled(open);
    }
}

void WidgetsDrawer::updateUiState()
{
    if(property("a_drawerWidth").toInt() != width()) {
        setProperty("a_drawerWidth", width());
    }
    const QString state = QStringLiteral("mode=%1 width=%2 min=%3 max=%4 level=%5 owner=%6 scrim=%7")
                              .arg(m_mode).arg(width()).arg(m_minWidth).arg(m_maxWidth).arg(m_level).arg(m_owner).arg(m_scrim ? 1 : 0);
    if(state != m_uiState) {
        m_uiState = state;
        setProperty("a_uiState", state);
    }
}

bool WidgetsDrawer::event(QEvent* event)
{
    switch(event->type()) {
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::Resize:
        updateEscape();
        if(event->type() == QEvent::Resize) {
            updateUiState(); // a_drawerWidth: the rows checks take W from it (spec D 3.5)
        }
        break;
    default: break;
    }
    return Super::event(event);
}

void WidgetsDrawer::keyPressEvent(QKeyEvent* event)
{
    if(event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier && m_close->isVisibleTo(this)) {
        escape(); // back (nested) or the close button action
        event->accept();
        return;
    }
    Super::keyPressEvent(event);
}

void WidgetsDrawer::SetTitle(const QString& text)
{
    m_title->setText(text);
}

void WidgetsDrawer::AddHeaderWidget(QWidget* widget, bool beforeClose)
{
    Q_ASSERT(widget != nullptr);
    if(beforeClose) {
        m_header->insertWidget(m_header->indexOf(m_delete), widget, 0, Qt::AlignVCenter);
    } else {
        m_header->insertWidget(m_header->indexOf(m_title), widget, 0, Qt::AlignVCenter);
    }
}

WidgetsDrawerForm* WidgetsDrawer::form()
{
    if(m_form == nullptr) {
        m_form = new WidgetsDrawerForm(); // a child of the drawer (a_drawer is set): polished with the drawer rules
        m_form->setObjectName(QStringLiteral("DrawerRows"));
        // The drawer padding inside the form: its divider rows run through it (WidgetsDrawerFormLayout, spec A 2.3)
        m_form->FormLayout()->setContentsMargins(DrawerPadding, 0, DrawerPadding, 0);
        static_cast<WidgetsDrawerBodyLayout*>(m_body)->Form = m_form;
        m_body->addWidget(m_form, 1);
    }
    return m_form;
}

QSize WidgetsDrawer::sizeHint() const
{
    const QSize hint = Super::sizeHint();
    return QSize(qMax(hint.width(), WidgetsDrawerWidth()), hint.height());
}

bool WidgetsDrawer::CanWrap(const QWidget* form)
{
    if(form == nullptr || form->parentWidget() == nullptr) {
        return false;
    }
    QWidget* parent = form->parentWidget();
    if(auto* splitter = qobject_cast<QSplitter*>(parent)) {
        return splitter->indexOf(const_cast<QWidget*>(form)) >= 0;
    }
    return layoutContainsWidget(parent->layout(), form);
}

WidgetsDrawer* WidgetsDrawer::ShellOf(const QWidget* form)
{
    return form != nullptr ? qobject_cast<WidgetsDrawer*>(form->property("w_drawerShell").value<QObject*>()) : nullptr;
}

WidgetsDrawer* WidgetsDrawer::Wrap(QWidget* form, QLabel* formTitle)
{
    Q_ASSERT(form != nullptr);
    QWidget* parent = form->parentWidget();
    auto* drawer = new WidgetsDrawer(parent);
    if(auto* splitter = qobject_cast<QSplitter*>(parent)) {
        splitter->replaceWidget(splitter->indexOf(form), drawer);
    } else if(parent != nullptr && parent->layout() != nullptr) {
        // Also a form in a nested layout of its parent
        delete parent->layout()->replaceWidget(form, drawer);
    }
    drawer->Adopt(form, formTitle);
    return drawer;
}

void WidgetsDrawer::adoptShell(QWidget* form, QLabel* formTitle)
{
    if(formTitle != nullptr && formTitle != m_title) {
        // The form title takes the place of the drawer title: the code that sets its text keeps working.
        delete m_header->replaceWidget(m_title, formTitle, Qt::FindDirectChildrenOnly);
        m_title->deleteLater();
        m_title = formTitle;
        m_title->setProperty("Title", true);
        m_title->show();
        // The title was polished in the form, without the drawer rules
        m_title->style()->unpolish(m_title);
        m_title->style()->polish(m_title);
    }
    form->setProperty("w_drawerShell", QVariant::fromValue<QObject*>(this)); // ShellOf: the close button, the binding
    // Its own close buttons (the drawer has one in the title row) go away.
    for(auto* button : form->findChildren<QPushButton*>(QStringLiteral("BtnCloseMinor"))) {
        button->hide();
    }
    for(auto* scrollArea : form->findChildren<QScrollArea*>()) {
        scrollArea->setFrameShape(QFrame::NoFrame);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        // As the drawer body: the content takes the viewport width instead of running past it
        if(scrollArea->widgetResizable() && scrollArea->widget() != nullptr) {
            QWidget* content = scrollArea->widget();
            content->setSizePolicy(QSizePolicy::Ignored, content->sizePolicy().verticalPolicy());
        }
    }
}

void WidgetsDrawer::Adopt(QWidget* form, QLabel* formTitle)
{
    Q_ASSERT(form != nullptr);
    // A form its view hid before the adoption: the drawer starts hidden (a layout never shows an explicitly hidden widget)
    const bool formHidden = form->isHidden() && form->testAttribute(Qt::WA_WState_ExplicitShowHide);
    adoptShell(form, formTitle);
    // The drawer gives the padding; the rows of the form keep their own layout until they move to the rows API
    if(form->layout() != nullptr) {
        form->layout()->setContentsMargins(0, 0, 0, 0);
    }
    this->form()->AddCustom(form, 1); // reparents the form under a_drawer / a_filledForm (the drawer and its rows)
    // The form was built (and polished) without a_drawer / a_filledForm: its plain controls take the drawer rules now; the field
    // tiles resolve their variant themselves (ContainerChanged).
    WidgetsFilledForm::Set(this, true);
    WidgetsFilledForm::AdoptBareControls(this);
    // The views address the bare form after the binding (WidgetVisibility(ui->Drawer) by the selection, as before the wrap):
    // the drawer follows the explicit hide / show of the form instead of staying open with an empty body.
    if(m_adopted != nullptr) {
        m_adopted->removeEventFilter(this);
    }
    m_adopted = form;
    form->installEventFilter(this);
    if(formHidden) {
        m_hiddenWithForm = true;
        hide();
    }
}

bool WidgetsDrawer::eventFilter(QObject* watched, QEvent* event)
{
    // HideToParent / ShowToParent: only the explicit setVisible of the form (not the drawer hiding its children)
    if(watched == m_adopted.data()) {
        if(event->type() == QEvent::HideToParent && !isHidden()) {
            m_hiddenWithForm = true;
            hide();
        } else if(event->type() == QEvent::ShowToParent && m_hiddenWithForm) {
            m_hiddenWithForm = false;
            show();
        }
    }
    return Super::eventFilter(watched, event);
}
