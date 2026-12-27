// Host test with made-up lists and saves: cc -std=gnu11 -fsanitize=address,undefined -I <dm>/host/android test_odyssey.c -lm -lz
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
size_t ZSTD_decompress(void *a,size_t b,const void *c,size_t d) { (void)a; (void)b; (void)c; (void)d; return 0; }
#include "odyssey.c"
#include <assert.h>
#include <unistd.h>

// A small BYML writer. A node is its type and its word.
typedef struct { int type; uint32_t v; } Node;
static struct { char name[256][48]; int n; } names[2];     // keys and texts, both sorted before anything is written
static uint8_t out[1<<20];
static size_t end;
static void put(uint32_t v) { memcpy(out+end,&v,4); end+=4; }
static int name_id(int table,const char *s) {
    for (int i=0;i<names[table].n;i++) if (!strcmp(names[table].name[i],s)) return i;
    assert(names[table].n<256);
    strcpy(names[table].name[names[table].n],s);
    return names[table].n++;
}
static Node num(int v) { return (Node){BY_INT,(uint32_t)v}; }
static Node yes(bool v) { return (Node){BY_BOOL,v}; }
static Node words(const char *s) { return (Node){BY_TEXT,(uint32_t)name_id(1,s)}; }
static Node list_of(int n,const Node *v) {
    Node me={BY_LIST,(uint32_t)end};
    put(BY_LIST|n<<8);
    for (int i=0;i<n;i++) out[end+i]=v[i].type;
    end+=(n+3)&~3;
    for (int i=0;i<n;i++) put(v[i].v);
    return me;
}
typedef struct { const char *key; Node node; } Pair;
static Node dict_of(int n,const Pair *v) {
    Node me={BY_DICT,(uint32_t)end};
    put(BY_DICT|n<<8);
    for (int i=0;i<n;i++) { put(name_id(0,v[i].key)|(uint32_t)v[i].node.type<<24); put(v[i].node.v); }
    return me;
}
#define DICT(...) dict_of(sizeof (Pair[]){__VA_ARGS__}/sizeof(Pair),(Pair[]){__VA_ARGS__})
static void begin(void) { memset(out,0,sizeof out); memset(names,0,sizeof names); end=16; }
static Bytes finish(Node root) {
    size_t at[2];
    for (int t=0;t<2;t++) {
        at[t]=end;
        put(0xc2|names[t].n<<8);
        size_t table=end,text;
        end+=4*(names[t].n+1);
        for (int i=0;i<=names[t].n;i++) {
            text=end-at[t];
            memcpy(out+table+4*i,&(uint32_t){text},4);
            if (i<names[t].n) { strcpy((char *)out+end,names[t].name[i]); end+=strlen(names[t].name[i])+1; }
        }
        end=(end+3)&~(size_t)3;
    }
    memcpy(out,"YB\3\0",4);
    memcpy(out+4,(uint32_t[]){at[0],at[1],root.v},12);
    uint8_t *copy=malloc(end);
    memcpy(copy,out,end);
    return (Bytes){copy,end,false};
}

static struct { char key[64],text[160]; int64_t v; } said[4096];
static int says;
static int slot_of(const char *key) {
    for (int i=0;i<says;i++) if (!strcmp(said[i].key,key)) return i;
    assert(says<4096);
    strcpy(said[says].key,key);
    return says++;
}
static void integer(void *c,const char *k,int64_t v) { (void)c; said[slot_of(k)].v=v; }
static void string(void *c,const char *k,const char *v) { (void)c; snprintf(said[slot_of(k)].text,160,"%s",v); }
static int64_t value_of(const char *k) { return said[slot_of(k)].v; }
#define SAYS(key,want) do { const char *got=said[slot_of(key)].text; if (strcmp(got,want)) { printf("%s: '%s', not '%s'\n",key,got,want); return 1; } } while (0)
#define IS(key,want) do { long long got=value_of(key); if (got!=(want)) { printf("%s: %lld, not %lld\n",key,got,(long long)(want)); return 1; } } while (0)

