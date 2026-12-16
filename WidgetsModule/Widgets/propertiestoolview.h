#ifndef PROPERTIESTOOLVIEW_H
#define PROPERTIESTOOLVIEW_H

#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QCheckBox>

#ifdef UNITS_MODULE_LIB
#include <UnitsModule/internal.hpp>
#endif

#include <WidgetsModule/internal.hpp>

struct LineData;
class QPushButton;
class PropertiesToolView;
class WidgetPropertiesToolViewWrapper : public WidgetWrapper
{
    using Super = WidgetWrapper;
public:
    WidgetPropertiesToolViewWrapper(class PropertiesToolView* folder);
    LocalPropertyBoolCommutator& ContentVisibilityCommutator() const;
    DECLARE_WIDGET_WRAPPER_FUNCTIONS(WidgetPropertiesToolViewWrapper, PropertiesToolView)
};

template <typename T>
struct TPropertiesToolWrapper;
struct PropertiesToolViewWrapper {
    WidgetAbstractButtonWrapper HeaderWrapper;
    WidgetPropertiesToolViewWrapper FolderWrapper;
    LocalPropertyBool& WidgetVisibility() const { return HeaderWrapper.WidgetVisibility(); }
    PropertiesToolView* GetView() const { return FolderWrapper.GetWidget(); }
    CommonDispatcher<const LineData&>& OnPropertyAdded() const;

    LocalPropertyBoolCommutator& ContentVisibilityCommutator() const;

    PropertiesToolViewWrapper(QAbstractButton* header = nullptr, PropertiesToolView* body = nullptr)
        : HeaderWrapper(header)
        , FolderWrapper(body)
    {}

    bool operator==(const PropertiesToolViewWrapper& another) const { return GetView() == another.GetView(); }

    template <typename T>
    struct TPropertiesToolWrapper<T> CreateObjectWrapper(T* object, bool visibleByDefault = false);
    template <typename T>
    struct TPropertiesToolWrapper<T> CreateObjectWrapper(const std::function<T* ()>& objectGetter, bool visibleByDefault = false);
};

class PropertiesToolFolderView : public QFrame
{
    Q_OBJECT
    Q_PROPERTY(QSize buttonOffset MEMBER m_buttonOffset)
    using Super = QFrame;
public:
    struct BindingRules
    {
        QAbstractButton* ToolButton;
        QWidget* Widget;
        FAction Binding;
        FAction ReleaseBind;
        FAction Destroy;

        BindingRules(QWidget* widget, const FAction& bind = nullptr, const FAction& release = nullptr)
            : ToolButton(nullptr)
            , Widget(widget)
            , Binding(bind)
            , ReleaseBind(release)
        {}
    };

    PropertiesToolFolderView(QWidget* parent = nullptr);

    PropertiesToolViewWrapper BeginFolder(const Name& folderName, const FTranslationHandler& title, int index = -1);
    WidgetAbstractButtonWrapper BeginFolder(const Name& folderName, const FTranslationHandler& title, const BindingRules& widget, int index = -1);
    void Clear();

    bool DestroyFolder(const Name& folderName);
    int Count();
    DispatcherConnection AddDeleteButton(const WidgetAbstractButtonWrapper& folder, const FAction& onClicked);
    void AddWidget(QWidget* w, int index = -1);
    void AddLayout(QLayout* l, int index = -1);

    void Bind();
    void Release();

    QByteArray SaveState() const;
    bool LoadState(const QByteArray& state);

    LocalPropertyBool ForceDisabled;
    Dispatcher OnAboutToBeChanged;

private:
    class QVBoxLayout* m_layout;
    QHash<Name, BindingRules> m_widgets;
    DispatcherConnectionsSafe m_connections;
    QPushButton* m_deleteButton;
    QAbstractButton* m_deleteButtonOverFolder;
    QSize m_buttonOffset;
};
Q_DECLARE_METATYPE(SharedPointer<LocalPropertyBoolCommutator>)

