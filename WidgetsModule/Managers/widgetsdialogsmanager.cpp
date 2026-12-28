#include "widgetsdialogsmanager.h"

#include <QGraphicsDropShadowEffect>
#include <QBoxLayout>
#include <QApplication>
#include <QFileDialog>
#include <QSettings>
#include <QMessageBox>
#include <QLabel>
#include <QPushButton>
#include <QDesktopWidget>
#include <QSettings>
#include <QInputDialog>
#include <QColorDialog>
#include <QWindow>

#include <PropertiesModule/internal.hpp>

#include "WidgetsModule/Bars/menubarmovepane.h"
#include "WidgetsModule/Attachments/windowresizeattachment.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Dialogs/widgetsinputdialogview.h"
#include "WidgetsModule/Dialogs/widgetsdialog.h"
#include "WidgetsModule/Dialogs/widgetshyperlinkedlistdialogview.h"

const char* WidgetsDialogsManager::CustomViewPropertyKey = "CustomView";
const char* WidgetsDialogsManager::FDialogHandlerPropertyName = "DialogHandler";
const char* WidgetsDialogsManager::ResizeablePropertyName = "Resizeable";
const char* WidgetsDialogsManager::NoClosePropertyName = "NoClose";
const char* WidgetsDialogsManager::SizeHintPropertyName = "SizeHint";

WidgetsDialogsManager::WidgetsDialogsManager()
    : m_defaultParent(nullptr)
{

}

void WidgetsDialogsManager::ShowHyperlinkedListDialog(const FTranslationHandler& title, const QString& text, const QString& list, const FTranslationHandler& buttonText) const
{
    auto* view = new WidgetsHyperlinkedListDialogView();
    DescCustomDialogParams params;
    params.View = view;
    params.SetTitle(title);
    if(buttonText == nullptr) {
        params.AddButton(WidgetsDialogsManagerDefaultButtons::CancelRoleButton(TR(tr("Skip"))));
    } else {
        params.AddButton(WidgetsDialogsManagerDefaultButtons::CancelRoleButton(buttonText));
    }
    view->SetText(text, list);
    ShowTempDialog(params);
}

WidgetsDialog* WidgetsDialogsManager::createDialog(const DescCustomDialogParams& params) const
{
    WidgetsDialog* dialog = new WidgetsDialog(GetParentWindow());
    if(params.Title != nullptr) {
        dialog->SetHeaderText(params.Title);
    }
    auto* view = params.View;
    const auto& buttons = params.Buttons;
    if(view != nullptr) {
        dialog->SetContent(view);
        dialog->setFocusProxy(view);
        auto handler = view->property("DialogHandler");
        if(handler.isValid()) {
            (*((FDialogHandler*)handler.toLongLong()))(dialog);
        }
    }

    for(const auto& b : buttons) {
        dialog->AddButton(b);
    }
    if(params.Resizeable.has_value()) {
        dialog->setProperty(ResizeablePropertyName, params.Resizeable.value());
    }
    if(params.CustomSize.isValid()) {
        dialog->setProperty(SizeHintPropertyName, params.CustomSize);
    }
    if(params.Closeable.has_value()) {
        dialog->setProperty(NoClosePropertyName, !params.Closeable.value());
    }
    dialog->Initialize(params.OnDone, params.OnInitialized, params.DontShowHandler);
    return dialog;
}

void WidgetsDialogsManager::ShowTextDialog(const QString& title, const QString& text) const
{
    ShowTempDialog(DescCustomDialogParams().SetTitle(TR(title, =)).AddButton(WidgetsDialogsManagerDefaultButtons::CloseButton()).FillWithText(text));
}

bool WidgetsDialogsManager::ShowDeleteCancelDialog(const QString& title, const QString& text)
{
    return WidgetsDialogsManager::GetInstance().ShowTempDialog(DescCustomDialogParams()
                                                        .SetTitle(TR(title, =))
                                                        .FillWithText(text)
                                                        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                                                                   WidgetsDialogsManagerDefaultButtons::DeleteButton()));
}

