// Read-only race board, cup shelf and garage for the original 4.0.1 release.
// The README lists the tables and where each value was checked.
#include "duo_abi.h"
#include "../../common/pictures.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { KARTS=12, LAPS=7, TRACK=772, SLOTS=42 };
typedef struct { float x,y; } Point;
typedef struct {
    float pos[3],progress;
    uint32_t laps[LAPS],finish;     // milliseconds
    int rank,lap,coins,driver,look,kind,item[2],count[2];
    bool done;
} Kart;
#include "names.h"
#include "../../common/gaps.h"
#include "save.h"

typedef struct {
    int karts,course,mode,class;
    bool mirror;
    uint32_t seed;
    Kart k[KARTS];
} Grid;

// Cup points add up over four races, so they are only known when the board saw all of them.
typedef struct {
    uint32_t seed;
    int course,cup,race,karts,driver[KARTS],before[KARTS],now[KARTS];
    bool known,done;
} Series;

typedef struct { float eye[3],side[3],up[3],width,height; } Camera;
// The part of the minimap picture that holds the road, as a square.
typedef struct { uint8_t *pixels; int size,left,top,side; } Track;
typedef struct { char key[48]; Bytes file; unsigned idle; } Shelf;
typedef struct {
    unsigned tick,misses;
    uint32_t seed;
    int course,class,cup,kind,trend[2],last[2];
    bool racing,picked,classed,camera_ok;
    Camera camera;
    Track track;
    Past past;
    Series series;
    Save save;
    Shelf shelf;
} Race;

enum { MIRROR=4 };
static const char *const class_names[]={"50cc","100cc","150cc","200cc","Mirror"};

static duo_bool accept(const char *id) {
    return id && !strncasecmp(id,"158c0c7399aabd7bf83795c2ef3484c7",32);
}
static void *create(const duo_host *h,const char *json) {
    (void)h;
    (void)json;
    Race *r=calloc(1,sizeof(Race));
    if (r) { r->class=2; r->cup=-1; }
    return r;
}
static void destroy(void *p) {
    Race *r=p;
    if (r) { free((void *)r->shelf.file.p); free(r->track.pixels); }
    free(r);
}

