#pragma once
#include <math.h>
#include <stdint.h>

// Time between two racers. Needs KARTS and a Kart with its progress in laps.
// How long ago one kart was where another is now, from recent samples.
enum { PAST=1200 };
typedef struct { uint64_t when[PAST]; float at[PAST][KARTS]; unsigned next,count; } Past;
static void remember(Past *p,const Kart *k,uint64_t clock) {
    if (p->count && p->when[(p->next+PAST-1)%PAST]==clock) return;
    p->when[p->next]=clock;
    for (int j=0;j<KARTS;j++) p->at[p->next][j]=k[j].progress;
    p->next=(p->next+1)%PAST;
    if (p->count<PAST) p->count++;
}
// Tenths of a second, or -1 when the samples do not reach back far enough.
static int gap(const Past *p,const Kart *k,int ahead,int behind) {
    float mark=k[behind].progress;
    if (!p->count || !isfinite(mark)) return -1;
    unsigned at=(p->next+PAST-1)%PAST;
    uint64_t now=p->when[at];
    if (!(p->at[at][ahead]>mark)) return 0;
    for (unsigned i=1;i<p->count;i++) {
        unsigned old=(at+PAST-1)%PAST;
        float a=p->at[old][ahead],b=p->at[at][ahead];
        if (a<=mark && b>a) {
            float part=(mark-a)/(b-a);
            float when=(float)(p->when[old]-p->when[(p->next+PAST-p->count)%PAST])+part*(float)(p->when[at]-p->when[old]);
            return (int)lroundf(((float)(now-p->when[(p->next+PAST-p->count)%PAST])-when)/100);
        }
        at=old;
    }
    return -1;
}
