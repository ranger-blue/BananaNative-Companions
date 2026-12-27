// Field journal for Pokopia 3.0.0. All state belongs to this companion session.
#include "tables.h"
#include "terrain.h"
#include <stdarg.h>
#include <time.h>
#include "icons.h"
#include "locator.h"

enum { INVENTORY, HABITAT, RESIDENT, BOX, CRAFT, LISTS, TASKS=6 };
static const char *sections[]={"Inventory","Habitats","Residents","Storage","Recipes"};
static const int per_page[]={12,4,12,8,6};
typedef struct { int id, count; } Row;
typedef struct {
    Table items, names, pokemon, habitats, hints;
    Table recipes;
    Art art;
    int slot[1028];
    Location locations[1028];
    Snapshot snapshot;
    int recipe_ids[1500], have[6000], recipe, batches, all, build, full_dex;
    int tasks,locate;
    time_t due[3],clock,day;
    uint32_t key_of[6000][4];
    uint8_t seat[6000];
    uint8_t done[501][6];
    char query[18];
    Tile *map;
    uint8_t *common;
    struct timespec stamp, stage_stamp;
    int state, area, pin, hidden, multiple, dirty, revision, live_bag, live_pos;
    int count[LISTS], page[LISTS];
    Row rows[LISTS][BOXES*100];
    float x,z,at_x,at_z,way_x,way_z;
    uint8_t bag[120*5];
    char key[64];
} Journal;

static duo_bool accept(const char *id) {
    return id && !strncasecmp(id,"24b7f2793553d9d274609fdd0db4b90f",32);
}
static void destroy(void *p) {
    Journal *j=p;
    free(j->art.assets); free(j->recipes.bytes);
    free(j->items.bytes); free(j->names.bytes); free(j->pokemon.bytes);
    free(j->habitats.bytes); free(j->hints.bytes);
    free(j->map); free(j->common); free(j);
}
static void text(const duo_host *h,const char *key,const char *fmt,...) {
    char value[1024];
    va_list args;
    va_start(args,fmt);
    int n=vsnprintf(value,sizeof value,fmt,args);
    va_end(args);
    h->string(h->ctx,key,n>=0 && n<sizeof value?value:"");
}
static const uint8_t *house(Journal *j,int id) {
    return j->common+HOMES+id*21;
}
static int placed(const uint8_t *home) {
    return *home && home[3]>0 && home[3]<100 && half(home+6)<SIDE && half(home+10)<SIDE;
}
static const char *name_for(Journal *j,int tab,int id) {
    if (tab==RESIDENT) return entry(j->pokemon,id-4);
    if (tab==HABITAT) return entry(j->habitats,id);
    if (id>=j->items.rows) return "";
    return entry(j->names,half(j->items.bytes+64+id*56+34));
}

// Forms of one species share a name. Their order in the table is the order of the pictures.
static void picture(Journal *j,int id,char *out,size_t n) {
    const char *title=name_for(j,RESIDENT,id);
    int nth=0;
    if (*title) for (int i=4;i<id;i++) nth+=!strcmp(title,name_for(j,RESIDENT,i));
    portrait(out,n,title,nth);
}

#include "planner.h"
#include "atlas.h"

