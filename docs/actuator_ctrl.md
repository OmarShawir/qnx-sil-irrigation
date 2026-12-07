# actuator_ctrl (Member 2: Hard Real-Time Actuator and Safety)

Owner: Hosam Sayed Abdelaziz Eltalib

## Role
Hard real-time server that executes the pump command sent by the broker. Runs at
the highest SCHED_FIFO priority, logs latency and execution time (WCET) per command.

## Real-time parameters (simulation-scaled)
| Parameter | Value |
|---|---|
| Period Ti | sporadic, triggered by sensor (min inter-arrival 100 ms) |
| Execution Ci (WCET) | 1045 us (includes 1 ms simulated relay switching) |
| Deadline Di | 50 ms (sensor send to command done) |
| Priority Pi | 50 (SCHED_FIFO, highest) |

## Measured results (integrated run, with CPU stress active)
40 commands: average latency 1021 us, maximum 1115 us, WCET 1045 us, deadline misses 0.

## Concurrency problem: priority inversion
Low (prio 10) holds a mutex, medium (prio 30) hogs the CPU, high (prio 50) needs the mutex.
| Run | High thread blocked | Deadline 100 ms |
|---|---|---|
| Baseline (PTHREAD_PRIO_NONE) | 340.6 ms | MISSED |
| Fixed (PTHREAD_PRIO_INHERIT) | 40.5 ms | MET |

## Commands
    ./actuator_ctrl run
    ./actuator_ctrl pi_baseline
    ./actuator_ctrl pi_fixed
