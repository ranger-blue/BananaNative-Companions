#include "duo_abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <strings.h>
#include <stdarg.h>

#include "stage.h"
#include "style.h"
#include "../../common/pictures.h"
enum { PATH_N=200, VISIBLE=110, PAGE=9 };
enum { SHOW_BANANAS, SHOW_FOSSILS, SHOW_LOOSE, SHOW_ALL, SHOWS };
static const char *shows[]={"Bananas","Fossils","Chips + chests","Everything"};
typedef struct { Point p; int floor; } Step;
typedef struct {
    Stage stage;
    Index index;
    Progress progress;
    char saved[64],browse[64];
    uint32_t done[256];
    int marked,target,show,hints,page,revision,live,ready;
    int view,browsing,flat,cut,sites,picked;
    uint64_t refresh_at,drawn_at;
    int head,count;
    Site pin;
    Point here,origin;
    Step path[PATH_N];
    uint64_t actor,cursor,nearby;
    uint64_t block[32768];
} Trail;

static duo_bool accept(const char *id) {
    return id && !strncasecmp(id,"e25c90c1c136638885659fd55bf8a03b",32);
}
static void *create(const duo_host *h,const char *config) {
    Trail *t=calloc(1,sizeof *t);
    if (t) t->target=t->stage.loaded=-1;
    return t;
}
static void destroy(void *instance) {
    Trail *t=instance;
    if (t) release(&t->stage);
    free(t);
}

// Check both classes from the game's devtools row. Only read the pose's feet.
static int feet(const duo_host *h,uint64_t actor,Point *p) {
    uint64_t cls,pose;
    if (!actor || !h->read(h->ctx,actor,&cls,8) || cls!=h->base+0x238d1a8 ||
        !h->read(h->ctx,actor+0x60,&pose,8) || pose<h->start(h->ctx) || pose>=h->end(h->ctx) ||
        !h->read(h->ctx,pose,&cls,8) || cls!=h->base+0x2409050 ||
        !h->read(h->ctx,pose+8,p,sizeof *p)) return 0;
    return fabsf(p->x)<100000 && fabsf(p->y)<100000 && fabsf(p->z)<100000;
}
static int locate(Trail *t,const duo_host *h,Point *p) {
    if (feet(h,t->actor,p)) return 1;
    t->actor=0;
    uint64_t start=h->start(h->ctx),end=h->end(h->ctx);
    if (!start || end<=start) return 0;
    if (h->tick(h->ctx)<1800) return 0;
    // Loading can finish just after the scan passed the stage allocator.
    // Revisit its usual neighborhood while still covering the whole heap.
    const uint64_t hot=0x1c6000000ull,span=0x5000000;
    for (int i=0;i<12;i++) {
        uint64_t lo=start,hi=end,*offset=&t->cursor;
        if (i<6 && end-start>=hot+span) {
            lo+=hot;
            hi=lo+span;
            offset=&t->nearby;
        }
        if (*offset>=hi-lo) *offset=0;
        uint64_t a=lo+*offset;
        size_t n=hi-a<sizeof t->block?hi-a:sizeof t->block;
        *offset+=n;
        if (!h->read(h->ctx,a,t->block,n)) continue;
        for (size_t j=0;j<n/8;j++) if (t->block[j]==h->base+0x238d1a8 && feet(h,a+j*8,p)) {
            t->actor=a+j*8;
            return 1;
        }
    }
    return 0;
}