static void *create(const duo_host *h,const char *config) {
    Journal *j=calloc(1,sizeof *j);
    if (!j) return NULL;
    j->dirty=1;
    j->locate=1; j->batches=1;
    j->recipes=table(h,551,1500,44);
    index_art(&j->art,h);
    j->items=table(h,1097,6000,56);
    j->names=table(h,4915,4000,32);
    j->pokemon=table(h,2440,1024,8);
    j->habitats=table(h,4798,501,12);
    j->hints=table(h,4807,501,8);
    if (!j->items.bytes || !j->names.bytes || !j->pokemon.bytes || !j->habitats.bytes || !j->hints.bytes)
        h->log(h->ctx,1,"Pokopia: incomplete LINKDATA tables");
    index_items(j);
    return j;
}
static void catalogue(Journal *j) {
    memset(j->count,0,sizeof j->count);
    if (!j->common) return;
    for (int i=0;i<120;i++) {
        const uint8_t *p=j->bag+i*5;
        int id=half(p)&8191;
        if (id && p[4]) j->rows[INVENTORY][j->count[INVENTORY]++]=(Row){id,p[4]};
    }
    supplies(j);
    for (int i=1;i<=500;i++) {
        int flags=j->common[HABITATS+i*12]&3;
        if (j->full_dex>1 && (flags&2)) continue;
        if (j->full_dex==3 && !buildable(j,entry(j->habitats,i))) continue;
        if (flags || (j->full_dex && *entry(j->habitats,i))) j->rows[HABITAT][j->count[HABITAT]++]=(Row){i,flags};
    }
    for (int i=4;i<1028;i++) {
        const uint8_t *v=j->common+i*374;
        if (memcmp(v+1,(uint8_t[16]){0},16))
            j->rows[RESIDENT][j->count[RESIDENT]++]=(Row){i,half(v+17)};
    }
}
static const char *missing_save(const Journal *j) {
    return j->state==OLDER?"Old save. Save in the game to update it.":
           j->state==NO_SAVE?"No saved game yet":"Waiting for a compatible save";
}
static int pages(Journal *j,int tab) {
    return j->count[tab] ? (j->count[tab]+per_page[tab]-1)/per_page[tab] : 1;
}
// Game descriptions contain line breaks and inline icon tags.
static void clean(char *text) {
    char *to=text;
    for (char *p=text;*p;p++) {
        char *end=*p=='<'?strchr(p,'>'):NULL;
        if (end) {
            if (!strncmp(p,"<br>",4)) *to++=' ';
            p=end;
        } else *to++=(*p=='\n'||*p=='\r')?' ':*p;
    }
    *to=0;
}

static void list(Journal *j,const duo_host *h,int tab) {
    char key[64];
    const char *name=sections[tab];
    int count=j->count[tab], total=pages(j,tab);
    if (j->page[tab]>=total) j->page[tab]=total-1;
    snprintf(key,sizeof key,"page%s",name);
    text(h,key,"%d of %d   /   %d %s",j->page[tab]+1,total,count,
         tab==RESIDENT?"friends":tab==INVENTORY?"stacks":"entries");
    snprintf(key,sizeof key,"empty%s",name);
    text(h,key,"%s",count?"":!j->common?missing_save(j):tab==HABITAT && j->full_dex==3?"No new habitat has all its pieces yet":"No entries yet");
    for (int i=0;i<per_page[tab];i++) {
        int n=j->page[tab]*per_page[tab]+i;
        snprintf(key,sizeof key,"%s%don",name,i);
        h->integer(h->ctx,key,n<count);
        if (n>=count) continue;
        Row row=j->rows[tab][n];
        const char *title=name_for(j,tab,row.id);
        snprintf(key,sizeof key,"%s%d",name,i);
        if (*title) text(h,key,"%c%s",toupper((uint8_t)*title),title+1);
        else text(h,key,"#%d",row.id);
        snprintf(key,sizeof key,"%s%ddetail",name,i);
        if (tab==BOX) text(h,key,"Box %d  × %d",row.count/256,row.count%256);
        if (tab==INVENTORY || tab==CRAFT) text(h,key,"× %d",row.count);
        if (tab==RESIDENT) text(h,key,"%d%s",row.count,(j->locations[row.id].source || placed(house(j,row.id)))?"  ›":"");
        if (tab!=HABITAT) {
            snprintf(key,sizeof key,"%s%dicon",name,i);
            char art[32]="";
            if (tab==RESIDENT) picture(j,row.id,art,sizeof art);
            if (tab==RESIDENT) text(h,key,*art?"module:%s":"",art);
            else text(h,key,"module:item_%04d_m",row.id);
        }
        if (tab==HABITAT) {
            text(h,key,"%s",row.count&2?"Found":row.count?"Hint":"Unknown");
            const char *hint=entry(j->hints,row.id);
            char lines[513];
            strcpy(lines,hint);
            clean(lines);
            char *split=strlen(lines)>60?strchr(lines+48,' '):NULL;
            if (split) *split++=0;
            snprintf(key,sizeof key,"%s%d0",name,i); text(h,key,"%s",lines);
            snprintf(key,sizeof key,"%s%d1",name,i); text(h,key,"%s",split?split:"");
        }
    }
}

