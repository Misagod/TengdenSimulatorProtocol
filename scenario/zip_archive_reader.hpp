#pragma once

#include <QByteArray>
#include <QString>

namespace TengdenSimulator {

bool extractScenarioXml(const QByteArray& archive,
                        qsizetype maxXmlBytes,
                        QByteArray* output,
                        QString* error);

}  // namespace TengdenSimulator
