// Read-only race telemetry for the 1.9.0 single-player Grand Prix layout.
// See the game note for the two race tables and the observed field offsets.
#include "duo_abi.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { KARTS = 24 };
typedef struct { float x, z; } Point;
#include "course.h"
#ifdef __ANDROID__
#include "art.h"
#include "../../common/pictures.h"
#endif

typedef struct { Point pos; int rank; float progress, fraction; } Kart;
#include "drivers.h"
#include "hud.h"
#include "../../common/gaps.h"

typedef struct {
    unsigned tick,misses,stay,lost;
    uint32_t course;
    Hud hud;
    Timing timing;
    Past past;
    Route route;
    int leg,rival,order[KARTS],trend[2],last[2];
    uint8_t *map,*next;   // pictures of this leg and the one after it
    char title[96];
    bool checked,named,close,guessed;
    Driver drivers[KARTS];
} Race;

static duo_bool accept(const char *id) {
    return id && !strncasecmp(id, "f5d2aabbe31e639e38132f8d23aa5e3d", 32);
}

static void *create(const duo_host *host, const char *json) {
    (void)host;
    (void)json;
    return calloc(1, sizeof(Race));
}

static uint64_t pointer(const duo_host *h, uint64_t addr, unsigned offset) {
    uint64_t v;
    if (!addr || addr > UINT64_MAX - offset || !h->read(h->ctx, addr + offset, &v, sizeof v)) return 0;
    return v >= h->start(h->ctx) && v < h->end(h->ctx) ? v : 0;
}

// Karts that finish together share a rank until the race ends. Give each its
// own place: yours is the one the game shows, the others close up around it.
static void settle(Kart k[KARTS]) {
    int order[KARTS],n=0;
    for (int j=1;j<KARTS;j++) {
        int i=n++;
        for (;i && k[order[i-1]].rank>k[j].rank;i--) order[i]=order[i-1];
        order[i]=j;
    }
    for (int i=0;i<n;i++) k[order[i]].rank=i+(i>=k[0].rank);
}
static int snapshot(const duo_host *h, Kart k[KARTS], unsigned *grid, uint64_t *settings) {
    uint64_t race = pointer(h, h->base, 0x37e24d0);
    uint64_t groups = pointer(h, pointer(h, race, 0xc0), 8);
    uint64_t group = pointer(h, groups, 0);
    uint64_t config = pointer(h, pointer(h, group, 8), 0);
    int count;
    if (!config || !h->read(h->ctx, config + 0xc0, &count, sizeof count) || count != KARTS) return 0;
    *settings=config;
    uint64_t players = pointer(h, pointer(h, h->base, 0x37e4f70), 0xf8);
    if (!players || !h->read(h->ctx, players + 8, grid, sizeof *grid) || *grid >= KARTS) return 0;
    uint64_t rows = pointer(h, pointer(h, race, 0x1d8), 8);
    uint64_t slots[KARTS];
    if (!rows || !h->read(h->ctx, rows, slots, sizeof slots)) return 0;
    unsigned seen = 0, ties = 0;
    for (int j = 0; j < KARTS; ++j) {
        struct Row { float x, y, z; uint8_t unused[0x20];
                     float progress, distance, fraction; uint32_t current, best, rank; } data;
        _Static_assert(offsetof(struct Row, rank) == 0xdc - 0x9c, "race position and rank");
        if (slots[j] < h->start(h->ctx) || slots[j] >= h->end(h->ctx) ||
            !h->read(h->ctx, slots[j] + 0x9c, &data, sizeof data)) return 0;
        if (!isfinite(data.x) || !isfinite(data.z) || fabsf(data.x) > 100000 || fabsf(data.z) > 100000 ||
            data.rank >= KARTS) return 0;
        ties += seen>>data.rank&1;
        seen |= 1u << data.rank;
        k[j] = (Kart){{data.x, data.z}, data.rank, data.progress, data.fraction};
    }
    if (ties > KARTS/2 || rows != pointer(h, pointer(h, race, 0x1d8), 8)) return 0;
    if (ties) settle(k);
    return 1;
}