static struct timespec modified(int area) {
    char path[1024];
    struct stat s;
    if (!path_for(path,area) || stat(path,&s)) return (struct timespec){0};
#ifdef __APPLE__
    return s.st_mtimespec;
#else
    return s.st_mtim;
#endif
}
static int changed(struct timespec a,struct timespec b) {
    return a.tv_sec!=b.tv_sec || a.tv_nsec!=b.tv_nsec;
}
static int next_area(int start) {
    for (int i=0;i<99;i++) {
        int n=(start+i)%99+1;
        if (modified(n).tv_sec) return n;
    }
    return 0;
}
static void select_area(Journal *j,int area) {
    if (j->area==area) return;
    free(j->map);
    j->map=NULL;
    memset(&j->snapshot,0,sizeof j->snapshot);
    j->area=area;
    j->multiple=next_area(area)!=area;
    j->live_pos=0;
    j->stage_stamp=(struct timespec){0};
    j->dirty=1;
}
static void refresh(Journal *j) {
    struct timespec now=modified(0);
    if (now.tv_sec && changed(now,j->stamp)) {
        uint8_t *common=saved(0,COMMON);
        if (common) {
            if (j->area && !j->multiple) j->multiple=next_area(j->area)!=j->area;
            free(j->common);
            j->common=common; j->stamp=now; j->dirty=1;
            if (!j->live_bag) memcpy(j->bag,common+BAG,sizeof j->bag);
            if (!j->locate && j->pin>0 && (!placed(house(j,j->pin)) || house(j,j->pin)[3]!=j->area)) j->pin=0;
        }
    }
    if (!j->common) {
        int state=save_state();
        if (state!=j->state) { j->state=state; j->dirty=1; }
        return;
    }
    if (!j->area) select_area(j,next_area(0));
    if (!j->area) return;
    now=modified(j->area);
    if (now.tv_sec && changed(now,j->stage_stamp)) {
        float x,z;
        Snapshot snapshot;
        Tile *map=terrain(j->area,&x,&z,&snapshot);
        if (map) {
            free(j->map);
            j->map=map; j->snapshot=snapshot;
            j->x=x; j->z=z; j->stage_stamp=now;
            snprintf(j->key,sizeof j->key,"module:terrain-%d-%d",j->area,++j->revision);
            j->dirty=1;
        }
    }
}
static duo_bool action(void *p,const char *name,int64_t arg) {
    Journal *j=p;
    j->dirty=1;
    if (!strcmp(name,"locate")) { j->locate=!j->locate; j->pin=0; return 1; }
    if (plan_action(j,name,arg)) return 1;
    if (!strcmp(name,"waypoint")) {
        if (!j->map) return 0;
        j->way_x=((uint32_t)arg>>16)*(SIDE/65535.f);
        j->way_z=((uint32_t)arg&65535)*(SIDE/65535.f);
        if (j->way_x>=SIDE || j->way_z>=SIDE) return 0;
        j->pin=-1;
        float near=3.0f;
        if (!j->hidden) for (int i=0;i<j->count[RESIDENT];i++) {
            int id=j->rows[RESIDENT][i].id;
            Location l=j->locations[id];
            if (!l.source) continue;
            float d=hypotf(j->way_x-l.x,j->way_z-l.z);
            if (d<near) { j->pin=id; near=d; }
        }
        return 1;
    }
    if (!strcmp(name,"pin")) {
        int base=j->page[RESIDENT]*per_page[RESIDENT];
        if (arg<0 || arg>=per_page[RESIDENT] || base+arg>=j->count[RESIDENT]) return 0;
        int id=j->rows[RESIDENT][base+arg].id;
        const uint8_t *home=house(j,id);
        if (j->locations[id].source) { j->pin=id; return 1; }
        if (!placed(home) || !modified(home[3]).tv_sec) return 0;
        j->pin=id;
        select_area(j,home[3]);
        return 1;
    }
    if (!strcmp(name,"area")) { j->pin=0; select_area(j,next_area(j->area)); return 1; }
    if (!strcmp(name,"homes")) { j->hidden=!j->hidden; return 1; }
    if (!strcmp(name,"focus")) {
        float near=1e9f;
        int best=0;
        if (!j->pin) for (int i=0;i<j->count[RESIDENT];i++) {
            int id=j->rows[RESIDENT][i].id;
            Location l=j->locations[id];
            float d=hypotf(l.x-j->at_x,l.z-j->at_z);
            if (l.source && d<near) { best=id; near=d; }
        }
        j->pin=best;
        return 1;
    }
    for (int t=0;t<LISTS;t++) if (!strcmp(name,sections[t]) && (arg==1 || arg==-1)) {
        int n=pages(j,t);
        j->page[t]=(j->page[t]+arg+n)%n;
        return 1;
    }
    return 0;
}

