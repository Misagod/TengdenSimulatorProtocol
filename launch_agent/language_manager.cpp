#include <QCoreApplication>
#include <QLocale>
#include <QSettings>
#include <launch_agent/language_manager.hpp>

namespace TengdenSimulator::LaunchAgent {
namespace {
const auto LanguageSetting = QStringLiteral("Appearance/language");
const auto System = QStringLiteral("system");
const auto Chinese = QStringLiteral("zh_CN");
const auto English = QStringLiteral("en");
}  // namespace

LanguageManager::LanguageManager(QObject* parent)
    : QObject(parent)
{
    const QSettings settings(QCoreApplication::organizationName(),
                             QCoreApplication::applicationName());
    m_currentLanguage = settings.value(LanguageSetting, System).toString();
    if (m_currentLanguage != System && m_currentLanguage != Chinese
        && m_currentLanguage != English)
        m_currentLanguage = System;
    applyTranslator();
}

QString LanguageManager::currentLanguage() const
{
    return m_currentLanguage;
}

int LanguageManager::revision() const
{
    return m_revision;
}

void LanguageManager::setLanguage(const QString& language)
{
    if ((language != System && language != Chinese && language != English)
        || language == m_currentLanguage)
        return;
    m_currentLanguage = language;
    QSettings settings(QCoreApplication::organizationName(),
                       QCoreApplication::applicationName());
    settings.setValue(LanguageSetting, m_currentLanguage);
    settings.sync();
    applyTranslator();
    ++m_revision;
    emit languageApplied();
    emit currentLanguageChanged();
}

void LanguageManager::applyTranslator()
{
    if (m_translatorInstalled)
    {
        QCoreApplication::removeTranslator(&m_translator);
        m_translatorInstalled = false;
    }
    const bool useChinese
        = m_currentLanguage == Chinese
          || (m_currentLanguage == System
              && QLocale::system().language() == QLocale::Chinese);
    if (useChinese
        && m_translator.load(QStringLiteral(":/i18n/launch_agent_zh_CN.qm")))
        m_translatorInstalled
            = QCoreApplication::installTranslator(&m_translator);
}

}  // namespace TengdenSimulator::LaunchAgent