static Bytes msbt(void) {
    static uint8_t b[512];
    const char *label="ScenarioName_obj1";
    uint16_t text[]={'A',0x0e,1,2,2,'z','b','\n',0xe9,0x2019,0};      // a control code with two bytes of its own
    memset(b,0,sizeof b);
    memcpy(b,"MsgStdBn",8);
    unsigned length=strlen(label),size=4+8+1+length+4,at=32;
    memcpy(b+at,"LBL1",4); memcpy(b+at+4,&size,4);
    memcpy(b+at+16,(uint32_t[]){1,1,12},12);
    b[at+28]=length; memcpy(b+at+29,label,length);
    at+=16+((size+15)&~15u);
    size=8+sizeof text;
    memcpy(b+at,"TXT2",4); memcpy(b+at+4,&size,4);
    memcpy(b+at+16,(uint32_t[]){1,8},8);
    memcpy(b+at+24,text,sizeof text);
    return (Bytes){b,at+16+size,false};
}

static void write_save(const char *folder,int slot,int world,bool torn) {
    begin();
    Node moons[6],coins[4],worlds[WORLDS],feats[2],hats[1]={words("Tuxedo")},none[1]={words("")};
    for (int i=0;i<6;i++) moons[i]=DICT({"UniqueId",num(10+i)},{"IsGet",yes(i<2)},{"HintStatus",num(i==3)});
    for (int i=0;i<4;i++) coins[i]=DICT({"UniqueId",num(500+i)},{"IsGet",yes(i<3)});
    for (int i=0;i<WORLDS;i++) worlds[i]=DICT({"ScenarioNo",num(i==0?2:1)},{"PayShineNum",num(0)},{"ShopShine",num(i==0)},{"UseCoinCollectNum",num(i==0)});
    feats[0]=DICT({"Name",words("First")},{"IsGet",yes(true)});
    feats[1]=DICT({"Name",words("Second")},{"IsGet",yes(false)});
    Node m=list_of(6,moons),c=list_of(4,coins),w=list_of(WORLDS,worlds),f=list_of(2,feats),h=list_of(1,hats),n=list_of(1,none);
    Bytes b=finish(DICT({"WorldId",num(world)},{"ShineData",m},{"GetCoinCollectData",c},{"WorldInfo",w},{"AchievementSaveData",f},
                        {"ItemCap",h},{"ItemCloth",n},{"ItemSticker",n},{"ItemGift",n}));
    uint8_t *file=calloc(1,b.n+4096);
    memcpy(file+4,(uint32_t[]){1,0x20000c,b.n},12);
    memcpy(file+16,b.p,b.n);
    uint32_t sum=crc32(0,file+4,b.n+4092)+torn;
    memcpy(file,&sum,4);
    char path[512];
    snprintf(path,sizeof path,"%s/File%d.bin",folder,slot+1);
    FILE *o=fopen(path,"wb");
    fwrite(file,1,b.n+4096,o);
    fclose(o);
    snprintf(path,sizeof path,"%s/Common.bin",folder);
    uint8_t common[0x400]={0};
    common[0x14]=slot;
    memcpy(common+0x18,"USen",5);
    o=fopen(path,"wb");
    fwrite(common,1,sizeof common,o);
    fclose(o);
    free(file);
    free((void *)b.p);
}
static size_t no_rom(void *c,const char *p,uint64_t o,void *b,size_t n) { (void)c; (void)p; (void)o; (void)b; (void)n; return 0; }

