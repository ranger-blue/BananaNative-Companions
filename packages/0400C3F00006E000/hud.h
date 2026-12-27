#pragma once
#include <time.h>

// Only the companion thread follows guest addresses. A pane may disappear
// between the draw and this sample, so recheck its name and parent.
typedef struct {
    uint64_t pane,seen,since;
    float width;
    char name[48];
} Item;
typedef struct {
    Item held[2],incoming;
    uint64_t seen;
    int coins;
} Hud;

static uint64_t milliseconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return now.tv_sec*1000ull+now.tv_nsec/1000000;
}
static uint64_t ref(const duo_host *h,uint64_t p) {
    uint64_t v;
    return p && h->read(h->ctx,p,&v,8)?v:0;
}
static unsigned u32(const duo_host *h,uint64_t p) {
    unsigned v;
    return h->read(h->ctx,p,&v,4)?v:0;
}
static int coins(const duo_host *h,uint64_t box) {
    uint32_t glyphs[32];
    unsigned n=u32(h,box+0x20c),cap=u32(h,box+0x1d8);
    if (!n || n>8 || n>cap || cap>4096 ||
        !h->read(h->ctx,ref(h,box+0x1e0),glyphs,16*n)) return -1;
    int amount=-1;
    for (unsigned i=0;i<n;i++) {
        unsigned code=glyphs[4*i+2]>>11;
        unsigned digit=code>=0xff10?code-0xff10:code-'0';
        if (digit>9) continue;
        if (amount>9) return -1;
        amount=amount<0?digit:amount*10+digit;
    }
    return amount;
}
static int coin_plate(const duo_host *h,uint64_t parent) {
    char name[24];
    if (!parent || !h->read(h->ctx,parent+0xb0,name,sizeof name) || memcmp(name,"N_All_00",9)) return -1;
    uint64_t child=ref(h,parent+0x28);
    for (int i=0;i<24 && child>=8 && child!=parent+0x20;i++) {
        uint64_t p=child-8;
        if (ref(h,p+0x18)!=parent) break;
        float width;
        if (h->read(h->ctx,p+0xb0,name,sizeof name) && !memcmp(name,"T_Num_00",9) &&
            h->read(h->ctx,p+0x50,&width,4) && fabsf(width-100)<6 && (u32(h,p+0x58)&1))
            return coins(h,p);
        child=ref(h,p+0x10);
    }
    return -1;
}
static bool item_name(const char *s) {
    return (!strncmp(s,"IconItem.",9) || !strncmp(s,"IconFoodItem_",13)) &&
        strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.")==strlen(s);
}
static bool item_texture(const duo_host *h,uint64_t p,char *out) {
    uint64_t mat=ref(h,p+0xd8);
    if (!mat) return false;
    unsigned count=u32(h,mat+0x14)&3;
    uint64_t table=ref(h,mat+0x18);
    for (unsigned i=0;table && i<count;i++) {
        uint64_t texture=ref(h,table+16*i+8);
        if (texture<0x48) continue;
        uint64_t brti=ref(h,texture+16);
        uint64_t s=brti && u32(h,brti)==0x49545242?ref(h,brti+0x60)+2:ref(h,texture-0x48);
        if (s<=2 || !h->read(h->ctx,s,out,48) || !memchr(out,0,48)) continue;
        out[strcspn(out,"^")]=0;
        if (item_name(out)) return true;
    }
    return false;
}
static void observe(Hud *hud,const duo_host *h,uint64_t p,uint64_t now) {
    char name[24];
    if (!h->read(h->ctx,p+0xb0,name,sizeof name)) return;
    if (!memcmp(name,"P_Base_0",8) || !memcmp(name,"W_Base_0",8)) {
        int value=coin_plate(h,ref(h,p+0x18));
        if (value>=0) { hud->coins=value; hud->seen=now; }
    } else if (!memcmp(name,"P_PictureIcon_00",17)) {
        float transform[8],size[2];
        Item item={.pane=p,.seen=now};
        if (!h->read(h->ctx,p+0x70,transform,sizeof transform) ||
            !h->read(h->ctx,p+0x50,size,sizeof size) || !item_texture(h,p,item.name)) return;
        item.width=fabsf(transform[0])*size[0]+fabsf(transform[1])*size[1];
        if (transform[7]<-100) hud->incoming=item;
        else {
            Item *a=hud->held;
            int k=a[0].pane==p?0:a[1].pane==p?1:a[0].seen>a[1].seen;
            // During roulette multiple icons can pass through one slot.
            // Wait for a stable texture before reporting a held item.
            Item old=a[k];
            item.since=old.pane==p && now-old.seen<350 && !strcmp(old.name,item.name)?old.since:now;
            a[k]=item;
        }
    }
}
static void show_item(const duo_host *h,const Item *item,const char *key,const char *art,bool live) {
    h->integer(h->ctx,key,live);
    if (live) {
        char path[80];
        snprintf(path,sizeof path,"module:hud_%s",item->name);
        h->string(h->ctx,art,path);
    }
}
static bool settled(const Item *item,uint64_t now) {
    return item->seen && now-item->seen<350 && item->seen-item->since>=180;
}
static void read_hud(Hud *hud,const duo_host *h,uint64_t now) {
    if (!h->get_int) return;
    // Deduplicate repeated draws of a pane before following its child list.
    uint64_t cache[512]={0};
    for (unsigned i=0;i<=2048;i++) {
        uint64_t p=h->get_int(h->ctx,"__ui2d_next",0);
        if (!p) break;
        unsigned index=((p>>4)^(p>>13))&511;
        if (cache[index]==p) continue;
        cache[index]=p;
        observe(hud,h,p,now);
    }
    bool valid=hud->seen && now-hud->seen<550;
    h->integer(h->ctx,"coinVisible",valid);
    if (valid) h->integer(h->ctx,"coins",hud->coins);
    Item *a=hud->held,*b=a+1;
    if (!settled(a,now) || (settled(b,now) && b->width>a->width)) { a=b; b=hud->held; }
    show_item(h,a,"hasItem","firstItem",settled(a,now));
    show_item(h,b,"reserve","secondItem",settled(b,now));
    show_item(h,&hud->incoming,"warning","danger",hud->incoming.seen && now-hud->incoming.seen<=450);
}

