# Tengden Simulator Protocol and Launch Agent

This repository builds the bidirectional DataRelay plugin
`builtin.tengden-simulator` and the Windows desktop application
`tengden_launch_agent.exe`. The plugin validates training-control requests,
builds a catalog of every participating aircraft, coordinates software startup
on every participating host, and routes later commands to the correct aircraft.

The Tengden aircraft-simulator multicast wire format is isolated behind the
`IAircraftMessageEncoder` interface and `AircraftEncoderRegistry`. Training
start and end coordinate Agents without emitting aircraft-simulator
datagrams. The simulation engine has a separate fixed initialization message
and multicast channel.

## Protocol configuration

```json
{
  "downloadTimeoutMs": 10000,
  "maxScenarioArchiveBytes": 67108864,
  "maxScenarioXmlBytes": 4194304,
  "agentAckTimeoutMs": 3000,
  "agentRetryDelayMs": 1000,
  "agentHeartbeatIntervalMs": 3000,
  "agentOfflineAfterMs": 10000,
  "maxAgentFrameBytes": 1048576,
  "maxConcurrentTrainings": 16
}
```

For a `state=1` publication, `scenario.url` must be an absolute HTTP or HTTPS
URL. The plugin downloads the ZIP, locates the unique `scenario.xml`, and
builds a complete aircraft catalog. Every request `planes[]` entry must match
exactly one scenario `<airplane>` by hexadecimal `typeCode + planeCode`.
Published plane IDs and combined aircraft codes must be unique. Prefixes, case,
and leading zeroes do not affect matching; extra non-participating scenario
aircraft are allowed.

All participating planes' `seats[].hosts[].soft[]` entries and the unique
`engineSeat.hosts[].soft[]` entries become launch tasks. Tasks are grouped into
one batch per host for each training. A host and its software may be shared by
different trainings; each training receives an independent process instance
identified by its launch command ID. Every host must have a live Agent session.
The plugin first asks every Agent to validate and reserve its complete batch,
then sends commit only after all prepare acknowledgements succeed. Rejection or
timeout cancels every target batch and rolls the publication back.

Every engine-seat software task appends the training context to its configured
`paras`: `--training-id <trainId> --scenario-url "<scenario.url>"`. Aircraft
seat software keeps its configured arguments unchanged.

Commands carrying `airplaneId` are routed to that exact plane in the active
training. Weather, interference, tag, virtual-troop, time and ordinary training
control commands are broadcast to all participating aircraft. Encoding is
atomic: if any target lacks an encoder or rejects the command, no simulator
datagram is emitted. Successful datagrams include `trainId`, `planeId`,
`typeCode` and `planeCode` in DataRelay metadata.

Version 0.6.0 removes the old plugin-level `typeCode` and `planeCode`
configuration fields. Remove them from existing rule configurations before
upgrading; aircraft identity now comes exclusively from the publication and
scenario catalog.

One Protocol instance can maintain multiple trainings concurrently. State,
scenario downloads, Agent coordination and software reporting are isolated by
`trainId`. Different trainings may launch the same software ID and executable
path on the same host without sharing a process. `maxConcurrentTrainings` defaults to 16 and
accepts values from 1 through 256.

## DataRelay session setup

The rule boundary must contain exactly these labeled channels:

- One `builtin.udp` channel with `{ "role": "tengden-simulator" }`.
- One multicast `builtin.udp` channel with
  `{ "role": "simulation-engine" }`.
- One `builtin.udp` channel with `{ "role": "environment-control" }` for
  environment-directing messages.
- One `builtin.tcp` server channel with `{ "role": "launch-agent" }`.
- One `builtin.tcp` client channel with
  `{ "role": "training-center-status" }`.
- One `builtin.udp` channel that receives simulator telemetry with
  `{ "role": "tengden-telemetry" }`.

Configure the TCP server to listen on the address and port used by the Agents.
Allow that inbound TCP port through the Windows firewall on the DataRelay
host. The v2 protocol uses plaintext TCP and is intended only for an isolated,
trusted training network.

Configure the status client channel with the training control center TCP
server address and port. After a training is committed, each software whose
publication entry has `reportFlag="1"` is considered online only while its
Agent reports `running`. The plugin sends one compact JSON object per online
software immediately and then every three seconds, terminated by `\n`:

```json
{"trainId":123,"planeId":1001,"seatId":2001,"softId":4001}
```

Status-channel disconnections do not fail a publication. Messages are neither
queued nor replayed while disconnected; current online software is reported
again on subsequent intervals after the DataRelay client channel reconnects.

The plugin accepts canonical topics `/trainControl`, `/sendWeather`,
`/sendEMI`, `/showTagControl`, `/sendVirtualTroops`, `/sendTime`, and
`/sendEmergency`. Topics are exact and case-sensitive. Requests receive a JSON
response through their DataRelay completion handle; Events are processed
without an upstream response.

When an active training receives `state=2`, the plugin sends the fixed
14-byte ASCII payload `Initialization` once to the `simulation-engine`
multicast channel. This engine message is independent of the per-aircraft
simulator protocol and is not duplicated when a training has multiple planes.

Aircraft encoders select a logical output channel for every encoded payload.
The registry resolves that selection through the active rule's channel
bindings, so simulator and environment-control messages can use different
DataRelay channels while retaining atomic encoding and a single control
response.

## Launch Agent deployment

