# Build all four QNX modules for x86_64.
# Usage: source ~/qnx800/qnxsdp-env.sh && make      (make clean to remove binaries)
CC     = qcc -Vgcc_ntox86_64
CFLAGS = -Wall -O2
BINS   = sensor_node actuator_ctrl ipc_security_broker telemetry_client

all: $(BINS)
	@echo "build OK"

sensor_node: sensor_node.c common.h
	$(CC) $(CFLAGS) -o $@ $< -lm

actuator_ctrl: actuator_ctrl.c common.h
	$(CC) $(CFLAGS) -o $@ $<

ipc_security_broker: ipc_security_broker.c common.h
	$(CC) $(CFLAGS) -o $@ $<

telemetry_client: telemetry_client.c common.h
	$(CC) $(CFLAGS) -o $@ $< -lsocket

clean:
	rm -f $(BINS)

.PHONY: all clean