struct LineData {
    LineData();
    LineData(const Name& id, QWidget* w, ElidedLabel* lb = nullptr);

    ElidedLabel* Label;
    QWidget* Editor;
    WidgetWrapper EditorWrapper;
    WidgetElidedLabelWrapper LabelWrapper;
    LocalPropertyBool& WidgetEnablity() const { return EditorWrapper.WidgetEnablity(); }
    LocalPropertyBool& WidgetVisibility() const { return EditorWrapper.WidgetVisibility(); }
    LineData& SetPrecision(int presicion) { GetEditorWrapper<WidgetDoubleSpinBoxWrapper>()->setDecimals(presicion); return *this; }
    LineData& SetReadOnly(bool readOnly) { WidgetEnablity() = !readOnly; return *this; }
//    LocalPropertySequentialEnum<HighLightEnum>& WidgetHighlighted() const { return EditorWrapper.WidgetHighlighted(); }
    LocalPropertyBoolCommutator& ContentVisibilityCommutator() const;

    const Name& GetId() const { return m_id; }
    template<typename Widget>
    Widget* GetEditor() const { return reinterpret_cast<Widget*>(Editor); }
    template<typename Wrapper>
    const Wrapper& GetEditorWrapper() const { return reinterpret_cast<const Wrapper&>(EditorWrapper); }

    operator qint64() const { return m_id; }
private:
    Name m_id;
};

class PropertiesToolView : public QFrame
{
    Q_OBJECT
    using Super = QFrame;
public:
    PropertiesToolView(QWidget* parent = nullptr);

    Name Key;
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyString* ()>& propertyGetter);
    template<class T>
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertySequentialEnum<T>* ()>& propertyGetter, const std::function<void (ModelsStandardListModelContainer&)>& handler = [](ModelsStandardListModelContainer&){})
    {
        auto* cb = new QComboBox;
        WidgetComboboxWrapper(cb).SetEnum<T>(handler);

        return addProperty(propertyName, title, cb, [this, propertyGetter](QWidget* w){
            auto* property = propertyGetter();
            if(property == nullptr) {
                return;
            }
            auto* comboBox = reinterpret_cast<QComboBox*>(w);
            m_connectors.AddConnector<LocalPropertiesComboBoxConnector>(property, comboBox);
        });
    }

    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalProperty<Name>* ()>& propertyGetter, const std::function<QAbstractItemModel*()>& modelGetter, int column = 0)
    {
        auto* cb = new QComboBox;

        return addProperty(propertyName, title, cb, [this, propertyGetter, modelGetter, column](QWidget* w){
            auto* property = propertyGetter();
            if(property == nullptr) {
                return;
            }
            auto* comboBox = reinterpret_cast<QComboBox*>(w);
            comboBox->setModel(modelGetter());
            comboBox->setModelColumn(column);
            m_connectors.AddConnector<LocalPropertiesComboBoxConnector>(property, comboBox, IdRole);
        });
    }

    template<class Property>
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<Property* ()>& propertyGetter, const std::function<ModelsStandardListModelPtr ()>& modelGetter)
    {
        auto* cb = new QComboBox;
        auto* filterModel = new ViewModelsFilterModelBase(cb);
        auto* viewModel = new ViewModelsStandardListModel(filterModel);
        filterModel->setSourceModel(viewModel);
        filterModel->setDynamicSortFilter(true);
        cb->setModel(filterModel);

        return addProperty(propertyName, title, cb, [this, propertyGetter, modelGetter, viewModel, filterModel](QWidget* w){
            auto* property = propertyGetter();
            if(property == nullptr) {
                return;
            }
            const auto& model = modelGetter();
            viewModel->SetData(model);
            auto* comboBox = reinterpret_cast<QComboBox*>(w);

            m_connectors.AddConnector<LocalPropertiesComboBoxConnector>(property, comboBox, IdRole);
        });
    }

    LineData AddColorProperty(const Name& propertyName, const FTranslationHandler& label, const std::function<LocalPropertyColor* ()>& propertyGetter, bool hasAlpha);
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyBool* ()>& propertyGetter);

    template<class Property>
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& label, const std::function<Property* ()>& propertyGetter);

