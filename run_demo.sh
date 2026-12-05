#!/bin/sh
# Runs on the QNX target:  cd /data && ./run_demo.sh [host_ip]
cd /data
HOST=${1:-192.168.122.1}
./ipc_security_broker > broker.out 2>&1 &
sleep 1
./actuator_ctrl run > actuator.out 2>&1 &
sleep 1
./telemetry_client $HOST --inject --stress > telemetry.out 2>&1 &
./sensor_node run 300
sleep 1
slay telemetry_client
slay actuator_ctrl
slay ipc_security_broker
echo "---- actuator ----"; tail -3 actuator.out
echo "---- broker ----";   tail -3 broker.out
echo "---- telemetry ----"; tail -4 telemetry.out
