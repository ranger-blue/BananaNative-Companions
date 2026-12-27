// Kingdoms, Moons, regional coins and Crazy Cap stores, read from the save file and the game's own lists.
// The README says what each value was checked against.
#include "duo_abi.h"
#include "../../common/byml.h"
#include "../../common/pictures.h"
#include <strings.h>

#include "atlas.h"
#include "save.h"
enum { ROWS=14, CELLS=12, STORES=13, FEATS=61, SCALE=1000 };
typedef struct { float x,y; } Point;
typedef struct {
    int world,scenario;
    float view[8];
    uint8_t *pixels;
    Point spot[MOONS];
    bool shown[MOONS];
} Map;
typedef struct { uint8_t *p; int w,h,cell[2]; } Sheet;    // an icon font, its cells are stored upside down
typedef struct {
    unsigned tick,revision;
    int world,pick,page,named;             // named: the kingdom whose Moon names are loaded
    bool follow,names,missing,fresh,texts;
    char title[WORLDS][48],region[WORLDS][48],good[WORLDS][GOODS][64],feat[MOONS][64],moon[MOONS][96],language[8];
    Atlas atlas;
    Save save;
    Map map;
    Sheet icons,pictures;
} Board;
// The game counts its kingdoms in another order than the journey.
static const uint8_t journey[WORLDS]={0,1,2,4,3,5,6,7,9,8,10,11,12,13,14,15,16};
static const struct { const char *name; int coin; } regions[]={
    {"Cap",48},{"Waterfall",49},{"Sand",50},{"Forest",51},{"Lake",52},{"Clash",53},{"City",54},{"Sea",55},
    {"Snow",56},{"Lava",57},{"Sky",58},{"Moon",59},{"Peach",60}};

static bool has(const Save *s,const Moon *m) { return m->flags&FEAT?s->feat[m->id]:m->id<IDS && s->moon[m->id]; }
enum { TO_FIND, FOUND, LATER, LOCKED };
// The chapters do not simply count up: the game moves Cascade from 2 to 7 when the Odyssey leaves, and to 3 after the ending.
static bool rock_open(const Board *r,int world) { return !r->atlas.world[world].rock || r->save.scenario[world]==r->atlas.world[world].rock; }
static int state_of(const Board *r,int world,const Moon *m) {
    if (has(&r->save,m)) return FOUND;
    int scene=r->save.scenario[world];
    if (m->flags&ROCK && !rock_open(r,world)) return LOCKED;
    return m->scenes && scene>0 && scene<=SCENES && !(m->scenes>>(scene-1)&1)?LATER:TO_FIND;
}
static int look_of(const Board *r,int world,const Moon *m) { int s=state_of(r,world,m); return s==LOCKED?LATER:s; }
// The Moons of the list beside the map: all of them, or only the missing ones.
static int listed(const Board *r,uint8_t to[MOONS]) {
    const World *w=r->atlas.world+r->world;
    int n=0;
    for (int i=0;i<w->moons;i++) if (!r->missing || !has(&r->save,w->moon+i)) to[n++]=i;
    return n;
}
static void turn_to(Board *r,int pick) {
    uint8_t list[MOONS];
    int n=listed(r,list);
    for (int i=0;i<n;i++) if (list[i]==pick) r->page=i/ROWS;
}
static bool stores(const World *w) { return w->goods>0; }

