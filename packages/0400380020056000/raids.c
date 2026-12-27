#include <stdarg.h>
#include <strings.h>
#include "live.h"
#include "../../common/pictures.h"

enum { ROWS=6, FOES=5, SHELF=16, LINE=66 };
typedef struct {
    Guide guide;
    Progress progress;
    int raid,foe,plan,page,item,offset,more;
    int order[PLANS];
    bool loaded,live,dirty,all;
    uint64_t next;
} Report;

static duo_bool accept(const char *id) {
    return id && !strncasecmp(id,"663c2e087a083f05307f229dfc4042d5",32);
}
static void *create(const duo_host *h,const char *json) {
    return calloc(1,sizeof(Report));
}
// Destinations stay hidden until the game has opened them, or on request.
static bool visible(Report *r,int i) {
    return r->all || r->guide.raids[i].part==0 || r->progress.seen[i] ||
           r->progress.done[i] || r->progress.last==r->guide.raids[i].hash;
}
// The hardest open raid at or below your level, or else the easiest one.
static int goal(Report *r) {
    int best=-1;
    for (int i=0;i<r->guide.count;i++) {
        if (!visible(r,i) || r->progress.done[i]) continue;
        if (best<0) { best=i; continue; }
        unsigned a=r->guide.raids[i].level,b=r->guide.raids[best].level,mine=r->progress.level;
        if ((a<=mine)!=(b<=mine)?a<=mine:a<=mine?a>b:a<b) best=i;
    }
    return best;
}
static int current(Report *r) {
    int k=location(&r->guide,r->progress.last);
    if (k<0) k=goal(r);
    return k<0?0:k;
}
static int cycle(Report *r,int delta) {
    int n=r->guide.count,i=r->raid;
    for (int j=0;j<n;j++) {
        i=(i+delta+n)%n;
        if (visible(r,i)) return i;
    }
    return 0;
}
// An open raid with an enemy that drops the material, uncleared ones first.
static int source(Report *r,uint32_t hash) {
    Guide *g=&r->guide;
    int found=-1;
    for (int i=0;i<g->count;i++) if (visible(r,i)) {
        Raid *raid=g->raids+i;
        for (int j=0;j<raid->n;j++) {
            Foe *f=enemy(g,raid->foes[j]);
            if (f && f->drop==hash && (found<0 || (r->progress.done[found] && !r->progress.done[i]))) found=i;
        }
    }
    return found;
}

enum State { READY, SHORT, LOCKED, BUILT };
static enum State state(const Report *r,int plan) {
    const Plan *p=r->guide.plans+plan;
    const Progress *s=&r->progress;
    if (p->type?s->owned[plan]:s->ship>p->level) return BUILT;
    if (p->type?s->ship<p->level:s->ship!=p->level) return LOCKED;
    if (s->shards<p->cost) return SHORT;
    for (int i=0;i<p->n;i++) {
        Need n=p->needs[i];
        if (n.index>=0 && s->have[n.index][n.rare]<n.amount) return SHORT;
    }
    return READY;
}
// How far off a plan is, in tenths of a percent of what it asks for.
static int shortfall(const Report *r,int plan) {
    const Plan *p=r->guide.plans+plan;
    const Progress *s=&r->progress;
    int total=p->cost?1000:0,open=p->cost && s->shards<p->cost?1000-(int)(1000ull*s->shards/p->cost):0;
    for (int i=0;i<p->n;i++) {
        Need n=p->needs[i];
        if (n.index<0 || n.amount<=0) continue;
        unsigned have=s->have[n.index][n.rare];
        total+=1000;
        if (have<n.amount) open+=1000-1000*have/n.amount;
    }
    return total?(int)(1000ll*open/total):0;
}
static void sort(Report *r) {
    int n=r->guide.builds,rank[PLANS];
    for (int i=0;i<n;i++) {
        r->order[i]=i;
        rank[i]=state(r,i)*10000+(state(r,i)==LOCKED?(int)r->guide.plans[i].level*100:shortfall(r,i));
    }
    for (int i=1;i<n;i++) for (int j=i;j>0 && rank[r->order[j]]<rank[r->order[j-1]];j--) {
        int k=r->order[j];
        r->order[j]=r->order[j-1];
        r->order[j-1]=k;
    }
}