#ifdef UNITS_MODULE_LIB
    template<class Property>
    LineData AddProperty(const Name& propertyName, const Measurement* measurement, const FTranslationHandler& title, const std::function<Property* ()>& propertyGetter, const QVector<Dispatcher*>& labelUpdaters = {})
    {
        auto* spinBox = new WidgetsDoubleSpinBoxWithCustomDisplay();
        spinBox->setButtonSymbols(QDoubleSpinBox::NoButtons);

        return addProperty(propertyName, title, spinBox, [this, propertyName, propertyGetter, measurement, title, labelUpdaters](QWidget* w){
            auto* property = propertyGetter();
            if(property == nullptr) {
                return;
            }
            auto* spinBox = reinterpret_cast<WidgetsDoubleSpinBoxWithCustomDisplay*>(w);
            ///TODO: kostil with label
            m_connectors.AddConnector(measurement, property, spinBox, FindRow(propertyName).Label, title, labelUpdaters);
        });
    }
    LineData AddDoubleProperty(const Name& propertyName, const Measurement* measurement, const FTranslationHandler& title, const std::function<LocalPropertyDoubleOptional* ()>& propertyGetter, const QVector<Dispatcher*>& labelUpdaters = {});
#endif
    LineData AddTextProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyString* ()>& propertyGetter);

    const LineData& FindRow(const Name& propertyName) const;

    LineData AddData(const Name& id, QWidget* widget, const FTranslationHandler& title = nullptr, const QVector<Dispatcher*>& labelUpdaters = QVector<Dispatcher*>(), Qt::Orientation orientation = Qt::Horizontal);
    LineData AddTableView(const Name& id, ViewModelsTableBase* viewModel = nullptr, const Latin1Name& stateTag = Latin1Name());

    LineData AddCatalog(const Name& id, const FTranslationHandler& title, QAbstractItemModel* model,
                        const std::function<LocalPropertyString* ()>& keyGetter);

    QWidget* OpenSection(const FTranslationHandler& header);
    QWidget* CloseSection();
    void Bind();
    void ClearBindings();

    LocalPropertyBool ForceDisabled;
    Dispatcher OnAboutToBeChanged;

    mutable CommonDispatcher<const LineData&> OnPropertyAdded;

private:
    LineData addProperty(const Name& propertyName, const FTranslationHandler& title, QWidget* widget, const std::function<void(QWidget*)>& binding);

private:
    friend class PropertiesToolFolderView;
    struct Binding
    {
        LineData Data;
        std::function<void (QWidget* w)> BindingHandler;
    };

    class QGridLayout* m_layout;
    QHash<Name, Binding> m_bindings;
#ifdef UNITS_MODULE_LIB
    MeasurementWidgetConnectors m_connectors;
#else
    LocalPropertiesWidgetConnectorsContainer m_connectors;
#endif
    DispatcherConnectionsSafe m_connections;
};

template<>
inline LineData PropertiesToolView::AddProperty<LocalPropertyString>(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyString* ()>& propertyGetter)
{
    return addProperty(propertyName, title, new QLineEdit, [this, propertyGetter](QWidget* w){
        auto* property = propertyGetter();
        if(property == nullptr) {
            return;
        }
        auto* lineEdit = reinterpret_cast<QLineEdit*>(w);
        m_connectors.AddConnector<LocalPropertiesLineEditConnector>(property, lineEdit);
    });
}

