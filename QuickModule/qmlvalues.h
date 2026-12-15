#ifndef QMLVALUES_H
#define QMLVALUES_H

#include <QObject>
#include <QStringList>

#include <UnitsModule/internal.hpp>

// Child objects of QmlProperties for fields that need more than one value in QML.
// Q_OBJECT: QML reads Q_PROPERTY with NOTIFY signals, a binding is not updated without them.
// Both objects are reused by QmlProperties when the same name is bound again after Clear(): QML keeps
// its references (props.azm) valid, so they are never deleted while the bridge lives.

// props.<name>.value / unit / precision / step / min / max; value is in the current user unit.
// Conversion, min/max and unit system changes are done by MeasurementProperty (UnitsModule).
class QmlMeasurementValue : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double value READ GetValue WRITE SetValue NOTIFY valueChanged)
    Q_PROPERTY(QString unit READ GetUnit NOTIFY unitChanged)
    Q_PROPERTY(int precision READ GetPrecision NOTIFY precisionChanged)
    Q_PROPERTY(double step READ GetStep NOTIFY stepChanged)
    Q_PROPERTY(double min READ GetMin NOTIFY rangeChanged)
    Q_PROPERTY(double max READ GetMax NOTIFY rangeChanged)

public:
    explicit QmlMeasurementValue(QObject* parent);
    ~QmlMeasurementValue() override;

    void Bind(const Measurement* measurement, LocalPropertyDouble* property);
    // Detaches from the property; QML keeps showing the last value, writes are ignored
    void Unbind();
    bool IsBound() const { return m_property != nullptr; }

    double GetValue() const;
    void SetValue(double value);
    QString GetUnit() const;
    qint32 GetPrecision() const;
    double GetStep() const;
    double GetMin() const;
    double GetMax() const;

Q_SIGNALS:
    void valueChanged();
    void unitChanged();
    void precisionChanged();
    void stepChanged();
    void rangeChanged();

private:
    void syncFromBase();

private:
    const Measurement* m_measurement;
    LocalPropertyDouble* m_property;
    // Shared: SetValue keeps the instance alive if the write makes the owner rebind this object
    SharedPointer<MeasurementProperty> m_measurementProperty;
    DispatcherConnectionsSafe m_bindingConnections;
};

// props.<name>.index / names: LocalPropertySequentialEnum (translated names) or LocalPropertyInt with a list of names
class QmlIndexValue : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int index READ GetIndex WRITE SetIndex NOTIFY indexChanged)
    Q_PROPERTY(QStringList names READ GetNames NOTIFY namesChanged)

public:
    using FNamesHandler = std::function<QStringList ()>;

    explicit QmlIndexValue(QObject* parent);
    ~QmlIndexValue() override;

    // retranslator may be nullptr; when it fires, names are taken from namesHandler again
    void Bind(LocalPropertyInt* property, const FNamesHandler& namesHandler, const Dispatcher* retranslator);
    // Detaches from the property; QML keeps showing the last index, writes are ignored
    void Unbind();
    bool IsBound() const { return m_property != nullptr; }

    qint32 GetIndex() const;
    // Out of [0, names.size()) is rejected
    void SetIndex(qint32 index);
    QStringList GetNames() const { return m_names; }

Q_SIGNALS:
    void indexChanged();
    void namesChanged();

private:
    void updateNames();

private:
    LocalPropertyInt* m_property;
    qint32 m_lastIndex;
    QStringList m_names;
    FNamesHandler m_namesHandler;
    DispatcherConnectionsSafe m_bindingConnections;
};

#endif // QMLVALUES_H
