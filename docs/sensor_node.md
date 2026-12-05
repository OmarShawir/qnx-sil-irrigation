# Sensor Node

**Owner:** Omar Nasreldin Mahgoub Shawir  
**Module:** Member 1 — Edge Sensor and Context Awareness

## Overview

`sensor_node` simulates the soil-moisture, temperature, and humidity edge node
for the secure irrigation system, adapted from Fathy and Ali, *Sensors*,
23(4), 2023. It generates periodic readings, injects noise and sensor faults,
filters anomalous values, seals each message with an authentication token and
checksum, and sends it to the broker using QNX message passing.

## Real-time parameters

Values are simulation-scaled.

| Parameter | Value | Description |
|---|---:|---|
| Period (`Ti`) | 100 ms | `CLOCK_MONOTONIC` POSIX timer; releases are delivered as QNX pulses |
| Deadline (`Di`) | 100 ms | A reading should be sent before the next period |
| Priority (`Pi`) | 40 (`SCHED_FIFO`) | Below the actuator (50) and broker (45) |
| Send cost (`Ci`) | Approximately 6–16 us | Measured as `MsgSend` round-trip time when no pump command is issued |

## QNX mechanisms

- `timer_create`, `SIGEV_PULSE_INIT`, and `MsgReceivePulse` provide periodic
  releases.
- `name_open` and `MsgSend` connect the sensor node to the broker.
- The context-aware filter treats a change greater than 25 units as a fault and
  substitutes the previous valid value. In the reported run, 8 injected faults
  were filtered across 300 samples.

## Concurrency experiment: shared ring buffer

Two producer threads (soil and temperature sensors) write to a shared ring
buffer. Without synchronization, both can read the same head index and
overwrite each other's updates.

| Run | Expected pushes | Ring head | Lost updates | Elapsed time |
|---|---:|---:|---:|---:|
| Baseline (no lock) | 400,000 | 211,357 | 188,643 (47.16%) | 9.01 ms |
| Fixed (`pthread_mutex_t`) | 400,000 | 400,000 | 0 (0.00%) | 96.68 ms |

The mutex prevents lost updates, at the cost of a run approximately 10 times
slower in this measurement.

## Usage

```sh
./sensor_node race_baseline
./sensor_node race_fixed
./sensor_node run 300
```