template<>
inline LineData PropertiesToolView::AddProperty<LocalPropertyInt>(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyInt* ()>& propertyGetter)
{
    auto* spinBox = new WidgetsSpinBoxWithCustomDisplay();
    spinBox->setButtonSymbols(QSpinBox::NoButtons);

    return addProperty(propertyName, title, spinBox, [this, propertyGetter](QWidget* w){
        auto* property = propertyGetter();
        if(property == nullptr) {
            return;
        }
        auto* spinBox = reinterpret_cast<WidgetsSpinBoxWithCustomDisplay*>(w);
        m_connectors.AddConnector<LocalPropertiesSpinBoxConnector>(property, spinBox);
    });
}

template<>
inline LineData PropertiesToolView::AddProperty<LocalPropertyIntOptional>(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyIntOptional* ()>& propertyGetter)
{
    auto* spinBox = new WidgetsSpinBoxWithCustomDisplay();
    spinBox->setButtonSymbols(QSpinBox::NoButtons);

    return addProperty(propertyName, title, spinBox, [this, propertyGetter](QWidget* w){
        auto* property = propertyGetter();
        if(property == nullptr) {
            return;
        }
        auto* spinBox = reinterpret_cast<WidgetsSpinBoxWithCustomDisplay*>(w);
        m_connectors.AddConnector<LocalPropertiesSpinBoxConnector>(property, spinBox);
    });
}

template<>
inline LineData PropertiesToolView::AddProperty<LocalPropertyDouble>(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyDouble* ()>& propertyGetter)
{
    auto* spinBox = new WidgetsDoubleSpinBoxWithCustomDisplay();
    spinBox->setButtonSymbols(QDoubleSpinBox::NoButtons);

    return addProperty(propertyName, title, spinBox, [this, propertyGetter](QWidget* w){
        auto* property = propertyGetter();
        if(property == nullptr) {
            return;
        }
        auto* spinBox = reinterpret_cast<WidgetsDoubleSpinBoxWithCustomDisplay*>(w);
        m_connectors.AddConnector<LocalPropertiesDoubleSpinBoxConnector>(property, spinBox);
    });
}

template<>
inline LineData PropertiesToolView::AddProperty<LocalPropertyDoubleOptional>(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyDoubleOptional* ()>& propertyGetter)
{
    auto* spinBox = new WidgetsDoubleSpinBoxWithCustomDisplay();
    spinBox->setButtonSymbols(QDoubleSpinBox::NoButtons);

    return addProperty(propertyName, title, spinBox, [this, propertyGetter](QWidget* w){
        auto* property = propertyGetter();
        if(property == nullptr) {
            return;
        }
        auto* spinBox = reinterpret_cast<WidgetsDoubleSpinBoxWithCustomDisplay*>(w);
        m_connectors.AddConnector<LocalPropertiesDoubleSpinBoxConnector>(property, spinBox);
    });
}


template<>
inline LineData PropertiesToolView::AddProperty<LocalPropertyBool>(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyBool* ()>& propertyGetter)
{
    return addProperty(propertyName, title, new QCheckBox(), [this, propertyGetter](QWidget* w){
        auto* property = propertyGetter();
        if(property == nullptr) {
            return;
        }
        auto* spinBox = reinterpret_cast<QCheckBox*>(w);
        m_connectors.AddConnector<LocalPropertiesCheckBoxConnector>(property, spinBox);
    });
}

template <typename T>
struct TPropertiesToolWrapper {
    using FObjectGetter = std::function<T* ()>;

    TPropertiesToolWrapper(T* object, PropertiesToolView* folder, bool visibleByDefault = false)
        : TPropertiesToolWrapper([object]{ return object; }, folder, visibleByDefault)
    {}

    TPropertiesToolWrapper(const FObjectGetter& objectGetter, PropertiesToolView* folder, bool visibleByDefault = false)
        : m_folder(folder)
        , m_objectGetter(objectGetter)
    {
        if(visibleByDefault) {
            OnPropertyAdded->Connect(CDL, [](const LineData& ld) {
                ld.EditorWrapper.WidgetVisibility() = true;
            });
        }
    }

    void OpenSection(const FTranslationHandler& header)
    {
        m_folder->OpenSection(header);
    }

