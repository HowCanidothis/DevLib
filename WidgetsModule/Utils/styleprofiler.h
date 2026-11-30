#ifndef STYLEPROFILER_H
#define STYLEPROFILER_H

// TEMPORARY (27.11.2026): statistics of style sheet application. Remove after the analysis.
// Counts style related events per widget class while the object lives, times the stages (Mark)
// and appends the report to <application dir>/style_profile.log.

#include <algorithm>

#include <QApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QEvent>
#include <QDynamicPropertyChangeEvent>
#include <QFile>
#include <QHash>
#include <QPair>
#include <QTextStream>
#include <QVector>
#include <QWidget>

class StyleProfiler : public QObject
{
    struct Segment
    {
        QString Name;
        qint64 Nsecs;
        QHash<int, qint64> Events;
    };

public:
    explicit StyleProfiler(const QString& stage)
        : m_stage(stage)
        , m_lastMark(0)
    {
        m_header = widgetsSummary();
        qApp->installEventFilter(this);
        m_timer.start();
    }

    ~StyleProfiler() override
    {
        Mark(QStringLiteral("end"));
        qApp->removeEventFilter(this);
        write();
    }

    void Mark(const QString& name)
    {
        auto now = m_timer.nsecsElapsed();
        m_segments.append({ name, now - m_lastMark, m_segmentEvents });
        m_segmentEvents.clear();
        m_lastMark = m_timer.nsecsElapsed(); // the bookkeeping above is not counted
    }

    bool eventFilter(QObject* object, QEvent* event) override
    {
        if(!object->isWidgetType()) {
            return false;
        }
        switch(event->type()) {
        case QEvent::Polish:
        case QEvent::PolishRequest:
        case QEvent::FontChange:
        case QEvent::PaletteChange:
        case QEvent::StyleChange:
        case QEvent::LayoutRequest:
        case QEvent::DynamicPropertyChange:
        case QEvent::ParentChange:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::Resize:
        case QEvent::UpdateRequest:
        case QEvent::Paint:
            ++m_segmentEvents[event->type()];
            ++m_total[event->type()];
            ++m_byClass[qMakePair(int(event->type()), QString::fromLatin1(object->metaObject()->className()))];
            if(event->type() == QEvent::DynamicPropertyChange) {
                auto* propertyEvent = static_cast<QDynamicPropertyChangeEvent*>(event);
                ++m_properties[QString::fromLatin1(object->metaObject()->className()) + QStringLiteral(".") + QString::fromLatin1(propertyEvent->propertyName())];
            }
            break;
        default:
            break;
        }
        return false;
    }

private:
    static QString eventName(int type)
    {
        switch(type) {
        case QEvent::Polish: return QStringLiteral("Polish");
        case QEvent::PolishRequest: return QStringLiteral("PolishRequest");
        case QEvent::FontChange: return QStringLiteral("FontChange");
        case QEvent::PaletteChange: return QStringLiteral("PaletteChange");
        case QEvent::StyleChange: return QStringLiteral("StyleChange");
        case QEvent::LayoutRequest: return QStringLiteral("LayoutRequest");
        case QEvent::DynamicPropertyChange: return QStringLiteral("DynamicPropertyChange");
        case QEvent::ParentChange: return QStringLiteral("ParentChange");
        case QEvent::Show: return QStringLiteral("Show");
        case QEvent::Hide: return QStringLiteral("Hide");
        case QEvent::Resize: return QStringLiteral("Resize");
        case QEvent::UpdateRequest: return QStringLiteral("UpdateRequest");
        case QEvent::Paint: return QStringLiteral("Paint");
        default: return QString::number(type);
        }
    }

    static QString eventsLine(const QHash<int, qint64>& events)
    {
        QStringList parts;
        for(auto it = events.cbegin(); it != events.cend(); ++it) {
            parts.append(QStringLiteral("%1=%2").arg(eventName(it.key())).arg(it.value()));
        }
        parts.sort();
        return parts.join(QStringLiteral(" "));
    }

    static QString widgetsSummary()
    {
        const auto widgets = qApp->allWidgets();
        qint32 hidden = 0;
        qint32 polished = 0;
        qint32 ownStyleSheet = 0;
        for(auto* w : widgets) {
            if(!w->isVisible()) {
                ++hidden;
            }
            if(w->testAttribute(Qt::WA_WState_Polished)) {
                ++polished;
            }
            if(!w->styleSheet().isEmpty()) {
                ++ownStyleSheet;
            }
        }
        return QStringLiteral("widgets=%1 hidden=%2 polished=%3 ownStyleSheet=%4")
            .arg(widgets.size()).arg(hidden).arg(polished).arg(ownStyleSheet);
    }

    void write()
    {
        QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/style_profile.log"));
        if(!file.open(QFile::Append | QFile::Text)) {
            return;
        }
        QTextStream out(&file);
        qint64 total = 0;
        for(const auto& segment : qAsConst(m_segments)) {
            total += segment.Nsecs;
        }
        out << "=== " << m_stage << " " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
        out << "before: " << m_header << "\n";
        out << "after:  " << widgetsSummary() << "\n";
        out << "total: " << total / 1000000 << " ms\n";
        out << "stages:\n";
        for(const auto& segment : qAsConst(m_segments)) {
            out << "  " << segment.Name << ": " << segment.Nsecs / 1000000 << " ms | " << eventsLine(segment.Events) << "\n";
        }
        out << "events: " << eventsLine(m_total) << "\n";
        QVector<QPair<qint64, QString>> rows;
        for(auto it = m_byClass.cbegin(); it != m_byClass.cend(); ++it) {
            rows.append(qMakePair(it.value(), eventName(it.key().first) + QStringLiteral(" ") + it.key().second));
        }
        std::sort(rows.begin(), rows.end(), [](const QPair<qint64, QString>& a, const QPair<qint64, QString>& b) { return a.first > b.first; });
        out << "top event/class:\n";
        for(qint32 i = 0; i < rows.size() && i < 40; ++i) {
            out << "  " << rows.at(i).first << " " << rows.at(i).second << "\n";
        }
        QVector<QPair<qint64, QString>> properties;
        for(auto it = m_properties.cbegin(); it != m_properties.cend(); ++it) {
            properties.append(qMakePair(it.value(), it.key()));
        }
        std::sort(properties.begin(), properties.end(), [](const QPair<qint64, QString>& a, const QPair<qint64, QString>& b) { return a.first > b.first; });
        out << "top dynamic properties:\n";
        for(qint32 i = 0; i < properties.size() && i < 30; ++i) {
            out << "  " << properties.at(i).first << " " << properties.at(i).second << "\n";
        }
        out << "\n";
    }

private:
    QString m_stage;
    QString m_header;
    QElapsedTimer m_timer;
    qint64 m_lastMark;
    QVector<Segment> m_segments;
    QHash<int, qint64> m_segmentEvents;
    QHash<int, qint64> m_total;
    QHash<QPair<int, QString>, qint64> m_byClass;
    QHash<QString, qint64> m_properties;
};

#endif // STYLEPROFILER_H