#include "paper.h"
static duo_bool image(void *p,const duo_host *h,const char *key,void *dst,duo_pixels send) {
    Journal *j=p;
    if (!strcmp(key,"module:paper")) return paper(dst,send);
    if (!strcmp(key,"module:atlas")) return atlas(j,h,dst,send);
    if (!strcmp(key,"module:pin")) {
        symbol(!strcmp(key,"module:pin"),dst,send);
        return 1;
    }
    if (!strncmp(key,"module:item_",12) || !strncmp(key,"module:icon_poke_",17))
        return icon(&j->art,h,key+7,dst,send);
    return (!strcmp(key,j->key) || !strcmp(key,"module:terrain")) && paint_map(j->map,dst,send);
}

// Runtime rows have a 16-byte stride. The first five bytes match the saved slot.
// Require agreement with a nonempty committed bag before following changes.
static int inventory(Journal *j,const duo_host *h) {
    uint8_t raw[120*16], slots[120*5];
    uint64_t base=h->start(h->ctx);
    if (!base || !h->read(h->ctx,base+0x7d8b86c8,raw,sizeof raw)) return 0;
    int matches=0, occupied=0;
    for (int i=0;i<120;i++) {
        const uint8_t *p=raw+i*16;
        int id=half(p)&8191;
        if (id>=6000 || (!!id != !!p[4])) return 0;
        if (id) occupied++;
        if (id && !memcmp(j->common+BAG+i*5,p,5)) matches++;
        memcpy(slots+i*5,p,5);
    }
    if (!occupied || (!j->live_bag && matches<2)) return 0;
    if (memcmp(slots,j->bag,sizeof slots)) {
        j->dirty=1;
        memcpy(j->bag,slots,sizeof slots);
    }
    return 1;
}

// A stage stores the last outdoor spawn. Match that anchor before trusting the
// runtime position, which continues to move after the player leaves home.
static int player(Journal *j,const duo_host *h,float *x,float *z) {
    uint64_t base=h->start(h->ctx);
    float anchor[3],pos[19];
    if (!j->map || !base || !h->read(h->ctx,base+0x72b8fca4,anchor,sizeof anchor) ||
        !h->read(h->ctx,base+0x81a3a7e0,pos,sizeof pos)) return 0;
    if (!(fabsf(1024+anchor[0]/100-j->x)<.02f && fabsf(1024+anchor[2]/100-j->z)<.02f &&
          pos[17]>0 && pos[17]<12800 && fabsf(pos[16]-pos[0])<600 &&
          fabsf(pos[18]-pos[2])<600 && fabsf(pos[17]-pos[1])<600)) return 0;
    float a=1024+pos[16]/100, b=1024+pos[18]/100;
    if (!(a>=0 && a<SIDE && b>=0 && b<SIDE) || !j->map[(int)b*SIDE+(int)a].kind) return 0;
    *x=a; *z=b;
    return 1;
}