static float distance(Point a,Point b) {
    return hypotf(hypotf(a.x-b.x,a.z-b.z),a.y-b.y);
}
static Site *selected(Trail *t) {
    if (t->target==LIMIT) return &t->pin;
    return t->target>=0 && t->target<t->stage.count?&t->stage.sites[t->target]:NULL;
}
static int remaining(const Stage *s,const Site *p) {
    int n=0;
    for (int i=0;i<s->rows;i++) n+=s->list[i].site>=0 && s->sites+s->list[i].site==p && !s->list[i].found;
    return n;
}
static bool context(int kind) { return kind==WARP || kind==GETAWAY || kind==SHOP; }
static bool wanted(const Trail *t,int kind) {
    switch (t->show) {
        case SHOW_BANANAS: return kind==BANANA || kind==COURSE;
        case SHOW_FOSSILS: return kind==FOSSIL;
        case SHOW_LOOSE: return kind==CHIP || kind==CHEST;
        default: return !context(kind);
    }
}
static bool eligible(const Trail *t,const Site *p) {
    if (context(p->kind)) return true;
    return !p->found && wanted(t,p->kind) &&
        (!t->hints || p->hinted || (p->kind!=BANANA && p->kind!=FOSSIL));
}
// Prefer the area DK is in. A site on another sublayer is rarely the closest walk.
// Bananas that open after the story come last.
static float effort(const Trail *t,const Site *p) {
    return distance(t->here,p->p)+(p->floor==t->ready?0:2000)+(p->later?4000:0);
}
static void choose(Trail *t,int advance) {
    Site *old=advance?selected(t):NULL;
    float last=old?effort(t,old):-1,first=INFINITY,after=INFINITY;
    int a=-1,b=-1;
    for (int i=0;i<t->stage.count;i++) {
        Site *p=t->stage.sites+i;
        if (!eligible(t,p) || context(p->kind)) continue;
        float d=effort(t,p);
        if (d<first) { first=d; a=i; }
        if ((d>last || (d==last && i>t->target)) && d<after) { after=d; b=i; }
    }
    t->target=b>=0?b:a;
    t->browsing=0;
    t->picked=advance;
}
// Keep pointing at the nearest site while DK moves, until a target is picked by hand.
static void follow(Trail *t) {
    if (t->picked || t->browsing || *t->browse) return;
    Site *old=selected(t);
    int was=t->target;
    choose(t,0);
    if (old && eligible(t,old) && effort(t,old)<effort(t,selected(t))+15) t->target=was;
}
static void flags(Trail *t) {
    Stage *s=&t->stage;
    const Progress *p=&t->progress;
    for (int i=0;i<s->rows;i++) {
        Banana *b=s->list+i;
        b->found=set(p,b->key);
        b->hinted=set(p,b->hint);
    }
    for (int i=0;i<s->count;i++) {
        Site *v=s->sites+i;
        v->hinted=set(p,v->hint);
        if (v->kind==COURSE) v->found=!remaining(s,v);
        else if (v->kind==CHIP || v->kind==CHEST) {
            v->found=false;
            for (int j=0;j<t->marked;j++) v->found|=t->done[j]==v->id;
        } else v->found=set(p,v->key);
    }
}

