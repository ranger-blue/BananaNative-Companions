// The committed save file. The game writes it after every Moon, at checkpoints and when a kingdom changes.
#pragma once
#include <sys/stat.h>
#include <zlib.h>
#ifdef __APPLE__
#define st_mtim st_mtimespec
#endif
typedef struct {
    bool ok;
    int slot,world,scenario[WORLDS],shop[WORLDS],paid[WORLDS],spent[WORLDS];
    uint8_t moon[IDS],hint[IDS],coin[IDS],feat[MOONS],bought[WORLDS][GOODS];
    char language[8];
    long long stamp;
} Save;

static bool save_path(char path[1024],const char *file) {
    const char *root=getenv("DM_SAVE");
    int n=root && *root?snprintf(path,1024,"%s/%s",root,file):0;
    return n>0 && n<1024;
}
// Which of the five files is being played, and the game's language.
static bool read_common(Save *s) {
    char path[1024];
    uint8_t head[0x40];
    FILE *f=save_path(path,"Common.bin")?fopen(path,"rb"):NULL;
    bool ok=f && fread(head,1,sizeof head,f)==sizeof head;
    if (f) fclose(f);
    unsigned slot=ok?word((Bytes){head,sizeof head,false},0x14):9;
    if (slot>4) return false;
    s->slot=slot;
    memcpy(s->language,head+0x18,7);
    s->language[7]=0;
    for (char *c=s->language;*c;c++) if (!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz",*c)) *c=0;
    return true;
}
static uint8_t *read_file(const char *path,size_t *n) {
    struct stat st;
    FILE *f=fopen(path,"rb");
    uint8_t *data=NULL;
    if (f && !fstat(fileno(f),&st) && st.st_size>32 && st.st_size<=8<<20 && (data=malloc(st.st_size))) {
        *n=fread(data,1,st.st_size,f);
        if (*n!=(size_t)st.st_size) { free(data); data=NULL; }
    }
    if (f) fclose(f);
    return data;
}
static void marks(Bytes b,const char *key,const char *flag,int type,uint8_t *to) {
    size_t list=field(b,by_root(b),key,BY_LIST);
    memset(to,0,IDS);
    for (unsigned i=0;i<by_count(b,list);i++) {
        size_t row=by_item(b,list,i,BY_DICT);
        unsigned id=field(b,row,"UniqueId",BY_INT);
        if (id<IDS && field(b,row,flag,type)) to[id]=1;
    }
}
static bool owns(Bytes b,const Good *g) {
    static const char *const bags[]={"ItemCap","ItemCloth","ItemSticker","ItemGift"};
    size_t list=field(b,by_root(b),bags[g->type],BY_LIST);
    for (unsigned i=0;i<by_count(b,list);i++) if (!strcmp(by_text(b,list,i),g->name)) return true;
    return false;
}
// True when something changed.
static bool read_save(Save *s,Atlas *a) {
    char path[1024],file[16];
    struct stat st;
    Save next=*s;
    if (!read_common(&next)) { bool was=s->ok; s->ok=false; s->stamp=0; return was; }
    snprintf(file,sizeof file,"File%d.bin",next.slot+1);
    if (!save_path(path,file) || stat(path,&st)) { bool was=s->ok; s->ok=false; s->stamp=0; return was; }
    next.stamp=((long long)st.st_mtime*1000003+st.st_mtim.tv_nsec)*31+st.st_size+next.slot+1;
    if (next.stamp==s->stamp) return false;
    size_t n=0;
    uint8_t *raw=read_file(path,&n);
    // The first word is a checksum of the rest, so a file that is being written is left for the next round.
    Bytes all={raw,n,false};
    unsigned size=word(all,12);
    Bytes b=slice(all,16,size);
    if (!raw || !by_root(b) || crc32(0,raw+4,n-4)!=word(all,0)) { free(raw); return false; }
    size_t root=by_root(b);
    next.ok=true;
    next.world=field(b,root,"WorldId",BY_INT);
    if (next.world<0 || next.world>=WORLDS) next.world=0;
    marks(b,"ShineData","IsGet",BY_BOOL,next.moon);
    marks(b,"ShineData","HintStatus",BY_INT,next.hint);
    marks(b,"GetCoinCollectData","IsGet",BY_BOOL,next.coin);
    size_t worlds=field(b,root,"WorldInfo",BY_LIST),feats=field(b,root,"AchievementSaveData",BY_LIST);
    for (int w=0;w<WORLDS;w++) {
        size_t row=by_item(b,worlds,w,BY_DICT);
        next.scenario[w]=field(b,row,"ScenarioNo",BY_INT);
        next.shop[w]=field(b,row,"ShopShine",BY_INT);
        next.paid[w]=field(b,row,"PayShineNum",BY_INT);
        next.spent[w]=field(b,row,"UseCoinCollectNum",BY_INT);
        for (int i=0;i<a->world[w].goods;i++) next.bought[w][i]=owns(b,a->world[w].good+i);
    }
    for (unsigned i=0;i<MOONS;i++) next.feat[i]=field(b,by_item(b,feats,i,BY_DICT),"IsGet",BY_BOOL)!=0;
    add_feats(a,b);
    free(raw);
    *s=next;
    return true;
}
