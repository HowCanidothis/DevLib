#include "qtqssreader.h"

#include <algorithm>

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QColor>
#include <QDateTime>
#include <QSet>
#include <QVector>

#include <QApplication>
#include <QRegularExpression>

#include <SharedModule/External/external.hpp>

#include "WidgetsModule/Utils/styleprofiler.h" // TEMPORARY
#include "WidgetsModule/Managers/widgetsthememanager.h"

namespace {
// Resource files (svg) get the colors of the theme: QtSvg does not read rgba(), so a translucent color is laid over the
// card surface (icons and the logo are drawn on it or on a background close to it).
bool parseQssColor(const QString& value, qint32& r, qint32& g, qint32& b, double& a)
{
    thread_local static QRegularExpression reRgb(R"(^\s*rgba?\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*(?:,\s*([\d.]+)\s*)?\)\s*$)");
    auto match = reRgb.match(value);
    if(match.hasMatch()) {
        r = match.captured(1).toInt(); g = match.captured(2).toInt(); b = match.captured(3).toInt();
        a = match.captured(4).isEmpty() ? 1.0 : match.captured(4).toDouble();
        return true;
    }
    QColor color(value.trimmed());
    if(!color.isValid()) {
        return false;
    }
    r = color.red(); g = color.green(); b = color.blue(); a = color.alphaF();
    return true;
}

QString opaqueForSvg(const QString& text, const QString& surface)
{
    thread_local static QRegularExpression reRgba(R"(rgba\(\s*\d+\s*,\s*\d+\s*,\s*\d+\s*,\s*[\d.]+\s*\))");
    qint32 sr = 0, sg = 0, sb = 0; double sa = 1.0;
    if(!parseQssColor(surface, sr, sg, sb, sa)) {
        return text;
    }
    QString result;
    qint32 prev = 0;
    auto it = reRgba.globalMatch(text);
    while(it.hasNext()) {
        auto match = it.next();
        result += text.midRef(prev, match.capturedStart() - prev);
        qint32 r = 0, g = 0, b = 0; double a = 1.0;
        parseQssColor(match.captured(0), r, g, b, a);
        auto mix = [a](qint32 c, qint32 s) { return qRound(c * a + s * (1.0 - a)); };
        result += QColor(mix(r, sr), mix(g, sg), mix(b, sb)).name();
        prev = match.capturedEnd();
    }
    result += text.midRef(prev);
    return result;
}

// Once per process: style_<hash> folders of other color sets that were not written for a day. The temp folder is
// shared by the running instances, and a running instance rewrites the files of its folder on every apply
void removeStaleResourceFolders(const QDir& tempDir, const QString& currentFolder)
{
    static bool removed = false;
    if(removed) {
        return;
    }
    removed = true;
    const auto expired = QDateTime::currentDateTime().addDays(-1);
    for(const auto& folder : tempDir.entryInfoList({ QStringLiteral("style_*") }, QDir::Dirs | QDir::NoDotAndDotDot)) {
        if(folder.fileName() == currentFolder) {
            continue;
        }
        QDir dir(folder.absoluteFilePath());
        QDateTime lastWritten = folder.lastModified();
        for(const auto& file : dir.entryInfoList(QDir::Files)) {
            lastWritten = std::max(lastWritten, file.lastModified());
        }
        if(lastWritten < expired) {
            dir.removeRecursively();
        }
    }
}
}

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
    WidgetsThemeManager::GetInstance().styleApplied();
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
        // @temp is the folder of the resource files of this set of colors: Qt caches images by path, files rewritten
        // in place keep the colors of the previous theme
        static const QString tempPlaceholder = QStringLiteral("<qss-temp-dir>");
        importsFile.replace("@temp", tempPlaceholder.toUtf8());
        it = rePal.globalMatch(importsFile, 0);
        while(it.hasNext()) {
            auto next = it.next();
            colors.insert(Name(next.captured(1)), next.captured(2));
        }
        // Theme tokens (@cTheme.*, @cAppearance.*) over the variables of the file, then the variables that refer
        // to other variables (@cbg.2: @cTheme.widget;) get their values
        WidgetsThemeManager::GetInstance().fillQSSVariables(colors);
        for(qint32 pass = 0; pass < 8; ++pass) {
            bool changed = false;
            for(auto colorIt = colors.begin(); colorIt != colors.end(); ++colorIt) {
                if(!colorIt.value().contains(QStringLiteral("@c"))) {
                    continue;
                }
                QString value;
                const QString& source = colorIt.value();
                auto refIt = reColors.globalMatch(source);
                qint32 prev = 0;
                while(refIt.hasNext()) {
                    auto match = refIt.next();
                    value += source.midRef(prev, match.capturedStart() - prev);
                    auto foundIt = colors.constFind(Name(match.captured(1)));
                    value += foundIt != colors.constEnd() && foundIt.key() != colorIt.key() ? foundIt.value().trimmed() : match.captured(1);
                    prev = match.capturedEnd();
                }
                value += source.midRef(prev);
                if(value != source) {
                    colorIt.value() = value;
                    changed = true;
                }
            }
            if(!changed) {
                break;
            }
        }
        // The resource templates are read before the folder name: it hashes only the variables they use (and the
        // surface of opaqueForSvg). The px settings of Appearance (radius, gap, grid brightness) do not change the
        // files, so a slider drag keeps one folder instead of creating a new one for every value
        struct ResourceTemplate
        {
            QString FileName;
            QByteArray Content;
        };
        QVector<ResourceTemplate> resourceTemplates;
        QSet<QString> usedVariables;
        usedVariables.insert(QStringLiteral("@cTheme.surface"));
        it = reResources.globalMatch(importsFile, 0);
        while(it.hasNext()) {
            QDir dir(it.next().captured(1));
            for(const QString& s : dir.entryList(QDir::Files)) {
                QFile templateFile(dir.absoluteFilePath(s));
                if(!templateFile.open(QFile::ReadOnly)) {
                    continue;
                }
                ResourceTemplate resourceTemplate{ s, templateFile.readAll() };
                auto usedIt = reColors.globalMatch(QString::fromUtf8(resourceTemplate.Content));
                while(usedIt.hasNext()) {
                    usedVariables.insert(usedIt.next().captured(1));
                }
                resourceTemplates.append(resourceTemplate);
            }
        }
        QStringList colorsKey;
        for(const auto& variable : usedVariables) {
            colorsKey.append(variable + colors.value(Name(variable)));
        }
        colorsKey.sort();
        const auto& tempDir = SharedSettings::GetInstance().PathSettings.TempDir;
        const QString resourcesFolder = QStringLiteral("style_%1").arg(qHash(colorsKey.join(QChar(';'))), 8, 16, QChar('0'));
        const QString resourcesDir = tempDir.absoluteFilePath(resourcesFolder);
        QDir().mkpath(resourcesDir);
        removeStaleResourceFolders(tempDir, resourcesFolder);
        // WPSCAppearanceStyle (appearance.qss) takes its switch images from the same folder
        WidgetsThemeManager::GetInstance().m_resourcesDir = resourcesDir;
        for(auto& value : colors) {
            value.replace(tempPlaceholder, resourcesDir);
        }
        // The match offsets are in characters of the decoded text: the text is cut as QString, not as UTF-8 bytes
        // (cut as bytes, every non-ASCII character shifted the rest of the file and broke the style sheet after it).
        auto applyConstants = [&colors](QByteArray& result, const QByteArray& fileContentUtf8, const QString& fileName, bool opaque = false) {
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
                    // StylesModule/check_tokens.py finds these in all the files and both modes without the application
                    qCWarning(LC_SYSTEM) << "Style sheet: no token" << match.captured(1) << "in" << fileName;
                    Q_ASSERT_X(false, "QtQSSReader", qPrintable(QStringLiteral("no token %1 in %2").arg(match.captured(1), fileName)));
                    text += QStringLiteral("red");
                }
                prev = match.capturedEnd();
            }
            text += fileContent.midRef(prev);
            if(opaque) {
                text = opaqueForSvg(text, colors.value(Name(QStringLiteral("@cTheme.surface"))));
            }
            result += text.toUtf8();
            return result;
        };
        for(const auto& resourceTemplate : resourceTemplates) {
            const QString& s = resourceTemplate.FileName;
            QByteArray newFileContent;
            applyConstants(newFileContent, resourceTemplate.Content, s, s.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive));
            // The style folder for the style sheet, the temp folder itself for the code that loads them by name
            // (IconsManager "CloseIcon", the about dialog logo, the pin texture)
            for(const QString& newFileName : { QDir(resourcesDir).absoluteFilePath(s), tempDir.absoluteFilePath(s) }) {
                QFile newFile(newFileName);
                if(newFile.open(QFile::WriteOnly)) {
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
                applyConstants(result, fileContent, qssFileName);
            } else {
                qCWarning(LC_SYSTEM) << "No such file" << qssFileName;
            }
        }
    } else {
        qCWarning(LC_SYSTEM) << file.errorString() << fi.absoluteFilePath();
    }
    return result;
}