static const float *place_of_moon(const Moon *m,int scene) {
    if (scene>0 && scene<=SCENES && m->placed>>(scene-1)&1) return m->at[scene-1];
    for (int s=0;s<SCENES;s++) if (m->placed>>s&1) return m->at[s];
    return NULL;
}
static Point project(const float *v,const float *at) {
    float x=v[0]*at[0]+v[1]*at[1]+v[2]*at[2]+v[3],y=v[4]*at[0]+v[5]*at[1]+v[6]*at[2]+v[7];
    return (Point){.5f+x/2,.5f-y/2};
}
// Moons behind the same door would hide each other, so they line up beside it.
static void place_moons(Board *r) {
    Map *m=&r->map;
    const World *w=r->atlas.world+m->world;
    const float near=26.f/1024,step=34.f/1024;
    for (int i=0;i<w->moons;i++) {
        const Moon *k=w->moon+i;
        m->shown[i]=false;
        const float *at=place_of_moon(k,r->save.scenario[m->world]);
        if (!at || state_of(r,m->world,k)==LOCKED) continue;
        Point p=project(m->view,at),q=p;
        if (p.x<.01f || p.y<.01f || p.x>.99f || p.y>.99f) continue;
        for (int turn=1;turn<24;turn++) {
            bool free=true;
            for (int j=0;j<i && free;j++) free=!m->shown[j] || hypotf(m->spot[j].x-q.x,m->spot[j].y-q.y)>=near;
            if (free) break;
            q=(Point){p.x+step*(turn%4),p.y+step*(turn/4)};
        }
        m->spot[i]=(Point){fminf(q.x,.98f),fminf(q.y,.98f)};
        m->shown[i]=true;
    }
}
#ifdef __ANDROID__
#include "art.h"
#endif

static duo_bool accept(const char *id) {
    return id && (!strncasecmp(id,"dfc5bb2d13bddab19e37f703dc40dff8",32) || !strncasecmp(id,"b424be150a8e7d78701cbe7a439d9ebf",32));
}
static void *create(const duo_host *h,const char *json) {
    (void)h;
    (void)json;
    Board *r=calloc(1,sizeof *r);
    if (r) { r->follow=true; r->pick=r->named=r->map.world=-1; }
    return r;
}
static void destroy(void *p) {
    Board *r=p;
    if (r) { free(r->map.pixels); free(r->icons.p); free(r->pictures.p); }
    free(r);
}

static void number_at(const duo_host *h,const char *prefix,int i,int value) {
    char key[24];
    snprintf(key,sizeof key,"%s%d",prefix,i);
    h->integer(h->ctx,key,value);
}
static void text_at(const duo_host *h,const char *prefix,int i,const char *value) {
    char key[24];
    snprintf(key,sizeof key,"%s%d",prefix,i);
    h->string(h->ctx,key,value);
}
static Bytes messages(const Board *r,const duo_host *h,const char *file) {
    char path[96];
    snprintf(path,sizeof path,"LocalizedData/%s/MessageData/%s.szs",*r->save.language?r->save.language:"USen",file);
    Bytes b=unpack(h,path,8<<20);
    if (b.p) return b;
    snprintf(path,sizeof path,"LocalizedData/USen/MessageData/%s.szs",file);
    return unpack(h,path,8<<20);
}
static void load_texts(Board *r,const duo_host *h) {
    static const char *const kinds[]={"ItemCap.msbt","ItemCloth.msbt","ItemSticker.msbt","ItemGift.msbt"};
    Bytes arc=messages(r,h,"SystemMessage"),names=find_member(arc,"StageName.msbt"),feats=find_member(arc,"AchievementName.msbt");
    char label[64];
    for (int w=0;w<WORLDS;w++) {
        const World *k=r->atlas.world+w;
        snprintf(label,sizeof label,"WorldName_%s",k->name);
        if (!message(names,label,r->title[w],sizeof r->title[w])) snprintf(r->title[w],sizeof r->title[w],"%s",k->name);
        snprintf(label,sizeof label,"RegionName_%s",k->name);
        message(names,label,r->region[w],sizeof r->region[w]);
        for (int i=0;i<k->goods;i++)
            if (!message(find_member(arc,kinds[k->good[i].type]),k->good[i].name,r->good[w][i],sizeof r->good[w][i]))
                snprintf(r->good[w][i],sizeof r->good[w][i],"%s",k->good[i].name);
    }
    const World *k=r->atlas.world+PEACH;
    for (int i=0;i<k->moons;i++) if (k->moon[i].flags&FEAT) message(feats,k->moon[i].label,r->feat[k->moon[i].id],sizeof *r->feat);
    free((void *)arc.p);
    snprintf(r->language,sizeof r->language,"%s",r->save.language);
    r->named=-1;
    r->texts=true;
}
static void load_names(Board *r,const duo_host *h) {
    const World *w=r->atlas.world+r->world;
    Bytes arc=messages(r,h,"StageMessage");
    for (int i=0;i<w->moons;i++) {
        const Moon *m=w->moon+i;
        char file[56];
        *r->moon[i]=0;
        if (m->flags&FEAT) { snprintf(r->moon[i],sizeof *r->moon,"%s",r->feat[m->id]); continue; }
        snprintf(file,sizeof file,"%s.msbt",m->stage);
        message(find_member(arc,file),m->label,r->moon[i],sizeof *r->moon);
    }
    free((void *)arc.p);
    r->named=r->world;
}

