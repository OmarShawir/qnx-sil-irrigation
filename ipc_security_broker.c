/* ipc_security_broker.c  (Member 3)
 * QNX native IPC server: name_attach + MsgReceive/MsgReply.
 * Enforces security (token + checksum), routes telemetry, forwards pump
 * commands to actuator_ctrl, handles _PULSE_CODE_DISCONNECT.              */
#include "common.h"
#include <sys/dispatch.h>

typedef union {
    uint16_t       type;
    irr_msg_t          m;
    struct _pulse  pulse;
} rbuf_t;

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0); set_prio(PRIO_BROKER);

    name_attach_t *att = name_attach(NULL, BROKER_NAME, 0);
    if (!att) { perror("name_attach"); return 1; }
    printf("[broker] up, channel %d, prio %d\n", att->chid, PRIO_BROKER);

    int act = -1;
    uint32_t accepted = 0, rejected = 0, pump_cmds = 0;
    float soil = 0, temp = 0, hum = 0;

    for (;;) {
        rbuf_t buf;
        struct _msg_info info;
        int rcvid = MsgReceive(att->chid, &buf, sizeof buf, &info);
        if (rcvid == -1) { perror("MsgReceive"); continue; }

        if (rcvid == 0) {                       /* pulse */
            if (buf.pulse.code == _PULSE_CODE_DISCONNECT) {
                ConnectDetach(buf.pulse.scoid); /* client went away */
                printf("[broker] client disconnected (scoid %d)\n", buf.pulse.scoid);
            }
            continue;
        }

        irr_reply_t r;
        memset(&r, 0, sizeof r);

        int ok = (info.msglen >= (int)sizeof(irr_msg_t)) && msg_valid(&buf.m) &&
                 (buf.m.type == MSG_SENSOR || buf.m.type == MSG_STATS_REQ);
        if (!ok) {
            rejected++;
            r.status = -1;
            printf("[broker] REJECTED message (bad token/checksum/type) total=%u\n", rejected);
        } else if (buf.m.type == MSG_SENSOR) {
            accepted++;
            soil = buf.m.soil; temp = buf.m.temp; hum = buf.m.hum;
            r.seq = buf.m.seq;
            if (soil < PUMP_ON_BELOW) {
                if (act < 0) act = name_open(ACTUATOR_NAME, 0);
                if (act >= 0) {
                    irr_msg_t c = buf.m;
                    c.type = MSG_PUMP_CMD;
                    c.token = AUTH_TOKEN;
                    msg_seal(&c);
                    irr_reply_t ar;
                    if (MsgSend(act, &c, sizeof c, &ar, sizeof ar) != -1) {
                        pump_cmds++;
                        r.status = 1;
                    }
                }
            }
        } else {                                /* MSG_STATS_REQ */
            accepted++;
        }
        r.soil = soil; r.temp = temp; r.hum = hum;
        r.accepted = accepted; r.rejected = rejected; r.pump_cmds = pump_cmds;
        MsgReply(rcvid, EOK, &r, sizeof r);
    }
    return 0;
}