qint32 WidgetsDialogsManager::ShowTempDialog(const DescCustomDialogParams& params, const DescShowDialogParams& showParams) const
{
    ScopedPointer<WidgetsDialog> dialog(createDialog(params));
    OnDialogCreated(dialog.get());
    DescShowDialogParams copy = showParams;
    copy.SetModal(true);
    auto result = ShowDialog(dialog.get(), copy);
    showParams.OnResult(result);
    return result;
}

std::optional<QString> WidgetsDialogsManager::GetText(const FTranslationHandler& title, const QString& text, const QStringList& keys, bool encrypted)
{
    LocalPropertyString v(text);
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddLineText(QString(), &v, keys, encrypted);

    auto res = ShowTempDialog(DescCustomDialogParams().SetView(dialogView).SetTitle(title)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return v;
}

std::optional<QDate> WidgetsDialogsManager::GetMonth(const FTranslationHandler& title, const QDate& current, const FTranslationHandler& confirmationButtonText)
{
    LocalPropertyDate v(current.isValid() ? current : QDate::currentDate());
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddMonth(QString(), &v);

    auto res = ShowTempDialog(DescCustomDialogParams().SetTitle(title).SetView(dialogView)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    confirmationButtonText ? WidgetsDialogsManagerDefaultButtons::SaveRoleButton(confirmationButtonText) : WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return v;
}

std::optional<QDateTime> WidgetsDialogsManager::GetDateTime(const FTranslationHandler& title, const QDateTime& current, const FTranslationHandler& confirmationButtonText)
{
    LocalPropertyDateTime v(current.isValid() ? current : QDateTime::currentDateTimeUtc());
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddDateTime(QString(), &v);

    auto res = ShowTempDialog(DescCustomDialogParams().SetTitle(title).SetView(dialogView)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    confirmationButtonText ? WidgetsDialogsManagerDefaultButtons::SaveRoleButton(confirmationButtonText) : WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return v;
}

std::optional<qint32> WidgetsDialogsManager::GetInt(const FTranslationHandler& title, qint32 defaultValue, const FTranslationHandler& confirmationButtonText)
{
    LocalPropertyInt v(defaultValue);
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddInt(QString(), &v);

    auto res = ShowTempDialog(DescCustomDialogParams().SetTitle(title).SetView(dialogView)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    confirmationButtonText ? WidgetsDialogsManagerDefaultButtons::SaveRoleButton(confirmationButtonText) : WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return v;
}

std::optional<QDate> WidgetsDialogsManager::GetDate(const FTranslationHandler& title, const QDate& current)
{
    LocalPropertyDate v(current.isValid() ? current : QDate::currentDate());
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddDate(title(), &v);

    auto res = ShowTempDialog(DescCustomDialogParams().SetTitle(title).SetView(dialogView)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return v;
}

std::optional<std::pair<QDate, QDate>> WidgetsDialogsManager::GetDateRange(const FTranslationHandler& title, const QDate& from, const QDate& to)
{
    LocalPropertyDate fromP(from.isValid() ? from : QDate::currentDate()), toP(to.isValid() ? to : QDate::currentDate());
    fromP.SetMinMax(from, to);
    toP.SetMinMax(from, to);
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddDateRange(title(), &fromP, &toP);
    auto res = ShowTempDialog(DescCustomDialogParams().SetTitle(title).SetView(dialogView)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return std::make_pair(fromP.Native(), toP.Native());
}

std::optional<std::pair<QDateTime, QDateTime>> WidgetsDialogsManager::GetDateTimeRange(const FTranslationHandler& title, const QDateTime& from, const QDateTime& to)
{
    LocalPropertyDateTime fromP(from.isValid() ? from : QDateTime::currentDateTimeUtc()), toP(to.isValid() ? to : QDateTime::currentDateTimeUtc());
    fromP.SetMinMax(from, to);
    toP.SetMinMax(from, to);
    auto* dialogView = new WidgetsInputDialogView();
    dialogView->AddDateTimeRange(title(), &fromP, &toP);
    auto res = ShowTempDialog(DescCustomDialogParams().SetTitle(title).SetView(dialogView)
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    WidgetsDialogsManagerDefaultButtons::ConfirmButton())
        .SetOnDone([&](qint32 v) {
        if(v == 0) {
            dialogView->Reset();
        }
        return true;
    }));
    if(res == 0) {
        return std::nullopt;
    }

    return std::make_pair(fromP.Native(), toP.Native());
}

std::optional<QColor> WidgetsDialogsManager::GetColor(const QColor& color, bool showAlpha)
{
    static std::optional<QColor> result;
    result = std::nullopt;
    auto createParams = [&](const WidgetColorDialogWrapper& wrapper) {
        return DescCustomDialogParams()
        .SetTitle(TR(tr("Apply Color?")))
        .SetView(wrapper.SetDefaultLabels())
        .AddButtons(WidgetsDialogsManagerDefaultButtons::CancelButton(),
                    WidgetsDialogsManagerDefaultButtons::DiscardRoleButton(TR("Remove Color")),
            WidgetsDialogsManagerDefaultButtons::ApplyButton())
        .SetOnDone([wrapper](qint32 r) {
            switch(r) {
            case 1:
                result = Qt::transparent; break;
            case 2: {
                auto cColor = wrapper->currentColor();
                if(cColor.alpha() == 0) {
                    if(cColor.rgb() != 0) {
                        cColor.setAlpha(255);
                    }
                }
                result = cColor; break;
            }
            default: break;
            }
            return true;
        });
    };
    auto* dialog = GetOrCreateDialog("ColorDialog", [createParams]{
        auto* dialog = new QColorDialog();
//        dialog->layout()->setContentsMargins(0,0,0,0);
        return createParams(dialog);
    });
    auto* view = dialog->GetView<QColorDialog>();
    view->setOption(QColorDialog::ShowAlphaChannel, showAlpha);
    view->setCurrentColor(color);
    ShowDialog(dialog);

    return result;
}

namespace {
struct NativeWindowAccess : public QWidget // QWidget::destroy is protected
{
    static void Destroy(QWidget* widget) { (widget->*(&NativeWindowAccess::destroy))(true, true); }
};
}

void WidgetsDialogsManager::followParentScreen(QDialog* dialog) const
{
    // A tagged dialog is created once and then only hidden; its hidden native window stays on the monitor it was shown on. When it is
    // shown again on a monitor of another scale, its size is scaled twice: by Qt (QDialog::adjustPosition gives the window the new
    // screen) and by Windows (WM_DPICHANGED). The dialog was cut off or larger than both monitors, more with every move of the main
    // window between them. Without the native window it is created again on the monitor of its parent, as a new dialog.
    if(dialog->isVisible() || dialog->windowHandle() == nullptr) {
        return;
    }
    const QWidget* parent = dialog->parentWidget() != nullptr ? dialog->parentWidget()->window() : GetParentWindow();
    const QWindow* parentWindow = parent != nullptr ? parent->windowHandle() : nullptr;
    if(parentWindow != nullptr && dialog->windowHandle()->screen() != parentWindow->screen()) {
        NativeWindowAccess::Destroy(dialog);
    }
}

WidgetsDialog* WidgetsDialogsManager::GetOrCreateDialog(const Name& tag, const std::function<DescCustomDialogParams ()>& paramsCreator)
{
    return GetOrCreateDialog<WidgetsDialog>(tag, [this, paramsCreator]{
        return createDialog(paramsCreator());
    });
}

qint32 WidgetsDialogsManager::ShowDialog(WidgetsDialog* dialog, const DescShowDialogParams& params) const
{
    dialog->setParent(GetParentWindow(), dialog->windowFlags());

    if(params.ResizeToDefault && !dialog->isMaximized()) {
        ResizeDialogToDefaults(dialog);
    } else {
        dialog->setMinimumWidth(400);
    }

    dialog->setModal(params.Modal);
    dialog->setFocus();

    qint32 result = -1;
    if(params.Modal) {
        OnModalDialogAboutToBeShown();
        result = dialog->exec();
        OnModalDialogClosed();
    } else {
        dialog->show();
    }
    return result;
}

void WidgetsDialogsManager::ResizeDialogToDefaults(QWidget* dialog) const
{
    // The reference is the window the dialog belongs to (its parent window, else the default parent - the main window): 2/3 of
    // the screen made a dialog bigger than the application window on a large monitor, and it was clipped. The main window
    // itself (main.cpp) and a dialog without a shown window to belong to keep the screen reference.
    QWidget* reference = dialog->parentWidget() != nullptr ? dialog->parentWidget()->window() : GetParentWindow();
    if(reference == nullptr || reference == dialog || !reference->isVisible() || reference->isMinimized()) {
        auto* desktop = QApplication::desktop();
        auto size = desktop->screenGeometry(dialog);
        dialog->resize(2 * size.width() / 3, 2 * size.height() / 3);
        return;
    }
    // 2/3 of the window, never larger than it (a minimum size of the dialog still wins, resize keeps it), centered on it.
    const QRect area = reference->geometry();
    const QSize size = QSize(2 * area.width() / 3, 2 * area.height() / 3).expandedTo(dialog->minimumSize()).boundedTo(area.size());
    dialog->resize(size);
    if(dialog->isWindow()) {
        dialog->move(area.center() - QPoint(dialog->width() / 2, dialog->height() / 2));
    }
}

void WidgetsDialogsManager::SetDefaultParentWindow(QWidget* window)
{
    m_defaultParent = window;
}

QWidget* WidgetsDialogsManager::GetParentWindow() const
{
    return m_defaultParent;
}

QList<QUrl> WidgetsDialogsManager::SelectDirectory(const DescImportExportSourceParams& params){
    QString searchDir(QString("last%1Folder").arg(params.Mode == DescImportExportSourceParams::Save ? "Save" : "Load"));
    QSettings internalSettings;
    QString lastSearchFolder;
    if(params.DefaultDirectory.isEmpty()) {
        lastSearchFolder = internalSettings.value(searchDir, QCoreApplication::applicationDirPath()).toString();
    } else {
        lastSearchFolder = params.DefaultDirectory;
    }
    QFileDialog fileDialog(GetParentWindow(), QString(), lastSearchFolder);
    OnDialogCreated(&fileDialog);
    auto filters = params.Filters;
    if(params.Mode == DescImportExportSourceParams::Save) {
        std::sort(filters.begin(), filters.end(), [&](const QString& f, const QString& s){
            auto fcontains = f.contains(params.DefaultSuffix);
            auto scontains = s.contains(params.DefaultSuffix);
            if(fcontains != scontains) {
                return fcontains;
            }
            return f.size() < s.size();
        });
    }
    if(params.Mode != DescImportExportSourceParams::DirectorySingle) {
        fileDialog.setNameFilters(filters);
    } else {
        fileDialog.setOption(QFileDialog::ShowDirsOnly, true);
    }
    fileDialog.setFileMode(params.Mode == DescImportExportSourceParams::Save ? QFileDialog::AnyFile : QFileDialog::ExistingFile);

    if(params.Mode == DescImportExportSourceParams::Save){
        fileDialog.setAcceptMode(QFileDialog::AcceptSave);
    }
    fileDialog.selectFile(params.FileName);

    if(fileDialog.exec() == QDialog::Rejected) {
        return {};
    }

    internalSettings.setValue(searchDir, fileDialog.directoryUrl().path());
    auto result = fileDialog.selectedUrls();
    // Qt / Windows bug fix, Native File picker doesn't work correctly if File Extensions is off at the Explorer.exe
    if(params.Mode == DescImportExportSourceParams::Save && !result.isEmpty()) {
        QFileInfo fileInfo(result.first().toLocalFile());
        auto parts = fileInfo.completeSuffix().split(".");
        qint32 expectedRoots = params.ExpectedExtensionsCount;
        if(parts.size() == expectedRoots) {
            return result;
        }
        auto baseName = fileInfo.absoluteFilePath();
        baseName.remove(fileInfo.completeSuffix());
        QStringList qtBugFixRoots;
        for(const auto& part : adapters::reverse(parts)) {
            if(expectedRoots-- == 0) {
                break;
            }
            qtBugFixRoots.prepend(part);
        }
        auto url = QUrl::fromLocalFile(baseName + qtBugFixRoots.join('.'));
        return { url };
    }


    return result;
}

void WidgetsDialogsManager::MakeFrameless(QWidget* widget, bool attachMovePane, const QString& movePaneId)
{
    if(widget->layout() == nullptr) {
        return;
    }

    auto resizeable = widget->property(ResizeablePropertyName).toBool();

    auto createNullLayout = []{
        auto* result = new QVBoxLayout();
        result->setMargin(0);
        result->setSpacing(0);
        return result;
    };

    auto sizeHintProperty = widget->property(SizeHintPropertyName);
    QSize size;
    if(sizeHintProperty.isNull()) {
        size = widget->layout()->sizeHint();
    } else {
        size = sizeHintProperty.toSize();
    }

    QVBoxLayout* contentWithPaneWidgetLayout = createNullLayout();
    contentWithPaneWidgetLayout->setContentsMargins(1,1,1,0);
    MenuBarMovePane* pane = nullptr;
    if(attachMovePane) {
        pane = new MenuBarMovePane(widget);
        pane->setProperty("a_type", movePaneId);
        contentWithPaneWidgetLayout->addWidget(pane);
        // Cloud dialog layout: the dialog title in the title bar row with the close button (it was under an empty 40px strip).
        // The minimum size is measured again without the header row that moved (CR2-04: a blank line stayed at the bottom).
        if(auto* dialog = qobject_cast<WidgetsDialog*>(widget)) {
            dialog->MoveHeaderTo(pane->GetTitleWidget());
            if(sizeHintProperty.isNull()) {
                widget->layout()->invalidate();
                size = widget->layout()->sizeHint();
            }
        }
        size.rheight() += pane->sizeHint().height();
    }
    QWidget* contentWithPaneWidget = new QFrame();
    QWidget* contentWidget = new QFrame();
    contentWithPaneWidgetLayout->addWidget(contentWidget);
    contentWithPaneWidget->setLayout(contentWithPaneWidgetLayout);

    auto* layout = widget->layout();
    auto cm = layout->contentsMargins();
    cm.setTop(0);
    layout->setContentsMargins(cm);
    widget->window()->setWindowFlag(Qt::FramelessWindowHint);
//    widget->window()->setAttribute(Qt::WA_TranslucentBackground);

    // QLayout::SetFixedSize: the dialog follows the size of its content while it is shown. The constraint sizes the widget of its
    // layout, so it moves to the new layout of the dialog; the minimum size below does not hold such a dialog.
    const bool followsContent = layout->sizeConstraint() == QLayout::SetFixedSize;
    if(followsContent) {
        layout->setSizeConstraint(QLayout::SetDefaultConstraint);
    }
    contentWidget->setLayout(layout);

//    AttachShadow(contentWithPaneWidget, false);

    auto* mainLayout = createNullLayout();
    mainLayout->addWidget(contentWithPaneWidget);
    if(followsContent) {
        mainLayout->setSizeConstraint(QLayout::SetFixedSize);
    }
    widget->setLayout(mainLayout);
    auto* messageDialog = qobject_cast<WidgetsDialog*>(widget);
    const bool message = messageDialog != nullptr && messageDialog->IsMessage();
    widget->setMinimumSize(message ? size : size + QSize(20,20)); // a message has no room to spread: its texts stay together

    widget->window()->layout()->setMargin(0);

    if(pane != nullptr) {
        pane->Resizeable = resizeable;
        pane->Closeable = !widget->property(NoClosePropertyName).toBool();
        WidgetWrapper(widget).AddEventFilter([widget, pane](QObject*, QEvent* e){
            if(e->type() == QEvent::Show) {
                pane->Modal = widget->isModal();
            }
            return false;
        });
    }
    if(resizeable) {
        WindowResizeAttachment::Attach(widget);
    }
}

void WidgetsDialogsManager::AttachShadow(QWidget* widget, bool applyMargins)
{
    auto* shadow = new QGraphicsDropShadowEffect();

    shadow->setColor(WidgetsDialogsManager::GetInstance().ShadowColor);
    shadow->setBlurRadius(WidgetsDialogsManager::GetInstance().ShadowBlurRadius);
    shadow->setOffset(0);
    widget->setGraphicsEffect(shadow);

    auto connections = WidgetWrapper(widget).WidgetConnections();

    WidgetsDialogsManager::GetInstance().ShadowBlurRadius.Connect(CDL, [shadow](auto radius){
        shadow->setBlurRadius(radius);
    }).MakeSafe(connections);
    WidgetsDialogsManager::GetInstance().ShadowColor.Connect(CDL, [shadow](const auto& color){
        shadow->setColor(color);
    }).MakeSafe(connections);
}
