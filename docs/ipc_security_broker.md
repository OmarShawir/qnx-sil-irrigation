# ipc_security_broker (Member 3: QNX IPC and Security Gateway)

Owner: Maged Abdulsalam Ali Murshed Al-Shami

## Role
QNX native IPC server (name_attach, MsgReceive, MsgReply). It validates every message
(authentication token plus FNV-1a checksum), rejects forged ones, forwards pump
commands to actuator_ctrl, answers telemetry requests, and handles
_PULSE_CODE_DISCONNECT when clients leave.

## Real-time parameters (simulation-scaled)
| Parameter | Value |
|---|---|
| Period Ti | event-driven (one message per sensor sample, 100 ms) |
| Deadline Di | 50 ms (shares the end-to-end deadline with the actuator) |
| Priority Pi | 45 (SCHED_FIFO) |
| Cost Ci | sensor round trip 6-16 us when no pump command; about 1.1 ms when it forwards to the actuator |

## Security measures
- Authentication: token must equal the shared value.
- Integrity: checksum over the whole message header and payload.
- Result: 12 forged messages injected by the fault-injection harness, all rejected (status -1).

## QNX mechanisms
name_attach, MsgReceive, MsgReply, MsgSend (to actuator), pulse handling with
ConnectDetach on _PULSE_CODE_DISCONNECT.
