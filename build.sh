#!/bin/bash
# Build all four modules for QNX 8.0 x86_64.  Run from this directory.
set -e
source ~/qnx800/qnxsdp-env.sh
CC="qcc -Vgcc_ntox86_64"
CFLAGS="-Wall -O2"
$CC $CFLAGS -o sensor_node          sensor_node.c          -lm
$CC $CFLAGS -o actuator_ctrl        actuator_ctrl.c
$CC $CFLAGS -o ipc_security_broker  ipc_security_broker.c
$CC $CFLAGS -o telemetry_client     telemetry_client.c     -lsocket
echo "build OK"
