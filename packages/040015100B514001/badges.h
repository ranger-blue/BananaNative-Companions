#pragma once
#include "courses.h"
#include "../../common/pictures.h"
#include "badge_ids.h"

enum { BADGES=sizeof badges/sizeof *badges };

static bool owned(const Progress *p,int i) { return p->badges>>badges[i].id&1; }
static int found(const Progress *p) {
    int n=0;
    for (int i=0;i<BADGES;i++) n+=owned(p,i);
    return n;
}
// The next badge still to find after this one, or -1 when all are there.
static int next_badge(const Progress *p,int from) {
    for (int j=1;j<=BADGES;j++) if (!owned(p,(from+j)%BADGES)) return (from+j)%BADGES;
    return -1;
}
// A flower for a badge without a readable icon.
enum { DRAWN=200 };
static void flower(uint8_t *rgba) {
    for (int y=0;y<DRAWN;y++) for (int x=0;x<DRAWN;x++) {
        float px=x-99.5f,py=y-99.5f,petal=-1e9f;
        for (int i=0;i<6;i++) petal=fmaxf(petal,38-hypotf(px-52*cosf(i*1.0472f),py-52*sinf(i*1.0472f)));
        float centre=34-hypotf(px,py),edge=fmaxf(petal,centre);
        uint32_t c=centre>0?0xfffbed:petal>7?0xf28c28:0xb4501e;
        uint8_t *p=rgba+4*(y*DRAWN+x);
        p[0]=c>>16; p[1]=c>>8; p[2]=c;
        p[3]=255*fminf(1,fmaxf(0,edge+.5f));
    }
}
// A badge still to find keeps its shape in one pale colour.
static void fade(uint8_t *rgba,size_t n) {
    for (size_t i=0;i+4<=n;i+=4) {
        int light=(rgba[i]*3+rgba[i+1]*6+rgba[i+2])/10;
        rgba[i]=120+light*100/255;
        rgba[i+1]=152+light*85/255;
        rgba[i+2]=158+light*80/255;
        rgba[i+3]=rgba[i+3]*3/4;
    }
}
