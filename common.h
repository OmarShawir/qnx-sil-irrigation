/* common.h - shared definitions for the Secure Irrigation SIL system (QNX 8.0)
 * Messages, security (token + checksum), timing helpers, priorities.      */
#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>
#include <sys/iomsg.h>      /* _IO_MAX */
#include <sys/neutrino.h>

#ifndef EOK
#define EOK 0
#endif

#define BROKER_NAME    "irrig_broker"
#define ACTUATOR_NAME  "irrig_actuator"
#define AUTH_TOKEN     0xC0FFEE42u

/* message types must be above _IO_MAX on name_attach() channels */
#define MSG_BASE       (_IO_MAX + 1)
#define MSG_SENSOR     (MSG_BASE + 1)
#define MSG_PUMP_CMD   (MSG_BASE + 2)
#define MSG_STATS_REQ  (MSG_BASE + 3)

/* ---- real-time parameters (Ti, Ci, Di, Pi) - simulation-scaled ---- */
#define PRIO_ACTUATOR        50    /* highest: hard real-time cut-off     */
#define PRIO_BROKER          45    /* security gateway                    */
#define PRIO_SENSOR          40    /* periodic producer                   */
#define PRIO_TELEMETRY       10    /* lowest: analytics / host bridge     */

#define SENSOR_PERIOD_MS     100   /* T  of sensor_node                   */
#define ACTUATOR_DEADLINE_MS 50    /* D  sensor send -> pump cmd done     */
#define TELEMETRY_PERIOD_MS  500   /* T  of telemetry_client              */
#define PUMP_ON_BELOW        30.0f /* soil moisture threshold (%)         */

typedef struct {
    uint16_t type;
    uint16_t seq;
    uint32_t token;        /* authentication token                        */
    uint64_t t_sent_ns;    /* CLOCK_MONOTONIC timestamp at sensor         */
    float    soil, temp, hum;
    uint32_t checksum;     /* integrity: FNV-1a over all bytes above      */
} irr_msg_t;

typedef struct {
    int32_t  status;       /* 0 ok, 1 ok+pump on, -1 rejected             */
    uint32_t seq;
    float    soil, temp, hum;
    uint32_t accepted, rejected, pump_cmds;
} irr_reply_t;

static inline uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static inline uint32_t msg_checksum(const irr_msg_t *m)
{
    const uint8_t *p = (const uint8_t *)m;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < offsetof(irr_msg_t, checksum); i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}
static inline void msg_seal(irr_msg_t *m)        { m->checksum = msg_checksum(m); }
static inline int  msg_valid(const irr_msg_t *m) { return m->token == AUTH_TOKEN && m->checksum == msg_checksum(m); }

static inline int set_prio(int prio)
{
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

/* burn CPU time of THIS thread (not wall time), so preemption is not counted */
static inline void burn_cpu_ms(int ms)
{
    struct timespec a, b;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &a);
    uint64_t start = (uint64_t)a.tv_sec * 1000000000ull + a.tv_nsec;
    uint64_t want  = (uint64_t)ms * 1000000ull;
    for (;;) {
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &b);
        uint64_t cur = (uint64_t)b.tv_sec * 1000000000ull + b.tv_nsec;
        if (cur - start >= want) break;
    }
}
#endif