typedef struct { int got,moons,locked,power,coins,bought; } Count;    // power: a Multi Moon counts three times
static Count count(const Board *r,int world) {
    const World *w=r->atlas.world+world;
    const Save *s=&r->save;
    Count c={.power=s->shop[world]};
    for (int i=0;i<w->moons;i++) {
        const Moon *m=w->moon+i;
        bool got=has(s,m);
        if (got) c.power+=m->flags&GRAND?3:1;
        // Like the game, a kingdom counts these only once its Moon Rock is open, even one that is collected already.
        if (m->flags&ROCK && !rock_open(r,world)) c.locked+=!got;
        else { c.moons++; c.got+=got; }
    }
    for (int i=0;i<IDS;i++) c.coins+=r->atlas.coin[i]==world+1 && s->coin[i];
    for (int i=0;i<w->goods;i++) c.bought+=s->bought[world][i];
    return c;
}
static int coin_icon(const World *w) {
    for (unsigned i=0;i<sizeof regions/sizeof *regions;i++) if (!strcmp(regions[i].name,w->name)) return regions[i].coin;
    return 0;
}

static void show_kingdoms(Board *r,const duo_host *h) {
    const Save *s=&r->save;
    int got=0,all=0,coins=0,coin_sum=0,power=0;
    char value[128];
    for (int i=0;i<WORLDS;i++) {
        int n=journey[i];
        const World *w=r->atlas.world+n;
        Count c=count(r,n);
        got+=c.got; all+=w->moons; coins+=c.coins; coin_sum+=w->coins; power+=c.power;
        text_at(h,"title",i,r->title[n]);
        snprintf(value,sizeof value,"%d/%d",c.got,c.moons);
        text_at(h,"moons",i,value);
        snprintf(value,sizeof value,"%d/%d",c.coins,w->coins);
        text_at(h,"coins",i,value);
        snprintf(value,sizeof value,"module:moon_%d_%d",n,c.got?1:0);
        text_at(h,"moonArt",i,value);
        snprintf(value,sizeof value,"module:icon_%d",coin_icon(w));
        text_at(h,"coinArt",i,value);
        number_at(h,"hasCoins",i,w->coins>0);
        number_at(h,"fill",i,c.moons?100*c.got/c.moons:0);
        number_at(h,"full",i,w->moons && c.got==w->moons && c.coins==w->coins);
        number_at(h,"here",i,n==s->world);
        number_at(h,"chosen",i,n==r->world);
    }
    snprintf(value,sizeof value,"%d of %d Moons",got,all);
    h->string(h->ctx,"moonSum",value);
    snprintf(value,sizeof value,"%d of %d coins",coins,coin_sum);
    h->string(h->ctx,"coinSum",value);
    // The Odyssey only wants Moons in a kingdom until it has been paid once.
    const World *here=r->atlas.world+s->world;
    int now=count(r,s->world).power,left=here->need-now;
    if (s->world<PEACH && here->need && s->paid[s->world]<here->need) {
        if (left>0) snprintf(value,sizeof value,"%d more Power Moon%s to leave the %s",left,left>1?"s":"",r->title[s->world]);
        else snprintf(value,sizeof value,"Enough Power Moons to leave the %s",r->title[s->world]);
    } else snprintf(value,sizeof value,"%d Power Moons, as a Multi Moon counts for three",power);
    h->string(h->ctx,"power",value);
}