static duo_bool action(void *instance,const char *name,int64_t arg) {
    Trail *t=instance;
    Stage *s=&t->stage;
    Site *p=selected(t);
    int pages=(s->rows+PAGE-1)/PAGE;
    if (!strcmp(name,"next") || !strcmp(name,"drop") || !strcmp(name,"row") || !strcmp(name,"target")) t->picked=1;
    if (!strcmp(name,"next")) {
        if (t->target==LIMIT) t->target=-1;
        choose(t,1);
    } else if (!strcmp(name,"show")) {
        t->show=(t->show+1)%SHOWS;
        if (t->target!=LIMIT) choose(t,0);
    } else if (!strcmp(name,"hints")) {
        t->hints=!t->hints;
        if (!p || !eligible(t,p)) choose(t,0);
    } else if (!strcmp(name,"mark") && p) {
        if (p->kind==PIN) t->target=-1;
        else if (p->kind!=CHIP && p->kind!=CHEST) return 0;
        else if (t->marked<256) {
            t->done[t->marked++]=p->id;
            p->found=true;
        }
        if (p->kind!=PIN || t->live) choose(t,0);
    } else if (!strcmp(name,"drop") && t->live && !*t->browse) {
        t->pin=(Site){.kind=PIN,.p=t->here,.floor=t->ready,.name="Remembered spot"};
        t->target=LIMIT;
    } else if (!strcmp(name,"up") && t->view>0) {
        t->view--;
        t->browsing=1;
    } else if (!strcmp(name,"down") && t->view+1<s->floors) {
        t->view++;
        t->browsing=1;
    } else if (!strcmp(name,"cut")) t->flat=!t->flat;
    else if (!strcmp(name,"center")) t->browsing=0;
    else if (!strcmp(name,"prev") && t->page>0) t->page--;
    else if (!strcmp(name,"more") && t->page+1<pages) t->page++;
    else if (!strcmp(name,"row") && arg>=0 && arg<PAGE) {
        // Rows are listed with missing bananas first, so walk that order again.
        int n=t->page*PAGE+(int)arg;
        for (int pass=0;pass<2;pass++) for (int i=0;i<s->rows;i++) if (s->list[i].found==pass && !n--) {
            Banana *b=s->list+i;
            if (b->site<0) return 1;
            t->target=b->site;
            t->view=s->sites[b->site].floor;
            t->browsing=t->view!=t->ready || !t->live;
            return 1;
        }
    } else if (!strcmp(name,"layer") && arg>=0 && arg<t->index.layers) {
        int order=(int)arg;
        for (int i=0;i<t->index.layers;i++) {
            int rank=0;
            for (int j=0;j<t->index.layers;j++) rank+=t->index.layer[j].depth<t->index.layer[i].depth ||
                (t->index.layer[j].depth==t->index.layer[i].depth && j<i);
            if (rank==order) snprintf(t->browse,sizeof t->browse,"%.24sLevelStage",t->index.layer[i].key);
        }
        if (!strcmp(t->browse,t->saved)) *t->browse=0;
        t->refresh_at=0;
    } else if (!strcmp(name,"home")) {
        *t->browse=0;
        t->browsing=0;
        t->refresh_at=0;
    } else if (!strcmp(name,"target")) {
        Point q={t->origin.x+(((uint32_t)arg>>16)/65535.f-.5f)*SPAN,t->here.y,
                 t->origin.z+(((uint32_t)arg&65535)/65535.f-.5f)*SPAN};
        float best=10;
        int hit=-1;
        for (int i=0;i<s->count;i++) {
            Site *v=s->sites+i;
            float d=hypotf(q.x-v->p.x,q.z-v->p.z);
            if (v->floor==t->view && eligible(t,v) && d<best) { best=d; hit=i; }
        }
        if (hit>=0) { t->target=hit; return 1; }
        t->pin=(Site){.kind=PIN,.p=q,.worth=1,.floor=t->view,.name="Map pin"};
        t->target=LIMIT;
    } else return 0;
    return 1;
}

