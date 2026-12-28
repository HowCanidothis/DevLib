#ifndef WIDGETSDIALOGSMANAGER_H
#define WIDGETSDIALOGSMANAGER_H

#include <PropertiesModule/internal.hpp>

#include "WidgetsModule/widgetsdeclarations.h"

class WidgetsDialogsManager : public SingletoneGlobal<WidgetsDialogsManager>
{
    template<class T> friend class SingletoneGlobal;
    WidgetsDialogsManager();
public:
    static const char* FDialogHandlerPropertyName;
    static const char* ResizeablePropertyName;
    static const char* CustomViewPropertyKey;
    static const char* NoClosePropertyName;
    static const char* SizeHintPropertyName;

    using FDialogHandler = std::function<void (class WidgetsDialog*)>;
    QList<QString> AutomatedSourcePaths;

    void SetDefaultParentWindow(QWidget* window);
    QWidget* GetParentWindow() const;

    bool ShowDeleteCancelDialog(const QString& title, const QString& text);
    qint32 ShowTempDialog(const DescCustomDialogParams& params, const DescShowDialogParams& showParams = DescShowDialogParams()) const;
    void ShowTextDialog(const QString& title, const QString& text) const;
    void ShowHyperlinkedListDialog(const FTranslationHandler& title, const QString& text, const QString& list, const FTranslationHandler& buttonText = nullptr) const;
    std::optional<QString> GetText(const FTranslationHandler& title, const QString& text = QString(), const QStringList& keys = QStringList(), bool encrypted = false);
    std::optional<QColor> GetColor(const QColor& color = QColor(), bool showAlpha = false);
    std::optional<qint32> GetInt(const FTranslationHandler& title, qint32 defaultValue, const FTranslationHandler& confirmationButtonText = FTranslationHandler());
    std::optional<QDate> GetDate(const FTranslationHandler& title, const QDate& current = QDate());
    std::optional<QDate> GetMonth(const FTranslationHandler& title, const QDate& current = QDate(), const FTranslationHandler& confirmationButtonText = FTranslationHandler());
    std::optional<QDateTime> GetDateTime(const FTranslationHandler& title, const QDateTime& current = QDateTime(), const FTranslationHandler& confirmationButtonText = FTranslationHandler());
    std::optional<std::pair<QDate, QDate>> GetDateRange(const FTranslationHandler& title, const QDate& from = QDate(), const QDate& to = QDate());
    std::optional<std::pair<QDateTime, QDateTime>> GetDateTimeRange(const FTranslationHandler& title, const QDateTime& from = QDateTime(), const QDateTime& to = QDateTime());
    QList<QUrl> SelectDirectory(const DescImportExportSourceParams& params);

    template<class T>
    T* GetOrCreateDialog(const Name& tag, const Name& restoreGeometryName = Name())
    {
        return GetOrCreateDialog<T>(tag, [this]{ return new T(GetParentWindow()); }, restoreGeometryName);
    }

    template<class T>
    T* GetOrCreateDialog(const Name& tag, const std::function<T* ()>& dialogCreator, const Name& restoreGeometryName = Name())
    {
        Q_ASSERT(!tag.IsNull());
        auto foundIt = m_taggedDialog.find(tag);
        if(foundIt != m_taggedDialog.end()) {
            Q_ASSERT(qobject_cast<T*>(foundIt.value()));
            followParentScreen(foundIt.value());
            return reinterpret_cast<T*>(foundIt.value());
        }
        auto* result = dialogCreator();
        OnDialogCreated(result);
        if(result->parentWidget() == nullptr) {
            result->setParent(GetParentWindow(), result->windowFlags());
        }
        if(!restoreGeometryName.IsNull()) {
            QSettings geometriesSettings;
            auto geometry = geometriesSettings.value("Geometries/" + restoreGeometryName.AsString()).toByteArray();
            WidgetWrapper(result).RestoreGeometry(geometry);
            WidgetWrapper(result).AddEventFilter([result, restoreGeometryName](QObject*, QEvent* event){
                if(event->type() == QEvent::Hide) {
                    QSettings geometriesSettings;
                    geometriesSettings.setValue("Geometries/" + restoreGeometryName.AsString(), WidgetWrapper(result).StoreGeometry());
                }
                return false;
            });
        }
        m_taggedDialog.insert(tag, result);
        return result;
    }

    WidgetsDialog* GetOrCreateDialog(const Name& tag, const std::function<DescCustomDialogParams ()>& paramsCreator);
    qint32 ShowDialog(WidgetsDialog* dialog, const DescShowDialogParams& params = DescShowDialogParams()) const;

    void ResizeDialogToDefaults(QWidget* dialog) const;
    void MakeFrameless(QWidget* widget, bool attachMovePane = true, const QString& movePaneId = QString());
    static void AttachShadow(class QWidget* w, bool applyMargins = true);

    LocalPropertyDouble ShadowBlurRadius;
    LocalPropertyColor ShadowColor;

    CommonDispatcher<QWidget*> OnDialogCreated;
    Dispatcher OnModalDialogAboutToBeShown;
    Dispatcher OnModalDialogClosed;

private:
    WidgetsDialog* createDialog(const DescCustomDialogParams& params) const;
    // A hidden dialog about to be shown again: the window it belongs to may be on a monitor of another scale now
    void followParentScreen(QDialog* dialog) const;

private:
    QHash<Name, QDialog*> m_taggedDialog;
    QWidget* m_defaultParent;

    Q_DECLARE_TR_FUNCTIONS(WidgetsDialogsManager)
};

template<>
inline QList<ImportExportSourcePtr> ImportExportSource::CreateSources<WidgetsDialogsManager>(const DescImportExportSourceParams& params)
{
    if(!WidgetsDialogsManager::GetInstance().AutomatedSourcePaths.isEmpty()) {
        return ContainerBuilder<QList<ImportExportSourcePtr>>().Append(WidgetsDialogsManager::GetInstance().AutomatedSourcePaths, [](const auto& it){
            return ImportExportFileSource::FromFilePath(*it);
        });
    }
    return ContainerBuilder<QList<ImportExportSourcePtr>>().Append(lq::select(WidgetsDialogsManager::GetInstance().SelectDirectory(params),0), [](const auto& it){
        return ::make_shared<ImportExportFileSource>(*it);
    });
}

#endif // WIDGETSDIALOGMANAGER_H