static void show_map(Board *r,const duo_host *h) {
    const Save *s=&r->save;
    const World *w=r->atlas.world+r->world;
    Count c=count(r,r->world);
    char value[128];
    uint8_t list[MOONS];
    int rows=listed(r,list),pages=(rows+ROWS-1)/ROWS,left=c.moons-c.got;
    if (r->page>=pages) r->page=pages-1;
    if (r->page<0) r->page=0;
    if (r->pick>=w->moons) r->pick=-1;
    snprintf(value,sizeof value,"module:map_%d_%u",r->world,r->revision);
    h->string(h->ctx,"mapArt",value);
    h->string(h->ctx,"kingdom",r->title[r->world]);
    h->string(h->ctx,"region",r->region[r->world]);
    snprintf(value,sizeof value,"%d of %d Moons",c.got,c.moons);
    h->string(h->ctx,"mapMoons",value);
    snprintf(value,sizeof value,"%d of %d coins",c.coins,w->coins);
    h->string(h->ctx,"mapCoins",value);
    h->integer(h->ctx,"mapHasCoins",w->coins>0);
    snprintf(value,sizeof value,"module:icon_%d",coin_icon(w));
    h->string(h->ctx,"mapCoinArt",value);
    snprintf(value,sizeof value,"module:moon_%d_1",r->world);
    h->string(h->ctx,"mapMoonArt",value);
    if (left && c.locked) snprintf(value,sizeof value,"%d to find, %d more with the Moon Rock",left,c.locked);
    else if (left) snprintf(value,sizeof value,"%d to find",left);
    else if (c.locked) snprintf(value,sizeof value,"All found, %d more with the Moon Rock",c.locked);
    else snprintf(value,sizeof value,"Every Moon collected");
    h->string(h->ctx,"mapNote",value);
    h->integer(h->ctx,"names",r->names);
    h->integer(h->ctx,"missing",r->missing);
    h->integer(h->ctx,"none",!rows);
    for (int j=0;j<ROWS;j++) {
        bool on=r->page*ROWS+j<rows;
        int i=on?list[r->page*ROWS+j]:0;
        number_at(h,"row",j,on);
        number_at(h,"rowGot",j,on && has(s,w->moon+i));
        number_at(h,"rowMiss",j,on && !has(s,w->moon+i));
        number_at(h,"rowPick",j,on && i==r->pick);
        if (!on) continue;
        const Moon *m=w->moon+i;
        bool known=has(s,m) || r->names || (!(m->flags&FEAT) && m->id<IDS && s->hint[m->id]);
        snprintf(value,sizeof value,"%d",i+1);
        text_at(h,"rowNo",j,value);
        text_at(h,"rowName",j,known?r->moon[i]:"???");
        snprintf(value,sizeof value,"module:moon_%d_%d",r->world,look_of(r,r->world,m));
        text_at(h,"rowArt",j,value);
    }
    snprintf(value,sizeof value,"%d / %d",r->page+1,pages>0?pages:1);
    h->string(h->ctx,"pageText",value);

    const Moon *m=r->pick>=0?w->moon+r->pick:NULL;
    bool shown=m && r->map.world==r->world && r->map.shown[r->pick];
    h->integer(h->ctx,"picked",m!=NULL);
    h->integer(h->ctx,"ring",shown);
    if (!m) { h->string(h->ctx,"pickText","Tap a Moon on the map or in the list"); return; }
    bool known=has(s,m) || r->names || (!(m->flags&FEAT) && m->id<IDS && s->hint[m->id]);
    h->string(h->ctx,"pickName",known?r->moon[r->pick]:"Name still hidden");
    snprintf(value,sizeof value,"module:moon_%d_%d",r->world,look_of(r,r->world,m));
    h->string(h->ctx,"pickArt",value);
    static const char *const states[]={"To find","Collected","Later in the story","In the Moon Rock"};
    const char *kind=m->flags&FEAT && !has(s,m)?"Archivist Toadette has it":states[state_of(r,r->world,m)];
    char square[24]="";
    if (shown) {
        Point p=r->map.spot[r->pick];
        // The map's own ruler: five columns and five rows inside a narrow frame
        int column=(p.x-.032f)/.19f,row=(p.y-.032f)/.19f;
        snprintf(square,sizeof square,"  \xc2\xb7  square %c%d",'A'+(row<0?0:row>4?4:row),1+(column<0?0:column>4?4:column));
        h->integer(h->ctx,"ringX",lroundf((p.x-.5f)*SCALE));
        h->integer(h->ctx,"ringY",lroundf((p.y-.5f)*SCALE));
    }
    snprintf(value,sizeof value,"No. %d%s  \xc2\xb7  %s%s",r->pick+1,m->flags&GRAND?"  \xc2\xb7  Multi Moon":"",kind,square);
    h->string(h->ctx,"pickText",value);
}