Install the generated `bin/tengden_launch_agent.exe` and its deployed Qt
runtime. The installed configuration is located at
`config/launch-agent.json`, relative to the installation root. Set the numeric
host ID to the corresponding `hosts[].id` in training publications:

```json
{
  "hostId": 3001,
  "serverHost": "192.168.1.10",
  "serverPort": 19001,
  "connectTimeoutMs": 5000,
  "maxFrameBytes": 1048576,
  "maxConcurrentLaunches": 16
}
```

Run or double-click the Agent in the logged-in training user's desktop session
so that started software can display its UI. No command-line arguments are
required; a missing or invalid fixed configuration file is reported in a
startup dialog.

The Agent requests administrator privileges through Windows UAC before it
connects to the server. Approve the prompt or enter administrator credentials.
Cancelling the prompt stops startup. Programs launched by the Agent inherit
its elevated privileges. Use a trusted server and restrict write access to the
Agent configuration and the programs it launches.

The Agent opens an MD3 status window showing the Protocol connection and every
currently managed software instance. Closing the window keeps the Agent running
in the Windows notification area; use the tray icon to reopen it or open the
log directory. Selecting Exit asks for confirmation and then stops every
managed process before terminating the Agent.

Daily logs are written to the user's local application-data directory under
`Tengden/tengden_launch_agent/logs`. Log files are named
`launch-agent-YYYY-MM-DD.log`, and files that are 14 days old are removed at
startup. The Agent does not require or attach to a console.

Use the **Launch at startup** option in the Agent settings to register it for
the current Windows user. The Agent writes only that user's startup registry
entry; it does not run as a Windows service. The same UAC prompt can appear at
sign-in. If you enter credentials for another account, the Agent's logs and
startup setting belong to that administrator account. Permit outbound TCP access to the
configured server. After a disconnect or connection failure, the Agent retries
every one second. It performs a versioned handshake and sends heartbeats every
three seconds after the server accepts the session.

The Agent accepts Windows `.exe` paths only. It can run multiple independent
launch batches concurrently, including separate instances of the same software.
Invalid tasks and duplicate software IDs or paths within one batch are rejected.
`maxConcurrentLaunches` defaults to 16 and
accepts values from 1 through 256. Each batch is cancelled independently by
its launch command ID. Processes are created suspended with an independent
console, assigned to a Windows Job Object with `KILL_ON_JOB_CLOSE`, and then
resumed. Exiting or terminating the Agent also terminates every process it
launched; merely closing the status window does not.

## TCP wire protocol

Each message is framed as `TLA1`, followed by a four-byte big-endian JSON
length and compact UTF-8 JSON. The default maximum JSON payload is 1 MiB.
The shared `agent_protocol` library handles fragmented and coalesced TCP data.
Commands carry UUID message IDs, session IDs, UTC expiry timestamps, and are
idempotent for the Agent process lifetime.

## Build and test

Requirements are CMake 3.24+, a C++17 Windows x64 compiler, Qt 6.9 Core,
Network, Quick, Quick Controls, Widgets and Test, DataRelaySdk 3.x API 4 / ABI
7, and the installed md3 QML package.

```powershell
cmake --preset windows-msvc-debug `
  -DDataRelaySdk_DIR=D:/path/to/lib/cmake/DataRelaySdk `
  -DMD3_ROOT=D:/path/to/md3 `
  -DCMAKE_PREFIX_PATH=D:/path/to/Qt/6.9.3/msvc2022_64
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug
```

## Release packages

Configure, build and package both Windows deliverables in one command:

```powershell
cmake --workflow --preset windows-msvc-pack
```

The command writes these versioned artifacts and their `.sha256` checksum
files to `build/windows-msvc-release/packages/`:

- `TengdenSimulatorProtocol-<version>-Windows-<arch>.zip` contains only
  `bin/plugins/datarelay/tengden_simulator_protocol.dll`. Extract it over the
  Data Relay Studio installation root. Data Relay Studio supplies the SDK and
  Qt runtime used by the plugin.
- `TengdenLaunchAgent-<version>-Windows-<arch>-Setup.exe` is an all-users NSIS
  installer. It requires administrator approval, installs under Program Files
  and creates a Start menu shortcut. The installed Agent requests administrator
  privileges on startup.

On the first Agent installation, the installer copies
`config/launch-agent.example.json` to `config/launch-agent.json`. Edit the live
file for the target host. Later installs and upgrades do not overwrite it, and
uninstalling the Agent leaves it in place. The uninstaller removes the startup
entry for the Windows user running the uninstall; startup entries belonging to
other user profiles are intentionally not modified.

Only `Release`, `RelWithDebInfo` and `MinSizeRel` builds may be packaged. A
Debug packaging attempt fails with an explanatory error. For an already built
Release tree, the equivalent commands are:

```powershell
cmake --build build/windows-msvc-release --target pack --config Release
# Or package without rebuilding:
cpack --preset windows-msvc-release
```

The plugin and Agent version is `0.8.0`. Agent TCP protocol version 3 uses
two-phase prepare/commit launch coordination and keeps
training, aircraft and seat identity inside Protocol; Agent messages identify
software batches by `launchCommandId`. An accepted training `state=5`
request cancels every launch command recorded for the active training and only
completes after all online Agents acknowledge that their managed processes
have stopped. Software restart commands remain reserved for a later extension
of the same connection protocol.