// Wall-clock estimate between observed start-line crossings. Pauses where
// the whole field stops and long gaps between samples do not accrue time.
typedef struct {
    uint64_t stamp,clock,elapsed,last,best;
    int lap;
    bool started;
    Point prev[KARTS];
} Timing;
static void advance(Timing *t,const Kart *k,uint64_t now) {
    float progress=k[0].progress;
    if (!isfinite(progress) || progress<0 || progress>=99) {
        uint64_t clock=t->clock;
        memset(t,0,sizeof *t);
        t->clock=clock;
        return;
    }
    int lap=(int)progress+1;
    if (!t->lap) {
        t->started=progress<.03f;
        t->lap=lap;
    }
    bool moving=false;
    for (int i=0;i<KARTS;i++) {
        Point p=k[i].pos;
        moving|=t->prev[i].x!=p.x || t->prev[i].z!=p.z;
        t->prev[i]=p;
    }
    if (t->stamp && now-t->stamp<500 && moving) {
        t->elapsed+=now-t->stamp;
        t->clock+=now-t->stamp;
    }
    t->stamp=now;
    if (lap==t->lap+1) {
        if (t->started && t->elapsed>1000) {
            t->last=t->elapsed;
            if (!t->best || t->last<t->best) t->best=t->last;
        }
        t->started=true;
        t->lap=lap;
        t->elapsed=0;
    }
}
static void split(const duo_host *h,const char *key,uint64_t ms) {
    char value[24];
    snprintf(value,sizeof value,"%u:%02u.%u",(unsigned)(ms/60000),(unsigned)(ms/1000%60),(unsigned)(ms/100%10));
    h->string(h->ctx,key,value);
}
