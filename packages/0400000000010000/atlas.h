// The game's own lists: kingdoms, Moons, regional coins and the Crazy Cap stores. No list is part of this package.
#pragma once
enum { WORLDS=17, MOONS=112, IDS=2048, GOODS=10, PEACH=14, SCENES=11 };
enum { GRAND=1, ROCK=2, FEAT=4 };     // a Multi Moon, one that needs the open Moon Rock, one of Archivist Toadette's
typedef struct {
    uint16_t id;                      // for Toadette's Moons the number in her list
    uint8_t flags;
    char stage[40],label[40];
    uint16_t scenes,placed;           // chapters in which it can be collected, and in which it has a place
    float at[SCENES][3];
} Moon;
typedef struct { char name[32]; uint8_t type,price; } Good;
enum { HAT, SUIT, STICKER, GIFT };
typedef struct {
    char name[16];
    Moon moon[MOONS];
    Good good[GOODS];
    int moons,goods,coins,need,rock;  // need: Power Moons for the flight on, rock: chapter that opens the Moon Rock
} World;
typedef struct {
    bool ready;
    World world[WORLDS];
    uint8_t coin[IDS];                // kingdom of a regional coin, counted from 1
} Atlas;

static int world_named(const Atlas *a,const char *name) {
    for (int i=0;i<WORLDS;i++) if (*name && !strcmp(a->world[i].name,name)) return i;
    return -1;
}
static bool load_worlds(Atlas *a,const duo_host *h) {
    Bytes arc=unpack(h,"SystemData/WorldList.szs",8<<20);
    Bytes list=find_member(arc,"WorldList.byml"),all=find_member(arc,"WorldListFromDb.byml");
    Bytes lock=find_member(arc,"StageLockList.byml"),coins=find_member(arc,"CoinCollectList.byml");
    bool ok=by_count(list,by_root(list))==WORLDS && by_count(all,by_root(all))==WORLDS;
    for (int i=0;ok && i<WORLDS;i++) {
        size_t row=by_item(list,by_root(list),i,BY_DICT);
        const char *name=property(list,row,"WorldName");
        ok=*name && strlen(name)<sizeof a->world[i].name;
        if (ok) strcpy(a->world[i].name,name);
        a->world[i].rock=field(list,row,"MoonRockScenario",BY_INT);
    }
    // Two kingdoms at a fork share one entry.
    size_t steps=field(lock,by_root(lock),"StageLockList",BY_LIST);
    for (unsigned i=0,w=0;ok && i<by_count(lock,steps);i++) {
        size_t numbers=field(lock,by_item(lock,steps,i,BY_DICT),"ShineNumInfo",BY_LIST);
        for (unsigned j=0;j<by_count(lock,numbers) && w<WORLDS;j++) a->world[w++].need=by_item(lock,numbers,j,BY_INT);
    }
    size_t table=field(coins,by_root(coins),"Table",BY_LIST);
    for (unsigned i=0;ok && i<by_count(coins,table);i++) {
        size_t row=by_item(coins,table,i,BY_DICT);
        const char *stage=property(coins,row,"StageName");
        unsigned id=field(coins,row,"UniqueId",BY_INT);
        for (int w=0;w<WORLDS && id<IDS && !a->coin[id];w++) {
            size_t stages=field(all,by_item(all,by_root(all),w,BY_DICT),"StageList",BY_LIST);
            for (unsigned j=0;j<by_count(all,stages);j++)
                if (!strcmp(property(all,by_item(all,stages,j,BY_DICT),"name"),stage)) { a->coin[id]=w+1; a->world[w].coins++; break; }
        }
    }
    free((void *)arc.p);
    return ok;
}
static bool load_moons(Atlas *a,const duo_host *h) {
    Bytes arc=unpack(h,"SystemData/ShineInfo.szs",4<<20),places=find_member(arc,"ShinePosList.byml");
    int total=0;
    for (int w=0;w<WORLDS;w++) {
        World *to=a->world+w;
        char name[64];
        snprintf(name,sizeof name,"ShineList_%sWorldHomeStage.byml",to->name);
        Bytes b=find_member(arc,name);
        size_t list=field(b,by_root(b),"ShineList",BY_LIST);
        for (unsigned i=0;i<by_count(b,list) && to->moons<MOONS;i++) {
            size_t row=by_item(b,list,i,BY_DICT);
            Moon *m=to->moon+to->moons++;
            m->id=field(b,row,"UniqueId",BY_INT);
            m->scenes=field(b,row,"ProgressBitFlag",BY_INT);
            m->flags=(field(b,row,"IsGrand",BY_BOOL)?GRAND:0)|(field(b,row,"IsMoonRock",BY_BOOL) || (to->rock && !(m->scenes&((1u<<(to->rock-1))-1)))?ROCK:0);
            snprintf(m->stage,sizeof m->stage,"%s",property(b,row,"StageName"));
            snprintf(m->label,sizeof m->label,"ScenarioName_%s",property(b,row,"ObjId"));
            total++;
        }
    }
    // Where the kingdom's map shows each one. A Moon in a side area sits at its entrance.
    for (unsigned i=0;i<by_count(places,by_root(places));i++) {
        size_t row=by_item(places,by_root(places),i,BY_DICT);
        unsigned id=field(places,row,"UniqueId",BY_INT);
        for (int w=0;w<WORLDS;w++) for (int j=0;j<a->world[w].moons;j++) {
            Moon *m=a->world[w].moon+j;
            if (m->id!=id) continue;
            for (int s=1;s<=SCENES;s++) {
                char key[8];
                snprintf(key,sizeof key,"%d",s);
                size_t at=field(places,row,key,BY_DICT);
                if (!at || !(word(places,at)>>8)) continue;
                float *to=m->at[s-1];
                to[0]=number(places,at,"X");
                to[1]=number(places,at,"Y");
                to[2]=number(places,at,"Z");
                if (isfinite(to[0]+to[1]+to[2])) m->placed|=1u<<(s-1);
            }
        }
    }
    free((void *)arc.p);
    return total>0;
}
static bool load_goods(Atlas *a,const duo_host *h) {
    static const char *const kinds[]={"Cap","Clothes","Sticker","Gift"};
    Bytes arc=unpack(h,"SystemData/ItemList.szs",1<<20),b=find_member(arc,"ItemList.byml");
    size_t list=by_root(b);
    for (unsigned i=0;i<by_count(b,list);i++) {
        size_t row=by_item(b,list,i,BY_DICT);
        int w=world_named(a,property(b,row,"StoreName"));
        if (w<0 || strcmp(property(b,row,"CoinType"),"Collect") || a->world[w].goods>=GOODS) continue;
        for (int k=0;k<4;k++) if (!strcmp(property(b,row,"ItemType"),kinds[k])) {
            Good *g=a->world[w].good+a->world[w].goods++;
            snprintf(g->name,sizeof g->name,"%s",property(b,row,"ItemName"));
            g->type=k;
            g->price=field(b,row,"Price",BY_INT);
        }
    }
    bool ok=list>0;
    free((void *)arc.p);
    return ok;
}
// Archivist Toadette's Moons follow the ones on the map of the Mushroom Kingdom. The save holds her list.
static void add_feats(Atlas *a,Bytes save) {
    World *w=a->world+PEACH;
    size_t list=field(save,by_root(save),"AchievementSaveData",BY_LIST);
    while (w->moons && w->moon[w->moons-1].flags&FEAT) w->moons--;
    for (unsigned i=0;i<by_count(save,list) && w->moons<MOONS;i++) {
        Moon *m=w->moon+w->moons++;
        *m=(Moon){.id=i,.flags=FEAT};
        snprintf(m->label,sizeof m->label,"%s",property(save,by_item(save,list,i,BY_DICT),"Name"));
    }
}