static void publish(const duo_host *h, const char *prefix, int j, int value) {
    char key[24];
    snprintf(key, sizeof key, "%s%d", prefix, j);
    h->integer(h->ctx, key, value);
}

static void drop_maps(Race *r) {
    free(r->map);
    free(r->next);
    r->map=r->next=NULL;
    r->leg=r->stay=r->lost=0;
    r->route.count=0;
}
static void destroy(void *instance) {
    drop_maps(instance);
    free(instance);
}

// Resolve the tapped rank once. Keep following the same kart through overtakes.
static duo_bool follow(void *p,const char *name,int64_t rank) {
    Race *r=p;
    if (!strcmp(name,"leader")) { r->rival=0; return 1; }
    if (!strcmp(name,"zoom")) { r->close=!r->close; return 1; }
    if (strcmp(name,"follow") || rank<0 || rank>=KARTS || r->misses>=4) return 0;
    int slot=r->order[rank];
    r->rival=slot==r->rival?0:slot;
    return 1;
}

#ifdef __ANDROID__
static duo_bool image(void *instance, const duo_host *h, const char *name, void *target, duo_pixels send) {
    Race *r = instance;
    if (!strcmp(name,"module:coin")) return picture(h,"Layout/Coin_00.Nin_Ounce_NVN2.blarc.zs","Coin_00",target,send);
    if (!strncmp(name,"module:hud_",11) && item_name(name+11))
        return picture(h,"Layout/IconItem_00.Nin_Ounce_NVN2.blarc.zs",name+11,target,send);
    if (!strcmp(name,"module:loading")) return artwork(h,true,target,send);
    if (!strcmp(name,"module:logo")) return artwork(h,false,target,send);
    if (r->named && !strncmp(name,"module:Driver_",14)) {
        for (int i=0;i<KARTS;i++) if (!strcmp(r->drivers[i].asset,name+7)) {
            char path[160];
            snprintf(path,sizeof path,"Layout/CommonCharaIcon_%s.Nin_Ounce_NVN2.bntx.zs",name+7);
            Bytes b=unpack(h,path,1<<20);
            Course c={.width=140,.height=140};
            uint8_t *pixels=texture(b,&c,false);
            free((void *)b.p);
            if (!pixels) return 0;
            send(target,140,140,pixels,140*140*4);
            free(pixels);
            return 1;
        }
    }
    for (int i=0;i<2;i++) {
        const uint8_t *pixels=i?r->next:r->map;
        const Course *c=r->route.maps+r->leg+i;
        if (!pixels || r->leg+i>=r->route.count || strncmp(name,"module:map_",11) || strcmp(name+11,c->id)) continue;
        unsigned side=fmaxf(c->width,c->height);
        send(target,side,side,pixels,side*side*4);
        return 1;
    }
    return 0;
}

const duo_extensions *eden_dsmod_get_extensions(uint32_t version, uint64_t hash) {
    static const duo_extensions ext = {.header={1,sizeof ext,DUO_EXT}, .image=image,.action=follow};
    return version == 1 && hash == DUO_EXT ? &ext : NULL;
}

