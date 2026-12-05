/* sensor_node.c  (Member 1)
 * Modes:
 *   run [N]         periodic sensor (timer_create + pulse), noise/fault
 *                   injection, context-aware filter, MsgSend to broker.
 *   race_baseline   RACE CONDITION demo: shared ring buffer, NO lock.
 *   race_fixed      same workload protected by pthread_mutex_t.            */
#include "common.h"
#include <math.h>
#include <sys/dispatch.h>

/* ------------------- race condition demo ------------------- */
#define RING_N 4096
#define PUSHES_PER_THREAD 200000

typedef struct { int src; int n; } sample_t;
static sample_t ring[RING_N];
static volatile uint32_t head = 0;
static pthread_mutex_t ring_mtx = PTHREAD_MUTEX_INITIALIZER;
static int use_mutex = 0;

static void *producer(void *arg)
{
    int src = (int)(intptr_t)arg;
    for (int i = 0; i < PUSHES_PER_THREAD; i++) {
        if (use_mutex) pthread_mutex_lock(&ring_mtx);
        uint32_t h = head;                       /* read index          */
        volatile int k;
        for (k = 0; k < 10; k++) ;               /* widen the window    */
        ring[h % RING_N].src = src;
        ring[h % RING_N].n = i;
        head = h + 1;                            /* write index         */
        if (use_mutex) pthread_mutex_unlock(&ring_mtx);
    }
    return NULL;
}

static void race_demo(int with_mutex)
{
    use_mutex = with_mutex;
    head = 0;
    pthread_t a, b;
    uint64_t t = now_ns();
    pthread_create(&a, NULL, producer, (void *)(intptr_t)1);   /* soil sensor */
    pthread_create(&b, NULL, producer, (void *)(intptr_t)2);   /* temp sensor */
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    uint64_t dt = now_ns() - t;
    uint32_t expected = 2u * PUSHES_PER_THREAD;
    printf("[race] mode=%s\n", with_mutex ? "FIXED (mutex)" : "BASELINE (no lock)");
    printf("[race] expected pushes = %u, ring head = %u, LOST = %u (%.2f%%)\n",
           expected, head, expected - head, 100.0 * (expected - head) / expected);
    printf("[race] elapsed = %.2f ms\n", dt / 1e6);
}

/* ------------------- periodic sensor ------------------- */
static float frand(void) { return (float)rand() / (float)RAND_MAX; }

static int run_sensor(int nsamples)
{
    int broker;
    while ((broker = name_open(BROKER_NAME, 0)) == -1) {
        fprintf(stderr, "[sensor] waiting for broker...\n");
        sleep(1);
    }

    int chid = ChannelCreate(0);
    int self = ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);
    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, self, SIGEV_PULSE_PRIO_INHERIT, _PULSE_CODE_MINAVAIL, 0);
    timer_t tid;
    if (timer_create(CLOCK_MONOTONIC, &ev, &tid) == -1) { perror("timer_create"); return 1; }
    struct itimerspec its;
    memset(&its, 0, sizeof its);
    its.it_value.tv_nsec = SENSOR_PERIOD_MS * 1000000L;
    its.it_interval = its.it_value;
    timer_settime(tid, 0, &its, NULL);
    set_prio(PRIO_SENSOR);

    FILE *log = fopen("/data/sensor_log.csv", "w");
    if (log) fprintf(log, "seq,raw,filtered,rtt_us,status\n");

    float soil = 60.0f, prev = 60.0f, temp = 26.0f, hum = 55.0f;
    int pump_on = 0, faults = 0;
    uint16_t seq = 0;

    for (int i = 0; i < nsamples; i++) {
        struct _pulse p;
        if (MsgReceivePulse(chid, &p, sizeof p, NULL) == -1) { perror("MsgReceivePulse"); break; }

        soil += pump_on ? 4.0f : -0.8f;          /* drying vs irrigating */
        soil += (frand() - 0.5f) * 1.0f;         /* sensor noise         */
        if (soil < 0) soil = 0;
        if (soil > 100) soil = 100;
        temp += (frand() - 0.5f) * 0.2f;
        hum  += (frand() - 0.5f) * 0.4f;

        float raw = soil;
        if ((i + 1) % 37 == 0) raw = 100.0f + frand();   /* injected fault */
        float val = raw;
        if (fabsf(raw - prev) > 25.0f) { val = prev; faults++; }  /* context filter */
        prev = val;

        irr_msg_t m;
        memset(&m, 0, sizeof m);
        m.type = MSG_SENSOR;
        m.seq = ++seq;
        m.token = AUTH_TOKEN;
        m.t_sent_ns = now_ns();
        m.soil = val; m.temp = temp; m.hum = hum;
        msg_seal(&m);

        irr_reply_t r;
        uint64_t t1 = now_ns();
        if (MsgSend(broker, &m, sizeof m, &r, sizeof r) == -1) { perror("MsgSend"); continue; }
        uint64_t rtt = now_ns() - t1;
        pump_on = (r.status == 1);

        if (log) fprintf(log, "%u,%.2f,%.2f,%llu,%d\n", seq, raw, val,
                         (unsigned long long)(rtt / 1000), r.status);
        if (seq % 10 == 0)
            printf("[sensor] seq=%u soil=%.1f pump=%d rtt=%llu us faults_filtered=%d\n",
                   seq, val, pump_on, (unsigned long long)(rtt / 1000), faults);
    }
    if (log) fclose(log);
    timer_delete(tid);
    printf("[sensor] finished, %d injected faults filtered\n", faults);
    return 0;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "run";
    if (!strcmp(mode, "race_baseline")) { race_demo(0); return 0; }
    if (!strcmp(mode, "race_fixed"))    { race_demo(1); return 0; }
    return run_sensor(argc > 2 ? atoi(argv[2]) : 300);
}
