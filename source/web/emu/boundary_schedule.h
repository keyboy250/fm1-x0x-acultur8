/* Worklet prototype. phase is the last pulse observed since an accepted Start.
 * The first pulse is zero. One main/audio thread owns this state. */
#include <stdint.h>

enum bs_result { BS_IDLE, BS_PENDING, BS_APPLIED, BS_STOP, BS_CONTINUE,
    BS_RESTART, BS_SOURCE, BS_POSITION, BS_PROJECT, BS_LOCKS, BS_BUSY };
typedef struct {
    uint32_t ticket, epoch, clock, due, applied_tick;
    uint8_t anchored, seen, phase, remaining, result;
} bs_schedule;

static void bs_cancel(bs_schedule *s,enum bs_result why)
{
    if(s->result==BS_PENDING){s->result=why;s->remaining=0;}
}
static void bs_transport(bs_schedule *s,int playing,int from_top)
{
    bs_cancel(s,!playing?BS_STOP:from_top?BS_RESTART:BS_CONTINUE);
    s->anchored=playing && from_top;
    s->phase=s->seen=0;
}
static void bs_position_changed(bs_schedule *s)
{
    bs_cancel(s,BS_POSITION);
    s->anchored=0;
}
static int bs_arm(bs_schedule *s,unsigned spacing,uint32_t epoch,uint32_t clock)
{
    if(!s->anchored || !s->seen || (spacing!=24 && spacing!=96) ||
       s->result==BS_PENDING || s->ticket==UINT32_MAX ||
       epoch==UINT32_MAX || clock==UINT32_MAX || epoch!=s->epoch || clock!=s->clock)return 0;
    s->remaining=spacing-s->phase%spacing;
    s->due=(s->phase+s->remaining)%96u;s->applied_tick=UINT32_MAX;
    s->result=BS_PENDING;s->ticket++;
    return 1;
}
static void bs_check(bs_schedule *s,uint32_t epoch,uint32_t clock)
{
    if(s->seen && (epoch!=s->epoch || clock!=s->clock)){
        bs_cancel(s,BS_SOURCE);
        s->anchored=0;
    }
}
static void bs_pulse(bs_schedule *s,uint32_t epoch,uint32_t clock,
                     enum bs_result (*publish)(void))
{
    if(!s->anchored)return;
    bs_check(s,epoch,clock);
    if(!s->anchored)return;
    if(!s->seen){s->epoch=epoch;s->clock=clock;}
    s->phase=s->seen?(s->phase+1)%96u:0;s->seen=1;
    if(s->result!=BS_PENDING || --s->remaining)return;
    /* A refusal is terminal as well. No retry on a later bar. */
    s->result=BS_BUSY;
    enum bs_result rc=publish();
    s->result=rc;
    if(rc==BS_APPLIED)s->applied_tick=s->phase;
}
