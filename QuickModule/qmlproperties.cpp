#include "qmlproperties.h"

#include <QCoreApplication>
#include <QThread>

const QString QmlProperties::MinSuffix = QStringLiteral("Min");
const QString QmlProperties::MaxSuffix = QStringLiteral("Max");

QmlProperties::QmlProperties(QObject* parent)
    : Super(this, parent)
    , m_generation(0)
{}

QmlProperties::~QmlProperties()
{
    OnAboutToBeDestroyed.Invoke();
    Clear();
}

void QmlProperties::BindMeasurement(const QString& name, const Measurement* measurement, LocalPropertyDouble& property)
{
    THREAD_ASSERT_IS_MAIN();
    Q_ASSERT(measurement != nullptr);
    registerKey(name, KeyKind::Measurement);
    auto* child = m_measurements.value(name, nullptr);
    if(child == nullptr) {
        child = new QmlMeasurementValue(this);
        m_measurements.insert(name, child);
        insertKey(name, QVariant::fromValue<QObject*>(child));
    }
    Q_ASSERT_X(!child->IsBound(), "QmlProperties::BindMeasurement", "name is bound twice without Clear()");
    child->Bind(measurement, &property);
}

void QmlProperties::BindIndex(const QString& name, LocalPropertyInt& property, const QStringList& names)
{
    bindIndex(name, property, [names]{ return names; }, nullptr);
}

void QmlProperties::BindIndex(const QString& name, LocalPropertyInt& property, const std::function<QStringList ()>& names, const Dispatcher& namesChanged)
{
    Q_ASSERT(names != nullptr);
    bindIndex(name, property, names, &namesChanged);
}

void QmlProperties::BindComputed(const QString& name, const Dispatcher& onChanged, const FReader& reader, const FWriter& writer)
{
    bindValue(name, onChanged, reader, writer);
}

void QmlProperties::BindAction(const QString& name, const FAction& action)
{
    THREAD_ASSERT_IS_MAIN();
    Q_ASSERT(!name.isEmpty());
    Q_ASSERT(action != nullptr);
    Q_ASSERT_X(!m_actions.contains(name), "QmlProperties::BindAction", "name is bound twice without Clear()");
    m_actions.insert(name, action);
}

void QmlProperties::trigger(const QString& name)
{
    THREAD_ASSERT_IS_MAIN();
    auto foundIt = m_actions.find(name);
    if(foundIt == m_actions.end()) {
        // Not bound or cleared by Clear(): ignored, as a write to a cleared name
        return;
    }
    auto action = foundIt.value(); // copy: the action may call Clear() and destroy the stored function
    action();
}

void QmlProperties::SetConstant(const QString& name, const QVariant& value)
{
    THREAD_ASSERT_IS_MAIN();
    registerKey(name, KeyKind::Constant);
    insertKey(name, value);
}

void QmlProperties::Clear()
{
    THREAD_ASSERT_IS_MAIN();
    ++m_generation;
    m_bindingConnections.clear();
    m_valueBindings.clear();
    m_actions.clear();
    for(auto* child : ::make_const(m_measurements)) {
        child->Unbind();
    }
    for(auto* child : ::make_const(m_indices)) {
        child->Unbind();
    }
}

QVariant QmlProperties::updateValue(const QString& key, const QVariant& input)
{
    THREAD_ASSERT_IS_MAIN();
    auto foundIt = m_valueBindings.find(key);
    if(foundIt == m_valueBindings.end()) {
        // Constant, limit, child object or a name cleared by Clear(): keep the stored value
        return value(key);
    }

    auto binding = foundIt.value(); // copy: the write may call Clear() and destroy the stored functions
    auto generation = m_generation;
    auto previousKey = m_writingKey;
    m_writingKey = key;
    auto result = binding.Writer(input);
    m_writingKey = previousKey;

    if(generation != m_generation) {
        // Clear() ran inside the write (model object replaced): the old property is not bound anymore,
        // answer with the current binding of the name or with what is stored now
        auto currentIt = m_valueBindings.find(key);
        return currentIt != m_valueBindings.end() ? currentIt.value().Reader() : value(key);
    }
    return result;
}

void QmlProperties::bindValue(const QString& name, const Dispatcher& onChanged, const FReader& reader, const FWriter& writer)
{
    THREAD_ASSERT_IS_MAIN();
    Q_ASSERT(reader != nullptr);
    Q_ASSERT(writer != nullptr);
    registerKey(name, KeyKind::Value);
    Q_ASSERT_X(!m_valueBindings.contains(name), "QmlProperties::Bind", "name is bound twice without Clear()");

    insertKey(name, reader());
    onChanged.Connect(CDL, [this, name, reader]{
        // During a write from QML the accepted value is returned by updateValue()
        if(m_writingKey != name) {
            insert(name, reader());
        }
    }).MakeSafe(m_bindingConnections);
    m_valueBindings.insert(name, { reader, writer });
}

void QmlProperties::bindLimits(const QString& name, const Dispatcher& onMinMaxChanged, const FReader& minReader, const FReader& maxReader)
{
    THREAD_ASSERT_IS_MAIN();
    auto minKey = name + MinSuffix;
    auto maxKey = name + MaxSuffix;
    registerKey(minKey, KeyKind::Limit);
    registerKey(maxKey, KeyKind::Limit);

    insertKey(minKey, minReader());
    insertKey(maxKey, maxReader());
    onMinMaxChanged.Connect(CDL, [this, minKey, maxKey, minReader, maxReader]{
        insert(minKey, minReader());
        insert(maxKey, maxReader());
    }).MakeSafe(m_bindingConnections);
}

void QmlProperties::bindIndex(const QString& name, LocalPropertyInt& property, const QmlIndexValue::FNamesHandler& namesHandler, const Dispatcher* retranslator)
{
    THREAD_ASSERT_IS_MAIN();
    registerKey(name, KeyKind::Index);
    auto* child = m_indices.value(name, nullptr);
    if(child == nullptr) {
        child = new QmlIndexValue(this);
        m_indices.insert(name, child);
        insertKey(name, QVariant::fromValue<QObject*>(child));
    }
    Q_ASSERT_X(!child->IsBound(), "QmlProperties::BindIndex", "name is bound twice without Clear()");
    child->Bind(&property, namesHandler, retranslator);
}

void QmlProperties::registerKey(const QString& name, KeyKind kind)
{
    Q_ASSERT(!name.isEmpty());
    auto foundIt = m_keyKinds.find(name);
    if(foundIt == m_keyKinds.end()) {
        m_keyKinds.insert(name, kind);
    } else {
        Q_ASSERT_X(foundIt.value() == kind, "QmlProperties", "name is already used by a binding of another kind");
    }
}

void QmlProperties::insertKey(const QString& name, const QVariant& value)
{
    auto isNew = !contains(name);
    insert(name, value);
    // QQmlPropertyMap refuses names of QObject members (objectName, destroyed, keys, ...) with a warning only
    Q_ASSERT_X(contains(name), "QmlProperties", "name is reserved by QQmlPropertyMap");
    if(isNew) {
        OnKeyAdded.Invoke();
    }
}