static void open_raid(Report *r,int i) {
    r->raid=i;
    r->foe=r->offset=r->more=0;
}
static duo_bool action(void *instance,const char *name,int64_t payload) {
    Report *r=instance;
    Guide *g=&r->guide;
    int pages=(g->builds+ROWS-1)/ROWS;
    if (!strcmp(name,"guide")) {
        r->all=!r->all;
        if (!visible(r,r->raid)) open_raid(r,current(r));
    } else if ((!strcmp(name,"next") || !strcmp(name,"prev")) && g->count) open_raid(r,cycle(r,*name=='n'?1:-1));
    else if (!strcmp(name,"goal")) {
        // The first tap goes to the suggestion, the next one back to the last raid.
        int k=goal(r);
        open_raid(r,k<0 || k==r->raid?current(r):k);
    } else if (!strcmp(name,"foe") && g->count && payload>=0 && payload<g->raids[r->raid].n) {
        r->offset=payload==r->foe?r->more:0;
        r->foe=payload;
    } else if (!strcmp(name,"plan") && payload>=0 && payload<ROWS && r->page*ROWS+payload<g->builds)
        r->plan=r->order[r->page*ROWS+payload];
    else if (!strcmp(name,"later") && pages) r->page=(r->page+1)%pages;
    else if (!strcmp(name,"earlier") && pages) r->page=(r->page+pages-1)%pages;
    else if (!strcmp(name,"find") && payload>=0 && payload<g->plans[r->plan].n) {
        Need n=g->plans[r->plan].needs[payload];
        int k=n.index<0?-1:source(r,g->items[n.index].hash);
        if (k<0) return 0;
        open_raid(r,k);
        for (int i=0;i<g->raids[k].n;i++) {
            Foe *f=enemy(g,g->raids[k].foes[i]);
            if (f && f->drop==g->items[n.index].hash) { r->foe=i; break; }
        }
    } else if (!strcmp(name,"item") && payload>=0 && payload<g->materials) r->item=payload;
    else if (!strcmp(name,"hunt") && r->item<g->materials) {
        int k=source(r,g->items[r->item].hash);
        if (k<0) return 0;
        open_raid(r,k);
    } else return 0;
    r->dirty=true;
    return 1;
}

