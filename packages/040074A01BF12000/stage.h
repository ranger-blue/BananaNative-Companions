#pragma once
#include "terrain.h"
#include "../../common/words.h"
enum { BANANA=1, COURSE, FOSSIL, CHIP, CHEST, WARP, GETAWAY, SHOP, PIN,
       LIMIT=640, FLOORS=12, LIST=128, LAYERS=24, COURSES=8, FLAGS=8192, KEYS=1700 };
typedef struct {
    Point p;
    int kind,floor,worth,course;
    bool found,hinted,later;
    uint32_t id,key,hint;
    char name[72];
} Site;
// One row of the game's own banana list. Challenge bananas point at their entrance.
typedef struct {
    char name[72],stage[48];
    uint32_t id,key,hint;
    int worth,site;
    bool found,hinted,later;
} Banana;
typedef struct {
    char name[64],layer[24],title[48];
    int count,rows,floors,blocks,loaded;
    float tint[3];
    Point center[FLOORS];
    int number[FLOORS];
    char course[COURSES][48];
    Site sites[LIMIT];
    Banana list[LIST];
    Field block[FIELDS];
} Stage;
typedef struct { char key[24],name[48]; int depth,total,found,bones,dug; } Layer;
typedef struct { uint32_t flag; short layer; bool bone; } Key;
typedef struct { int layers,keys; Layer layer[LAYERS]; Key key[KEYS]; } Index;

