/* telemetry_client.c  (Member 4)
 * Lowest-priority process: polls broker (name_open + MsgSend), forwards JSON
 * over UDP to the host, and hosts the fault-injection harness.
 * usage: telemetry_client [host_ip] [--inject] [--stress] [--rounds N]     */
#include "common.h"
#include <sys/dispatch.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static void *stress_thread(void *a)
{
    (void)a;
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = 20;                     /* above telemetry, below broker/actuator */
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    for (;;) burn_cpu_ms(50);                   /* CPU-load stress */
    return NULL;
}

int main(int argc, char **argv)
{
    const char *host = "192.168.122.1";         /* libvirt host bridge address */
    int inject = 0, stress = 0, rounds = 60;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--inject")) inject = 1;
        else if (!strcmp(argv[i], "--stress")) stress = 1;
        else if (!strcmp(argv[i], "--rounds") && i + 1 < argc) rounds = atoi(argv[++i]);
        else host = argv[i];
    }

    int broker;
    while ((broker = name_open(BROKER_NAME, 0)) == -1) {
        fprintf(stderr, "[telemetry] waiting for broker...\n");
        sleep(1);
    }
    set_prio(PRIO_TELEMETRY);

    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof dst);
    dst.sin_family = AF_INET;
    dst.sin_port = htons(9999);
    inet_pton(AF_INET, host, &dst.sin_addr);

    if (stress) {
        pthread_t t1, t2;
        pthread_create(&t1, NULL, stress_thread, NULL);
        pthread_create(&t2, NULL, stress_thread, NULL);
        printf("[telemetry] CPU stress threads started\n");
    }

    for (int i = 0; i < rounds; i++) {
        irr_msg_t m;
        irr_reply_t r;
        memset(&m, 0, sizeof m);
        m.type = MSG_STATS_REQ;
        m.seq = (uint16_t)i;
        m.token = AUTH_TOKEN;
        m.t_sent_ns = now_ns();
        msg_seal(&m);
        if (MsgSend(broker, &m, sizeof m, &r, sizeof r) != -1) {
            char json[256];
            int n = snprintf(json, sizeof json,
                "{\"t_ms\":%llu,\"soil\":%.1f,\"temp\":%.1f,\"hum\":%.1f,"
                "\"accepted\":%u,\"rejected\":%u,\"pump_cmds\":%u}\n",
                (unsigned long long)(now_ns() / 1000000ull), r.soil, r.temp, r.hum,
                r.accepted, r.rejected, r.pump_cmds);
            sendto(sock, json, n, 0, (struct sockaddr *)&dst, sizeof dst);
            if (i % 5 == 0) printf("[telemetry] %s", json);
        }

        if (inject && i % 5 == 4) {             /* fault injection: forged token */
            irr_msg_t bad = m;
            bad.token = 0xDEADBEEF;
            msg_seal(&bad);
            irr_reply_t br;
            if (MsgSend(broker, &bad, sizeof bad, &br, sizeof br) != -1)
                printf("[telemetry] INJECTED forged message -> broker status=%d (expected -1)\n", br.status);
        }
        struct timespec ts = { 0, TELEMETRY_PERIOD_MS * 1000000L };
        nanosleep(&ts, NULL);
    }
    name_close(broker);
    return 0;
}
