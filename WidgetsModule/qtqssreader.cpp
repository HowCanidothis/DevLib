#include "qtqssreader.h"

#include <QFile>
#include <QFileInfo>

#include <QApplication>
#include <QRegularExpression>

#include <SharedModule/External/external.hpp>

#include "WidgetsModule/Utils/styleprofiler.h" // TEMPORARY

QtQSSReader::QtQSSReader()
{

}

QtQSSReader::~QtQSSReader()
{

}

void QtQSSReader::SetEnableObserver(bool enable)
{
    if(enable) {
        if(_observer == nullptr) {
            _observer = new QtObserver(500, ThreadHandlerNoCheckMainLowPriority);
        }
    } else {
        _observer = nullptr;
    }
}

void QtQSSReader::Install(const QString& mainQSSFile)
{
    _fileName = mainQSSFile;

    auto styleProfiler = std::make_shared<StyleProfiler>(QStringLiteral("QtQSSReader::Install")); // TEMPORARY
    auto allWidgets = qApp->allWidgets();
    for(auto* w : allWidgets) {
        w->setUpdatesEnabled(false);
    }
    styleProfiler->Mark(QStringLiteral("updates off"));
    qApp->setStyleSheet(QString());
    styleProfiler->Mark(QStringLiteral("reset qss"));
    const QString css = ReadAll();
    styleProfiler->Mark(QStringLiteral("read qss files"));
    qApp->setStyleSheet(css);
    styleProfiler->Mark(QStringLiteral("apply qss"));
    for(auto* w : allWidgets) {
        w->setUpdatesEnabled(true);
    }
    styleProfiler->Mark(QStringLiteral("updates on"));
    // TEMPORARY: the report includes the deferred layout and paint events of the event loop.
    ThreadsBase::DoMain(CDL, [styleProfiler]{ styleProfiler->Mark(QStringLiteral("deferred events (layout, paint)")); }, Qt::LowEventPriority);
}

QString QtQSSReader::ReadAll()
{        
    if(_observer) {
        _observer->Clear();
        _observer->AddFileObserver(_fileName, [this]{
            ThreadsBase::DoMain(CONNECTION_DEBUG_LOCATION,[this]{
                Install(_fileName);
            });
        });
    }

    QByteArray result;
    QFileInfo fi(_fileName);
    QFile file(fi.absoluteFilePath());
    if(file.open(QFile::ReadOnly)) {
        QByteArray importsFile = file.readAll();
        thread_local static QRegularExpression rePal(R"((@c[\d\w_\.]+):([^;]+))");
        thread_local static QRegularExpression reResources(R"(@resource[\d\w_\.]*:([^;]+))");
        thread_local static QRegularExpression re("@import url\\(\"([^\\)]*)\"\\);");
        thread_local static QRegularExpression reColors(R"((@c[\d\w_\.]+))");
        QHash<Name, QString> colors;
        QRegularExpressionMatchIterator it;
        importsFile.replace("@temp", SharedSettings::GetInstance().PathSettings.TempDir.absolutePath().toUtf8());
        it = rePal.globalMatch(importsFile, 0);
        while(it.hasNext()) {
            auto next = it.next();
            colors.insert(Name(next.captured(1)), next.captured(2));
        }
        // The match offsets are in characters of the decoded text: the text is cut as QString, not as UTF-8 bytes
        // (cut as bytes, every non-ASCII character shifted the rest of the file and broke the style sheet after it).
        auto applyConstants = [&colors](QByteArray& result, const QByteArray& fileContentUtf8) {
            const QString fileContent = QString::fromUtf8(fileContentUtf8);
            QString text;
            text.reserve(fileContent.size());
            auto colorsIt = reColors.globalMatch(fileContent);
            qint32 prev = 0;
            while(colorsIt.hasNext()) {
                auto match = colorsIt.next();
                text += fileContent.midRef(prev, match.capturedStart() - prev);
                auto foundColorsIt = colors.constFind(Name(match.captured(1)));
                if(foundColorsIt != colors.constEnd()) {
                    text += foundColorsIt.value();
                } else {
                    qDebug() << QString("Can't find %1 color").arg(match.captured(1));
                    text += QStringLiteral("red");
                }
                prev = match.capturedEnd();
            }
            text += fileContent.midRef(prev);
            result += text.toUtf8();
            return result;
        };
        it = reResources.globalMatch(importsFile, 0);
        while(it.hasNext()) {
            QDir dir(it.next().captured(1));
            for(const QString& s : dir.entryList()) {
                auto newFileName = SharedSettings::GetInstance().PathSettings.TempDir.absoluteFilePath(s);
                QFile templateFile(dir.absoluteFilePath(s));
                QFile newFile(newFileName);
                if(templateFile.open(QFile::ReadOnly) && newFile.open(QFile::WriteOnly)) {
                    auto fileContent = templateFile.readAll();
                    QByteArray newFileContent;
                    applyConstants(newFileContent, fileContent);
                    newFile.write(newFileContent);
                }
            }
        }
        it = re.globalMatch(importsFile, 0);
        while (it.hasNext()) {
            QString qssFileName = it.next().captured(1);
            QFile qssFile(fi.absolutePath() + "/" + qssFileName);
            if(qssFile.open(QFile::ReadOnly)) {
                if(_observer) {
                    _observer->AddFileObserver(fi.absolutePath(), qssFileName, [this]{
                        Install(_fileName);
                    });
                }
                auto fileContent = qssFile.readAll();
                applyConstants(result, fileContent);
            } else {
                qCWarning(LC_SYSTEM) << "No such file" << qssFileName;
            }
        }
    } else {
        qCWarning(LC_SYSTEM) << file.errorString() << fi.absoluteFilePath();
    }
    return result;
}