static void text(const duo_host *h,const char *key,const char *format,...) {
    char value[320];
    va_list ap; va_start(ap,format);
    vsnprintf(value,sizeof value,format,ap); va_end(ap);
    h->string(h->ctx,key,value);
}
// The same for a numbered key such as "row3".
static void slot(const duo_host *h,const char *prefix,int i,const char *format,...) {
    char key[24],value[160];
    va_list ap; va_start(ap,format);
    vsnprintf(value,sizeof value,format,ap); va_end(ap);
    snprintf(key,sizeof key,"%s%d",prefix,i);
    h->string(h->ctx,key,value);
}
static void flag(const duo_host *h,const char *prefix,int i,int value) {
    char key[24];
    snprintf(key,sizeof key,"%s%d",prefix,i);
    h->integer(h->ctx,key,value);
}
static int tip(const duo_host *h,const char *s,int offset) {
    int pos=offset;
    for (int i=0;i<4;i++) {
        int n=strlen(s+pos);
        if (n>LINE) {
            n=LINE;
            while (n && s[pos+n]!=' ') n--;
            if (!n) n=LINE;
        }
        slot(h,"tip",i,"%.*s",n,s+pos);
        pos+=n;
        while (s[pos]==' ') pos++;
    }
    return s[pos]?pos:0;
}
static const char *called(const Material *m,int rare) {
    return *m->names[rare]?m->names[rare]:m->names[!rare];
}
static unsigned stock(const Report *r,int item) {
    const uint32_t *have=r->progress.have[item];
    return have[0]+have[1];
}
static void raid_page(Report *r,const duo_host *h) {
    Guide *g=&r->guide;
    Progress *s=&r->progress;
    Raid *a=g->raids+r->raid;
    int shown=0,at=0,next=goal(r);
    for (int i=0;i<g->count;i++) if (visible(r,i)) { shown++; if (i<=r->raid) at++; }
    h->integer(h->ctx,"art",g->count>0);
    text(h,"title","%s",g->count?a->name:"Raid data unavailable");
    text(h,"banner","module:raid_%s",a->id);
    text(h,"where","%d of %d",at,shown);
    text(h,"level",a->level>1?"Lv. %u":"Any level",a->level);
    // How the raid compares with you: 0 unknown, 1 fine, 2 tough.
    h->integer(h->ctx,"danger",!r->live || a->level<2?0:a->level>s->level?2:1);
    text(h,"status",s->done[r->raid]?"Cleared":s->last==a->hash?"Last visited":s->seen[r->raid]?"Open":r->live?"Not open yet":"");
    h->integer(h->ctx,"cleared",s->done[r->raid]);
    if (next<0) text(h,"goal","All open raids cleared");
    else if (next==r->raid) text(h,"goal","Suggested raid");
    else text(h,"goal","Try next: %s",g->raids[next].name);
    for (int i=0;i<FOES;i++) {
        Foe *f=g->count && i<a->n?enemy(g,a->foes[i]):NULL;
        flag(h,"foe",i,f!=NULL);
        flag(h,"foeon",i,f && i==r->foe);
        if (!f) continue;
        slot(h,"foeart",i,"module:Enemy/%s",f->id);
        slot(h,"foename",i,"%s",f->name);
    }
    Foe *f=g->count && a->n?enemy(g,a->foes[r->foe%a->n]):NULL;
    int k=f?material(g,f->drop):-1;
    h->integer(h->ctx,"enemy",f!=NULL);
    h->integer(h->ctx,"drop",k>=0);
    r->more=f?tip(h,*f->tip?f->tip:"No tactics on file for this enemy.",r->offset):tip(h,"The game lists no enemies for this raid.",0);
    text(h,"foe","%s",f?f->name:"");
    text(h,"moretip","%s",r->more || r->offset?"Tap for more":"");
    if (k>=0) {
        text(h,"dropart","module:EnemyMaterial/%s",g->items[k].id);
        text(h,"dropname","%s",called(g->items+k,0));
        text(h,"drophave",r->live?"You have %u":"",stock(r,k));
    }
}
static void shop_page(Report *r,const duo_host *h) {
    Guide *g=&r->guide;
    Progress *s=&r->progress;
    int count[4]={0},pages=(g->builds+ROWS-1)/ROWS;
    sort(r);
    for (int i=0;i<g->builds;i++) count[state(r,i)]++;
    if (r->live) text(h,"shopsum",count[READY]?"%d ready to build":"Nothing ready yet",count[READY]);
    else text(h,"shopsum","%d blueprints",g->builds);
    h->integer(h->ctx,"ready",r->live && count[READY]);
    text(h,"shopdone",r->live?"%d of %d built":"",count[BUILT],g->builds);
    text(h,"shoppage","%d / %d",pages?r->page+1:0,pages);
    for (int i=0;i<ROWS;i++) {
        int j=r->page*ROWS+i,plan=j<g->builds?r->order[j]:-1;
        flag(h,"plan",i,plan>=0);
        flag(h,"planon",i,plan>=0 && plan==r->plan);
        flag(h,"planready",i,plan>=0 && r->live && state(r,plan)==READY);
        flag(h,"plandone",i,plan>=0 && r->live && state(r,plan)==BUILT);
        if (plan<0) continue;
        Plan *p=g->plans+plan;
        slot(h,"planname",i,"%s",p->name);
        flag(h,"planpic",i,*p->art);
        slot(h,"planart",i,"module:%s",p->art);
        enum State now=state(r,plan);
        if (!r->live || now==LOCKED) slot(h,"planstate",i,"Ship level %u",p->level);
        else if (now==SHORT) slot(h,"planstate",i,"%d%% there",100-shortfall(r,plan)/10);
        else slot(h,"planstate",i,"%s",now==READY?"Ready to build":"Built");
    }
    Plan *p=g->plans+r->plan;
    enum State now=state(r,r->plan);
    h->integer(h->ctx,"plan",g->builds>0);
    h->integer(h->ctx,"planpic",g->builds && *p->art);
    text(h,"planname","%s",p->name);
    text(h,"planart","module:%s",p->art);
    text(h,"plankind",p->type==2?"Gadget":p->type==1?"Ship facility":"Hideout ship");
    text(h,"planstate","%s",!r->live?"":now==READY?"Ready to build":now==BUILT?"Built":now==LOCKED?"Raise the ship first":"Still collecting");
    h->integer(h->ctx,"planready",r->live && now==READY);
    // The ship's level, shards, then up to four materials.
    for (int i=0;i<6;i++) {
        bool cost=i==1,here=g->builds && (i==0 || (cost?p->cost>0:i-2<p->n && p->needs[i-2].index>=0));
        flag(h,"need",i,here);
        flag(h,"needpic",i,here && i>1);
        flag(h,"needok",i,0);
        slot(h,"needfrom",i,"");
        if (!here) continue;
        Need n=i>1?p->needs[i-2]:(Need){0};
        unsigned have=i==0?s->ship:cost?s->shards:s->have[n.index][n.rare],want=i==0?p->level:cost?p->cost:(unsigned)n.amount;
        slot(h,"needname",i,"%s",i==0?"Ship level":cost?"Shards":called(g->items+n.index,n.rare));
        if (r->live) slot(h,"needcount",i,"%u / %u",have,want);
        else slot(h,"needcount",i,"%u",want);
        flag(h,"needok",i,r->live && have>=want);
        if (i<2) continue;
        slot(h,"needart",i,"module:EnemyMaterial/%s",g->items[n.index].id);
        int k=source(r,g->items[n.index].hash);
        if (k<0) slot(h,"needfrom",i,"No open raid lists it");
        else if (!r->live || have<want) slot(h,"needfrom",i,"Find it: %s",g->raids[k].name);
    }
}
static void log_page(Report *r,const duo_host *h) {
    Guide *g=&r->guide;
    Progress *s=&r->progress;
    int values[]={s->cleared,s->scrolls,s->relics,s->compasses,s->gadgets};
    for (int i=0;i<5;i++) slot(h,"total",i,r->live?"%d":"\xe2\x80\x93",values[i]);
    for (int i=0;i<SHELF;i++) {
        bool here=i<g->materials;
        flag(h,"item",i,here);
        flag(h,"itemon",i,here && i==r->item);
        if (!here) continue;
        slot(h,"itemart",i,"module:EnemyMaterial/%s",g->items[i].id);
        slot(h,"itemhave",i,r->live?"%u":"\xe2\x80\x93",stock(r,i));
        flag(h,"itemnone",i,r->live && !stock(r,i));
    }
    if (r->item>=g->materials) return;
    Material *m=g->items+r->item;
    int k=source(r,m->hash),most=0,plans=0;
    for (int i=0;i<g->builds;i++) if (state(r,i)!=BUILT) for (int j=0;j<g->plans[i].n;j++)
        if (g->plans[i].needs[j].index==r->item) { most+=g->plans[i].needs[j].amount; plans++; }
    text(h,"itemname","%s",called(m,0));
    if (plans) text(h,"itemuse","%d blueprint%s still need %d in total",plans,plans>1?"s":"",most);
    else text(h,"itemuse","No blueprint needs more");
    if (k>=0) text(h,"itemfrom","Find it: %s",g->raids[k].name);
    else text(h,"itemfrom","No open raid lists it");
    h->integer(h->ctx,"itemfind",k>=0);
}
static void render(Report *r,const duo_host *h) {
    Progress *s=&r->progress;
    h->integer(h->ctx,"live",r->live);
    text(h,"guide",r->all?"All raids":"Open raids");
    text(h,"stat0",r->live?"Level %u":"No progress yet",s->level);
    text(h,"stat1",r->live?"Ship %u":"",s->ship);
    text(h,"stat2",r->live?"%u shards":"",s->shards);
    text(h,"stat3",r->live?"%u skill points":"",s->points);
    raid_page(r,h);
    shop_page(r,h);
    log_page(r,h);
}
static void sample(void *instance,const duo_host *h) {
    Report *r=instance;
    if (!r->loaded) {
        guide(&r->guide,h);
        r->loaded=true;
        r->dirty=true;
    }
    uint64_t now=h->tick(h->ctx);
    if (now>=r->next) {
        r->next=now+45;
        Progress s={0};
        bool valid=progress(h,&r->guide,&s);
        if (valid && (!r->live || memcmp(&s,&r->progress,sizeof s))) {
            int k=location(&r->guide,s.last);
            bool moved=s.last!=r->progress.last,first=!r->live;
            r->progress=s;
            if (k>=0 && moved) open_raid(r,k);
            if (first && r->guide.builds) { sort(r); r->plan=r->order[0]; }
            r->dirty=true;
        }
        if (valid!=r->live) r->dirty=true;
        r->live=valid;
    }
    if (r->dirty) { render(r,h); r->dirty=false; }
}
static duo_bool image(void *instance,const duo_host *h,const char *key,void *dst,duo_pixels send) {
#ifdef __ANDROID__
    Report *r=instance;
    if (!strcmp(key,"module:tape")) return picture(h,"Layout/WdmMapPointStage_00.Nin_Ounce_NVN2.blarc.zs","NetTape_01",dst,send);
    if (!strncmp(key,"module:raid_",12)) {
        for (int i=0;i<r->guide.count;i++) if (!strcmp(key+12,r->guide.raids[i].id)) {
            char path[128];
            snprintf(path,sizeof path,"UI/Tex/Dungeon/%s_crop.bntx.zs",r->guide.raids[i].id);
            return picture(h,path,NULL,dst,send);
        }
    }
    if (strchr(key,'/') && !strstr(key,"..")) {
        char path[128];
        snprintf(path,sizeof path,"UI/Tex/%s.bntx.zs",key+7);
        return picture(h,path,NULL,dst,send);
    }
#endif
    if (strcmp(key,"module:ink")) return 0;
    uint8_t *buf=malloc(620*540*4);
    if (!buf) return 0;
    for (int y=0;y<540;y++) for (int x=0;x<620;x++) {
        uint8_t *p=buf+4*(620*y+x);
        float a=sinf(x*.041f)+cosf(y*.055f)+sinf(x*.018f+y*.023f);
        int d=x+2*y+21*a;
        int dot=(x%8-4)*(x%8-4)+(y%8-4)*(y%8-4);
        int tint=dot<5?9:0;
        p[0]=(d<246 || d>1365?72:31)+tint;
        p[1]=(d<246 || d>1365?47:29)+tint;
        p[2]=(d<246 || d>1365?124:50)+tint;
        p[3]=255;
    }
    send(dst,620,540,buf,620*540*4);
    free(buf);
    return 1;
}
const duo_extensions *eden_dsmod_get_extensions(uint32_t version,uint64_t hash) {
    static const duo_extensions ext={.header={1,sizeof ext,DUO_EXT},.action=action,.image=image};
    return version==1 && hash==DUO_EXT?&ext:NULL;
}
const duo_module *eden_dsmod_get_module(uint32_t version,uint64_t hash) {
    static const duo_module mod={.version=1,.size=sizeof mod,.hash=DUO_ABI,.title=UINT64_C(0x0400380020056000),
        .name="Raid report",.required=DUO_ROM|DUO_IMAGES,.accept=accept,.create=create,.destroy=free,.sample=sample};
    return version==1 && hash==DUO_ABI?&mod:NULL;
}
