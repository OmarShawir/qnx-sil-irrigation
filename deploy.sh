#!/bin/bash
# usage: ./deploy.sh <TARGET_IP>
IP=${1:-$TARGET_IP}
KEY=~/.ssh/qnx-target
scp -i $KEY sensor_node actuator_ctrl ipc_security_broker telemetry_client run_demo.sh root@$IP:/data/
ssh -i $KEY root@$IP 'chmod +x /data/*'
echo "deployed to $IP"
