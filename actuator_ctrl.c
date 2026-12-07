/* actuator_ctrl.c  (Member 2)
 * Modes:
 *   run             hard real-time actuator server (highest SCHED_FIFO prio),
 *                   logs latency + WCET per command, counts deadline misses.
 *   pi_baseline     PRIORITY INVERSION demo, mutex protocol = PRIO_NONE.
 *   pi_fixed        same, mutex protocol = PTHREAD_PRIO_INHERIT.
 * All pi_* threads are pinned to CPU 0 so inversion can actually occur.     */
#include "common.h"
#include <sys/dispatch.h>

/* ------------------- priority inversion demo ------------------- */
#define LOW_PRIO   10      /* telemetry-like thread, holds the lock   */
#define MED_PRIO   30      /* unrelated CPU hog                       */
#define HIGH_PRIO  50      /* actuator thread, needs the lock         */
#define LOW_HOLD_MS     60
#define HIGH_START_MS   20
#define MED_START_MS    30
#define MED_BURN_MS     300
#define HIGH_DEADLINE_MS 100

static pthread_mutex_t mtx;
static uint64_t t0;
static uint64_t t_low_lock, t_low_unlock, t_high_req, t_high_got, t_med_start, t_med_end;

static void pin_cpu0(void) { ThreadCtl(_NTO_TCTL_RUNMASK, (void *)(uintptr_t)1); }

static void sleep_until_ms(int ms)
{
    uint64_t target = t0 + (uint64_t)ms * 1000000ull;
    struct timespec ts;
    ts.tv_sec = target / 1000000000ull;
    ts.tv_nsec = target % 1000000000ull;
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
}

static void *low_thread(void *a)
{
    (void)a; pin_cpu0();
    pthread_mutex_lock(&mtx);
    t_low_lock = now_ns();
    burn_cpu_ms(LOW_HOLD_MS);                   /* critical section */
    t_low_unlock = now_ns();
    pthread_mutex_unlock(&mtx);
    return NULL;
}
static void *med_thread(void *a)
{
    (void)a; pin_cpu0();
    sleep_until_ms(MED_START_MS);
    t_med_start = now_ns();
    burn_cpu_ms(MED_BURN_MS);
    t_med_end = now_ns();
    return NULL;
}
static void *high_thread(void *a)
{
    (void)a; pin_cpu0();
    sleep_until_ms(HIGH_START_MS);
    t_high_req = now_ns();
    pthread_mutex_lock(&mtx);
    t_high_got = now_ns();
    pthread_mutex_unlock(&mtx);
    return NULL;
}

static pthread_t spawn(void *(*fn)(void *), int prio)
{
    pthread_attr_t at;
    struct sched_param sp;
    pthread_t t;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    pthread_attr_init(&at);
    pthread_attr_setinheritsched(&at, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&at, SCHED_FIFO);
    pthread_attr_setschedparam(&at, &sp);
    pthread_create(&t, &at, fn, NULL);
    return t;
}

static double ms(uint64_t a) { return (a - t0) / 1e6; }

static void pi_demo(int inherit)
{
    pthread_mutexattr_t ma;
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setprotocol(&ma, inherit ? PTHREAD_PRIO_INHERIT : PTHREAD_PRIO_NONE);
    pthread_mutex_init(&mtx, &ma);

    pin_cpu0();
    set_prio(60);                               /* main creates all threads first */
    t0 = now_ns();
    pthread_t l = spawn(low_thread, LOW_PRIO);
    pthread_t m = spawn(med_thread, MED_PRIO);
    pthread_t h = spawn(high_thread, HIGH_PRIO);
    pthread_join(h, NULL); pthread_join(m, NULL); pthread_join(l, NULL);

    double blocked = (t_high_got - t_high_req) / 1e6;
    printf("[pi] mode=%s\n", inherit ? "FIXED (PTHREAD_PRIO_INHERIT)" : "BASELINE (PTHREAD_PRIO_NONE)");
    printf("[pi] low   locked @ %.1f ms, unlocked @ %.1f ms\n", ms(t_low_lock), ms(t_low_unlock));
    printf("[pi] med   running %.1f ms -> %.1f ms\n", ms(t_med_start), ms(t_med_end));
    printf("[pi] high  requested lock @ %.1f ms, got it @ %.1f ms\n", ms(t_high_req), ms(t_high_got));
    printf("[pi] HIGH BLOCKED %.1f ms  (deadline %d ms) -> %s\n",
           blocked, HIGH_DEADLINE_MS, blocked <= HIGH_DEADLINE_MS ? "DEADLINE MET" : "DEADLINE MISSED");
}

/* ------------------- actuator server ------------------- */
static int run_server(void)
{
    name_attach_t *att = name_attach(NULL, ACTUATOR_NAME, 0);
    if (!att) { perror("name_attach"); return 1; }
    setvbuf(stdout, NULL, _IOLBF, 0); set_prio(PRIO_ACTUATOR);
    printf("[actuator] up, prio %d, deadline %d ms\n", PRIO_ACTUATOR, ACTUATOR_DEADLINE_MS);

    FILE *log = fopen("/data/actuator_log.csv", "w");
    if (log) fprintf(log, "seq,latency_us,handle_us,deadline_miss\n");

    unsigned n = 0, miss = 0;
    double sum_lat = 0;
    uint64_t max_lat = 0, max_handle = 0;

    for (;;) {
        union { uint16_t type; irr_msg_t m; struct _pulse pulse; } buf;
        int rcvid = MsgReceive(att->chid, &buf, sizeof buf, NULL);
        if (rcvid == -1) { perror("MsgReceive"); continue; }
        if (rcvid == 0) {
            if (buf.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(buf.pulse.scoid);
            continue;
        }
        irr_reply_t r;
        memset(&r, 0, sizeof r);
        if (buf.m.type != MSG_PUMP_CMD || !msg_valid(&buf.m)) {
            r.status = -1;
            MsgReply(rcvid, EOK, &r, sizeof r);
            continue;
        }
        uint64_t t_in = now_ns();
        burn_cpu_ms(1);                          /* simulated relay/pump switching */
        uint64_t t_out = now_ns();

        uint64_t lat = t_out - buf.m.t_sent_ns;  /* sensor send -> command done */
        uint64_t handle = t_out - t_in;          /* execution time (Ci)         */
        int late = lat > (uint64_t)ACTUATOR_DEADLINE_MS * 1000000ull;
        n++; sum_lat += lat; miss += late;
        if (lat > max_lat) max_lat = lat;
        if (handle > max_handle) max_handle = handle;
        if (log) { fprintf(log, "%u,%llu,%llu,%d\n", buf.m.seq,
                   (unsigned long long)(lat / 1000), (unsigned long long)(handle / 1000), late); fflush(log); }

        r.status = 0; r.seq = buf.m.seq;
        MsgReply(rcvid, EOK, &r, sizeof r);

        if (n % 10 == 0)
            printf("[actuator] n=%u avg_lat=%.0f us max_lat=%llu us WCET=%llu us misses=%u\n",
                   n, sum_lat / n / 1000.0, (unsigned long long)(max_lat / 1000),
                   (unsigned long long)(max_handle / 1000), miss);
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "run";
    if (!strcmp(mode, "pi_baseline")) { pi_demo(0); return 0; }
    if (!strcmp(mode, "pi_fixed"))    { pi_demo(1); return 0; }
    return run_server();
}