static void text(const duo_host *h,const char *key,const char *format,...) {
    char value[140];
    va_list ap;
    va_start(ap,format);
    vsnprintf(value,sizeof value,format,ap);
    va_end(ap);
    h->string(h->ctx,key,value);
}
static void put(const duo_host *h,const char *key,int i,int value) {
    char name[28];
    snprintf(name,sizeof name,"%s%d",key,i);
    h->integer(h->ctx,name,value);
}
static void marker(const Trail *t,const duo_host *h,const char *kind,int i,int icon,Point p) {
    char key[28];
    put(h,kind,i,icon);
    if (!icon) return;
    snprintf(key,sizeof key,"%sx%d",kind,i); h->number(h->ctx,key,p.x-t->origin.x);
    snprintf(key,sizeof key,"%sy%d",kind,i); h->number(h->ctx,key,t->origin.z-p.z);
}
static void step(Trail *t,const duo_host *h,int i) {
    bool on=t->live && !*t->browse && i<t->count && t->path[i].floor==t->view;
    marker(t,h,"trail",i,on?TRAIL:0,t->path[i].p);
}
static void record(Trail *t,const duo_host *h) {
    if (t->count) {
        float d=distance(t->path[(t->head+PATH_N-1)%PATH_N].p,t->here);
        if (d<3) return;
        if (d>100) {
            for (int i=0;i<PATH_N;i++) put(h,"trail",i,0);
            t->head=t->count=0;
        }
    }
    t->path[t->head]=(Step){t->here,t->ready};
    if (t->count<PATH_N) t->count++;
    step(t,h,t->head);
    t->head=(t->head+1)%PATH_N;
}
static bool open_stage(Trail *t,const duo_host *h,const char *name) {
    if (!strcmp(t->stage.name,name)) return false;
    load_stage(&t->stage,h,name);
    t->view=t->browsing=t->page=0;
    t->cut=INT32_MAX;
    t->target=-1;
    t->picked=0;
    t->revision++;
    t->origin=t->stage.center[0];
    return true;
}
static void refresh(Trail *t,const duo_host *h) {
    static Progress fresh;
    if (!t->index.layers) load_index(&t->index,h);
    if (active_stage(&fresh)) {
        t->progress=fresh;
        if (strcmp(t->saved,fresh.name)) {
            strcpy(t->saved,fresh.name);
            t->head=t->count=t->live=0;
            t->actor=0;
            t->here=(Point){0};
        }
        tally(&t->index,&t->progress);
    }
    const char *name=*t->browse?t->browse:t->saved;
    if (!*name) return;
    bool moved=open_stage(t,h,name);
    flags(t);
    Stage *s=&t->stage;
    if (moved) {
        // Until DK is found in memory, start from the last saved warp point.
        t->here=s->center[0];
        if (!*t->browse) for (int i=0;i<s->count;i++) if (s->sites[i].id==tag(t->progress.checkpoint)) t->here=s->sites[i].p;
        t->ready=floor_of(s,t->here);
        choose(t,0);
    } else if (t->target>=0 && t->target<s->count && s->sites[t->target].found) choose(t,0);
}