static void homes(Journal *j,const duo_host *h) {
    char key[24];
    int n=0,kinds[64]={0};
    if (!j->hidden) for (int i=0;i<j->count[RESIDENT] && n<64;i++) {
        Location l=j->locations[j->rows[RESIDENT][i].id];
        if (!l.source) continue;
        snprintf(key,sizeof key,"hx%d",n); h->number(h->ctx,key,l.x);
        snprintf(key,sizeof key,"hy%d",n); h->number(h->ctx,key,-l.z);
        int slot=j->slot[j->rows[RESIDENT][i].id];
        kinds[n++]=slot && l.source!=1?slot:1;
    }
    for (int i=0;i<64;i++) {
        snprintf(key,sizeof key,"home%d",i); h->integer(h->ctx,key,kinds[i]);
    }
}
static void sample(void *p,const duo_host *h) {
    Journal *j=p;
    uint64_t tick=h->tick(h->ctx);
    reminders(j,h);
    if (j->dirty || tick%300==1) refresh(j);
    if (j->common && (j->dirty || tick%20==1)) {
        int ok=inventory(j,h);
        if (!ok) memcpy(j->bag,j->common+BAG,sizeof j->bag);
        if (ok!=j->live_bag) j->dirty=1;
        j->live_bag=ok;
    }
    if (!j->dirty && tick%4) return;
    float x=j->x,z=j->z;
    int live=player(j,h,&x,&z);
    j->at_x=x; j->at_z=z;
    if (j->dirty) catalogue(j);
    if (j->dirty || tick%12==0) {
        memset(j->locations,0,sizeof j->locations);
        if (live && j->locate) actors(j->locations,h,j->map);
        for (int i=0;i<j->count[RESIDENT];i++) {
            int id=j->rows[RESIDENT][i].id;
            const uint8_t *home=house(j,id);
            Location *l=&j->locations[id];
            if (j->locate && !l->source) *l=position(j->snapshot.actors+26*id,2,j->map);
            if (!l->source && placed(home) && home[3]==j->area)
                *l=(Location){half(home+6),half(home+10),1};
        }
        homes(j,h);
    }
    if (j->pin<0) { x=j->way_x; z=j->way_z; }
    if (j->pin>0) {
        Location l=j->locations[j->pin];
        if (l.source) { x=l.x; z=l.z; }
        else { j->pin=0; j->dirty=1; }
    }
    h->number(h->ctx,"mx",x); h->number(h->ctx,"my",-z);
    if (j->pin) text(h,"coords","%.0f blocks away",hypotf(x-j->at_x,z-j->at_z));
    else text(h,"coords","X %.0f   Z %.0f",x,z);
    if (live!=j->live_pos) { j->live_pos=live; j->dirty=1; }
    text(h,"statusMap","%s",!j->map?"No terrain":j->pin<0?"Map pin":j->pin?
         (const char *[]){ "","Saved home","Saved location","Live resident" }[j->locations[j->pin].source]:
         live?"Outdoor position":"Last save");
    if (!j->dirty) return;
    j->dirty=0;
    for (int t=0;t<LISTS;t++) list(j,h,t);
    plans(j,h);
    h->integer(h->ctx,"ready",!!j->map);
    text(h,"terrain","%s",j->key);
    text(h,"notice","%s",j->map?"":!j->common?missing_save(j):"Waiting for a saved area");
    text(h,"mode","%s",j->locate?"Find residents":"Find homes");
    text(h,"statusInventory","%s",j->live_bag?"Live bag":"Last save");
    text(h,"dex","%s",(const char *[]){"My Dex","All habitats","Undiscovered","Ready to build"}[j->full_dex]);
    text(h,"statusResidents","Last save   /   Friendship points");
    text(h,"target","%s",j->pin<0?"Waypoint":j->pin?name_for(j,RESIDENT,j->pin):live?"You":"Saved position");
    text(h,"focus","%s",j->pin?"Back to you":j->locate?"Nearest friend":"Nearest home");
    text(h,"homes","%s",j->hidden?"Show markers":"Hide markers");
    text(h,"area","Area %02d",j->area);
    h->integer(h->ctx,"multiple",j->multiple);
}

const duo_module *eden_dsmod_get_module(uint32_t version,uint64_t hash) {
    static const duo_module m={.version=1,.size=sizeof m,.hash=DUO_ABI,.title=UINT64_C(0x0400A3A01EE4C000),
        .name="Field journal",.required=DUO_ROM|DUO_IMAGES,.accept=accept,.create=create,.destroy=destroy,.sample=sample};
    return version==1 && hash==DUO_ABI?&m:NULL;
}
const duo_extensions *eden_dsmod_get_extensions(uint32_t version,uint64_t hash) {
    static const duo_extensions ext={.header={1,sizeof ext,DUO_EXT},.action=action,.image=image};
    return version==1 && hash==DUO_EXT?&ext:NULL;
}
