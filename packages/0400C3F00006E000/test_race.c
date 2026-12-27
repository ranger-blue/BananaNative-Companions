// Synthetic guest tables exercise only the profile reader.
#include <assert.h>
#include "race.c"

static unsigned char heap[0x4000];
static uint64_t start(void *ctx) { return 1; }
static uint64_t end(void *ctx) { return sizeof heap; }
static duo_bool read_field(void *ctx, uint64_t a, void *out, size_t n) {
    if (a == 0x37e24d0 + 1) a = 0;
    if (a == 0x37e4f70 + 1) a = 8;
    if (a >= sizeof heap || n > sizeof heap - a) return 0;
    memcpy(out, heap+a, n);
    return 1;
}
static void link_at(int offset, uint64_t value) { memcpy(heap+offset, &value, sizeof value); }
static int live, position, shown, warning, held, ahead, mapped, seen, mine;
static char gap_text[24], follows[80], watch[24];
static int64_t empty(void *ctx,const char *key,int64_t fallback) { return fallback; }
// Which faces and cards are on. The app keeps each value until the next one.
static unsigned faces, cards;
static void mark(unsigned *set, const char *digits, int64_t value) {
    unsigned bit=1u<<atoi(digits);
    *set=value?*set|bit:*set&~bit;
}
static void integer(void *ctx, const char *key, int64_t value) {
    if (!strncmp(key, "on", 2)) mark(&faces, key+2, value);
    if (!strncmp(key, "card", 4) && key[4]>='0' && key[4]<='9') mark(&cards, key+4, value);
    if (!strcmp(key, "rivalOn")) mark(&faces, "31", value);
    if (!strcmp(key, "coinVisible")) shown=value;
    if (!strcmp(key, "hasItem")) held=value;
    if (!strcmp(key, "warning")) warning=value;
    if (!strcmp(key, "live")) live = value;
    if (!strcmp(key, "position")) position = value;
    if (!strcmp(key, "card0")) ahead = value;
    if (!strcmp(key, "mapped")) mapped = value;
    if (!strcmp(key, "on0")) seen = value;
    if (!strcmp(key, "myX")) mine = value;
}
static void string(void *ctx, const char *key, const char *value) {
    if (!strcmp(key, "cardGap0")) snprintf(gap_text, sizeof gap_text, "%s", value);
    if (!strcmp(key, "watch")) snprintf(watch, sizeof watch, "%s", value);
    if (!strcmp(key, "cardName2")) snprintf(follows, sizeof follows, "%s", value);
}
static void step(Race *r, duo_host *h) {
    for (int i = 0; i < 5; ++i) sample(r, h);
}
int main(void) {
    duo_host h = {.base=1, .read=read_field, .start=start, .end=end, .integer=integer, .string=string};
    Timing t={0};
    Kart racers[KARTS]={0};
    racers[0].progress=-.02f;
    advance(&t,racers,100);
    assert(!t.started);
    for (int i=0;i<21;i++) {
        racers[0].pos.x=i;
        racers[0].progress=i*.05f;
        advance(&t,racers,200+i*100);
    }
    assert(t.lap==2 && t.last==2000 && t.best==2000);
    advance(&t,racers,2300);
    assert(t.elapsed==0 && t.clock==2000);
    // The second kart passed this point 1.5 seconds before the first.
    static Past past;
    for (int i=0;i<40;i++) {
        racers[0].progress=i*.01f;
        racers[1].progress=.15f+i*.01f;
        remember(&past,racers,1000+i*100);
        remember(&past,racers,1000+i*100);
    }
    assert(past.count==40 && gap(&past,racers,1,0)==15 && gap(&past,racers,0,1)==0);
    racers[0].progress=.01f;
    assert(gap(&past,racers,1,0)==-1);
    char when[16];
    static Race race;
    seconds(&race,15,true,when);
    assert(!strcmp(when,"1.5s"));
    seconds(&race,-1,true,when);
    assert(!strcmp(when,"\xe2\x80\x93"));
    race.past.count=PAST;
    seconds(&race,-1,true,when);
    assert(!strcmp(when,"90s+"));
    Hud hud={0};
    link_at(0x108+0x18,0x500);
    strcpy((char*)heap+0x108+0xb0,"P_Base_00");
    strcpy((char*)heap+0x500+0xb0,"N_All_00");
    link_at(0x528,0xa08);
    link_at(0xa18,0x500);
    strcpy((char*)heap+0xab0,"T_Num_00");
    float width=100;
    memcpy(heap+0xa50,&width,4);
    heap[0xa58]=1;
    link_at(0xbd8,4);
    link_at(0xbe0,0xe00);
    heap[0xc0c]=2;
    link_at(0xe08,'1'<<11);
    link_at(0xe18,'7'<<11);
    observe(&hud,&h,0x108,10);
    assert(hud.coins==17 && hud.seen==10);
    link_at(0xe08,0xff10u<<11);
    link_at(0xe18,0xff15u<<11);
    observe(&hud,&h,0x108,20);
    assert(hud.coins==5 && hud.seen==20);
    heap[0xa58]=0;
    observe(&hud,&h,0x108,30);
    assert(hud.seen==20);

    strcpy((char*)heap+0x108+0xb0,"P_PictureIcon_00");
    link_at(0x108+0xd8,0x1200);
    heap[0x1214]=1;
    link_at(0x1218,0x1300);
    link_at(0x1308,0x1400);
    link_at(0x1410,0x1500);
    memcpy(heap+0x1500,"BRTI",4);
    link_at(0x1560,0x1600);
    heap[0x1600]=14;
    strcpy((char*)heap+0x1602,"IconItem.003^w");
    observe(&hud,&h,0x108,40);
    assert(!strcmp(hud.held[0].name,"IconItem.003"));
    float y=-300;
    memcpy(heap+0x108+0x70+28,&y,4);
    observe(&hud,&h,0x108,50);
    assert(hud.incoming.seen==50 && hud.held[0].seen==40);
    h.get_int=empty;
    read_hud(&hud,&h,100);
    assert(shown && !held && warning);
    memset(heap+0x108+0x70+28,0,4);
    observe(&hud,&h,0x108,240);
    read_hud(&hud,&h,240);
    assert(shown && held && warning);
    strcpy((char*)heap+0x1602,"IconItem.004^w");
    observe(&hud,&h,0x108,300);
    read_hud(&hud,&h,401);
    assert(shown && !held && warning);
    read_hud(&hud,&h,600);
    assert(!shown && !held && !warning);
    assert(item_name("IconItem.003") && !item_name("IconItem./bad"));
    memset(heap,0,sizeof heap);
    Race r = {0};
    assert(lap_percent((Kart){.progress=-.02f,.fraction=.98f})==0);
    assert(lap_percent((Kart){.progress=1.25f,.fraction=.25f})==25);
    assert(!lap_percent((Kart){.progress=NAN,.fraction=.25f}));
    assert(!lap_percent((Kart){.progress=1,.fraction=INFINITY}));
    assert(tag("Driver_Luigi_00")==0x0613a431 && tag("Driver_DK_00")==0x7baa7432);
    Driver driver;
    char name[DRIVER_LEN]="Driver_KoopaRiders_00";
    assert(driver_name(&driver,name) && !strcmp(driver.label,"Bowser"));
    assert(!strcmp(driver.asset,name));
    strcpy(name,"Driver_../invalid_00");
    assert(!driver_name(&driver,name));
    memset(name,'a',sizeof name);
    memcpy(name,"Driver_",7);
    assert(!driver_name(&driver,name));
    Course c = {.x=100,.z=20,.scale=2,.sine=1};
    Point v = project(&c,(Point){105,22});
    assert(v.x == -4 && v.z == 10);
    Route route;
    char id[COURSE_ID];
    assert(!find_course((Bytes){0},0,0,NULL,0,id) && !find_course((Bytes){heap,sizeof heap,0},0,0,NULL,0,id));
    assert(!named_course((Bytes){0},1,id) && !named_course((Bytes){heap,sizeof heap,0},1,id));
    assert(!load_route((Bytes){0},(Bytes){0},"Race_Test_A_00",&route));
    static Glossary words={.count=2,.terms={{0,"Name_Race_WestCity_D_00","Crown City"},{0,"Name_Race_ToadFactory_A_00","Toad's Factory"}}};
    char title[96];
    course_name(&words,"Race_WestCity_A_00",title,sizeof title);
    assert(!strcmp(title,"Crown City"));
    course_name(&words,"InterStageEx1_ToadFactoryToWestCity_A_00",title,sizeof title);
    assert(!strcmp(title,"Toad's Factory \xe2\x80\xba Crown City"));
    course_name(&words,"Race_Unknown_A_00",title,sizeof title);
    assert(!*title);
    assert(!accept("F5D2AABBE31E639E0000000000000000"));
    assert(accept("F5D2AABBE31E639E38132F8D23AA5E3D"));
    link_at(0, 0x100);
    link_at(8, 0xb00);
    link_at(0xbf8, 0xc00);
    heap[0xc08] = 23;
    link_at(0x1c0, 0x300);
    link_at(0x308, 0x400);
    link_at(0x400, 0x500);
    link_at(0x508, 0x600);
    link_at(0x600, 0x700);
    link_at(0x2d8, 0x800);
    link_at(0x808, 0x900);
    for (int i = 0; i < KARTS; ++i) {
        link_at(0x900+8*i, 0x1000+i*256);
        heap[0x10dc+i*256] = 23-i;
    }
    step(&r, &h);
    assert(!live);
    heap[0x7c0] = 24;
    for (int i=0;i<KARTS;i++) {
        float progress=1+i*.01f;
        memcpy(heap+0x1000+i*256+0xc8,&progress,4);
    }
    step(&r, &h);
    assert(live && position == 24 && ahead && !strcmp(gap_text,"\xe2\x80\x93"));
    assert(!strcmp(follows,"1  Kart") && !mapped);
    assert(follow(&r,"follow",22) && r.rival==1);
    assert(!follow(&r,"follow",24) && !follow(&r,"follow",-1));
    // Two karts can finish together and share a rank until the race ends.
    heap[0x10dc] = 22;
    for (int i=0;i<5;i++) step(&r, &h);
    assert(live && position == 23 && r.order[22]==0 && r.order[23]==1);
    heap[0x10dc] = heap[0x15dc] = 17;
    step(&r, &h);
    assert(live && position == 18 && r.order[17]==0);
    unsigned placed=0;
    for (int i=0;i<KARTS;i++) placed|=1u<<r.order[i];
    assert(placed==(1u<<KARTS)-1);
    heap[0x10dc] = 22;
    heap[0x15dc] = 18;
    heap[0x11dc] = 23;
    step(&r, &h);
    assert(position == 23 && r.rival==1 && r.order[23]==1);
    assert(!strcmp(follows,"24  Kart"));
    assert(follow(&r,"leader",0) && !r.rival && follow(&r,"zoom",0) && r.close);

    // A route of two legs. Step onto the second and stay for a second.
    Race way={0};
    way.route=(Route){"LongRally_Test",2,{{.id="a",.scale=.01f,.cosine=1,.width=8,.height=8},{.id="b",.x=30,.scale=.01f,.cosine=1,.width=8,.height=8}}};
    way.map=calloc(8*8,4);
    way.next=calloc(8*8,4);
    way.next[4*(4*8+4)+3]=255;
    step(&way,&h);
    assert(mapped && seen && !way.leg && !mine && !strcmp(watch,"REACH TOP 20"));
    float x=31;
    memcpy(heap+0x109c,&x,4);
    for (int i=0;i<11;i++) step(&way,&h);
    assert(!way.leg && mine==248);
    step(&way,&h);
    assert(way.leg==1 && mine==8 && !way.next && way.map);
    // The first cut leaves 20 of 24 drivers, the next one 16.
    step(&way,&h);
    assert(!strcmp(watch,"REACH TOP 16") && !strcmp(follows,"16  Kart"));
    // Far outside a guessed map the board falls back to the field alone.
    x=9000;
    memcpy(heap+0x109c,&x,4);
    for (int i=0;i<121;i++) step(&way,&h);
    assert(mapped && way.route.count && way.map);
    way.guessed=true;
    for (int i=0;i<121;i++) step(&way,&h);
    assert(!mapped && !way.route.count && !way.map);

    link_at(0x900, UINT64_MAX);
    for (int i = 0; i < 4; ++i) step(&r, &h);
    assert(!live && r.close && !r.past.count);
    assert(!faces && !cards);
}