static void show_store(Board *r,const duo_host *h) {
    static const char *const kinds[]={"Hat","Outfit","Sticker","Souvenir"};
    const Save *s=&r->save;
    char value[128];
    int slot=0,bought=0,goods=0,shown=-1;
    for (int i=0;i<WORLDS;i++) {
        int n=journey[i];
        const World *w=r->atlas.world+n;
        if (!stores(w) || slot>=STORES) continue;
        Count c=count(r,n);
        bought+=c.bought; goods+=w->goods;
        if (shown<0 || n==r->world) shown=n;
        text_at(h,"store",slot,r->title[n]);
        snprintf(value,sizeof value,"%d/%d",c.bought,w->goods);
        text_at(h,"storeSum",slot,value);
        snprintf(value,sizeof value,"module:icon_%d",coin_icon(w));
        text_at(h,"storeArt",slot,value);
        number_at(h,"storePick",slot,n==r->world);
        number_at(h,"storeFull",slot,c.bought==w->goods);
        slot++;
    }
    snprintf(value,sizeof value,"%d of %d regional items",bought,goods);
    h->string(h->ctx,"storeAll",value);
    if (shown<0) return;
    const World *w=r->atlas.world+shown;
    Count c=count(r,shown);
    int price=0,purse=c.coins-s->spent[shown];
    h->string(h->ctx,"storeName",r->title[shown]);
    snprintf(value,sizeof value,"module:icon_%d",coin_icon(w));
    h->string(h->ctx,"storeCoin",value);
    for (int i=0;i<GOODS;i++) {
        bool on=i<w->goods,have=on && s->bought[shown][i];
        number_at(h,"good",i,on);
        number_at(h,"goodHave",i,have);
        number_at(h,"goodOpen",i,on && !have);
        if (!on) continue;
        if (!have) price+=w->good[i].price;
        text_at(h,"goodName",i,r->good[shown][i]);
        text_at(h,"goodKind",i,kinds[w->good[i].type]);
        snprintf(value,sizeof value,"%d",w->good[i].price);
        text_at(h,"goodPrice",i,value);
    }
    snprintf(value,sizeof value,"%d",purse>0?purse:0);
    h->string(h->ctx,"purse",value);
    if (!price) snprintf(value,sizeof value,"You own everything from this kingdom");
    else if (purse>=price) snprintf(value,sizeof value,"Enough for the rest, which costs %d",price);
    else snprintf(value,sizeof value,"The rest costs %d, so %d more to find",price,price-(purse>0?purse:0));
    h->string(h->ctx,"storeNote",value);
}

static void sample(void *p,const duo_host *h) {
    Board *r=p;
    unsigned tick=r->tick++;
    if (!r->atlas.ready) {
        if (tick%60) return;
        memset(&r->atlas,0,sizeof r->atlas);
        if (!h->rom || !load_worlds(&r->atlas,h) || !load_moons(&r->atlas,h) || !load_goods(&r->atlas,h)) return;
        r->atlas.ready=true;
    }
    if (tick%30==0) {
        int before=r->save.ok?r->save.world:-1;
        if (read_save(&r->save,&r->atlas)) {
            r->fresh=true;
            r->revision++;
            if (r->save.world!=before) r->follow=true;    // a new kingdom takes over the board
        }
    }
    if (!r->fresh) return;
    r->fresh=false;
    h->integer(h->ctx,"ready",r->save.ok);
    if (!r->save.ok) return;
    if (r->follow && r->world!=r->save.world) { r->world=r->save.world; r->pick=-1; r->page=0; }
    if (!r->texts || strcmp(r->language,r->save.language)) load_texts(r,h);
    if (r->named!=r->world) load_names(r,h);
    show_kingdoms(r,h);
    show_map(r,h);
    show_store(r,h);
}

