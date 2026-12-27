#include <assert.h>
#include "raids.c"

size_t ZSTD_decompress(void *out,size_t cap,const void *src,size_t len) { return 0; }
static uint8_t heap[2048];
static duo_bool get(void *ctx,uint64_t p,void *out,size_t n) {
    if (p>=sizeof heap || n>sizeof heap-p) return 0;
    memcpy(out,heap+p,n);
    return 1;
}
static void put(int p,uint32_t v) { memcpy(heap+p,&v,4); }
int main(void) {
    assert(accept("663C2E087A083F05307F229DFC4042D5") && !accept("other"));
    assert(tag("Invalid")==0x7e3d1e46 && tag("ph0_01")==2549896692u);
    assert(tag("Normal")==0x390b012d);
    Report *r=create(NULL,NULL);
    assert(r && !action(r,"next",0) && !action(r,"plan",0) && !action(r,"later",0) && !action(r,"find",0));
    Guide *g=&r->guide;
    Progress *s=&r->progress;
    g->count=4;
    g->raids[0]=(Raid){.name="Beach",.hash=1,.level=5,.foes={100},.n=1};
    g->raids[1]=(Raid){.hash=2,.part=1,.level=9};
    g->raids[2]=(Raid){.hash=3,.level=8,.foes={101,100},.n=2};
    g->raids[3]=(Raid){.hash=4,.level=20};
    // Later chapters stay hidden until asked for.
    assert(action(r,"next",0) && r->raid==2 && action(r,"prev",0) && r->raid==0 && action(r,"prev",0) && r->raid==3);
    assert(action(r,"guide",0) && action(r,"prev",0) && action(r,"prev",0) && r->raid==1);
    assert(action(r,"guide",0) && r->raid!=1);
    // Suggest the hardest raid you can handle.
    s->level=10;
    assert(goal(r)==2);
    s->done[2]=true;
    assert(goal(r)==0);
    s->level=1;
    s->done[0]=true;
    assert(goal(r)==3);
    s->done[3]=true;
    assert(goal(r)==-1 && action(r,"goal",0));
    g->enemies=1;
    g->foes[0]=(Foe){.hash=100,.drop=42};
    g->materials=1;
    g->items[0]=(Material){42,"Tire_00",{"Tire",""}};
    assert(source(r,42)==0 && source(r,43)==-1);
    s->done[2]=false;
    assert(source(r,42)==2);
    assert(action(r,"hunt",0) && r->raid==2 && !action(r,"item",1));
    assert(action(r,"foe",1) && r->foe==1 && !action(r,"foe",2));

    g->builds=4;
    g->plans[0]=(Plan){.type=2,.level=3};
    g->plans[1]=(Plan){.type=2,.level=1,.cost=100,.needs={{0,0,4}},.n=1};
    g->plans[2]=(Plan){.type=2,.level=1,.needs={{0,0,2}},.n=1};
    g->plans[3]=(Plan){.type=0,.level=1};
    s->ship=2;
    s->shards=50;
    s->have[0][0]=2;
    assert(state(r,0)==LOCKED && state(r,1)==SHORT && state(r,2)==READY && state(r,3)==BUILT);
    assert(shortfall(r,1)==500 && shortfall(r,2)==0);
    sort(r);
    assert(r->order[0]==2 && r->order[1]==1 && r->order[2]==0 && r->order[3]==3);
    assert(action(r,"plan",1) && r->plan==1 && !action(r,"plan",4) && action(r,"later",0) && !r->page);
    assert(action(r,"find",0) && r->raid==2 && r->foe==1 && !action(r,"find",1));
    s->owned[2]=true;
    assert(state(r,2)==BUILT);
    memset(s,0,sizeof *s);
    duo_host h={.read=get};
    put(32,128);
    put(32+24,1);
    put(32+28,1);
    put(128+24,2);
    put(128+0x498,1);
    put(128+0x120,640);
    put(128+0x128,1);
    put(640+0x78,1500);
    put(640+0x80,4);
    put(1500,1);
    assert(table(&h,g,&r->progress,RAIDS,32));
    assert(r->progress.seen[1] && r->progress.done[1] && r->progress.cleared==1);
    put(128,128);
    assert(!table(&h,g,&r->progress,RAIDS,32));
    put(32+24,300);
    assert(!table(&h,g,&r->progress,RAIDS,32));
    uint8_t data[]={1,0,0,0,8,0,0,0,'A',0,10,0,'B',0,0,0};
    char out[8]={0};
    message((Bytes){data,sizeof data,false},0,out,sizeof out);
    assert(!strcmp(out,"A B"));
    free(r);
    return 0;
}