    void CloseSection()
    {
        m_folder->CloseSection();
    }

    LineData AddTableView(const Name& id, ViewModelsTableBase* viewModel, const Latin1Name& stateTag = Latin1Name())
    {
        return Register(m_folder->AddTableView(id, viewModel, stateTag));
    }

    LineData AddWidget(const Name& id, QWidget* widget, const FTranslationHandler& title = nullptr, Qt::Orientation orientation = Qt::Horizontal, const QVector<Dispatcher*>& labelUpdaters = QVector<Dispatcher*>()){
        return Register(m_folder->AddData(id, widget, title, labelUpdaters, orientation));
    }

    template<class Property>
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<Property& (T*)>& member, const std::function<ModelsStandardListModelPtr ()>& modelGetter)
    {
        return Register(m_folder->AddProperty<Property>(propertyName, title, getter(member), modelGetter));
    }

    template<typename Property>
    LineData AddProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<Property& (T*)>& member){
        return Register(m_folder->AddProperty<Property>(propertyName, title, getter(member)));
    }

    LineData AddIdProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalProperty<Name>& (T*)>& member, const std::function<QAbstractItemModel*()>& modelGetter, int modelColumn = 0)
    {
        return Register(m_folder->AddProperty(propertyName, title, getter(member), modelGetter, modelColumn));
    }

    LineData AddCatalog(const Name& id, const FTranslationHandler& title, QAbstractItemModel* model, const std::function<LocalPropertyString& (T*)>& member)
    {
        return Register(m_folder->AddCatalog(id, title, model, getter(member)));
    }

    LineData AddBoolProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyBool& (T*)>& member)
    {
        return AddProperty<LocalPropertyBool>(propertyName, title, member);
    }

    LineData AddStringProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyString& (T*)>& member)
    {
        return AddProperty<LocalPropertyString>(propertyName, title, member);
    }

    LineData AddTextProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyString& (T*)>& member)
    {
        return Register(m_folder->AddTextProperty(propertyName, title, getter(member)));
    }

    LineData AddColorProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyColor& (T*)>& member, bool hasAlpha = true)
    {
        return Register(m_folder->AddColorProperty(propertyName, title, getter(member), hasAlpha));
    }

    template<class Enum>
    LineData AddEnumProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertySequentialEnum<Enum>& (T*)>& member, const QSet<qint32>& items = QSet<qint32>())
    {
        std::function<void (ModelsStandardListModelContainer&)> handler = [](ModelsStandardListModelContainer&){};
        if(!items.isEmpty()){
            handler = [items](ModelsStandardListModelContainer& c){
                int index(0);
                auto end = std::remove_if(c.begin(), c.end(), [&index, items](const QHash<qint32, QVariant>&){
                    return !items.contains(index++);
                });
                c.resize(std::distance(c.begin(), end));
            };
        }
        return Register(m_folder->AddProperty<Enum>(propertyName, title, getter(member), handler));
    }

    LineData AddIntProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyIntOptional&(T*)>& member)
    {
        return AddProperty<LocalPropertyIntOptional>(propertyName, title, member);
    }

    LineData AddIntProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyInt&(T*)>& member)
    {
        return AddProperty<LocalPropertyInt>(propertyName, title, member);
    }

    LineData AddDoubleProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyDoubleOptional&(T*)>& member)
    {
        return AddProperty<LocalPropertyDoubleOptional>(propertyName, title, member);
    }

    LineData AddDoubleProperty(const Name& propertyName, const FTranslationHandler& title, const std::function<LocalPropertyDouble&(T*)>& member)
    {
        return AddProperty<LocalPropertyDouble>(propertyName, title, member);
    }

