#include <QXmlStreamReader>
#include <cmath>
#include <scenario/scenario_parser.hpp>

namespace TengdenSimulator {
namespace {

bool readDouble(QXmlStreamReader* reader,
                const QString& field,
                std::optional<double>* output,
                QString* error)
{
    const auto text
        = reader->readElementText(QXmlStreamReader::ErrorOnUnexpectedElement)
              .trimmed();
    bool ok = false;
    const auto value = text.toDouble(&ok);
    if (!ok || !std::isfinite(value))
    {
        if (error)
            *error = QStringLiteral("airplane.%1 must be a finite number")
                         .arg(field);
        return false;
    }
    *output = value;
    return true;
}

bool readInteger(QXmlStreamReader* reader,
                 const QString& field,
                 std::optional<qint64>* output,
                 QString* error)
{
    const auto text
        = reader->readElementText(QXmlStreamReader::ErrorOnUnexpectedElement)
              .trimmed();
    bool ok = false;
    const auto value = text.toLongLong(&ok, 10);
    if (!ok)
    {
        if (error)
            *error = QStringLiteral("airplane.%1 must be an integer").arg(field);
        return false;
    }
    *output = value;
    return true;
}

bool readHexCode(QXmlStreamReader* reader,
                 const QString& field,
                 std::optional<quint32>* output,
                 QString* error)
{
    const auto text
        = reader->readElementText(QXmlStreamReader::ErrorOnUnexpectedElement)
              .trimmed();
    quint32 value = 0;
    if (!parseHexCode(text, &value))
    {
        if (error)
            *error = QStringLiteral("airplane.%1 must be a hexadecimal code")
                         .arg(field);
        return false;
    }
    *output = value;
    return true;
}

bool parsePosition(QXmlStreamReader* reader,
                   ScenarioAirplane::Position* position,
                   QString* error)
{
    while (!reader->atEnd())
    {
        const auto token = reader->readNext();
        if (token == QXmlStreamReader::EndElement
            && reader->name().compare(QStringLiteral("position"),
                                      Qt::CaseInsensitive)
                   == 0)
            return true;
        if (token != QXmlStreamReader::StartElement)
            continue;

        const auto name = reader->name().toString();
        if (name.compare(QStringLiteral("heading"), Qt::CaseInsensitive) == 0)
        {
            if (!readDouble(reader, "position.heading", &position->heading, error))
                return false;
        }
        else if (name.compare(QStringLiteral("longitude"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            if (!readDouble(reader,
                            "position.longitude",
                            &position->longitude,
                            error))
                return false;
        }
        else if (name.compare(QStringLiteral("latitude"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            if (!readDouble(reader,
                            "position.latitude",
                            &position->latitude,
                            error))
                return false;
        }
        else if (name.compare(QStringLiteral("altitude"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            if (!readDouble(reader,
                            "position.altitude",
                            &position->altitude,
                            error))
                return false;
        }
        else
        {
            reader->skipCurrentElement();
        }
    }
    return false;
}

bool parseAirportPoint(QXmlStreamReader* reader,
                       const QString& field,
                       ScenarioAirplane::AirportPoint* point,
                       QString* error)
{
    if (field.endsWith(QStringLiteral("Lon"), Qt::CaseInsensitive))
        return readDouble(reader, field, &point->longitude, error);
    if (field.endsWith(QStringLiteral("Lat"), Qt::CaseInsensitive))
        return readDouble(reader, field, &point->latitude, error);
    return readDouble(reader, field, &point->altitude, error);
}

bool parseAirport(QXmlStreamReader* reader,
                  const QString& elementName,
                  ScenarioAirplane::Airport* airport,
                  QString* error)
{
    while (!reader->atEnd())
    {
        const auto token = reader->readNext();
        if (token == QXmlStreamReader::EndElement
            && reader->name().compare(elementName, Qt::CaseInsensitive) == 0)
            return true;
        if (token != QXmlStreamReader::StartElement)
            continue;

        const auto name = reader->name().toString();
        if (name.compare(QStringLiteral("guid"), Qt::CaseInsensitive) == 0)
        {
            if (!readInteger(reader,
                             elementName + ".guid",
                             &airport->guid,
                             error))
                return false;
        }
        else if (name.compare(QStringLiteral("name"), Qt::CaseInsensitive) == 0)
        {
            airport->name
                = reader
                      ->readElementText(
                          QXmlStreamReader::ErrorOnUnexpectedElement)
                      .trimmed();
        }
        else
        {
            ScenarioAirplane::AirportPoint* point = nullptr;
            if (name.startsWith(QStringLiteral("a0"), Qt::CaseInsensitive))
                point = &airport->approach0;
            else if (name.startsWith(QStringLiteral("a1"),
                                     Qt::CaseInsensitive))
                point = &airport->approach1;
            else if (name.startsWith(QStringLiteral("a2"),
                                     Qt::CaseInsensitive))
                point = &airport->approach2;
            else if (name.startsWith(QStringLiteral("d0"),
                                     Qt::CaseInsensitive))
                point = &airport->departure0;
            else if (name.startsWith(QStringLiteral("d1"),
                                     Qt::CaseInsensitive))
                point = &airport->departure1;
            else if (name.startsWith(QStringLiteral("d2"),
                                     Qt::CaseInsensitive))
                point = &airport->departure2;

            const auto isCoordinate
                = name.endsWith(QStringLiteral("Lon"), Qt::CaseInsensitive)
                  || name.endsWith(QStringLiteral("Lat"), Qt::CaseInsensitive)
                  || name.endsWith(QStringLiteral("Alt"), Qt::CaseInsensitive);
            if (point && isCoordinate)
            {
                if (!parseAirportPoint(reader,
                                       elementName + "." + name,
                                       point,
                                       error))
                    return false;
            }
            else
            {
                reader->skipCurrentElement();
            }
        }
    }
    return false;
}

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
        else if (name.compare(QStringLiteral("initialOilVolume"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            if (!readDouble(reader,
                            "initialOilVolume",
                            &airplane->initialOilVolume,
                            error))
                return false;
        }
        else if (name.compare(QStringLiteral("position"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            ScenarioAirplane::Position position;
            if (!parsePosition(reader, &position, error))
                return false;
            airplane->position = position;
        }
        else if (name.compare(QStringLiteral("weapon1A"),
                              Qt::CaseInsensitive)
                     == 0
                 || name.compare(QStringLiteral("weapon1B"),
                                 Qt::CaseInsensitive)
                        == 0
                 || name.compare(QStringLiteral("weapon2A"),
                                 Qt::CaseInsensitive)
                        == 0
                 || name.compare(QStringLiteral("weapon2B"),
                                 Qt::CaseInsensitive)
                        == 0
                 || name.compare(QStringLiteral("weapon3A"),
                                 Qt::CaseInsensitive)
                        == 0
                 || name.compare(QStringLiteral("weapon3B"),
                                 Qt::CaseInsensitive)
                        == 0
                 || name.compare(QStringLiteral("weapon4A"),
                                 Qt::CaseInsensitive)
                        == 0
                 || name.compare(QStringLiteral("weapon4B"),
                                 Qt::CaseInsensitive)
                        == 0)
        {
            std::optional<quint32>* weapon = nullptr;
            if (name.compare(QStringLiteral("weapon1A"), Qt::CaseInsensitive)
                == 0)
                weapon = &airplane->weapon1A;
            else if (name.compare(QStringLiteral("weapon1B"),
                                  Qt::CaseInsensitive)
                     == 0)
                weapon = &airplane->weapon1B;
            else if (name.compare(QStringLiteral("weapon2A"),
                                  Qt::CaseInsensitive)
                     == 0)
                weapon = &airplane->weapon2A;
            else if (name.compare(QStringLiteral("weapon2B"),
                                  Qt::CaseInsensitive)
                     == 0)
                weapon = &airplane->weapon2B;
            else if (name.compare(QStringLiteral("weapon3A"),
                                  Qt::CaseInsensitive)
                     == 0)
                weapon = &airplane->weapon3A;
            else if (name.compare(QStringLiteral("weapon3B"),
                                  Qt::CaseInsensitive)
                     == 0)
                weapon = &airplane->weapon3B;
            else if (name.compare(QStringLiteral("weapon4A"),
                                  Qt::CaseInsensitive)
                     == 0)
                weapon = &airplane->weapon4A;
            else
                weapon = &airplane->weapon4B;
            if (!readHexCode(reader, name, weapon, error))
                return false;
        }
        else if (name.compare(QStringLiteral("takeOffAirport"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            ScenarioAirplane::Airport airport;
            if (!parseAirport(reader, name, &airport, error))
                return false;
            airplane->takeOffAirport = airport;
        }
        else if (name.compare(QStringLiteral("landAirport"),
                              Qt::CaseInsensitive)
                 == 0)
        {
            ScenarioAirplane::Airport airport;
            if (!parseAirport(reader, name, &airport, error))
                return false;
            airplane->landAirport = airport;
        }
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
