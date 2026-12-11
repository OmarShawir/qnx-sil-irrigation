# Secure IoT Irrigation - QNX SIL prototype (SCSE 3143)

Software-in-the-loop adaptation of Fathy and Ali, "A Secure IoT-Based Irrigation System for
Precision Agriculture Using the Expeditious Cipher", Sensors 23(4), 2023 (SDG 2), on QNX 8.0.

## Modules / owners
| Process | Member | Role | Priority |
|---|---|---|---|
| sensor_node | 1. Omar Nasreldin Mahgoub Shawir | periodic timer + pulses, noise/fault injection, filter, race demo | 40 |
| actuator_ctrl | 2. Hosam Sayed Abdelaziz Eltalib | SCHED_FIFO 50, WCET log, priority-inversion demo | 50 |
| ipc_security_broker | 3. Maged Abdulsalam Ali Murshed Al-Shami | name_attach / MsgReceive / MsgReply, token + checksum, pulses | 45 |
| telemetry_client | 4. Abdelrahman Zakaria Mohamed Ahmed | name_open / MsgSend, UDP JSON to host, fault injection + CPU stress | 10 |

Per-module notes are in `docs/`. The demo video plan is in `docs/demo_video_script.md`.

## Build and run
    Build (host):   ./build.sh
    Deploy (host):  ./deploy.sh $TARGET_IP
    Run (target):   cd /data && ./run_demo.sh [host_ip]
    Host dashboard: nc -ul 9999

## Concurrency experiments (target)
    ./sensor_node race_baseline     # RACE: lost updates, no lock
    ./sensor_node race_fixed        # fixed with pthread_mutex_t
    ./actuator_ctrl pi_baseline     # PRIORITY INVERSION (PRIO_NONE)
    ./actuator_ctrl pi_fixed        # fixed (PTHREAD_PRIO_INHERIT)

## Results (measured)
| Experiment | Baseline | Fixed / result |
|---|---|---|
| Race condition, 400,000 pushes | 188,643 lost (47.16%) | 0 lost |
| Priority inversion, high thread blocked | 340.6 ms, deadline missed | 40.5 ms, deadline met |
| Actuator latency, CPU stress on | max 1115 us, WCET 1045 us | 0 misses (50 ms deadline) |
| Forged messages | 12 injected | 12 rejected |

Outputs: /data/sensor_log.csv  /data/actuator_log.csv  (copy back to results/ with scp)