// A scene is only used while its class table is the expected one.
static bool is(const duo_host *h,uint64_t p,unsigned table) {
    return p && ref(h,p)==h->base+table;
}
static uint64_t race_scene(const duo_host *h,uint64_t game) {
    uint64_t flow=ref(h,ref(h,game+0x20)+8);
    if (!flow || !(u32(h,flow+0x180)&4)) return 0;
    uint64_t scene=ref(h,flow+0x190+8*4);
    return is(h,scene,0x1260090)?scene:0;
}
static bool snapshot(const duo_host *h,Grid *g) {
    uint64_t game=ref(h,h->base+0x1358c70),scene=race_scene(h,game);
    uint64_t setup=ref(h,ref(h,ref(h,game+0x28)+0x240)+0x10);
    uint8_t rules[0x1a4];
    if (!scene || !setup || !h->read(h->ctx,setup,rules,sizeof rules)) return false;
    #define RULE(offset) word((Bytes){rules,sizeof rules,false},offset)
    *g=(Grid){.karts=RULE(0x180),.course=RULE(0x1a0),.mode=RULE(8),.class=RULE(0x10),.mirror=RULE(0x24)>>16&1,.seed=RULE(0x2c)};
    if (g->mirror) g->class=MIRROR;
    if (g->karts<1 || g->karts>KARTS || g->course<FIRST_COURSE || g->course>LAST_COURSE || !courses[g->course-FIRST_COURSE].label) return false;

    uint64_t director=ref(h,scene+0x218),rows=ref(h,director+0x40),order=ref(h,director+0x58),laps=ref(h,order+0x48);
    uint64_t items=ref(h,scene+0x240),owners=ref(h,items+0xe8);
    if (u32(h,director+0x38)<3+KARTS || !rows || !is(h,order,0x12cfe88) || !laps) return false;
    bool holds=is(h,items,0x11ad188) && owners && u32(h,items+0xe0)>=(unsigned)g->karts;
    unsigned seen=0;
    for (int i=0;i<g->karts;i++) {
        Kart *k=g->k+i;
        uint32_t row[0x90/4],track[0x38/4-8];
        uint64_t p=ref(h,rows+8*(3+i));
        if (!is(h,p,0x12cfc48) || !h->read(h->ctx,p,row,sizeof row) || !h->read(h->ctx,laps+0x78*i+0x20,track,sizeof track)) return false;
        k->rank=row[0x40/4];
        k->lap=row[0x44/4];
        k->coins=row[0x50/4];
        k->done=(row[0x3c/4]&5)==5;
        k->finish=clock_ms(row[0x4c/4]);
        for (int n=0;n<LAPS;n++) k->laps[n]=clock_ms(row[(0x58+8*n)/4]);
        memcpy(&k->progress,track,4);
        memcpy(k->pos,track+3,sizeof k->pos);
        k->driver=RULE(0x3c+0x1c*i);
        k->look=RULE(0x40+0x1c*i);
        k->kind=RULE(0x44+0x1c*i);
        if (k->rank<0 || k->rank>=g->karts || k->lap<0 || k->lap>LAPS || k->coins<0 || k->coins>10 ||
            !isfinite(k->progress) || !isfinite(k->pos[0]+k->pos[1]+k->pos[2])) return false;
        seen|=1u<<k->rank;
        k->item[0]=k->item[1]=-1;
        uint64_t owner=holds?ref(h,owners+8*i):0;
        if (!owner) continue;
        uint64_t current=ref(h,owner+0x58);
        for (int n=0;n<2;n++) {
            uint64_t slot=ref(h,owner+0x60+8*n);
            uint8_t state=0;
            uint32_t type=~0u;
            if (!slot || !h->read(h->ctx,slot+0x41,&state,1) || !h->read(h->ctx,slot+0xc8,&type,4)) continue;
            int at=slot==current?0:1;   // the large slot on the main screen comes first
            if (state==1 || state==2) k->item[at]=ROLLING;
            else if (state==3 && type<ITEMS) {
                k->item[at]=type;
                // Triples count down while they are used one by one.
                if (!at && u32(h,owner+0xc8)==type) k->count[at]=u32(h,owner+0xc0);
            }
        }
    }
    #undef RULE
    // The game swaps places one by one. A torn read shows two racers in one place.
    return seen==(1u<<g->karts)-1;
}

