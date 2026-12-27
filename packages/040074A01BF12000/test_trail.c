#include <assert.h>
#include "trail.c"

// Synthetic archives are stored without compression.
size_t ZSTD_decompress(void *out,size_t cap,const void *src,size_t len) {
    if (len!=4096 || cap<len) return 0;
    memcpy(out,src,len);
    return len;
}
static uint64_t heap[64];
static uint64_t start(void *ctx) { return 4096; }
static uint64_t end(void *ctx) { return 4096+sizeof heap; }
static uint64_t tick(void *ctx) { return 2000; }
static duo_bool read_heap(void *ctx,uint64_t addr,void *dst,size_t n) {
    if (addr<start(ctx) || addr>=end(ctx) || n>end(ctx)-addr) return 0;
    memcpy(dst,(uint8_t*)heap+addr-start(ctx),n);
    return 1;
}
static void integer(void *ctx,const char *key,int64_t value) {}
static void coordinate(void *ctx,const char *key,double value) {}

// One 8x16x8 block: a floor at the bottom, a slab at y=12 over half of it.
static uint8_t info[36],heads[1]={0xc0},body[2*4100];
static size_t rom(void *ctx,const char *path,uint64_t off,void *out,size_t n) {
    const uint8_t *p=strstr(path,"Info")?info:strstr(path,"vhead")?heads:strstr(path,"vbody")?body:NULL;
    size_t size=p==info?sizeof info:p==heads?sizeof heads:p?sizeof body:0;
    if (!out) return size;
    memcpy(out,p+off,n);
    return n;
}
static uint32_t seen_w;
static void drawn(void *dst,uint32_t w,uint32_t h,const uint8_t *px,size_t n) {
    assert(n==w*h*4);
    seen_w=w;
    memcpy(dst,px+4*((h/2)*w+w/2),4);
}
static void test_terrain(void) {
    int size[]={8,16,8};
    float cell=2;
    uint32_t chunk=4096;
    memcpy(info+12,size,sizeof size);
    memcpy(info+24,&cell,4);
    for (int i=0;i<2;i++) memcpy(body+i*4100,&chunk,4);
    for (int z=0;z<8;z++) for (int x=0;x<8;x++) {
        body[4+(z*64+x)*8]=255;
        if (x<4) body[4100+4+(z*64+4*8+x)*8]=255;
    }
    duo_host h={.rom=rom};
    Field f={.id="block"};
    assert(field_open(&f,&h,"Test",(Point){100,0,0},(Point){0,0,0}) && field_load(&f,&h,"Test"));
    const uint32_t *left=column(&f,96,0),*right=column(&f,104,0);
    assert(left && right && !column(&f,120,0));
    assert(below(left,15)==12 && below(left,11)==0 && below(right,15)==0 && below(right,0)==0);
    assert(roofed(&f,1,(Point){96,-14,0}) && !roofed(&f,1,(Point){104,-14,0}));
    uint8_t open[4],wall[4];
    const float tint[]={.2f,.6f,.5f};
    assert(relief(&f,1,(Point){96,0,0},1e6f,tint,open,drawn) && seen_w==MAP);
    assert(relief(&f,1,(Point){96,0,0},9,tint,wall,drawn) && memcmp(open,wall,3));
    free(f.bits);

    // The mine is stored on its side.
    f=(Field){.id="block"};
    assert(field_open(&f,&h,"Test",(Point){0},(Point){-90,0,0}) && f.n[1]==8 && f.n[2]==16 && field_load(&f,&h,"Test"));
    assert(below(column(&f,0,15),7)==7 && below(column(&f,0,0),7)==-1);
    free(f.bits);
    f=(Field){0};
    assert(!field_open(&f,&(duo_host){.rom=rom},"Test",(Point){0},(Point){0}) || f.row);
}
static void test_recording(void) {
    duo_host h={.integer=integer,.number=coordinate};
    Trail *t=create(NULL,NULL);
    t->live=1;
    record(t,&h);
    t->here.x=1;
    record(t,&h);
    assert(t->count==1);
    for (int i=1;i<=PATH_N;i++) {
        t->here.x=i*4;
        record(t,&h);
    }
    assert(t->count==PATH_N && t->head==1 && t->path[0].p.x==PATH_N*4);
    t->here.x=0;
    record(t,&h);
    assert(t->count==1);
    destroy(t);
}
static void test_save(void) {
    // Names are hashed the way the save does it.
    assert(tag("Bananamond")==0x2e354140 && tag("CheckPointId")==0x72219977);
    uint32_t lit=flag("BananamondList","a-b","IsBroken"),dark=flag("FossilList","a-b","IsGet");
    assert(lit==tag("BananamondList.a-b.IsBroken") && flag("CheckPointList","a","")==tag("CheckPointList.a"));
    uint32_t file[64]={0x01020304,1,120};
    uint32_t directory[]={lit,1,dark,0,0,2,0x2e354140,6,0x5f7fd5b5,8,0,16,0x5f842ef3,120,0x72219977,184,0,22,0xabdbf00c,248};
    memcpy(file+10,directory,sizeof directory);
    strcpy((char*)(file+30),"TestStage");
    file[62]=10001;
    static Progress progress;
    Bytes b={(const uint8_t*)file,sizeof file,false};
    assert(decode_progress(b,&progress) && progress.bananas==6 && progress.chips==8 && progress.gold==10001);
    assert(set(&progress,lit) && !set(&progress,dark) && !set(&progress,0));
    static Index x={.layers=1,.keys=2,.key={{0},{0,0,true}},.layer={{"Lake","Lagoon Layer",20000,1,0,1}}};
    x.key[0].flag=lit; x.key[1].flag=dark;
    tally(&x,&progress);
    assert(x.layer[0].found==1 && x.layer[0].dug==0);
    assert(!decode_progress(slice(b,0,255),&progress));
    file[23]=UINT32_MAX;
    assert(!decode_progress(b,&progress));
    assert(!length(b,UINT32_MAX) && !nth(b,UINT32_MAX,0,0xc1));
}

