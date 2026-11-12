#include <QXmlStreamReader>
#include <scenario/scenario_parser.hpp>

namespace TengdenSimulator {
namespace {

bool parseAirplane(QXmlStreamReader* reader,
                   ScenarioAirplane* airplane,
                   QString* error)
{
    while (!reader->atEnd())
    {
        const auto token = reader->readNext();
        if (token == QXmlStreamReader::EndElement
            && reader->name().compare(QStringLiteral("airplane"),
                                      Qt::CaseInsensitive)
                   == 0)
            break;
        if (token != QXmlStreamReader::StartElement) continue;

        const auto name = reader->name().toString();
        if (name.compare(QStringLiteral("typeCode"), Qt::CaseInsensitive) == 0)
            airplane->rawTypeCode
                = reader->readElementText(QXmlStreamReader::ErrorOnUnexpectedElement)
                      .trimmed();
        else if (name.compare(QStringLiteral("planeCode"),
                              Qt::CaseInsensitive)
                 == 0)
            airplane->rawPlaneCode
                = reader->readElementText(QXmlStreamReader::ErrorOnUnexpectedElement)
                      .trimmed();
        else if (name.compare(QStringLiteral("name"), Qt::CaseInsensitive) == 0)
            airplane->name
                = reader->readElementText(QXmlStreamReader::ErrorOnUnexpectedElement)
                      .trimmed();
        else
            reader->skipCurrentElement();
    }

    if (reader->hasError()) return false;
    if (!parseHexCode(airplane->rawTypeCode, &airplane->code.typeCode)
        || !parseHexCode(airplane->rawPlaneCode, &airplane->code.planeCode))
    {
        if (error)
            *error = QStringLiteral(
                "Every airplane must contain valid hexadecimal typeCode and planeCode");
        return false;
    }
    return true;
}

}  // namespace

bool parseScenarioAirplanes(const QByteArray& xml,
                            QList<ScenarioAirplane>* airplanes,
                            QString* error)
{
    if (!airplanes) return false;
    airplanes->clear();
    QXmlStreamReader reader(xml);
    while (!reader.atEnd())
    {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::DTD)
        {
            if (error)
                *error = QStringLiteral("scenario.xml must not contain a DTD");
            return false;
        }
        if (token != QXmlStreamReader::StartElement
            || reader.name().compare(QStringLiteral("airplane"),
                                     Qt::CaseInsensitive)
                   != 0)
            continue;
        ScenarioAirplane airplane;
        if (!parseAirplane(&reader, &airplane, error))
        {
            if (error && error->isEmpty()) *error = reader.errorString();
            return false;
        }
        airplanes->append(std::move(airplane));
    }
    if (reader.hasError())
    {
        if (error) *error = reader.errorString();
        return false;
    }
    return true;
}

bool selectScenarioAirplane(const QList<ScenarioAirplane>& airplanes,
                            const AircraftCode& wanted,
                            ScenarioAirplane* selected,
                            QString* error)
{
    QList<const ScenarioAirplane*> matches;
    for (const auto& airplane : airplanes)
        if (airplane.code == wanted) matches.append(&airplane);
    if (matches.size() != 1)
    {
        if (error)
            *error = matches.isEmpty()
                         ? QStringLiteral(
                               "scenario.xml does not contain the configured airplane")
                         : QStringLiteral(
                               "scenario.xml contains multiple configured airplanes");
        return false;
    }
    if (selected) *selected = *matches.constFirst();
    return true;
}

}  // namespace TengdenSimulator
