#pragma once
#include "../../common/words.h"

// The Switch 2 Edition mounts the original game's files as program 0.
#ifdef SWITCH_TITLE
#define GAME ""
#else
#define GAME "program0:/"
#endif

enum { WORLDS=9, SLOTS=81, ROWS=5 };
typedef struct {
    int id, slot, seeds;
    bool coins, photo;
    char name[128], rating[40];
} Course;
typedef struct { char title[80]; Course course[SLOTS]; int size; } World;
typedef struct { uint32_t exits[SLOTS], mask[SLOTS]; uint64_t badges, listed; } Progress;

// Directory identifiers from the world structs in GameDataList.Product.110.
// Course keys are local to the map, independent of the thumbnail number.
static const uint32_t columns[WORLDS][2]={
    {0x0235d948,0xa4dbcac9}, // Savanna
    {0x03722209,0x4ebb08c0}, // Naka
    {0x6486ee21,0x0e079bd1}, // Yama
    {0xb0c3ae80,0x76c6ed9e}, // Wa
    {0xef8f7386,0x6daa7028}, // Sabaku
    {0xaeb9e677,0x2c5ab3e2}, // Kin
    {0x44bda143,0x7278166a}, // Nettai
    {0xdbc2c66f,0x9f6b1bcb}, // Castle
    {0xe4897294,0x1f2d0da0}, // Himitu
};

// Collected badges fill a list of label hashes in the order they were found.
static void collected(Bytes b,size_t pos,Progress *next) {
    unsigned n=word(b,pos);
    if (!n || n>128 || !slice(b,pos,4+4*n).p) return;
    next->listed=1;
    for (int id=0;id<64;id++) {
        char label[16];
        snprintf(label,sizeof label,"BadgeId%02d",id);
        uint32_t hash=tag(label);
        for (unsigned i=0;i<n;i++) if (word(b,pos+4+4*i)==hash) next->badges|=UINT64_C(1)<<id;
    }
}
static bool decode(Bytes b,int w,Progress *result) {
    unsigned stop=word(b,8);
    if (w<0 || w>=WORLDS || word(b,0)!=0x01020304 || word(b,4)!=1 ||
        stop<40 || stop>b.n || stop%8) return false;
    Progress next={0};
    unsigned found=0;
    for (unsigned p=40;p<stop;p+=8) {
        uint32_t id=word(b,p);
        if (id==0xcfba9bf8 && word(b,p+4)>=stop) collected(b,word(b,p+4),&next);
        for (int k=0;k<2;k++) if (id==columns[w][k]) {
            size_t pos=word(b,p+4);
            if (pos<stop || !slice(b,pos,4+4*SLOTS).p || word(b,pos)!=SLOTS || (found&(1u<<k))) return false;
            memcpy(k?next.mask:next.exits,b.p+pos+4,4*SLOTS);
            found|=1u<<k;
        }
    }
    if (found!=3) return false;
    *result=next;
    return true;
}
static bool saved(int w,Progress *result) {
    const char *root=getenv("DM_SAVE");
    char path[1024];
    if (!root || snprintf(path,sizeof path,"%s/game_data.sav",root)>=sizeof path) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    uint8_t bytes[65536];
    size_t n=fread(bytes,1,sizeof bytes,f);
    bool ok=feof(f) && !ferror(f) && decode((Bytes){bytes,n,false},w,result);
    fclose(f);
    return ok;
}
static Bytes read_table(const duo_host *h,const char *path) {
    size_t n=h->rom(h->ctx,path,0,NULL,0);
    if (!n || n>512*1024) return (Bytes){0};
    uint8_t *p=malloc(n);
    if (!p || h->rom(h->ctx,path,0,p,n)!=n || n<16 || memcmp(p,"YB",2)) {
        free(p);
        return (Bytes){0};
    }
    return (Bytes){p,n,false};
}
static const char *prop(Bytes b,unsigned obj,const char *key) {
    // Index zero is a valid BYML string, including in files without an empty string.
    if (!obj || obj>=b.n || b.p[obj]!=0xc1) return "";
    for (unsigned i=0;i<count(b,obj,0xc1);i++) {
        size_t p=obj+4ull+i*8;
        unsigned v=word(b,p);
        if ((v>>24)==0xa0 && !strcmp(by_string(b,word(b,4),v&0xffffff),key))
            return by_string(b,word(b,8),word(b,p+4));
    }
    return "";
}
static void thumbnail(char *path,size_t cap,int id) {
    snprintf(path,cap,GAME "UI/Tex/Thumbnail/Course%03d_Course.bntx.zs",id);
}
static void load_world(World *world,int w,const duo_host *h,Glossary *names,const char *title) {
    char path[160];
    snprintf(world->title,sizeof world->title,"%s",title);
    snprintf(path,sizeof path,GAME "Stage/WorldMapInfo/World%03d.game__stage__WorldMapInfo.bgyml",w+1);
    Bytes map=read_table(h,path);
    unsigned table=field(map,word(map,12),"CourseTable",0xc0);
    for (unsigned i=0;i<count(map,table,0xc0) && world->size<SLOTS;i++) {
        unsigned obj=element(map,table,i);
        int slot=0,id=0;
        if (sscanf(prop(map,obj,"Key"),"Course%2d",&slot)!=1 || slot<1 || slot>=SLOTS ||
            sscanf(prop(map,obj,"StagePath"),"Work/Stage/StageParam/Course%3d",&id)!=1 || id<1) continue;
        snprintf(path,sizeof path,GAME "Stage/CourseInfo/Course%03d_Course.game__stage__CourseInfo.bgyml",id);
        Bytes info=read_table(h,path);
        const char *label=prop(info,word(info,12),"CourseNameLabel");
        const char *name=lookup(names,tag(label));
        if (*label && *name) {
            Course *c=&world->course[world->size++];
            c->slot=slot;
            c->id=id;
            snprintf(c->name,sizeof c->name,"%s",name);
            const char *d=prop(info,word(info,12),"CourseDifficulty");
            snprintf(c->rating,sizeof c->rating,"%s",!strcmp(d,"ExtraHard")?"Extra hard":d);
            thumbnail(path,sizeof path,id);
            c->photo=h->rom(h->ctx,path,0,NULL,0)>0;
            snprintf(path,sizeof path,GAME "Stage/MapAnalysisInfo/Course%03d_Course.game__stage__MapAnalysisInfo.bgyml",id);
            Bytes meta=read_table(h,path);
            c->coins=field(meta,word(meta,12),"IsExistBigTenLuckyCoin",0xd0)!=0;
            c->seeds=field(meta,word(meta,12),"WonderFlowerNum",0xd1);
            free((void*)meta.p);
        }
        free((void*)info.p);
    }
    free((void*)map.p);
}