#ifdef UNITS_MODULE_LIB
    LineData AddDoubleProperty(const Name& propertyName, const Measurement* measurement, const FTranslationHandler& title, const std::function<LocalPropertyDoubleOptional&(T*)>& member, const QVector<Dispatcher*>& labelUpdaters = QVector<Dispatcher*>()){
        FTranslationHandler titleUnit;
        if(title().contains(MEASUREMENT_UN) || measurement->CurrentUnitLabel.Native().isEmpty()){
            titleUnit = title;
        } else {
            titleUnit = TR(QString("%1 (%un)").arg(title()), title);
        }
        return Register(m_folder->AddDoubleProperty(propertyName, measurement, titleUnit, getter(member), labelUpdaters));
    }
    LineData AddDoubleProperty(const Name& propertyName, const Measurement* measurement, const FTranslationHandler& title, const std::function<LocalPropertyDouble&(T*)>& member, const QVector<Dispatcher*>& labelUpdaters = QVector<Dispatcher*>()){
        FTranslationHandler titleUnit;
        if(title().contains(MEASUREMENT_UN) || measurement->CurrentUnitLabel.Native().isEmpty()){
            titleUnit = title;
        } else {
            titleUnit = TR(QString("%1 (%un)").arg(title()), title);
        }
        return Register(m_folder->AddProperty<LocalPropertyDouble>(propertyName, measurement, titleUnit, getter(member), labelUpdaters));
    }
//    LineData AddDoubleProperty(const Name& propertyName, const Measurement* measurement, const FTranslationHandler& title, const std::function<StateParameterProperty<LocalPropertyDoubleOptional>&(T*)>& member){
//        return AddDoubleProperty(propertyName, title, measurement, [member](T* o) -> LocalPropertyDoubleOptional& { return member(o).InputValue; });
//    }
#endif
    // Connections of the lines live in their own holder (no pointer to the caller's container);
    // the caller's connections own the OnPropertyAdded subscription and clear the holder on destruction.
    TPropertiesToolWrapper<T>& WrapVisible(const char* locationInfo, LocalPropertyBool* active, DispatcherConnectionsSafe& connections){
        auto lineConnections = DispatcherConnectionsSafeCreate();
        auto subscribe = [locationInfo, active, lineConnections](const LineData& data){
            data.ContentVisibilityCommutator().ConnectFrom(locationInfo, *active).MakeSafe(*lineConnections);
        };
        for(const auto& data : m_properties){
            subscribe(data);
        }
        OnPropertyAdded->Connect(locationInfo, subscribe).MakeSafe(connections);
        connections.append(::make_shared<DispatcherConnectionSafe>(DispatcherConnection([lineConnections]{
            lineConnections->clear();
        })));
        return *this;
    }

    T* GetData() const { return m_objectGetter(); }

    SharedPointerInitialized<CommonDispatcher<const LineData&>> OnPropertyAdded;

private:
    template<class Property>
    std::function<Property* ()> getter(const std::function<Property& (T*)>& member) const
    {
        auto objectGetter = m_objectGetter;
        return [objectGetter, member]() -> Property* {
            auto* object = objectGetter();
            return object != nullptr ? &member(object) : nullptr;
        };
    }

    LineData Register(const LineData& data){
        m_properties.insert(data);
        OnPropertyAdded->Invoke(data);
        return data;
    }

    PropertiesToolView* m_folder;
    FObjectGetter m_objectGetter;
    QSet<LineData> m_properties;
};


template<typename T>
struct TPropertiesToolWrapper<T> PropertiesToolViewWrapper::CreateObjectWrapper(T* object, bool visibleByDefault){
    return {object, GetView(), visibleByDefault};
}
template<typename T>
struct TPropertiesToolWrapper<T> PropertiesToolViewWrapper::CreateObjectWrapper(const std::function<T* ()>& objectGetter, bool visibleByDefault){
    return {objectGetter, GetView(), visibleByDefault};
}
inline CommonDispatcher<const LineData&>& PropertiesToolViewWrapper::OnPropertyAdded() const {
    return GetView()->OnPropertyAdded;
}

#endif // PROPERTIESTOOLVIEW_H