static void show_map(Race *r,const duo_host *h) {
    char key[COURSE_ID+16];
    snprintf(key,sizeof key,"module:map_%s",r->route.maps[r->leg].id);
    h->string(h->ctx,"course",key);
}
static void next_map(Race *r,const duo_host *h) {
    free(r->next);
    r->next=r->leg+1<r->route.count?track(h,r->route.maps+r->leg+1):NULL;
}
static void load_course(Race *r,const duo_host *h,Point start,uint64_t config) {
    drop_maps(r);
    *r->route.id=*r->title=0;
    Bytes arc=unpack(h,"System/GymlArchive/general_format.Product_190.sarc.zs",16<<20);
    roster(arc,h,config,r->drivers);
    r->named=true;
    Bytes world=unpack(h,"RSDB/BancWorldTransformInfo.Product.190.rstbl.byml.zs",2<<20);
    uint32_t ids[256];
    char id[COURSE_ID];
    unsigned n=h->read(h->ctx,config,ids,sizeof ids)?256:0;
    r->guessed=!named_course(arc,r->course,id);
    if (!r->guessed || find_course(arc,start.x,start.z,ids,n,id)) {
        if (load_route(arc,world,id,&r->route)) r->map=track(h,r->route.maps);
        if (r->map) { show_map(r,h); next_map(r,h); }
        else r->route.count=0;
        size_t size=h->rom(h->ctx,"Mals/USen/MsgMain.msarc",0,NULL,0);
        uint8_t *text=size && size<4<<20?malloc(size):NULL;
        Glossary *g=malloc(sizeof *g);
        if (text && g && h->rom(h->ctx,"Mals/USen/MsgMain.msarc",0,text,size)==size) {
            glossary(g,entry((Bytes){text,size,false},"Course.msbt"));
            course_name(g,id,r->title,sizeof r->title);
        }
        free(text);
        free(g);
        h->log(h->ctx,0,id);
    } else h->log(h->ctx,0,"No matching course at the grid");
    free((void *)arc.p);
    free((void *)world.p);
}
#else
static void show_map(Race *r,const duo_host *h) {}
static void next_map(Race *r,const duo_host *h) { free(r->next); r->next=NULL; }
#endif

static bool on_road(const Course *c,const uint8_t *map,Point p) {
    int side=fmaxf(c->width,c->height);
    int x=(int)((p.x+.5f)*side),y=(int)((p.z+.5f)*side);
    return map && x>=0 && x<side && y>=0 && y<side && map[4*(y*side+x)+3]>40;
}
// Move to the next leg once the player has been on its road for a second.
static void advance_leg(Race *r,const duo_host *h,Point player) {
    const Course *c=r->route.maps+r->leg;
    if (r->leg+1<r->route.count && on_road(c+1,r->next,project(c+1,player))) {
        if (++r->stay<12) return;
        free(r->map);
        r->map=r->next;
        r->next=NULL;
        r->leg++;
        r->lost=0;
        show_map(r,h);
        next_map(r,h);
    } else if (r->guessed) {
        // A course guessed from its grid can be wrong. Drop it once the player
        // has left the picture for ten seconds.
        Point p=project(c,player);
        r->lost=fabsf(p.x)<.6f && fabsf(p.z)<.6f?0:r->lost+1;
        if (r->lost>120) drop_maps(r);
    }
    r->stay=0;
}

// Lap distance is negative on the grid, when the wrapped fraction would
// otherwise make the progress bar look almost full.
static int lap_percent(Kart k) {
    if (!(k.progress>=0 && k.progress<100 && k.fraction>=0 && k.fraction<=1)) return 0;
    return (int)(100*k.fraction);
}
static void text(const duo_host *h,const char *prefix,int j,const char *value) {
    char key[24];
    snprintf(key,sizeof key,"%s%d",prefix,j);
    h->string(h->ctx,key,value);
}
static void seconds(const Race *r,int tenths,bool racing,char out[16]) {
    if (!racing || (tenths<0 && r->past.count<PAST)) strcpy(out,"\xe2\x80\x93");
    else if (tenths<0) strcpy(out,"90s+");
    else snprintf(out,16,"%d.%ds",tenths/10,tenths%10);
}
// 0 is the kart in front, 1 the one behind, 2 the one being followed.
static void card(Race *r,const duo_host *h,const Kart *k,int i,int slot,const int *away) {
    publish(h,"card",i,slot>0);
    if (slot<=0) return;
    const Driver *d=r->drivers+slot;
    char value[80],when[16];
    bool known=r->named && d->asset[0];
    int distance=away[k[slot].rank];
    publish(h,"cardKnown",i,known);
    if (known) { snprintf(value,sizeof value,"module:%s",d->asset); text(h,"cardFace",i,value); }
    snprintf(value,sizeof value,known?"%d  %s":"%d  Kart",k[slot].rank+1,d->label);
    text(h,"cardName",i,value);
    seconds(r,distance,k[0].progress>=0,when);
    text(h,"cardGap",i,when);
    if (i>1) return;
    // Compare with the same kart a moment ago: 1 closing, 2 pulling away.
    int far=distance<0 || distance>999?999:distance,*t=r->trend+i,*last=r->last+i;
    if (*last/1000!=slot) { *t=0; *last=slot*1000+far; }
    else if (abs(far-*last%1000)>2) { *t=far<*last%1000?1:2; *last=slot*1000+far; }
    publish(h,"cardTrend",i,*t);
}