int main(void) {
    // A list that ends the file, with a length that needs padding
    begin();
    Bytes b=finish((Node){BY_LIST,16});
    free((void *)b.p);
    uint8_t tail[32]={'Y','B',3,0,[12]=16,[16]=BY_LIST,1,[20]=BY_INT,[24]=77};
    assert(by_item((Bytes){tail,28,false},16,0,BY_INT)==77);
    assert(!by_item((Bytes){tail,27,false},16,0,BY_INT));
    assert(!by_item((Bytes){tail,28,false},16,1,BY_INT) && !by_item((Bytes){tail,28,false},16,0,BY_TEXT));

    char text[64];
    assert(message(msbt(),"ScenarioName_obj1",text,sizeof text) && !strcmp(text,"Ab \xc3\xa9\xe2\x80\x99"));
    assert(!message(msbt(),"ScenarioName_obj2",text,sizeof text) && !*text);
    assert(message(msbt(),"ScenarioName_obj1",text,5));
    for (size_t n=0;n<msbt().n;n++) message((Bytes){msbt().p,n,false},"ScenarioName_obj1",text,sizeof text);

    duo_host host={.integer=integer,.string=string,.rom=no_rom};
    Board *r=create(&host,"{}");
    Atlas *a=&r->atlas;
    a->ready=true;
    const char *const kingdoms[]={"Cap","Waterfall","Sand","Forest","Lake","Cloud","Clash","City","Sea","Snow","Lava","Attack","Sky","Moon","Peach","Special1","Special2"};
    for (int i=0;i<WORLDS;i++) { strcpy(a->world[i].name,kingdoms[i]); a->world[i].rock=4; }
    World *cap=a->world;
    cap->need=5;
    cap->coins=4;
    cap->goods=2;
    cap->good[0]=(Good){"Tuxedo",HAT,1};
    cap->good[1]=(Good){"Statue",GIFT,5};
    for (int i=0;i<4;i++) a->coin[500+i]=1;
    for (int i=0;i<20;i++) {
        cap->moon[i]=(Moon){.id=i<6?10+i:100+i,.flags=i==1?GRAND:i==5?ROCK:0,.scenes=i==5?8:i==6?12:15,.at={{i*10.f,0,0},{i*10.f,0,0}},.placed=i==4?0:i==7?1:3};
        cap->moons++;
    }
    cap->moon[3].at[1][0]=20;      // behind the same door as the one before

    char folder[]="/tmp/odyssey-XXXXXX";
    assert(mkdtemp(folder));
    setenv("DM_SAVE",folder,1);
    sample(r,&host);
    IS("ready",0);
    write_save(folder,1,0,true);
    for (int i=0;i<60;i++) sample(r,&host);
    IS("ready",0);              // a file that is still being written
    write_save(folder,1,0,false);
    for (int i=0;i<60;i++) sample(r,&host);
    IS("ready",1); IS("here0",1); IS("chosen0",1);
    SAYS("moons0","2/19"); SAYS("coins0","3/4"); SAYS("title0","Cap"); IS("hasCoins1",0);
    // One Moon, a Multi Moon and one from the store
    SAYS("power","Enough Power Moons to leave the Cap");
    cap->need=8;
    r->fresh=true;
    sample(r,&host);
    SAYS("power","3 more Power Moons to leave the Cap");
    SAYS("moons14","1/2");      // Toadette's list comes from the save
    SAYS("mapMoons","2 of 19 Moons"); SAYS("mapNote","17 to find, 1 more with the Moon Rock");
    SAYS("rowArt0","module:moon_0_1"); SAYS("rowArt2","module:moon_0_0"); SAYS("rowArt5","module:moon_0_2"); SAYS("rowArt6","module:moon_0_2");
    SAYS("rowName2","???"); SAYS("rowName3","");     // a hint from the game gives the name away
    SAYS("pageText","1 / 2"); IS("row13",1);

    // Chapter 7 comes before chapter 3, so only the exact number means that the rock is open.
    for (int k=0;k<3;k++) {
        r->save.scenario[0]=k==1?4:7;
        r->save.moon[15]=k==2;
        r->fresh=true;
        sample(r,&host);
        SAYS("moons0",k==1?"2/20":"2/19");      // the game leaves out a collected one as long as the rock is closed
    }
    r->save.scenario[0]=2;
    r->save.moon[15]=0;
    r->fresh=true;
    sample(r,&host);

    // The stores know what is bought and what the coins still buy.
    SAYS("storeSum0","1/2"); IS("goodHave0",1); IS("goodOpen1",1); SAYS("purse","2"); SAYS("storeNote","The rest costs 5, so 3 more to find");

    // The map: every Moon can be reached with taps, also behind one door.
    r->map.world=0;
    r->map.view[0]=.008f;
    r->map.view[3]=-.8f;
    place_moons(r);
    assert(!r->map.shown[4] && !r->map.shown[5] && r->map.shown[2] && r->map.shown[3] && r->map.shown[6]);
    assert(hypotf(r->map.spot[2].x-r->map.spot[3].x,r->map.spot[2].y-r->map.spot[3].y)>.02f);
    bool reached[MOONS]={0};
    for (int c=0;c<CELLS*CELLS;c++) for (int turn=0;turn<20;turn++) if (action(r,"spot",c)) reached[r->pick]=true;
    for (int i=0;i<cap->moons;i++) assert(reached[i]==r->map.shown[i]);
    assert(!action(r,"spot",CELLS*CELLS) && !action(r,"spot",0));

    // Lists: pages, one tap picks, the next one lets go, and the filter keeps the numbers of the full list.
    assert(action(r,"world",0) && action(r,"page",1)); sample(r,&host);
    SAYS("pageText","2 / 2"); SAYS("rowNo0","15"); IS("row6",0);
    assert(action(r,"row",0)); sample(r,&host);
    IS("picked",1); IS("rowPick0",1); SAYS("pickName","Name still hidden"); SAYS("pickArt","module:moon_0_0");
    assert(action(r,"missing",0)); sample(r,&host);
    SAYS("pageText","1 / 2"); SAYS("rowNo0","3"); IS("rowPick12",1);
    assert(action(r,"names",0)); sample(r,&host);
    SAYS("rowName0","");
    assert(!action(r,"row",ROWS) && !action(r,"world",WORLDS) && !action(r,"nothing",0));
    assert(action(r,"page",1) && !action(r,"row",10));

    // A kingdom that was picked by hand stays until the game travels on.
    assert(action(r,"turn",0)); sample(r,&host);
    IS("chosen16",1);
    assert(action(r,"turn",1) && action(r,"turn",1)); sample(r,&host);
    IS("chosen1",1); IS("here0",1);
    write_save(folder,1,2,false);
    for (int i=0;i<60;i++) sample(r,&host);
    IS("here2",1); IS("chosen2",1); IS("chosen1",0);

    // Another file slot, then no save at all
    write_save(folder,4,1,false);
    for (int i=0;i<60;i++) sample(r,&host);
    IS("here1",1);
    char path[512];
    snprintf(path,sizeof path,"rm -r '%s'",folder);
    assert(!system(path));
    for (int i=0;i<60;i++) sample(r,&host);
    IS("ready",0);

    // Broken files must not be read past their end. The checksum is made to fit.
    assert(mkdtemp(strcpy(folder,"/tmp/odyssey-XXXXXX")));
    setenv("DM_SAVE",folder,1);
    write_save(folder,1,0,false);
    snprintf(path,sizeof path,"%s/File2.bin",folder);
    size_t n;
    uint8_t *good=read_file(path,&n);
    assert(good);
    srand(1);
    int parsed=0;
    for (int k=0;k<4000;k++) {
        uint8_t *bad=malloc(n);
        memcpy(bad,good,n);
        for (int j=0;j<4;j++) bad[16+rand()%(n-4112)]=rand();
        uint32_t sum=crc32(0,bad+4,n-4);
        memcpy(bad,&sum,4);
        FILE *o=fopen(path,"wb");
        fwrite(bad,1,n,o);
        fclose(o);
        free(bad);
        r->save.stamp=0;
        parsed+=read_save(&r->save,a);
        r->fresh=true;
        r->tick=1;
        sample(r,&host);
    }
    free(good);
    assert(parsed>3000);
    snprintf(path,sizeof path,"rm -r '%s'",folder);
    assert(!system(path));
    destroy(r);
    puts("odyssey ok");
}
