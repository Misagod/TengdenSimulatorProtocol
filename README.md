# Tengden Simulator Protocol Plugin

Tengden Simulator Protocol is a standalone, one-way DataRelay protocol plugin.
It accepts the training control center's HTTP requests, validates their JSON
payloads, and will translate them to the Tengden simulator multicast protocol.

The downstream multicast wire format has not yet been supplied. The current
version therefore returns HTTP 501 for every otherwise valid request and never
emits placeholder datagrams. The only downstream protocol TODO is isolated in
`core/multicast_encoder.cpp`.

## Supported HTTP endpoints

- `POST /trainControl`
- `POST /sendWeather`
- `POST /sendEMI`
- `POST /showTagControl`
- `POST /sendVirtualTroops`
- `POST /sendTime`
- `POST /sendEmergency`

Requests must use `Content-Type: application/json`. Unknown fields are ignored,
while documented required fields, types, conditional fields, ranges, point
counts, and nested training configuration are validated.

## DataRelay session setup

Use an HTTP server channel on the left side of a one-way rule and a UDP
multicast channel on the right side. Give the UDP channel this label:

```json
{ "role": "tengden-simulator" }
```

The UDP channel owns multicast address, port, interface, TTL, and loopback
configuration. The protocol requires exactly one `builtin.udp` channel with
that role in its rule boundary.

## Requirements

- CMake 3.24 or newer
- A C++17 compiler
- Qt 6.9 with Core and Test (for tests)
- DataRelaySdk 3.x, API version 4 and ABI version 7

## Configure, build, and test

```powershell
cmake --preset windows-msvc-debug `
  -DDataRelaySdk_DIR=D:/path/to/lib/cmake/DataRelaySdk `
  -DCMAKE_PREFIX_PATH=D:/path/to/Qt/6.9.3/msvc2022_64
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug
```

The plugin ID is `builtin.tengden-simulator`, its initial version is `0.1.0`,
and it declares itself as a non-bidirectional protocol plugin.
