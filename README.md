# Secure IoT Irrigation - QNX SIL prototype (SCSE 3143)

Modules / owners (rename to your members)
| Process | Member | Role |
|---|---|---|
| sensor_node | 1 | periodic timer + pulses, noise/fault injection, filter, race demo |
| actuator_ctrl | 2 | SCHED_FIFO 50, WCET log, priority-inversion demo |
| ipc_security_broker | 3 | name_attach / MsgReceive / MsgReply, token + checksum, pulses |
| telemetry_client | 4 | name_open / MsgSend, UDP JSON to host, fault injection + CPU stress |

Build (host):   ./build.sh
Deploy (host):  ./deploy.sh $TARGET_IP
Run (target):   cd /data && ./run_demo.sh
Host dashboard: nc -ul 9999

Concurrency experiments (target)
  ./sensor_node race_baseline     # RACE: lost updates, no lock
  ./sensor_node race_fixed        # fixed with pthread_mutex_t
  ./actuator_ctrl pi_baseline     # PRIORITY INVERSION (PRIO_NONE)
  ./actuator_ctrl pi_fixed        # fixed (PTHREAD_PRIO_INHERIT)

Outputs: /data/sensor_log.csv  /data/actuator_log.csv  (copy back with scp)