static float dot(const float *a,const float *b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
static bool unit(float *v) {
    float n=sqrtf(dot(v,v));
    if (!(n>1e-6f)) return false;
    for (int i=0;i<3;i++) v[i]/=n;
    return true;
}
static void cross(const float *a,const float *b,float *out) {
    for (int i=0;i<3;i++) out[i]=a[(i+1)%3]*b[(i+2)%3]-a[(i+2)%3]*b[(i+1)%3];
}
// The game draws its minimap from this camera: eye, target, up, width and height.
static bool load_camera(const uint8_t *data,Camera *c) {
    float v[11],ahead[3];
    memcpy(v,data,sizeof v);
    for (int i=0;i<3;i++) { c->eye[i]=v[i]; ahead[i]=v[3+i]-v[i]; }
    c->width=v[9];
    c->height=v[10];
    if (!(c->width>1 && c->height>1) || !unit(ahead)) return false;
    cross(ahead,v+6,c->side);
    if (!unit(c->side)) return false;
    cross(c->side,ahead,c->up);
    return true;
}
// Cut away the empty border, so that short courses fill the panel too.
static void frame_track(Track *t) {
    int left=t->size,top=t->size,right=-1,bottom=-1;
    for (int y=0;t->pixels && y<t->size;y++) for (int x=0;x<t->size;x++) {
        if (t->pixels[4*(y*t->size+x)+3]<96) continue;
        if (x<left) left=x;
        if (x>right) right=x;
        if (y<top) top=y;
        bottom=y;
    }
    t->side=t->size;
    t->left=t->top=0;
    if (right<=left || bottom<=top) return;
    int road=right-left>bottom-top?right-left:bottom-top;
    t->side=road+road/8;   // room for a face at the edge
    t->left=(left+right-t->side)/2;
    t->top=(top+bottom-t->side)/2;
}
static Point on_track(const Track *t,Point p) {
    if (t->side<=0) return p;
    return (Point){((p.x+.5f)*t->size-t->left)/t->side-.5f,((p.y+.5f)*t->size-t->top)/t->side-.5f};
}
static Point project(const Camera *c,const float *pos) {
    float d[3]={pos[0]-c->eye[0],pos[1]-c->eye[1],pos[2]-c->eye[2]};
    return (Point){dot(d,c->side)/c->width,-dot(d,c->up)/c->height};
}

static void publish(const duo_host *h,const char *prefix,int j,int value) {
    char key[24];
    snprintf(key,sizeof key,"%s%d",prefix,j);
    h->integer(h->ctx,key,value);
}
static void text(const duo_host *h,const char *prefix,int j,const char *value) {
    char key[24];
    snprintf(key,sizeof key,"%s%d",prefix,j);
    h->string(h->ctx,key,value);
}
static void span(uint32_t ms,char out[16]) {
    snprintf(out,16,"%u:%02u.%03u",ms/60000,ms/1000%60,ms%1000);
}
static bool named(const Kart *k) { return (unsigned)k->driver<sizeof drivers/sizeof *drivers; }
static const char *name_of(const Kart *k) { return named(k)?drivers[k->driver].label:"Racer"; }
static void face(const duo_host *h,const char *key,const char *known,int j,const Kart *k) {
    bool has=named(k) && *drivers[k->driver].asset;
    publish(h,known,j,has);
    if (!has) return;
    char value[40];
    snprintf(value,sizeof value,"module:face_%d_%d",k->driver,k->look>=0 && k->look<9?k->look:0);
    text(h,key,j,value);
}
// Two slots for one racer: <prefix>On, <prefix>Roll and <prefix>Art, each with the slot number behind it.
static void bubbles(const duo_host *h,const char *prefix,int j,const Kart *k,bool visible) {
    for (int n=0;n<2;n++) {
        int item=visible?k->item[n]:-1;
        char key[24],value[32];
        snprintf(key,sizeof key,"%sOn",prefix);
        publish(h,key,2*j+n,item>=0);
        snprintf(key,sizeof key,"%sRoll",prefix);
        publish(h,key,2*j+n,item==ROLLING);
        if (item<0) continue;
        snprintf(value,sizeof value,"module:item_%s",item_art(item,k->count[n]));
        snprintf(key,sizeof key,"%sArt",prefix);
        text(h,key,2*j+n,value);
    }
}

static const int prize[KARTS]={15,12,10,9,8,7,6,5,4,3,2,1};
static bool find_cup(int course,int *cup,int *race) {
    if (course>=64 && course<=66) course=52;   // Animal Crossing has a course ID for each season
    for (int i=0;i<4*CUPS;i++) if (cups[i/4].courses[i%4]==course) { *cup=i/4; *race=i%4; return true; }
    return false;
}
static void count_points(Series *s,const Grid *g,int me) {
    if (s->seed!=g->seed || s->course!=g->course || s->karts!=g->karts) {
        int cup=-1,race=-1;
        bool found=!g->mode && find_cup(g->course,&cup,&race);
        bool next=found && s->known && s->done && cup==s->cup && race==s->race+1 && s->karts==g->karts;
        for (int i=0;i<g->karts;i++) next&=s->driver[i]==g->k[i].driver;
        for (int i=0;i<KARTS;i++) s->before[i]=next?s->before[i]+s->now[i]:0;
        s->known=found && (!race || next);
        s->done=false;
        s->seed=g->seed;
        s->course=g->course;
        s->cup=cup;
        s->race=race;
        s->karts=g->karts;
    }
    for (int i=0;i<g->karts;i++) {
        s->driver[i]=g->k[i].driver;
        s->now[i]=prize[g->k[i].rank];
    }
    s->done|=g->k[me].done;
}

// Race time of one racer: finished laps and the running one.
static uint32_t elapsed(const Kart *k,int laps) {
    if (k->done) return k->finish;
    uint32_t sum=0;
    for (int n=0;n<=k->lap && n<laps;n++) sum+=k->laps[n];
    return sum;
}
static void seconds(const Race *r,int tenths,char out[16]) {
    if (tenths<0) strcpy(out,r->past.count<PAST?"\xe2\x80\x93":"90s+");
    else snprintf(out,16,"%d.%ds",tenths/10,tenths%10);
}
static void clear_board(const duo_host *h) {
    h->integer(h->ctx,"live",0);
    h->integer(h->ctx,"mapped",0);
    h->integer(h->ctx,"alert",0);
    h->integer(h->ctx,"totals",0);
    for (int j=0;j<KARTS;j++) { publish(h,"on",j,0); publish(h,"me",j,0); publish(h,"done",j,0); }
    for (int i=0;i<2;i++) publish(h,"card",i,0);
    for (int i=0;i<2*KARTS;i++) { publish(h,"rowOn",i,0); publish(h,"rowRoll",i,0); }
    for (int i=0;i<4;i++) { publish(h,"cardOn",i,0); publish(h,"cardRoll",i,0); }
    for (int i=0;i<2;i++) { publish(h,"myOn",i,0); publish(h,"myRoll",i,0); }
}
// The racer ahead is card 0, the one behind card 1.
static void card(Race *r,const duo_host *h,const Grid *g,int i,int slot,int me,int tenths,bool visible) {
    publish(h,"card",i,slot>=0);
    Kart none={.item={-1,-1}};
    bubbles(h,"card",i,slot<0?&none:g->k+slot,visible);
    if (slot<0) return;
    const Kart *k=g->k+slot;
    char value[48];
    face(h,"cardFace","cardKnown",i,k);
    snprintf(value,sizeof value,"%d  %s",k->rank+1,name_of(k));
    text(h,"cardName",i,value);
    seconds(r,tenths,value);
    text(h,"cardGap",i,value);
    // Compare with the same racer a moment ago: 1 closing, 2 pulling away.
    int far=tenths<0 || tenths>999?999:tenths,*t=r->trend+i,*last=r->last+i,id=slot+1;
    if (*last/1000!=id) { *t=0; *last=id*1000+far; }
    else if (abs(far-*last%1000)>2) { *t=far<*last%1000?1:2; *last=id*1000+far; }
    publish(h,"cardTrend",i,g->k[me].done?0:*t);
}

#ifdef __ANDROID__
#include "art.h"
#else
static void load_track(Race *r,const duo_host *h) { (void)r; (void)h; }
#endif

static void new_race(Race *r,const duo_host *h,const Grid *g) {
    const CourseName *c=courses+g->course-FIRST_COURSE;
    r->seed=g->seed;
    r->course=g->course;
    r->racing=true;
    r->past.count=r->past.next=0;
    memset(r->trend,0,sizeof r->trend);
    memset(r->last,0,sizeof r->last);
    char value[96];
    uint8_t camera[45];
    snprintf(value,sizeof value,"Course/%s/course_mapcamera.bin",c->folder);
    r->camera_ok=h->rom && h->rom(h->ctx,value,0,camera,sizeof camera)==sizeof camera && load_camera(camera,&r->camera);
    load_track(r,h);
    snprintf(value,sizeof value,"module:track_%d_%d",g->course,g->mirror);
    h->string(h->ctx,"track",value);
    h->string(h->ctx,"title",c->label);
    int cup,race;
    bool found=find_cup(g->course,&cup,&race);
    h->integer(h->ctx,"inCup",found);
    if (found) { snprintf(value,sizeof value,"module:cup_%d_3",cup); h->string(h->ctx,"cupArt",value); }
    const char *class=g->class>=0 && g->class<CLASSES?class_names[g->class]:NULL;
    if (found && !g->mode) snprintf(value,sizeof value,"%s%s%s Cup  \xc2\xb7  Race %d of 4",class?class:"",class?"  \xc2\xb7  ":"",cups[cup].label,race+1);
    else if (g->karts==1 && r->save.ok) {   // a Time Trial: the times to beat
        char best[16]="no time yet",staff[16];
        int t=trial(g->course),fast=g->class==3;
        if (r->save.best[fast][t]) span(r->save.best[fast][t],best);
        span(r->save.staff[fast][t],staff);
        snprintf(value,sizeof value,"Best %s  \xc2\xb7  Staff %s",best,staff);
    } else snprintf(value,sizeof value,"%s%s%s%s",class?class:"",class && found?"  \xc2\xb7  ":"",found?cups[cup].label:"",found?" Cup":"");
    h->string(h->ctx,"event",value);
    if (found && !g->mode) { r->cup=cup; r->picked=true; r->save.fresh=true; }
}

static void show_race(Race *r,const duo_host *h,const Grid *g) {
    int me=0,order[KARTS],laps=g->course==BABY_PARK?7:3,people=0;
    for (int i=g->karts-1;i>=0;i--) {
        order[g->k[i].rank]=i;
        if (g->k[i].kind!=1) people++;
        if (!g->k[i].kind) me=i;
    }
    const Kart *own=g->k+me;
    // What rivals hold is only shown when they are all played by the game.
    bool rivals=people<=1;
    uint32_t clock=0,running=0;
    for (int i=0;i<g->karts;i++) {
        uint32_t t=elapsed(g->k+i,laps);
        if (t>clock) clock=t;
        if (!g->k[i].done && t>running) running=t;
    }
    if (running) clock=running;
    remember(&r->past,g->k,clock);
    count_points(&r->series,g,me);

    // Add up the gaps between neighbours, so that they grow with every place.
    int away[KARTS]={0},rank=own->rank;
    for (int step=-1;step<=1;step+=2) for (int j=rank+step;j>=0 && j<g->karts;j+=step) {
        int front=step<0?order[j]:order[j-1],back=step<0?order[j+1]:order[j];
        const Kart *a=g->k+front,*b=g->k+back;
        int part=a->done && b->done?(b->finish-a->finish+50)/100:gap(&r->past,g->k,front,back);
        away[j]=part<0 || away[j-step]<0?-1:away[j-step]+part;
    }
    h->integer(h->ctx,"mapped",r->camera_ok);
    h->integer(h->ctx,"totals",r->series.cup>=0);
    int threat=-1;
    for (int j=0;j<KARTS;j++) {
        publish(h,"on",j,j<g->karts);
        publish(h,"me",j,j==rank);
        if (j>=g->karts) {
            publish(h,"done",j,0);
            for (int n=0;n<2;n++) { publish(h,"rowOn",2*j+n,0); publish(h,"rowRoll",2*j+n,0); }
            continue;
        }
        int i=order[j];
        const Kart *k=g->k+i;
        char value[48],when[16];
        if (r->camera_ok) {
            Point p=on_track(&r->track,project(&r->camera,k->pos));
            if (g->mirror) p.x=-p.x;
            publish(h,"x",j,lroundf(fmaxf(-.5f,fminf(.5f,p.x))*TRACK));
            publish(h,"y",j,lroundf(fmaxf(-.5f,fminf(.5f,p.y))*TRACK));
        }
        face(h,"face","known",j,k);
        text(h,"name",j,name_of(k));
        publish(h,"done",j,k->done);
        publish(h,"coins",j,k->coins);
        if (k->done) span(k->finish,value);
        else if (j==rank) snprintf(value,sizeof value,"You");
        else {
            seconds(r,away[j],when);
            snprintf(value,sizeof value,"%s %s",when,j<rank?"ahead":"behind");
        }
        text(h,"gap",j,value);
        snprintf(value,sizeof value,"%d/%d",k->lap<laps?k->lap+1:laps,laps);
        text(h,"lap",j,value);
        if (r->series.known) snprintf(value,sizeof value,"%d",r->series.before[i]+r->series.now[i]);
        else snprintf(value,sizeof value,"+%d",r->series.now[i]);
        text(h,"points",j,value);
        bubbles(h,"row",j,k,rivals || i==me);
        for (int n=0;n<2 && rivals && i!=me && !own->done;n++)
            if ((k->item[n]==SPINY && !rank) || k->item[n]==LIGHTNING) threat=4*i+n;
    }
    h->integer(h->ctx,"alert",threat>=0);
    if (threat>=0) {
        const Kart *k=g->k+threat/4;
        char value[64];
        bool spiny=k->item[threat%4]==SPINY;
        snprintf(value,sizeof value,"%s has %s",name_of(k),spiny?"a Spiny Shell":"Lightning");
        h->string(h->ctx,"warning",value);
        h->string(h->ctx,"danger",spiny?"module:item_Togezo":"module:item_Thunder");
    }
    card(r,h,g,0,rank?order[rank-1]:-1,me,rank?away[rank-1]:-1,rivals);
    card(r,h,g,1,rank+1<g->karts?order[rank+1]:-1,me,rank+1<g->karts?away[rank+1]:-1,rivals);
    h->integer(h->ctx,"leading",!rank);
    h->integer(h->ctx,"trailing",rank==g->karts-1);
    bubbles(h,"my",0,own,true);

    char value[32];
    snprintf(value,sizeof value,"%d",rank+1);
    h->string(h->ctx,"place",value);
    h->string(h->ctx,"suffix",rank==0?"st":rank==1?"nd":rank==2?"rd":"th");
    h->integer(h->ctx,"wide",rank>8);
    snprintf(value,sizeof value,"%d/%d",own->lap<laps?own->lap+1:laps,laps);
    h->string(h->ctx,"myLap",value);
    h->integer(h->ctx,"myCoins",own->coins);
    // The last three laps up to the current one, then the race time.
    int first=own->lap<3?0:own->lap-(own->lap<laps?2:3),best=-1;
    for (int n=0;n<own->lap && n<laps;n++) if (best<0 || own->laps[n]<own->laps[best]) best=n;
    for (int i=0;i<3;i++) {
        int n=first+i;
        bool run=n<=own->lap && n<laps && n<LAPS;
        snprintf(value,sizeof value,"LAP %d",n+1);
        text(h,"lapName",i,value);
        if (run) span(own->laps[n],value);
        else strcpy(value,"\xe2\x80\x93");
        text(h,"lapTime",i,value);
        publish(h,"lapBest",i,run && n==best);
    }
    span(elapsed(own,laps),value);
    h->string(h->ctx,"total",value);
    h->integer(h->ctx,"live",1);
}

static void show_cups(Race *r,const duo_host *h) {
    const Save *s=&r->save;
    int gold=0,stars=0,class=r->class,cup=r->cup;
    h->integer(h->ctx,"saved",s->ok);
    if (!s->ok) return;
    for (int i=0;i<CUPS;i++) {
        gold+=s->trophy[class][i]==3;
        stars+=s->stars[class][i]==3;
    }
    if (!r->picked) {   // suggest the first cup that is not finished yet
        cup=0;
        for (int i=CUPS-1;i>=0;i--) if (s->trophy[class][i]<3) cup=i;
    }
    char value[64];
    for (int i=0;i<CUPS;i++) {
        snprintf(value,sizeof value,"module:cup_%d_%d",i,s->trophy[class][i]);
        text(h,"cup",i,value);
        publish(h,"cupStars",i,s->trophy[class][i]?s->stars[class][i]:0);
        publish(h,"cupPick",i,i==cup);
        if (s->trophy[class][i] && s->stars[class][i]) {
            snprintf(value,sizeof value,"module:star_%d",s->stars[class][i]);
            text(h,"cupStar",i,value);
        }
    }
    for (int i=0;i<CLASSES;i++) publish(h,"class",i,i==class);
    snprintf(value,sizeof value,"%d of %d gold  \xc2\xb7  %d with 3 stars",gold,CUPS,stars);
    h->string(h->ctx,"cupSum",value);
    int fast=class==3,beaten=0;   // Time Trials have two classes
    for (int i=0;i<TRIALS;i++) beaten+=s->best[fast][i] && s->best[fast][i]<s->staff[fast][i];
    snprintf(value,sizeof value,"%d of %d staff ghosts beaten at %s",beaten,TRIALS,fast?"200cc":"150cc");
    h->string(h->ctx,"ghostSum",value);
    snprintf(value,sizeof value,"%s Cup",cups[cup].label);
    h->string(h->ctx,"cupName",value);
    static const char *const won[]={"Not won yet","Bronze trophy","Silver trophy","Gold trophy"};
    int t=s->trophy[class][cup],n=t?s->stars[class][cup]:0;
    if (n) snprintf(value,sizeof value,"%s  \xc2\xb7  %d star%s",won[t],n,n>1?"s":"");
    else snprintf(value,sizeof value,"%s",won[t]);
    h->string(h->ctx,"cupState",value);
    for (int i=0;i<4;i++) {
        int course=cups[cup].courses[i];
        snprintf(value,sizeof value,"module:course_%d",course);
        text(h,"pict",i,value);
        text(h,"course",i,courses[course-FIRST_COURSE].label);
        uint32_t best=s->best[fast][trial(course)],staff=s->staff[fast][trial(course)];
        char mine[16],theirs[16];
        span(best,mine);
        span(staff,theirs);
        if (!best) snprintf(value,sizeof value,"Staff ghost %s",theirs);
        else if (best<staff) snprintf(value,sizeof value,"%s  \xc2\xb7  ghost beaten",mine);
        else snprintf(value,sizeof value,"%s  \xc2\xb7  staff %s",mine,theirs);
        text(h,"trial",i,value);
        publish(h,"trialWon",i,best && best<staff);
        publish(h,"here",i,r->racing && (r->course==course || (course==52 && r->course>=64 && r->course<=66)));
    }
}
static void show_garage(Race *r,const duo_host *h) {
    const Save *s=&r->save;
    if (!s->ok) return;
    int have[3]={0},all=0,total=0;
    for (int k=0;k<3;k++) {
        for (int i=0;i<part_count[k];i++) have[k]+=s->part[k][i];
        char value[24];
        snprintf(value,sizeof value,"%s  %d/%d",part_kind[k],have[k],part_count[k]);
        text(h,"shelfName",k,value);
        publish(h,"shelf",k,k==r->kind);
        all+=have[k];
        total+=part_count[k];
    }
    char value[64];
    snprintf(value,sizeof value,"%d of %d parts",all,total);
    h->string(h->ctx,"partSum",value);
    for (int i=0;i<SLOTS;i++) {
        bool on=i<part_count[r->kind];
        publish(h,"part",i,on);
        publish(h,"partHave",i,on && s->part[r->kind][i]);
        if (!on) continue;
        snprintf(value,sizeof value,"module:part_%d_%d_%d",r->kind,i,s->part[r->kind][i]);
        text(h,"partArt",i,value);
        text(h,"partName",i,part_names[r->kind][i].label);
    }
    snprintf(value,sizeof value,"%d",s->coins);
    h->string(h->ctx,"purse",value);
    bool more=s->next>0;
    h->integer(h->ctx,"more",more);
    if (more) {
        int left=s->next>s->coins?s->next-s->coins:0;
        if (left) snprintf(value,sizeof value,"%d more coin%s for the next part",left,left>1?"s":"");
        else snprintf(value,sizeof value,"A new part is due after your next race");
        h->integer(h->ctx,"filled",s->next>s->from?100*(s->coins-s->from)/(s->next-s->from):0);
    } else snprintf(value,sizeof value,"Every coin part is unlocked");
    h->string(h->ctx,"nextPart",value);
}

static void sample(void *p,const duo_host *h) {
    Race *r=p;
    unsigned tick=r->tick++;
    if (r->shelf.file.p && ++r->shelf.idle>300) {
        free((void *)r->shelf.file.p);
        r->shelf=(Shelf){0};
    }
    if (tick%5==0) {
        Grid g;
        if (snapshot(h,&g)) {
            r->misses=0;
            if (!r->racing || g.seed!=r->seed || g.course!=r->course) {
                if (!r->classed && !g.mode && g.class>=0 && g.class<CLASSES) r->class=g.class;
                new_race(r,h,&g);
            }
            show_race(r,h,&g);
        } else if (++r->misses==4) {
            r->racing=false;
            free(r->track.pixels);
            r->track=(Track){0};
            r->save.fresh=true;
            clear_board(h);
        }
    }
    if (tick%60==0 || r->save.fresh) {
        r->save.fresh=false;
        read_save(&r->save,h);
        show_cups(r,h);
        show_garage(r,h);
    }
}
static duo_bool action(void *p,const char *name,int64_t value) {
    Race *r=p;
    if (!strcmp(name,"class") && value>=0 && value<CLASSES) { r->class=value; r->classed=true; }
    else if (!strcmp(name,"cup") && value>=0 && value<CUPS) { r->cup=value; r->picked=true; }
    else if (!strcmp(name,"kind") && value>=0 && value<3) r->kind=value;
    else return 0;
    r->save.fresh=true;
    return 1;
}
#ifdef __ANDROID__
const duo_extensions *eden_dsmod_get_extensions(uint32_t version,uint64_t hash) {
    static const duo_extensions ext={.header={1,sizeof ext,DUO_EXT},.image=image,.action=action};
    return version==1 && hash==DUO_EXT?&ext:NULL;
}
#endif

const duo_module *eden_dsmod_get_module(uint32_t version,uint64_t hash) {
    static const duo_module module={
        .version=1,.size=sizeof module,.hash=DUO_ABI,.title=UINT64_C(0x0100152000022000),
        .name="Race board",.required=DUO_ROM|DUO_IMAGES,.accept=accept,.create=create,.destroy=destroy,.sample=sample
    };
    return version==1 && hash==DUO_ABI?&module:NULL;
}
