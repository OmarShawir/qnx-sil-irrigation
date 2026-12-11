# Multitasking design and timing

## Processes and priorities (SCHED_FIFO)

| Process | Priority | Role |
|---|---|---|
| actuator_ctrl | 50 | Switches the pump. Hard deadline. |
| ipc_security_broker | 45 | Checks token and checksum, forwards valid pump commands. |
| sensor_node | 40 | Reads soil data every 100 ms, driven by a timer pulse. |
| telemetry_client | 10 | Polls the broker and sends JSON over UDP to the host. |

The stress threads started by `telemetry_client --stress` run at priority 20.
They are below the sensor, broker and actuator, so they cannot delay the pump.

Data flows sensor -> broker -> actuator. Telemetry only reads statistics from the broker.
All processes talk through QNX message passing (name_attach, MsgSend, MsgReceive, MsgReply) and pulses.

## Timing requirements

| Task | Requirement | How the code does it |
|---|---|---|
| sensor_node | period T = 100 ms | timer_create with a pulse event |
| actuator_ctrl | deadline D = 50 ms, from sensor send to pump command done | CLOCK_MONOTONIC timestamp in each message; latency and misses logged to actuator_log.csv |
| telemetry_client | period T = 500 ms | lowest priority, polls the broker |

## Baseline versus fix

Each experiment runs twice with one change and reports one number.

| Experiment | Baseline | Fix | Number compared |
|---|---|---|---|
| Race condition | `./sensor_node race_baseline` (no lock) | `./sensor_node race_fixed` (mutex) | lost pushes out of 400000 |
| Priority inversion | `./actuator_ctrl pi_baseline` (PTHREAD_PRIO_NONE) | `./actuator_ctrl pi_fixed` (PTHREAD_PRIO_INHERIT) | time the priority-50 thread is blocked, against a 100 ms deadline |

Both run on one CPU (pinned to core 0), so the threads really compete.
