# telemetry_client (Member 4: Analytics and Fault-Injection)

Owner: Abdelrahman Zakaria Mohamed Ahmed

## Role
Lowest-priority process. It polls the broker (name_open plus MsgSend), forwards the
statistics as JSON over UDP to a host dashboard, and hosts the fault-injection and
stress harness.

## Real-time parameters (simulation-scaled)
| Parameter | Value |
|---|---|
| Period Ti | 500 ms |
| Deadline Di | 500 ms |
| Priority Pi | 10 (SCHED_FIFO, lowest) |

## Fault injection and stress tests
- Forged messages (wrong token): 12 injected, all rejected by the broker.
- CPU stress: 2 busy threads at priority 20 during the whole integrated run.
- Isolation result: with stress active, the actuator still showed maximum latency
  1115 us and 0 deadline misses (deadline 50 ms), because priorities 50 and 45 are
  above the stress threads.

## Host bridge
UDP JSON sent to the host on port 9999 (view with: nc -ul 9999).

## Commands
    ./telemetry_client 192.168.122.1 --inject --stress