int main(void) {
    test_terrain();
    test_recording();
    test_save();
    assert(accept("E25C90C1C136638885659FD55BF8A03B") && !accept("other"));
    assert(kind_of("FossilDesertRare")==FOSSIL && !kind_of("FossilEmpty"));
    assert(kind_of("BananamondChip")==CHIP && kind_of("BananamondSubHang")==BANANA);

    Trail *t=create(NULL,NULL);
    assert(t);
    duo_host h={.start=start,.end=end,.read=read_heap,.tick=tick};
    heap[0]=0x238d1a8;
    heap[12]=4096+128;
    heap[16]=0x2409050;
    Point pos={3,4,0};
    memcpy(heap+17,&pos,sizeof pos);
    assert(locate(t,&h,&t->here) && t->here.y==4);
    heap[16]=0;
    assert(!locate(t,&h,&pos));

    Stage *s=&t->stage;
    t->live=1;
    s->floors=2;
    s->center[1].y=-200;
    s->count=5;
    s->sites[0]=(Site){.kind=BANANA,.p={100,0,0},.id=1};
    s->sites[1]=(Site){.kind=COURSE,.p={20,0,0},.id=2};
    s->sites[2]=(Site){.kind=CHIP,.id=3};
    s->sites[3]=(Site){.kind=WARP,.id=4,.p={600,0,600}};
    s->sites[4]=(Site){.kind=BANANA,.p={0,-200,0},.floor=1,.id=5};
    s->rows=2;
    s->list[0]=(Banana){.site=1};
    s->list[1]=(Banana){.site=-1,.found=true};
    choose(t,0);
    assert(t->target==1 && remaining(s,s->sites+1)==1);
    // The nearest site is followed until one is picked. A small lead is not enough to switch.
    Point spot=t->here;
    t->here=(Point){65,0,0}; follow(t); assert(t->target==1);
    t->here=(Point){90,0,0}; follow(t); assert(t->target==0);
    t->here=(Point){20,0,0}; s->sites[1].later=true; follow(t); assert(t->target==0);
    s->sites[1].later=false; t->picked=1; follow(t); assert(t->target==0);
    t->here=spot; choose(t,0); assert(t->target==1 && !t->picked);
    // Sites on another sublayer come last, places are never chosen for you.
    assert(action(t,"next",0) && t->target==0 && action(t,"next",0) && t->target==4);
    assert(action(t,"next",0) && t->target==1);
    assert(!action(t,"mark",0));
    assert(action(t,"show",0) && action(t,"show",0) && t->target==2);
    assert(action(t,"mark",0) && t->marked==1 && s->sites[2].found && t->target==-1);
    assert(action(t,"show",0) && action(t,"hints",0) && !eligible(t,s->sites) && eligible(t,s->sites+3));
    assert(action(t,"hints",0) && eligible(t,s->sites));
    assert(action(t,"drop",0) && selected(t)->p.y==4);
    assert(action(t,"mark",0) && selected(t)!=&t->pin);
    assert(!action(t,"up",0) && action(t,"down",0) && t->view==1 && !action(t,"down",0));
    assert(action(t,"center",0) && !t->browsing && action(t,"up",0));
    assert(action(t,"row",0) && t->target==1 && action(t,"row",1) && t->target==1);
    assert(action(t,"target",0x82c78000) && t->target==1);
    assert(action(t,"target",0xe000e000) && selected(t)==&t->pin && selected(t)->worth==1);
    assert(!action(t,"more",0) && !action(t,"prev",0) && !action(t,"layer",0) && !action(t,"unknown",0));
    destroy(t);
    return 0;
}
