#ifndef QMLPROPERTIES_H
#define QMLPROPERTIES_H

#include <QQmlPropertyMap>

#include <cmath>
#include <type_traits>

#include "qmlvalues.h"

// Bridge from LocalProperty fields to QML. The window owns one object, binds model fields and gives it to
// QmlWidget, which publishes it as the context property "props".
//   Bind(name, LocalProperty<T>&)        -> props.name (bool, int, double, QString, QColor, QDate, QDateTime, ...)
//   Bind(name, LocalPropertyLimitedDecimal<T>&) also gives read-only props.nameMin / props.nameMax
//   BindMeasurement(name, measurement, LocalPropertyDouble&) -> props.name.value/unit/precision/step/min/max
//   BindEnum(name, LocalPropertySequentialEnum<E>&), BindIndex(name, LocalPropertyInt&, names) -> props.name.index/names
//   SetConstant(name, value)             -> props.name, read-only for QML
//   BindComputed(name, onChanged, reader, writer) -> props.name: a value made by reader (formatted text of a field...)
//   BindAction(name, action)             -> props.trigger(name) in QML runs action (buttons, links)
// Writes from QML go through updateValue(): the value is assigned to the property (validator, min/max and
// subscriptions as with SetValue) and the map keeps what the property accepted.
// Rules:
// - main thread only;
// - bind names before the QML is loaded where possible: a binding that reads a missing key logs a TypeError at
//   load. A key added later is announced by OnKeyAdded, QmlWidget then re-evaluates the bindings that read props;
// - a name keeps its kind (value, measurement, index, constant) for the bridge lifetime;
// - Clear() removes all bindings (subscriptions and setters); keys stay with their last values, QML writes are
//   ignored until the name is bound again. Bind again the same names after Clear() (model object replaced);
// - the bridge must not outlive the bound properties without Clear(): owner is the window.
class QmlProperties : public QQmlPropertyMap
{
    // Q_OBJECT: QQmlPropertyMap subclass is registered through its own staticMetaObject (protected constructor)
    Q_OBJECT
    using Super = QQmlPropertyMap;

public:
    using FReader = std::function<QVariant ()>;
    using FWriter = std::function<QVariant (const QVariant&)>;

    static const QString MinSuffix;
    static const QString MaxSuffix;

    explicit QmlProperties(QObject* parent = nullptr);
    ~QmlProperties() override;

    template<class T>
    void Bind(const QString& name, LocalProperty<T>& property)
    {
        bindProperty<T>(name, property);
    }

    void Bind(const QString& name, LocalPropertyBool& property)
    {
        bindProperty<bool>(name, property);
    }

    template<class T>
    void Bind(const QString& name, LocalPropertyLimitedDecimal<T>& property)
    {
        bindProperty<T>(name, property);
        auto* pProperty = &property;
        bindLimits(name, property.OnMinMaxChanged,
                   [pProperty]{ return QVariant::fromValue(pProperty->GetMin()); },
                   [pProperty]{ return QVariant::fromValue(pProperty->GetMax()); });
    }

    void BindMeasurement(const QString& name, const Measurement* measurement, LocalPropertyDouble& property);

    template<class Enum>
    void BindEnum(const QString& name, LocalPropertySequentialEnum<Enum>& property)
    {
        // Names are the same as property.GetNames(); static call: the handler does not keep the property
        bindIndex(name, property, []{ return TranslatorManager::GetNames<Enum>(); }, &TranslatorManager::GetInstance().OnLanguageChanged);
    }

    void BindIndex(const QString& name, LocalPropertyInt& property, const QStringList& names);
    // Names that change (items of a view model): names() is read again when namesChanged is invoked
    void BindIndex(const QString& name, LocalPropertyInt& property, const std::function<QStringList ()>& names, const Dispatcher& namesChanged);

    // A value that is not one property: reader gives it to QML (also after onChanged), writer takes the value written by
    // QML and returns the value to show (what was accepted; e.g. the text formatted again, or the old text if rejected)
    void BindComputed(const QString& name, const Dispatcher& onChanged, const FReader& reader, const FWriter& writer);

    // QML runs the action by props.trigger(name). The action runs at once, inside the QML handler: an action that opens a
    // modal dialog or rebuilds the window should defer itself (QTimer::singleShot with the window as the context).
    // After Clear() a trigger is ignored until the name is bound again.
    void BindAction(const QString& name, const FAction& action);
    Q_INVOKABLE void trigger(const QString& name);

    // Read-only for QML; may be called again to change the value
    void SetConstant(const QString& name, const QVariant& value);

    void Clear();

    // Invoked first in the destructor, while the bridge is still valid: QmlWidget unloads its QML here
    Dispatcher OnAboutToBeDestroyed;
    // A key was created (once per name): QML bindings that already ran do not see it without re-evaluation
    Dispatcher OnKeyAdded;

protected:
    QVariant updateValue(const QString& key, const QVariant& input) override;

private:
    enum class KeyKind
    {
        Value,
        Limit,
        Measurement,
        Index,
        Constant
    };

    struct ValueBinding
    {
        FReader Reader;
        FWriter Writer;
    };

    template<class T>
    static bool convert(const QVariant& input, T& result)
    {
        auto converted = input;
        if(!converted.convert(qMetaTypeId<T>())) {
            return false;
        }
        result = converted.value<T>();
        if constexpr (std::is_floating_point<T>::value) {
            return std::isfinite(result);
        } else {
            return true;
        }
    }

    template<class T>
    void bindProperty(const QString& name, LocalProperty<T>& property)
    {
        auto* pProperty = &property;
        bindValue(name, property.OnChanged,
                  [pProperty]{ return QVariant::fromValue(pProperty->Native()); },
                  [pProperty](const QVariant& input) {
                      T value{};
                      if(convert(input, value)) {
                          pProperty->SetValue(value);
                      }
                      return QVariant::fromValue(pProperty->Native());
                  });
    }

    void bindValue(const QString& name, const Dispatcher& onChanged, const FReader& reader, const FWriter& writer);
    void bindLimits(const QString& name, const Dispatcher& onMinMaxChanged, const FReader& minReader, const FReader& maxReader);
    void bindIndex(const QString& name, LocalPropertyInt& property, const QmlIndexValue::FNamesHandler& namesHandler, const Dispatcher* retranslator);
    void registerKey(const QString& name, KeyKind kind);
    void insertKey(const QString& name, const QVariant& value);

private:
    QHash<QString, KeyKind> m_keyKinds;
    QHash<QString, ValueBinding> m_valueBindings;
    QHash<QString, FAction> m_actions;
    QHash<QString, QmlMeasurementValue*> m_measurements; // children of this object, reused after Clear()
    QHash<QString, QmlIndexValue*> m_indices; // children of this object, reused after Clear()
    QString m_writingKey; // key written from QML right now: its own change notification is not sent back
    quint64 m_generation; // incremented by Clear(): detects a rebind made during a write from QML
    DispatcherConnectionsSafe m_bindingConnections;
};

#endif // QMLPROPERTIES_H