// Look up typed fields in the save directory. Offsets can move between saves.
typedef struct {
    char name[64],checkpoint[64];
    uint32_t bananas,chips;
    uint64_t gold;
    int count;
    uint32_t on[FLAGS];
} Progress;
static int order(const void *a,const void *b) {
    uint32_t x=*(const uint32_t*)a,y=*(const uint32_t*)b;
    return (x>y)-(x<y);
}
static bool set(const Progress *p,uint32_t flag) {
    return flag && p->count && bsearch(&flag,p->on,p->count,4,order);
}
static bool decode_progress(Bytes b,Progress *out) {
    unsigned end=word(b,8),type=0,seen=0;
    memset(out,0,sizeof *out);
    if (word(b,0)!=0x01020304 || word(b,4)!=1 || end<40 || end>b.n || end%8) return false;
    for (unsigned i=40;i<end;i+=8) {
        unsigned key=word(b,i),v=word(b,i+4);
        if (!key) {
            if (v<=type || v>255) return false;
            type=v;
        } else if (!type) {
            if (v && out->count<FLAGS) out->on[out->count++]=key;
        }
        else if (type==2 && key==0x2e354140) { out->bananas=v; seen|=1; }
        else if (type==2 && key==0x5f7fd5b5) { out->chips=v; seen|=2; }
        else if (type==16 && (key==0x5f842ef3 || key==0x72219977)) {
            if (v<end || !slice(b,v,64).p || !memchr(b.p+v,0,64)) return false;
            strcpy(key==0x5f842ef3?out->name:out->checkpoint,(const char*)b.p+v);
        } else if (type==22 && key==0xabdbf00c) {
            if (v<end || !slice(b,v,8).p) return false;
            memcpy(&out->gold,b.p+v,8);
            seen|=4;
        }
    }
    qsort(out->on,out->count,4,order);
    return seen==7 && *out->name &&
        strspn(out->name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==strlen(out->name);
}
static bool active_stage(Progress *progress) {
    const char *root=getenv("DM_SAVE");
    char path[1024];
    if (!root || snprintf(path,sizeof path,"%s/0/progress.sav",root)>=(int)sizeof path) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    long n=fseek(f,0,SEEK_END)?-1:ftell(f);
    uint8_t *buf=n>0 && n<=4*1024*1024?malloc(n):NULL;
    bool ok=buf && !fseek(f,0,SEEK_SET) && fread(buf,1,n,f)==(size_t)n &&
        decode_progress((Bytes){buf,n,false},progress);
    free(buf);
    fclose(f);
    return ok;
}

// The save names every flag by the hash of its path.
static uint32_t flag(const char *group,const char *id,const char *member) {
    char path[128];
    snprintf(path,sizeof path,"%s.%s%s%s",group,id,*member?".":"",member);
    return tag(path);
}
static unsigned length(Bytes b,unsigned pos) {
    if (!pos || !slice(b,pos,4).p || b.p[pos]!=0xc0) return 0;
    unsigned n=word(b,pos)>>8;
    return n<=65536 && slice(b,pos+4,((n+3)&~3u)+n*4).p?n:0;
}
static unsigned nth(Bytes b,unsigned pos,unsigned i,int type) {
    unsigned n=length(b,pos);
    return i<n && b.p[pos+4+i]==type?word(b,pos+4+((n+3)&~3u)+4*i):0;
}
static const char *prop(Bytes b,unsigned obj,const char *key) {
    unsigned v=field(b,obj,key,0xa0);
    return v?by_string(b,word(b,8),v):"";
}
static bool spot(Bytes b,unsigned obj,const char *key,Point *p) {
    unsigned v=field(b,obj,key,0xc1);
    if (!v) return false;
    *p=(Point){number(b,v,"X"),number(b,v,"Y"),number(b,v,"Z")};
    return fabsf(p->x)<100000 && fabsf(p->y)<100000 && fabsf(p->z)<100000;
}
static Bytes root(Bytes b) { return slice(b,0,16).p && !memcmp(b.p,"YB",2)?b:(Bytes){0}; }
static bool archive(const duo_host *h,const char *path,Bytes *out) {
    *out=unpack(h,path,32<<20);
    if (slice(*out,0,32).p && !memcmp(out->p,"SARC",4)) return true;
    free((void*)out->p);
    *out=(Bytes){0};
    return false;
}

static int kind_of(const char *s) {
    if (!strcmp(s,"BananamondChip")) return CHIP;
    if (!strncmp(s,"Bananamond",10)) return BANANA;
    if (!strcmp(s,"DoorChallengeCourse")) return COURSE;
    if (!strcmp(s,"TreasureBoxManualPlacement")) return CHEST;
    if (!strcmp(s,"CheckPoint")) return WARP;
    if (!strcmp(s,"Npc2VoxelMyHouse")) return GETAWAY;
    if (!strncmp(s,"Npc2VoxelShop",13)) return SHOP;
    if (!strncmp(s,"Fossil",6) && !strstr(s,"Empty") && !strstr(s,"Shop") && !strstr(s,"Tutorial")) return FOSSIL;
    return 0;
}
static bool inside(const Field *f,Point p) {
    float dx=p.x-f->at.x,dz=p.z-f->at.z;
    return fabsf(f->cs*dx-f->sn*dz)<=f->n[0]*f->cell*.5f && fabsf(f->sn*dx+f->cs*dz)<=f->n[2]*f->cell*.5f &&
        fabsf(p.y-f->at.y)<=f->n[1]*f->cell*.5f;
}
static int nearest_floor(const Stage *s,Point p) {
    int best=0;
    float last=INFINITY;
    for (int i=0;i<s->floors;i++) {
        const Point *c=&s->center[i];
        float d=fabsf(p.y-c->y)+.25f*hypotf(p.x-c->x,p.z-c->z);
        if (d<last) { last=d; best=i; }
    }
    return best;
}
static int floor_of(const Stage *s,Point p) {
    int best=-1;
    float last=INFINITY;
    for (int i=0;i<s->blocks;i++) {
        float d=fabsf(p.y-s->block[i].at.y);
        if (inside(s->block+i,p) && d<last) { last=d; best=s->block[i].floor; }
    }
    return best>=0?best:nearest_floor(s,p);
}
static void entries(Stage *s,Bytes b) {
    if (!b.p) return;
    unsigned list=field(b,word(b,12),"Bananamond",0xc0);
    for (unsigned i=0;i<length(b,list);i++) {
        unsigned e=nth(b,list,i,0xc1);
        if (!strcmp(prop(b,e,"InfoType"),"Floor") && s->floors<FLOORS) {
            s->number[s->floors++]=field(b,e,"FloorNum",0xd1);
            continue;
        }
        const char *guid=prop(b,e,"Guid"),*id=prop(b,e,"ObjId");
        if (!*guid || !*id || s->rows==LIST) continue;
        Banana *n=&s->list[s->rows++];
        *n=(Banana){.id=tag(id),.key=flag("BananamondList",guid,"IsBroken"),.hint=flag("BananamondList",guid,"IsOpenHint"),
            .worth=field(b,e,"BananamondNum",0xd1),.site=-1,.later=field(b,e,"IsOpenAfterClear",0xd0)};
        snprintf(n->stage,sizeof n->stage,"%s",prop(b,e,"Stage"));
        // Keep the label until the message file for this stage has been read.
        snprintf(n->name,sizeof n->name,"%s",prop(b,e,"Label"));
    }
}
// Characters and switches hold the bananas they hand out in nested links.
static void object(Stage *s,Bytes b,unsigned e,unsigned layout,int depth) {
    unsigned links=depth<4?field(b,e,"Links",0xc1):0;
    for (unsigned i=0,n=links?word(b,links)>>8:0;i<n && n<64;i++) {
        unsigned at=links+4+8*i;
        if (!slice(b,at,8).p || b.p[at+3]!=0xc0) continue;
        unsigned list=word(b,at+4);
        for (unsigned j=0;j<length(b,list);j++) object(s,b,nth(b,list,j,0xc1),layout,depth+1);
    }
    const char *unit=prop(b,e,"UnitConfigName");
    int kind=kind_of(unit);
    // Later story layouts only add things to collect and places to rest.
    if (!kind || s->count==LIMIT || (depth && kind!=BANANA) ||
        (layout && kind!=BANANA && kind!=FOSSIL && kind!=GETAWAY)) return;
    Site p={.kind=kind,.id=tag(prop(b,e,"Id")),.course=-1};
    if (!spot(b,e,"Translate",&p.p)) return;
    for (int j=0;j<s->count;j++) if (s->sites[j].id==p.id) return;
    if (kind==BANANA) {
        Banana *n=NULL;
        for (int j=0;j<s->rows && !n;j++) if (s->list[j].id==p.id) n=s->list+j;
        if (!n) return;
        n->site=s->count;
        p.key=n->key; p.hint=n->hint; p.worth=n->worth; p.later=n->later;
    } else if (kind==FOSSIL) {
        const char *guid=prop(b,e,"Guid");
        p.key=flag("FossilList",guid,"IsGet");
        p.hint=flag("FossilList",guid,"IsOpenHint");
        strcpy(p.name,strstr(unit,"RareSuper")?"Super rare fossil":strstr(unit,"Rare")?"Rare fossil":"Fossil");
    } else if (kind==COURSE) {
        unsigned n=field(b,e,"Index",0xd1);
        if (field(b,e,"IsDummy",0xd0) || !strstr(s->name,"LevelStage") || n>=COURSES || !*s->course[n]) return;
        p.course=n;
        for (int j=0;j<s->rows;j++) if (!strcmp(s->list[j].stage,s->course[n])) s->list[j].site=s->count;
    } else if (kind==WARP) p.key=flag("CheckPointList",prop(b,e,"Id"),"");
    else if (kind==SHOP) strcpy(p.name,strstr(unit,"Chip")?"Chip Exchange":strstr(unit,"Hint")?"Stuff shop":"Style shop");
    else if (kind==CHIP) strcpy(p.name,"Banandium Chip");
    else if (kind==CHEST) strcpy(p.name,"Treasure chest");
    // Names of places are matched once their message file is open.
    if (kind==WARP || kind==GETAWAY)
        snprintf(p.name,sizeof p.name,"%s_%s",prop(b,e,"Id"),kind==WARP?"CheckPoint":"Npc2VoxelMyHouse");
    s->sites[s->count++]=p;
}
static void parse(Stage *s,Bytes b) {
    b=root(b);
    if (!b.p) return;
    unsigned top=word(b,12),first=nth(b,top,0,0xc1),map=field(b,first,"Map",0xc0);
    int numbers=s->floors;
    s->floors=0;
    for (unsigned i=0;i<length(b,map) && s->floors<FLOORS;i++) {
        Point p;
        if (!spot(b,nth(b,map,i,0xc1),"Translate",&p)) continue;
        int j=s->floors++;
        for (;j && s->center[j-1].y<p.y;j--) s->center[j]=s->center[j-1];
        s->center[j]=p;
    }
    // Some layers draw more areas than they number. Do not guess their sublayers.
    if (numbers!=s->floors) memset(s->number,0,sizeof s->number);
    unsigned blocks=field(b,first,"VoxelField",0xc0);
    for (unsigned i=0;i<length(b,blocks) && s->blocks<FIELDS;i++) {
        unsigned v=nth(b,blocks,i,0xc1);
        Field *f=&s->block[s->blocks];
        Point at,turn;
        *f=(Field){0};
        snprintf(f->id,sizeof f->id,"%s",prop(b,v,"Id"));
        if (!spot(b,v,"Translate",&at) || !spot(b,v,"Rotate",&turn)) continue;
        f->at=at;
        f->sn=turn.x; f->cs=turn.y; f->cell=turn.z;   // Replaced by field_open.
        s->blocks++;
    }
    if (!s->floors) {
        s->center[0]=s->blocks?s->block[0].at:(Point){0};
        s->floors=1;
    }
    for (unsigned layout=0;layout<length(b,top) && layout<4;layout++) {
        unsigned list=field(b,nth(b,top,layout,0xc1),"ObjectList",0xc0);
        for (unsigned i=0;i<length(b,list);i++) object(s,b,nth(b,list,i,0xc1),layout,0);
    }
}

// Courses are named in LevelInfo as Work/.../<stage>.al__StageParam.gyml.
static void level(Stage *s,Bytes b) {
    b=root(b);
    if (!b.p) return;
    unsigned top=word(b,12),c=field(b,top,"MapColor",0xc1),list=field(b,top,"ChallengeCourseList",0xc0);
    if (c) {
        s->tint[0]=number(b,c,"R"); s->tint[1]=number(b,c,"G"); s->tint[2]=number(b,c,"B");
    }
    for (unsigned i=0;i<length(b,list) && i<COURSES;i++) {
        unsigned v=nth(b,list,i,0xa0);
        const char *p=v?by_string(b,word(b,8),v):"",*tail=strrchr(p,'/');
        snprintf(s->course[i],sizeof s->course[i],"%.*s",tail?(int)strcspn(tail+1,"."):0,tail?tail+1:"");
    }
}
static Bytes levels(const duo_host *h,const char *layer,const char *suffix,Bytes arc) {
    char name[64];
    snprintf(name,sizeof name,"%s.ss__%s.bgyml",layer,suffix);
    return entry(arc,name);
}
static void rename_site(char *name,size_t cap,Glossary *g,const char *fallback) {
    const char *s=lookup(g,tag(name));
    snprintf(name,cap,"%s",*s?s:fallback);
}
static void messages(Stage *s,const duo_host *h,Bytes words,Glossary *g) {
    char path[128];
    glossary(g,entry(words,"Glossary/Level.msbt"));
    snprintf(path,sizeof path,"Level_Name_%s",s->layer);
    snprintf(s->title,sizeof s->title,"%s",lookup(g,tag(path)));
    glossary(g,entry(words,"Glossary/ChallengeCourse.msbt"));
    const char *course=lookup(g,tag(s->name));
    if (*course) snprintf(s->title,sizeof s->title,"%s",course);
    for (int i=0;i<s->count;i++) if (s->sites[i].kind==COURSE)
        snprintf(s->sites[i].name,sizeof s->sites[i].name,"%s",lookup(g,tag(s->course[s->sites[i].course])));
    snprintf(path,sizeof path,"Glossary/LevelMsg/Develop/%s/Location.msbt",s->name);
    glossary(g,entry(words,path));
    for (int i=0;i<s->count;i++) {
        Site *p=s->sites+i;
        if (p->kind==WARP || p->kind==GETAWAY) rename_site(p->name,sizeof p->name,g,p->kind==WARP?"Warp point":"Getaway");
    }
    for (int i=0;i<s->rows;i++) {
        Banana *n=s->list+i;
        bool fresh=true;
        for (int j=0;j<i && fresh;j++) fresh=strcmp(n->stage,s->list[j].stage);
        if (!fresh) continue;
        snprintf(path,sizeof path,"Glossary/LevelMsg/Develop/%s/Bananamond.msbt",n->stage);
        glossary(g,entry(words,path));
        for (int j=i;j<s->rows;j++) if (!strcmp(n->stage,s->list[j].stage))
            rename_site(s->list[j].name,sizeof s->list[j].name,g,"Banandium Gem");
    }
    for (int i=0;i<s->rows;i++) {
        Banana *n=s->list+i;
        Site *p=n->site<0?NULL:s->sites+n->site;
        if (p && p->kind==BANANA) strcpy(p->name,n->name);
    }
}
static void release(Stage *s) {
    for (int i=0;i<s->blocks;i++) { free(s->block[i].bits); s->block[i].bits=NULL; }
    s->loaded=-1;
}
static void load_stage(Stage *s,const duo_host *h,const char *name) {
    char path[128];
    Bytes arc,words;
    release(s);
    memset(s,0,sizeof *s);
    s->loaded=-1;
    snprintf(s->name,sizeof s->name,"%s",name);
    const char *tail=strstr(name,"LevelStage");
    if (!strcmp(name,"IslandLevelStage")) strcpy(s->layer,"DKIsland");
    else snprintf(s->layer,sizeof s->layer,"%.*s",tail?(int)(tail-name):0,name);
    if (archive(h,"BananamondInfoList.alsarc.zs",&arc)) {
        // A challenge or battle belongs to the layer whose list names it.
        const char *item="";
        for (unsigned i=0;!*s->layer && i<(word(arc,26)&65535);i++) {
            Bytes b=root(member(arc,i,&item));
            unsigned list=b.p?field(b,word(b,12),"Bananamond",0xc0):0;
            for (unsigned j=0;j<length(b,list);j++) if (!strcmp(prop(b,nth(b,list,j,0xc1),"Stage"),name))
                snprintf(s->layer,sizeof s->layer,"%.*s",(int)strcspn(item,"."),item);
        }
        // The island only lists rush rewards. The save does not track those.
        if (strcmp(s->layer,"DKIsland")) entries(s,root(levels(h,s->layer,"BananamondInfoList",arc)));
        free((void*)arc.p);
    }
    if (archive(h,"LevelInfo.alsarc.zs",&arc)) {
        level(s,levels(h,s->layer,"LevelInfo",arc));
        free((void*)arc.p);
    }
    if (s->tint[0]+s->tint[1]+s->tint[2]<.1f) { s->tint[0]=.23f; s->tint[1]=.56f; s->tint[2]=.54f; }
    snprintf(path,sizeof path,"StageData/%s.alsarc.zs",name);
    if (archive(h,path,&arc)) {
        const char *item="";
        parse(s,member(arc,0,&item));
        free((void*)arc.p);
    } else { s->floors=1; s->blocks=0; }
    for (int i=0;i<s->blocks;i++) {
        Field *f=s->block+i;
        if (field_open(f,h,name,f->at,(Point){f->sn,f->cs,f->cell})) f->floor=nearest_floor(s,f->at);
        else s->block[i--]=s->block[--s->blocks];
    }
    for (int i=0;i<s->count;i++) s->sites[i].floor=floor_of(s,s->sites[i].p);
    Glossary *g=malloc(sizeof *g);
    if (g && archive(h,"Mals/USen.Product.300.sarc.zs",&words)) {
        messages(s,h,words,g);
        free((void*)words.p);
    }
    free(g);
    if (!*s->title) snprintf(s->title,sizeof s->title,"%s",*s->layer?s->layer:name);
}
static void load_floor(Stage *s,const duo_host *h,int floor) {
    if (s->loaded==floor) return;
    release(s);
    for (int i=0;i<s->blocks;i++) if (s->block[i].floor==floor) field_load(s->block+i,h,s->name);
    s->loaded=floor;
}

// Totals for every layer come from the same lists the game's collection menu uses.
static void load_index(Index *x,const duo_host *h) {
    Bytes arc,b;
    const char *item="";
    if (!archive(h,"BananamondInfoList.alsarc.zs",&arc)) return;
    for (unsigned i=0;i<(word(arc,26)&65535) && x->layers<LAYERS;i++) {
        b=root(member(arc,i,&item));
        // Test rooms and rush rewards have no collected flag in the save.
        if (!b.p || !strncmp(item,"Develop.",8) || !strncmp(item,"DKIsland.",9)) continue;
        Layer *l=&x->layer[x->layers];
        snprintf(l->key,sizeof l->key,"%.*s",(int)strcspn(item,"."),item);
        strcpy(l->name,l->key);
        unsigned list=field(b,word(b,12),"Bananamond",0xc0);
        for (unsigned j=0;j<length(b,list) && x->keys<KEYS;j++) {
            const char *guid=prop(b,nth(b,list,j,0xc1),"Guid");
            if (!*guid) continue;
            x->key[x->keys++]=(Key){flag("BananamondList",guid,"IsBroken"),x->layers,false};
            l->total++;
        }
        x->layers++;
    }
    free((void*)arc.p);
    if (archive(h,"FossilList.alsarc.zs",&arc)) {
        for (unsigned i=0;i<(word(arc,26)&65535);i++) {
            b=root(member(arc,i,&item));
            size_t n=strcspn(item,".");
            if (!b.p || n<7) continue;
            for (int k=0;k<x->layers;k++) {
                size_t m=strlen(x->layer[k].key);
                const char *rest=item+6+m;
                if (strncmp(item+6,x->layer[k].key,m) || (*rest!='.' && strncmp(rest,"Rare",4))) continue;
                unsigned list=field(b,word(b,12),"IdList",0xc0);
                for (unsigned j=0;j<length(b,list) && x->keys<KEYS;j++) {
                    unsigned v=nth(b,list,j,0xa0);
                    x->key[x->keys++]=(Key){flag("FossilList",by_string(b,word(b,8),v),"IsGet"),k,true};
                    x->layer[k].bones++;
                }
            }
        }
        free((void*)arc.p);
    }
    if (archive(h,"LevelInfo.alsarc.zs",&arc)) {
        for (int k=0;k<x->layers;k++) {
            b=root(levels(h,x->layer[k].key,"LevelInfo",arc));
            if (b.p) x->layer[k].depth=field(b,word(b,12),"Depth",0xd1);
        }
        free((void*)arc.p);
    }
    Glossary *g=malloc(sizeof *g);
    if (g && archive(h,"Mals/USen.Product.300.sarc.zs",&arc)) {
        glossary(g,entry(arc,"Glossary/Level.msbt"));
        for (int k=0;k<x->layers;k++) {
            char label[48];
            snprintf(label,sizeof label,"Level_Name_%s",x->layer[k].key);
            const char *name=lookup(g,tag(label));
            if (*name) snprintf(x->layer[k].name,sizeof x->layer[k].name,"%s",name);
        }
        free((void*)arc.p);
    }
    free(g);
}
static void tally(Index *x,const Progress *p) {
    for (int i=0;i<x->layers;i++) x->layer[i].found=x->layer[i].dug=0;
    for (int i=0;i<x->keys;i++) if (set(p,x->key[i].flag)) {
        Layer *l=&x->layer[x->key[i].layer];
        if (x->key[i].bone) l->dug++; else l->found++;
    }
}
