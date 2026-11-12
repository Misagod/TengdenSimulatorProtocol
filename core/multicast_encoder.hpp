#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <core/control_request.hpp>

namespace TengdenSimulator {

struct EncodeResult
{
    QList<QByteArray> datagrams;
    QString error;
};

class MulticastEncoder final
{
public:
    bool encode(const ControlRequest& request, EncodeResult* result) const;
};

}  // namespace TengdenSimulator