// The app keeps every value until the next one, so faces and gaps would stay on the title card.
static void clear_board(const duo_host *h) {
    h->integer(h->ctx,"live",0);
    h->integer(h->ctx,"rivalOn",0);
    for (int j=0;j<KARTS;j++) publish(h,"on",j,0);
    for (int i=0;i<3;i++) publish(h,"card",i,0);
}

static void sample(void *instance, const duo_host *h) {
    Race *r = instance;
    if (r->tick++ % 5) return;
    Kart k[KARTS];
    unsigned grid;
    uint64_t config;
    if (!snapshot(h, k, &grid, &config)) {
        // The game can swap two ranks during a sample. Discard torn snapshots.
        if (++r->misses == 4) {
            clear_board(h);
            drop_maps(r);
            Hud hud=r->hud;
            bool close=r->close;
            memset(r,0,sizeof *r);
            r->hud=hud;
            r->close=close;
            r->misses=4;
        }
        return;
    }
    r->misses = 0;
    uint64_t now=milliseconds();
    read_hud(&r->hud,h,now);
    advance(&r->timing,k,now);
    remember(&r->past,k,r->timing.clock);
#ifdef __ANDROID__
    // The next race of a Grand Prix can replace the course without a pause.
    uint32_t course=0;
    h->read(h->ctx,config+0x3c,&course,sizeof course);
    if (!r->checked || course!=r->course) {
        r->checked=true;
        r->course=course;
        load_course(r,h,k[0].pos,config);
    }
#endif
    int *order=r->order,rank=k[0].rank;
    for (int j=0;j<KARTS;j++) order[k[j].rank]=j;
    // A rally drops four drivers at every checkpoint. Watch whoever holds the
    // last safe place, or the first driver behind it once you are safe.
    int safe=!strncmp(r->route.id,"LongRally_",10)?KARTS-4*(r->leg+1):0;
    int slot=r->rival?r->rival:order[safe<=0?0:rank<safe?safe:safe-1];
    if (r->rival) h->string(h->ctx,"watch","FOLLOWING");
    else if (safe<=0) h->string(h->ctx,"watch","LEADER");
    else {
        char caption[24];
        snprintf(caption,sizeof caption,"%s TOP %d",rank<safe?"SAFE:":"REACH",safe);
        h->string(h->ctx,"watch",caption);
    }
    // Add up the gaps between neighbours, so that they grow with every place.
    int away[KARTS]={0};
    for (int step=-1;step<=1;step+=2) for (int j=rank+step;j>=0 && j<KARTS;j+=step) {
        int part=step<0?gap(&r->past,k,order[j],order[j+1]):gap(&r->past,k,order[j-1],order[j]);
        away[j]=part<0 || away[j-step]<0?-1:away[j-step]+part;
    }

    if (r->route.count) advance_leg(r,h,k[0].pos);
    bool mapped=r->route.count;
    // Without a map, spread the field around the player.
    float scale=r->close?2000:800,reach=60;
    for (int j=0;j<KARTS;j++) {
        if (mapped) k[j].pos=project(r->route.maps+r->leg,k[j].pos);
        else reach=fmaxf(reach,fmaxf(fabsf(k[j].pos.x-k[0].pos.x),fabsf(k[j].pos.z-k[0].pos.z)));
    }
    Point centre=mapped && !r->close?(Point){0,0}:k[0].pos;
    if (!mapped) scale=400/reach;
    h->integer(h->ctx,"mapped",mapped && !r->close);
    h->integer(h->ctx,"close",mapped && r->close);
    h->integer(h->ctx,"canZoom",mapped);
    h->integer(h->ctx,"mapX",lroundf(-centre.x*scale));
    h->integer(h->ctx,"mapY",lroundf(-centre.z*scale));
    for (int j=0;j<KARTS;j++) {
        int i=order[j],x=lroundf((k[i].pos.x-centre.x)*scale),y=lroundf((k[i].pos.z-centre.z)*scale);
        bool seen=abs(x)<=420 && abs(y)<=420,named=r->named && r->drivers[i].asset[0];
        if (!i) {
            x=x<-416?-416:x>416?416:x;
            y=y<-416?-416:y>416?416:y;
            h->integer(h->ctx,"myX",x);
            h->integer(h->ctx,"myY",y);
        }
        publish(h,"x",j,x);
        publish(h,"y",j,y);
        publish(h,"on",j,seen && i && i!=slot);
        publish(h,"me",j,!i);
        publish(h,"pick",j,i==r->rival && i);
        publish(h,"named",j,named);
        char value[72],when[16];
        if (named) {
            snprintf(value,sizeof value,"module:%s",r->drivers[i].asset);
            text(h,"face",j,value);
        }
        if (named && !i) h->string(h->ctx,"myFace",value);
        if (!i) h->integer(h->ctx,"myNamed",named);
        if (named) text(h,"row",j,r->drivers[i].label);
        else { snprintf(value,sizeof value,"Kart %d",i+1); text(h,"row",j,i?value:"You"); }
        seconds(r,away[j],k[0].progress>=0,when);
        snprintf(value,sizeof value,"%s %s",when,j<rank?"ahead":"behind");
        text(h,"gap",j,!i?"You":k[0].progress>=0?value:"On the grid");
        if (i==slot && i) {
            h->integer(h->ctx,"rivalX",x);
            h->integer(h->ctx,"rivalY",y);
            h->integer(h->ctx,"rivalOn",seen);
        }
    }
    if (!slot) h->integer(h->ctx,"rivalOn",0);
    card(r,h,k,0,rank?order[rank-1]:0,away);
    card(r,h,k,1,rank+1<KARTS?order[rank+1]:0,away);
    card(r,h,k,2,slot,away);
    h->integer(h->ctx,"mine2",!slot);
    h->integer(h->ctx,"leading",!rank);
    h->integer(h->ctx,"trailing",rank==KARTS-1);
    h->integer(h->ctx,"position",rank+1);

    bool circuit=!*r->route.id || !strncmp(r->route.id,"Race_",5);
    h->string(h->ctx,"title",*r->title?r->title:"Race map");
    h->integer(h->ctx,"timed",r->timing.started && circuit);
    h->integer(h->ctx,"completed",r->timing.last!=0 && circuit);
    split(h,"elapsed",r->timing.elapsed);
    split(h,"lastTime",r->timing.last);
    split(h,"bestTime",r->timing.best);
    char lap[32];
    int percent=lap_percent(k[0]);
    float total=k[0].progress;
    if (!(isfinite(total) && total>=0 && total<99)) strcpy(lap,"Start");
    else if (circuit) snprintf(lap,sizeof lap,"Lap %d",1+(int)total);
    else strcpy(lap,"Route");
    h->string(h->ctx,"lap",lap);
    snprintf(lap,sizeof lap,"%d%%",percent);
    h->string(h->ctx,"progress",lap);
    h->integer(h->ctx,"filled",percent);
    h->integer(h->ctx,"live",1);
}

const duo_module *eden_dsmod_get_module(uint32_t version, uint64_t hash) {
    static const duo_module module = {
        .version = 1, .size = sizeof module, .hash = DUO_ABI, .title = UINT64_C(0x0400C3F00006E000),
        .name = "Race board", .required = DUO_ROM | DUO_IMAGES, .accept = accept, .create = create, .destroy = destroy, .sample = sample
    };
    return version == 1 && hash == DUO_ABI ? &module : NULL;
}
