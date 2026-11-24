#pragma once

#include <QObject>
#include <QTranslator>

namespace TengdenSimulator::LaunchAgent {

class LanguageManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString currentLanguage READ currentLanguage NOTIFY
                   currentLanguageChanged)
    Q_PROPERTY(int revision READ revision NOTIFY currentLanguageChanged)

public:
    explicit LanguageManager(QObject* parent = nullptr);

    QString currentLanguage() const;
    int revision() const;

    Q_INVOKABLE void setLanguage(const QString& language);

signals:
    void languageApplied();
    void currentLanguageChanged();

private:
    void applyTranslator();

    QString m_currentLanguage;
    int m_revision = 0;
    QTranslator m_translator;
    bool m_translatorInstalled = false;
};

}  // namespace TengdenSimulator::LaunchAgent