static void header(Trail *t,const duo_host *h) {
    const Index *x=&t->index;
    const Progress *p=&t->progress;
    const Layer *l=NULL;
    int total=0,found=0,bones=0,dug=0;
    for (int i=0;i<x->layers;i++) {
        const Layer *v=x->layer+i;
        if (!strcmp(v->key,t->stage.layer)) l=v;
        total+=v->total; found+=v->found; bones+=v->bones; dug+=v->dug;
        int rank=0;
        for (int j=0;j<x->layers;j++) rank+=x->layer[j].depth<v->depth || (x->layer[j].depth==v->depth && j<i);
        char key[24];
        snprintf(key,sizeof key,"layer%d",rank); text(h,key,"%s",v->name);
        snprintf(key,sizeof key,"laysum%d",rank); text(h,key,"%d / %d",v->found,v->total);
        snprintf(key,sizeof key,"laybone%d",rank);
        if (v->bones) text(h,key,"%d / %d fossils",v->dug,v->bones); else text(h,key,"No fossils");
        snprintf(key,sizeof key,"laybar%d",rank);
        text(h,key,"module:bar-%d",v->total?(v->found*20+(v->found?v->total-1:0))/v->total:0);
        put(h,"layon",rank,!strcmp(v->key,t->stage.layer));
    }
    text(h,"title","%s",*t->stage.title?t->stage.title:"No saved game yet");
    text(h,"bananas","%d / %d",l?l->found:0,l?l->total:0);
    text(h,"fossils","%d / %d",l?l->dug:0,l?l->bones:0);
    text(h,"worldBananas","%d / %d bananas",found,total);
    text(h,"worldFossils","%d / %d fossils",dug,bones);
    text(h,"purse","%u chips   %llu gold",p->chips,(unsigned long long)(p->gold/1000));
    unsigned tint=0;
    for (int i=0;i<3;i++) tint=tint<<8|(unsigned)(t->stage.tint[i]*255);
    text(h,"frame","module:frame-0-%06x",tint);
    text(h,"sheet","module:frame-1-%06x",tint);
    text(h,"rock","module:frame-2-%06x",tint);
}
static void area(const Trail *t,int floor,char *out,size_t n) {
    const Stage *s=&t->stage;
    if (s->number[floor]) snprintf(out,n,"SL %d   ",s->number[floor]);
    else if (s->floors<2) *out=0;
    else snprintf(out,n,"Area %d of %d   ",floor+1,s->floors);
}
static void rows(Trail *t,const duo_host *h) {
    Stage *s=&t->stage;
    int pages=(s->rows+PAGE-1)/PAGE,skip=t->page*PAGE,shown=0,left=0;
    for (int i=0;i<s->rows;i++) left+=!s->list[i].found;
    for (int pass=0;pass<2;pass++) for (int i=0;i<s->rows && shown<PAGE;i++) {
        const Banana *b=s->list+i;
        if (b->found!=pass || skip-->0) continue;
        const Site *p=b->site<0?NULL:s->sites+b->site;
        bool secret=t->hints && !b->found && !b->hinted;
        char key[24],where[40]="";
        snprintf(key,sizeof key,"item%d",shown);
        if (secret) text(h,key,"Undiscovered banana");
        else text(h,key,"%s%s",b->name,b->worth>1?"  x3":"");
        snprintf(key,sizeof key,"itemicon%d",shown);
        text(h,key,"module:mark-%d",b->found?2:secret || b->later?3:1);
        if (b->found) strcpy(where,"Found");
        else if (b->later) strcpy(where,"After the story");
        else if (secret) strcpy(where,"Buy a hint");
        else if (!p) strcpy(where,!strncmp(b->stage,"Versus",6)?"Battle":strstr(b->stage,"LevelStage")?"Back in the layer":"Special stage");
        else if (p->floor!=t->ready || !t->live) area(t,p->floor,where,sizeof where);
        else snprintf(where,sizeof where,"%.0f away",distance(t->here,p->p));
        snprintf(key,sizeof key,"itemat%d",shown);
        text(h,key,"%s",where);
        put(h,"itemon",shown++,1);
    }
    for (int i=shown;i<PAGE;i++) put(h,"itemon",i,0);
    text(h,"pageno","%d left   %d / %d",left,pages?t->page+1:0,pages);
    text(h,"spoilers",t->hints?"Hints only":"All names");
    h->integer(h->ctx,"canPrev",t->page>0);
    h->integer(h->ctx,"canMore",t->page+1<pages);
}
static void card(Trail *t,const duo_host *h) {
    const Stage *s=&t->stage;
    Site *p=selected(t);
    bool any=false;
    for (int i=0;i<s->count;i++) any|=eligible(t,s->sites+i) && !context(s->sites[i].kind);
    h->integer(h->ctx,"has",p && !*t->browse);
    h->integer(h->ctx,"canNext",any);
    h->integer(h->ctx,"pinned",p && p->kind==PIN);
    h->integer(h->ctx,"loose",p && (p->kind==CHIP || p->kind==CHEST));
    if (!p) {
        text(h,"name1",any?"Pick a target":s->rows?"All found here!":"Nothing listed here");
        text(h,"name2",any?"Tap a marker":"");
        text(h,"note","");
        return;
    }
    // Two short lines read better than one long name shrunk to fit.
    char name[80];
    snprintf(name,sizeof name,"%s",p->name);
    int cut=0,n=strlen(name);
    if (n>17) for (int i=1;i<n;i++) if (name[i]==' ' && (!cut || abs(i-n/2)<abs(cut-n/2))) cut=i;
    text(h,"name1","%.*s",cut?cut:n,name);
    text(h,"name2","%s",cut?name+cut+1:"");
    char note[64]="";
    if (p->kind==COURSE) snprintf(note,sizeof note,"Challenge Course, %d left",remaining(s,p));
    else if (p->later) strcpy(note,"After the story");
    else if (p->kind==BANANA) strcpy(note,p->worth>1?"Banandium Gem x3":"Banandium Gem");
    else if (p->kind==WARP) strcpy(note,p->found?"Warp point":"Warp point, not reached");
    else if (p->kind==GETAWAY) strcpy(note,"Rest and change outfits");
    text(h,"note","%s",note);
    if (*t->browse) return;

    float dx=p->p.x-t->here.x,dz=p->p.z-t->here.z,dy=p->p.y-t->here.y,flat=hypotf(dx,dz);
    bool level=p->kind==PIN && p->worth;
    if (p->floor!=t->ready) {
        char where[40];
        area(t,p->floor,where,sizeof where);
        text(h,"range","%s",where);
        text(h,"height",p->floor<t->ready?"Go up":"Go down");
        text(h,"arrow","module:arrow-%d",p->floor<t->ready?0:8);
        return;
    }
    int turn=((int)lroundf(atan2f(dx,-dz)*8/3.14159265f)+16)%16;
    text(h,"range",flat<4 && (level || fabsf(dy)<6)?"Here":"%.0f away",level?flat:distance(p->p,t->here));
    if (level) text(h,"height","");
    else if (fabsf(dy)<3) text(h,"height","At your height");
    else text(h,"height","%.0f %s you",fabsf(dy),dy>0?"above":"below");
    if (flat<4) text(h,"arrow","module:here"); else text(h,"arrow","module:arrow-%d",turn);
}
static void sample(void *instance,const duo_host *h) {
    Trail *t=instance;
    Stage *s=&t->stage;
    uint64_t tick=h->tick(h->ctx);
    if (tick>=t->refresh_at) {
        refresh(t,h);
        t->refresh_at=tick+300;
    }
    Point pos;
    int live=!*t->browse && locate(t,h,&pos);
    if (live) {
        bool first=!t->live;
        t->here=pos;
        if (first || !(tick%16)) t->ready=floor_of(s,pos);
        if (first && t->target!=LIMIT) { t->live=1; choose(t,0); }
    }
    t->live=live;
    if (tick%8 || !*s->name) return;
    if (live && !(tick%64)) follow(t);

    int view=t->browsing?t->view:t->ready,cut=t->cut;
    if (view<0 || view>=s->floors) view=0;
    // Under a roof the surface hides the way. Slice just over DK's head instead.
    if (!live || t->flat || view!=t->ready) cut=INT32_MAX;
    else if (s->loaded==view) {
        if (!roofed(s->block,s->blocks,t->here)) cut=INT32_MAX;
        else if (cut==INT32_MAX || fabsf(cut-t->here.y-16)>12) cut=lroundf((t->here.y+16)/8)*8;
    }
    bool moved=view!=t->view || s->loaded<0;
    if ((moved || cut!=t->cut) && (moved || tick>=t->drawn_at+90)) {
        t->view=view;
        t->cut=cut;
        t->drawn_at=tick;
        t->revision++;
        t->origin=s->center[view];
        load_floor(s,h,view);
        for (int i=0;i<PATH_N;i++) step(t,h,i);
    }
    text(h,"terrain","module:land-%d",t->revision);
    if (live) record(t,h);
    // Elsewhere there is no DK to follow, so keep the chosen site in view.
    int n=0;
    Site *p=selected(t);
    Point eye=(*t->browse || t->browsing) && p && p->floor==t->view?p->p:t->here;
    if ((*t->browse || t->browsing) && (!p || p->floor!=t->view)) eye=t->origin;
    h->number(h->ctx,"mx",eye.x-t->origin.x);
    h->number(h->ctx,"my",t->origin.z-eye.z);
    marker(t,h,"kong",0,live && t->ready==t->view?KONG:0,t->here);

    for (int pass=0;pass<2;pass++) for (int i=0;i<s->count && n<VISIBLE;i++) {
        const Site *v=s->sites+i;
        if (v->floor!=t->view || i==t->target || !eligible(t,v) || context(v->kind)==pass) continue;
        float dy=v->p.y-t->here.y;
        int level=!live || t->view!=t->ready || context(v->kind) || fabsf(dy)<12?0:dy>0?1:2;
        marker(t,h,"site",n++,v->kind+16*level,v->p);
    }
    for (int i=n;i<t->sites;i++) put(h,"site",i,0);
    t->sites=n;
    bool goal=p && p->floor==t->view;
    marker(t,h,"ring",0,goal?RING:0,goal?p->p:t->here);
    marker(t,h,"goal",0,goal?p->kind:0,goal?p->p:t->here);

    char where[40];
    area(t,t->view,where,sizeof where);
    if (*t->browse) text(h,"status","%sBrowsing",where);
    else text(h,"status","%s%s",where,!live?"From the last save":t->cut!=INT32_MAX?"Tunnel view":"Surface view");
    text(h,"show","Show: %s",shows[t->show]);
    h->integer(h->ctx,"live",live);
    h->integer(h->ctx,"away",*t->browse!=0);
    h->integer(h->ctx,"floors",s->floors>1);
    header(t,h);
    rows(t,h);
    card(t,h);
}
static duo_bool image(void *instance,const duo_host *h,const char *key,void *dst,duo_pixels send) {
    Trail *t=instance;
    Stage *s=&t->stage;
    if (!strncmp(key,"module:land-",12)) {
        Field *f=calloc(FIELDS,sizeof *f);
        int n=0;
        for (int i=0;f && i<s->blocks;i++) if (s->block[i].floor==t->view && s->block[i].bits) f[n++]=s->block[i];
        duo_bool ok=f && relief(f,n,t->origin,t->cut==INT32_MAX?1e6f:t->cut,s->tint,dst,send);
        free(f);
        return ok;
    }
    if (!strncmp(key,"module:frame-",13)) return frame(dst,send,key[13]-'0',strtoul(key+15,NULL,16));
    if (!strncmp(key,"module:arrow-",13)) return picture_of(dst,send,160,160,pointer,atoi(key+13));
    if (!strncmp(key,"module:mark-",12)) return picture_of(dst,send,64,64,mark,atoi(key+12));
    if (!strncmp(key,"module:bar-",11)) return picture_of(dst,send,320,24,meter,atoi(key+11));
    if (!strcmp(key,"module:here")) return picture_of(dst,send,160,160,arrived,0);
    if (!strcmp(key,"module:fossil")) return picture_of(dst,send,64,64,symbol,FOSSIL);
    if (!strcmp(key,"module:slab")) return slab(dst,send);
    if (!strcmp(key,"module:blank")) return picture_of(dst,send,2,2,symbol,0);
#ifdef __ANDROID__
    static const char menu[]="Layout/MapIcon_L.Nin_Ounce_NVN2.blarc.zs";
    if (!strcmp(key,"module:kong")) return picture(h,menu,"StyleIcon_00",dst,send);
#endif
    if (!strcmp(key,"module:sites")) {
        Image kong={0};
#ifdef __ANDROID__
        picture(h,menu,"StyleIcon_00",&kong,keep);
#endif
        duo_bool ok=atlas(dst,send,kong);
        free(kong.px);
        return ok;
    }
    return 0;
}
const duo_extensions *eden_dsmod_get_extensions(uint32_t version,uint64_t hash) {
    static const duo_extensions ext={.header={1,sizeof ext,DUO_EXT},.action=action,.image=image};
    return version==1 && hash==DUO_EXT?&ext:NULL;
}
const duo_module *eden_dsmod_get_module(uint32_t version,uint64_t hash) {
    static const duo_module m={.version=1,.size=sizeof m,.hash=DUO_ABI,.title=UINT64_C(0x040074A01BF12000),
        .name="Bananza map",.required=DUO_ROM|DUO_IMAGES,.accept=accept,.create=create,.destroy=destroy,.sample=sample};
    return version==1 && hash==DUO_ABI?&m:NULL;
}