static void choose(Board *r,int world) {
    r->world=world;
    r->follow=false;
    r->pick=-1;
    r->page=0;
}
static int place_of(const Board *r) {
    for (int i=0;i<WORLDS;i++) if (journey[i]==r->world) return i;
    return 0;
}
// Tapping the same spot again takes the next Moon there, so that every one in a crowd can be reached.
static bool tap_map(Board *r,int cell) {
    const World *w=r->atlas.world+r->world;
    float x=(cell%CELLS+.5f)/CELLS,y=(cell/CELLS+.5f)/CELLS;
    int first=-1,next=-1;
    bool again=false;
    if (r->map.world!=r->world) return false;
    for (float reach=.5f;reach<=1.f && first<0;reach+=.5f) for (int i=0;i<w->moons;i++) {
        if (!r->map.shown[i] || fmaxf(fabsf(r->map.spot[i].x-x),fabsf(r->map.spot[i].y-y))>reach/CELLS) continue;
        if (first<0) first=i;
        again|=i==r->pick;
        if (next<0 && i>r->pick) next=i;
    }
    if (first<0) return false;
    r->pick=again && next>=0?next:first;
    turn_to(r,r->pick);
    return true;
}
static duo_bool action(void *p,const char *name,int64_t value) {
    Board *r=p;
    if (!r->save.ok) return 0;
    if (!strcmp(name,"world") && value>=0 && value<WORLDS) choose(r,journey[value]);
    else if (!strcmp(name,"turn") && (value==0 || value==1)) choose(r,journey[(place_of(r)+(value?1:WORLDS-1))%WORLDS]);
    else if (!strcmp(name,"store") && value>=0 && value<STORES) {
        for (int i=0,slot=0;i<WORLDS;i++) if (stores(r->atlas.world+journey[i]) && slot++==value) { choose(r,journey[i]); break; }
    } else if (!strcmp(name,"page") && (value==0 || value==1)) {
        uint8_t list[MOONS];
        int pages=(listed(r,list)+ROWS-1)/ROWS;
        if (pages) r->page=(r->page+(value?1:pages-1))%pages;
    } else if (!strcmp(name,"row") && value>=0 && value<ROWS) {
        uint8_t list[MOONS];
        if (r->page*ROWS+value>=listed(r,list)) return 0;
        int i=list[r->page*ROWS+value];
        r->pick=r->pick==i?-1:i;
    } else if (!strcmp(name,"spot") && value>=0 && value<CELLS*CELLS) {
        if (!tap_map(r,value)) return 0;
    } else if (!strcmp(name,"names")) r->names=!r->names;
    else if (!strcmp(name,"missing")) {
        r->missing=!r->missing;
        r->page=0;
        turn_to(r,r->pick);
    }
    else return 0;
    r->fresh=true;
    return 1;
}
#ifdef __ANDROID__
const duo_extensions *eden_dsmod_get_extensions(uint32_t version,uint64_t hash) {
    static const duo_extensions ext={.header={1,sizeof ext,DUO_EXT},.image=image,.action=action};
    return version==1 && hash==DUO_EXT?&ext:NULL;
}
#endif

#ifndef SWITCH_TITLE
#define SWITCH_TITLE UINT64_C(0x0400000000010000)
#endif
const duo_module *eden_dsmod_get_module(uint32_t version,uint64_t hash) {
    static const duo_module module={
        .version=1,.size=sizeof module,.hash=DUO_ABI,.title=SWITCH_TITLE,
        .name="Travel map",.required=DUO_ROM|DUO_IMAGES,.accept=accept,.create=create,.destroy=destroy,.sample=sample
    };
    return version==1 && hash==DUO_ABI?&module:NULL;
}
