#include "qmlvalues.h"

#include <QCoreApplication>
#include <QThread>

#include <cmath>

QmlMeasurementValue::QmlMeasurementValue(QObject* parent)
    : QObject(parent)
    , m_measurement(nullptr)
    , m_property(nullptr)
{}

QmlMeasurementValue::~QmlMeasurementValue()
{
    Unbind();
}

void QmlMeasurementValue::Bind(const Measurement* measurement, LocalPropertyDouble* property)
{
    THREAD_ASSERT_IS_MAIN();
    Q_ASSERT(measurement != nullptr);
    Q_ASSERT(property != nullptr);

    Unbind();
    if(m_measurementProperty == nullptr || m_measurement != measurement) {
        // MeasurementProperty takes the measurement only in its constructor
        m_measurementProperty = ::make_shared<MeasurementProperty>(measurement);
        m_measurement = measurement;
    }
    m_property = property;
    m_measurementProperty->Connect(property);

    m_measurementProperty->Value.OnChanged.Connect(CDL, [this]{
        emit valueChanged();
    }).MakeSafe(m_bindingConnections);
    m_measurementProperty->Value.OnMinMaxChanged.Connect(CDL, [this]{
        emit rangeChanged();
    }).MakeSafe(m_bindingConnections);
    m_measurementProperty->Precision.OnChanged.Connect(CDL, [this]{
        emit precisionChanged();
    }).MakeSafe(m_bindingConnections);
    m_measurementProperty->Step.OnChanged.Connect(CDL, [this]{
        emit stepChanged();
    }).MakeSafe(m_bindingConnections);
    m_measurement->CurrentUnitLabel.OnChanged.Connect(CDL, [this]{
        emit unitChanged();
    }).MakeSafe(m_bindingConnections);

    emit valueChanged();
    emit rangeChanged();
    emit precisionChanged();
    emit stepChanged();
    emit unitChanged();
}

void QmlMeasurementValue::Unbind()
{
    THREAD_ASSERT_IS_MAIN();
    m_bindingConnections.clear();
    if(m_measurementProperty != nullptr) {
        // Value keeps its last number for QML, the link to the base property is removed
        m_measurementProperty->Connect(nullptr);
    }
    m_property = nullptr;
}

double QmlMeasurementValue::GetValue() const
{
    return m_measurementProperty != nullptr ? m_measurementProperty->Value.Native() : 0.0;
}

void QmlMeasurementValue::SetValue(double value)
{
    THREAD_ASSERT_IS_MAIN();
    if(m_property != nullptr && std::isfinite(value)) {
        auto measurementProperty = m_measurementProperty; // the write may rebind this object, keep the instance alive
        measurementProperty->Value = value; // min/max in units, then ConnectBoth writes FromUnitToBase into the base property
        syncFromBase();
    }
    // Always notify: if the value was clamped or rejected the control must show the accepted value
    emit valueChanged();
}

void QmlMeasurementValue::syncFromBase()
{
    if(m_property == nullptr || m_measurementProperty == nullptr) {
        return;
    }
    // ConnectBoth blocks the back direction while it writes: a validator or a subscriber of the base property
    // that changed the written value is not seen by Value. Take the value from the base property silently
    // (silent: no write back to the base property).
    m_measurementProperty->Value.SetSilent(m_measurement->FromBaseToUnit(m_property->Native()));
}

QString QmlMeasurementValue::GetUnit() const
{
    return m_measurement != nullptr ? m_measurement->CurrentUnitLabel.Native() : QString();
}

qint32 QmlMeasurementValue::GetPrecision() const
{
    return m_measurementProperty != nullptr ? m_measurementProperty->Precision.Native() : 0;
}

double QmlMeasurementValue::GetStep() const
{
    return m_measurementProperty != nullptr ? m_measurementProperty->Step.Native() : 1.0;
}

double QmlMeasurementValue::GetMin() const
{
    return m_measurementProperty != nullptr ? m_measurementProperty->Value.GetMin() : std::numeric_limits<double>::lowest();
}

double QmlMeasurementValue::GetMax() const
{
    return m_measurementProperty != nullptr ? m_measurementProperty->Value.GetMax() : (std::numeric_limits<double>::max)();
}

QmlIndexValue::QmlIndexValue(QObject* parent)
    : QObject(parent)
    , m_property(nullptr)
    , m_lastIndex(-1)
{}

QmlIndexValue::~QmlIndexValue()
{
    Unbind();
}

void QmlIndexValue::Bind(LocalPropertyInt* property, const FNamesHandler& namesHandler, const Dispatcher* retranslator)
{
    THREAD_ASSERT_IS_MAIN();
    Q_ASSERT(property != nullptr);
    Q_ASSERT(namesHandler != nullptr);

    Unbind();
    m_property = property;
    m_namesHandler = namesHandler;

    m_lastIndex = m_property->Native();
    m_property->OnChanged.Connect(CDL, [this]{
        m_lastIndex = m_property->Native();
        emit indexChanged();
    }).MakeSafe(m_bindingConnections);
    if(retranslator != nullptr) {
        retranslator->Connect(CDL, [this]{
            updateNames();
        }).MakeSafe(m_bindingConnections);
    }

    updateNames();
    emit indexChanged();
}

void QmlIndexValue::Unbind()
{
    THREAD_ASSERT_IS_MAIN();
    // The property is not read here: Clear() runs when the model object is replaced, and the old object may be
    // destroyed already (LocalPropertySharedPtr notifies after the assignment). m_lastIndex follows OnChanged.
    m_bindingConnections.clear();
    m_property = nullptr;
}

qint32 QmlIndexValue::GetIndex() const
{
    // m_lastIndex follows OnChanged: the property is not read here, it may belong to a model object destroyed
    // before Clear() (see Unbind)
    return m_lastIndex;
}

void QmlIndexValue::SetIndex(qint32 index)
{
    THREAD_ASSERT_IS_MAIN();
    if(m_property != nullptr && 0 <= index && index < m_names.size()) {
        auto* property = m_property; // the write may rebind or unbind this object: do not read m_property after it
        property->SetValue(index);
    }
    // Always notify: a rejected or clamped index must be shown back in the control
    emit indexChanged();
}

void QmlIndexValue::updateNames()
{
    Q_ASSERT(m_namesHandler != nullptr);
    auto names = m_namesHandler();
    if(names != m_names) {
        m_names = names;
        emit namesChanged();
    }
}
