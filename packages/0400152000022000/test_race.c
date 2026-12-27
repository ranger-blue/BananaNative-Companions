// Synthetic guest tables and files exercise only the profile reader.
#include <assert.h>
#include "race.c"

enum { HEAP=0x40000, HELD=64 };
static unsigned char heap[HEAP];
static const uint64_t image_base=0x8000000;
static uint64_t next_free=0x1000;
static uint32_t prizes[52][2];
static uint64_t global,staff_ghosts=~0ull/2,record_end=~0ull/2;   // tables too far out for the small test heap
static uint8_t camera_file[45];
static duo_bool read_field(void *ctx,uint64_t a,void *out,size_t n) {
    if (a==image_base+0x1358c70 && n==8) { memcpy(out,&global,8); return 1; }
    if (a==image_base+0x135b150 && n==sizeof prizes) { memcpy(out,prizes,n); return 1; }
    if (a>=staff_ghosts && a<staff_ghosts+2*96*0x1a0 && n==4) { uint32_t v=1|31<<8; memcpy(out,&v,4); return 1; }
    if (a>=record_end && a<record_end+0x200) { memset(out,255,n); return 1; }
    if (a<8 || a>=HEAP || n>HEAP-a) return 0;
    memcpy(out,heap+a,n);
    return 1;
}
static size_t rom(void *ctx,const char *path,uint64_t off,void *out,size_t n) {
    if (strcmp(path,"Course/Gu_FirstCircuit/course_mapcamera.bin") && strcmp(path,"Course/Gu_WaterPark/course_mapcamera.bin")) return 0;
    if (!out) return sizeof camera_file;
    memcpy(out,camera_file+off,n);
    return n;
}
static void u64_at(uint64_t a,uint64_t v) { memcpy(heap+a,&v,8); }
static void u32_at(uint64_t a,uint32_t v) { memcpy(heap+a,&v,4); }
static void f32_at(uint64_t a,float v) { memcpy(heap+a,&v,4); }
static uint64_t make(size_t n) { uint64_t p=next_free; next_free+=(n+15)&~15ull; assert(next_free<HEAP); return p; }

// What the app would show: the last value of every key.
static struct { char key[24],text[64]; int64_t number; } board[2048];
static int keys;
static int find(const char *key) {
    for (int i=0;i<keys;i++) if (!strcmp(board[i].key,key)) return i;
    assert(keys<2048 && strlen(key)<sizeof board->key);
    strcpy(board[keys].key,key);
    return keys++;
}
static void integer(void *ctx,const char *key,int64_t v) { board[find(key)].number=v; }
static void string(void *ctx,const char *key,const char *v) { assert(strlen(v)<64); strcpy(board[find(key)].text,v); }
#define NUMBER(key) (board[find(key)].number)
#define TEXT(key) (board[find(key)].text)
#define SAYS(key,value) assert(!strcmp(TEXT(key),value))

static uint64_t flow,scene,setup,record,rows[KARTS],laps,owners[KARTS],slots[KARTS][2];
static uint32_t packed(unsigned ms) { return ms/60000|ms/1000%60<<8|ms%1000<<16; }
static void world(void) {
    global=make(0x40);
    uint64_t a=make(0x20),fw=make(0x250),root=make(0x820),profiles=make(0x200),user=make(0x200),b=make(0x20),director=make(0x60);
    flow=make(0x1c0); scene=make(0x250); setup=make(0x1b0); record=make(0x2050);
    uint64_t list=make(8*16),order=make(0x50),items=make(0xf0),owner_list=make(8*KARTS);
    u64_at(global+0x20,a); u64_at(a+8,flow); u64_at(global+0x28,fw); u64_at(flow+0x190+32,scene);
    u64_at(scene,image_base+0x1260090); u64_at(scene+0x218,director); u64_at(scene+0x240,items);
    u32_at(director+0x38,16); u64_at(director+0x40,list); u64_at(director+0x58,order);
    laps=make(0x78*KARTS); u64_at(order,image_base+0x12cfe88); u64_at(order+0x48,laps);
    u64_at(items,image_base+0x11ad188); u64_at(items+0xe8,owner_list); u32_at(items+0xe0,KARTS);
    for (int i=0;i<KARTS;i++) {
        rows[i]=make(0xa0); owners[i]=make(0xd0);
        u64_at(rows[i],image_base+0x12cfc48); u64_at(list+8*(3+i),rows[i]); u64_at(owner_list+8*i,owners[i]);
        for (int n=0;n<2;n++) { slots[i][n]=make(0xd0); u64_at(owners[i]+0x60+8*n,slots[i][n]); u32_at(slots[i][n]+0xc8,~0u); }
        u64_at(owners[i]+0x58,slots[i][0]);
        u32_at(owners[i]+0xc8,~0u);
        u32_at(setup+0x3c+0x1c*i,i); u32_at(setup+0x44+0x1c*i,i!=0);
    }
    u64_at(fw+0x240,b); u64_at(b+0x10,setup); u64_at(fw+0x190,root); u64_at(root+0x810,profiles);
    u64_at(profiles+0x158,user); u64_at(user+0x188,record);
    u32_at(setup+0x180,KARTS);
    u32_at(setup+0x10,2);
    staff_ghosts=profiles+0xb6550;
    record_end=record+0x13808;
    // Looks straight down on a field 1000 wide.
    float camera[11]={0,500,0, 0,0,0, 0,0,-1, 1000,1000};
    memcpy(camera_file,camera,sizeof camera);
    for (int i=0;i<52;i++) { prizes[i][0]=i<30?1:i<44?2:3; prizes[i][1]=i<30?i+4:i<44?i-30+4:i-44+1; }
}
static void race(int course,uint32_t seed) { u32_at(setup+0x1a0,course); u32_at(setup+0x2c,seed); heap[flow+0x180]=4; }
// place is 0-based, progress in laps
static void kart(int i,int place,float progress,unsigned time,bool done) {
    int lap=done?3:(int)progress;
    u32_at(rows[i]+0x3c,done?0x15:0x10); u32_at(rows[i]+0x40,place); u32_at(rows[i]+0x44,lap); u32_at(rows[i]+0x50,i%11);
    u32_at(rows[i]+0x4c,packed(done?time:599999));
    for (int n=0;n<3;n++) u32_at(rows[i]+0x58+8*n,packed(done?time/3:n<lap?40000:n==lap?time-40000*lap:0));
    f32_at(laps+0x78*i+0x20,progress);
    f32_at(laps+0x78*i+0x2c,100*(i-5)); f32_at(laps+0x78*i+0x30,0); f32_at(laps+0x78*i+0x34,-50*i);
}
static void held(int i,int slot,int state,int type) { heap[slots[i][slot]+0x41]=state; u32_at(slots[i][slot]+0xc8,type); }
static void step(Race *r,const duo_host *h) { for (int i=0;i<5;i++) sample(r,h); }

static void test_archives(void) {
    // "abcabcabcabc" as three plain bytes and one copy, then a long copy
    uint8_t in[]={'Y','a','z','0',0,0,0,40,0,0,0,0,0,0,0,0, 0xe0,'a','b','c',0x70,2, 0,2,10},out[40];
    assert(yaz0(in,sizeof in,out,sizeof out)==40 && !memcmp(out,"abcabcabcabcabc",15) && out[39]=='a'+39%3);
    assert(!yaz0(in,sizeof in-1,out,sizeof out) && !yaz0(in,sizeof in,out,39));
    in[21]=9;   // refers to bytes before the start
    assert(!yaz0(in,sizeof in,out,sizeof out));
    const char *name="";
    assert(!member((Bytes){out,sizeof out,false},0,&name).p);
}
static void test_frame(void) {
    // A road from (20,40) to (84,60) in a picture of 100
    static uint8_t pixels[100*100*4];
    for (int y=40;y<=60;y++) for (int x=20;x<=84;x++) pixels[4*(y*100+x)+3]=255;
    Track t={.pixels=pixels,.size=100};
    frame_track(&t);
    assert(t.side==72 && t.left==16 && t.top==14);
    Point p=on_track(&t,(Point){.02f,0});
    assert(fabsf(p.x)<.01f && fabsf(p.y)<.01f);
    memset(pixels,0,sizeof pixels);
    frame_track(&t);
    assert(t.side==100 && !t.left && !t.top);
}
int main(void) {
    duo_host h={.base=image_base,.read=read_field,.integer=integer,.string=string,.rom=rom};
    test_archives();
    test_frame();
    assert(accept("158c0c7399aabd7bf83795c2ef3484c7") && !accept("2c336a9bcf79c304") && !accept(NULL));
    assert(eden_dsmod_get_module(1,DUO_ABI)->title==0x0100152000022000);
    // Every cup lists four known courses, and no course is in two cups.
    bool used[LAST_COURSE+1]={0};
    for (int i=0;i<4*CUPS;i++) {
        int c=cups[i/4].courses[i%4],cup,at;
        assert(c>=FIRST_COURSE && c<=LAST_COURSE && !used[c] && courses[c-FIRST_COURSE].label && find_cup(c,&cup,&at) && 4*cup+at==i);
        used[c]=true;
    }
    int cup,at;
    assert(find_cup(65,&cup,&at) && !strcmp(cups[cup].label,"Crossing") && !find_cup(70,&cup,&at));
    assert(part_count[0]<=SLOTS && sizeof drivers/sizeof *drivers==53);
    assert(!strcmp(item_art(15,0),"Coin") && !strcmp(item_art(16,0),"SuperHorn") && !strcmp(item_art(ITEMS-1,0),"Teresa"));
    assert(!strcmp(item_art(7,0),"Mush3") && !strcmp(item_art(18,2),"Koura2") && !strcmp(item_art(19,1),"RedKoura"));
    assert(!strcmp(item_art(7,0),"Mush3") && !strcmp(item_art(7,2),"Mush2") && !strcmp(item_art(18,1),"Koura") && !strcmp(item_art(0,1),"Banana"));
    assert(part_price(0)==30 && part_price(15)==500 && part_price(36)==1600);

    Race *r=create(&h,"");
    step(r,&h);   // nothing is loaded yet
    assert(!NUMBER("live") && !NUMBER("saved"));
    world();

    // Trophies, stars, parts and coins
    heap[record+0x6c8]=3; heap[record+0x5c8]=2;      // Mushroom at 150cc: gold, two stars
    heap[record+0x688+1]=1; heap[record+0x708+23]=2; // Flower at 50cc: bronze. Spiny in Mirror: silver
    for (int i=0;i<4;i++) heap[record+0x1f88+i]=heap[record+0x1fc8+i]=3;
    heap[record+0x2008]=3;
    memset(heap+record+0x16f0,255,0x200);
    u32_at(record+0x16f0+4*(16-16),90000);     // Mario Circuit, a second faster than the staff ghost
    u32_at(record+0x16f0+4*(18-16),95000);
    heap[record+0x1f88+4]=3; heap[record+0x1f88+5]=1; // the first won part, and one that is still locked
    u32_at(record+0x1914,45);
    for (int i=0;i<12;i++) step(r,&h);
    assert(NUMBER("saved")==1 && NUMBER("class2")==1 && !NUMBER("live"));
    SAYS("cup0","module:cup_0_3"); SAYS("cupStar0","module:star_2"); SAYS("cup1","module:cup_1_0");
    SAYS("trial0","1:30.000  \xc2\xb7  ghost beaten"); SAYS("trial1","1:35.000  \xc2\xb7  staff 1:31.000"); SAYS("trial3","Staff ghost 1:31.000");
    SAYS("ghostSum","1 of 96 staff ghosts beaten at 150cc");
    assert(NUMBER("trialWon0")==1 && !NUMBER("trialWon1") && trial(66)==trial(52) && trial(122)==95 && trial(70)==-1);
    SAYS("cupName","Flower Cup"); SAYS("cupState","Not won yet"); SAYS("course3","Shy Guy Falls");
    SAYS("purse","45"); SAYS("nextPart","15 more coins for the next part"); SAYS("shelfName0","Bodies  5/41");
    assert(NUMBER("filled")==50 && NUMBER("partHave4")==1 && !NUMBER("partHave5") && NUMBER("part40")==1 && !NUMBER("part41"));
    SAYS("partSum","10 of 78 parts");
    assert(action(r,"class",0) && action(r,"cup",0) && action(r,"kind",2) && !action(r,"class",5) && !action(r,"cup",-1) && !action(r,"zoom",0));
    step(r,&h);
    SAYS("cup0","module:cup_0_3"); SAYS("cup1","module:cup_1_1");   // 150cc also counts for 50cc
    SAYS("cupState","Gold trophy  \xc2\xb7  2 stars"); SAYS("partName14","Paraglider");
    assert(!NUMBER("part15"));
    action(r,"class",4);
    step(r,&h);
    SAYS("cup0","module:cup_0_0"); SAYS("cup23","module:cup_23_2");
    heap[record+0x6c8+9]=7;   // not a trophy: this is not the save table
    action(r,"class",2);
    step(r,&h);
    assert(!NUMBER("saved"));
    heap[record+0x6c8+9]=0;
    r->save.fresh=true;

    // A race: kart 0 is the player in third place
    race(27,1);
    static const int place[KARTS]={2,0,1,3,4,5,6,7,8,9,10,11};
    for (int t=0;t<60;t++) {
        for (int i=0;i<KARTS;i++) kart(i,place[i],1+t*.005f+(12-place[i])*.02f,40000+t*200+1000,false);
        step(r,&h);
    }
    assert(NUMBER("live")==1 && NUMBER("mapped")==1 && NUMBER("saved")==1);
    SAYS("title","Mario Kart Stadium"); SAYS("event","150cc  \xc2\xb7  Mushroom Cup  \xc2\xb7  Race 1 of 4"); SAYS("track","module:track_27_0");
    SAYS("place","3"); SAYS("suffix","rd"); SAYS("myLap","2/3"); SAYS("name0","Luigi"); SAYS("face1","module:face_2_0");
    SAYS("lapName0","LAP 1"); SAYS("lapTime0","0:40.000"); SAYS("lapTime2","\xe2\x80\x93");
    assert(NUMBER("lapBest0")==1 && !NUMBER("lapBest1") && NUMBER("me2")==1 && !NUMBER("me0"));
    // .02 laps at .005 laps per 200 ms are 0.8 seconds, and they add up from racer to racer
    SAYS("cardGap0","0.8s"); SAYS("cardGap1","0.8s"); SAYS("gap0","1.6s ahead"); SAYS("gap2","You"); SAYS("gap5","2.4s behind");
    SAYS("cardName0","2  Peach"); SAYS("cardName1","4  Daisy");
    SAYS("points0","15"); SAYS("points2","10");
    // Kart 0 is at (-500, 0), kart 2 at (-300, -100): left of the middle, and up on the picture
    assert(NUMBER("x2")==-TRACK/2 && NUMBER("y2")==0 && NUMBER("x1")==lroundf(-.3f*TRACK) && NUMBER("y1")==lroundf(-.1f*TRACK));

    // Mirror is 150cc with a flag of its own. The road and the racers change sides.
    race(27,9);
    r->classed=false;   // the Cups page follows the race until a class is tapped
    u32_at(setup+0x24,0x10007);
    step(r,&h);
    assert(NUMBER("x2")==TRACK/2 && NUMBER("y2")==0 && NUMBER("class4")==1);
    SAYS("event","Mirror  \xc2\xb7  Mushroom Cup  \xc2\xb7  Race 1 of 4"); SAYS("track","module:track_27_1");
    u32_at(setup+0x24,7);
    race(27,1);
    step(r,&h);
    assert(NUMBER("x2")==-TRACK/2 && NUMBER("class2")==1);

    // Items: the current slot comes first, triples count down, roulettes hide what is coming
    held(0,0,3,15); held(0,1,3,7);
    u64_at(owners[0]+0x58,slots[0][1]); u32_at(owners[0]+0xc8,7); u32_at(owners[0]+0xc0,2);
    held(2,0,1,-1); held(5,1,3,10);
    step(r,&h);
    SAYS("myArt0","module:item_Mush2"); SAYS("myArt1","module:item_Coin");
    assert(NUMBER("myOn0") && NUMBER("myOn1") && !NUMBER("cardOn0") && NUMBER("cardRoll0") && NUMBER("rowOn11"));
    assert(NUMBER("alert")==1);
    SAYS("warning","Toad has Lightning");
    held(5,1,3,6);
    step(r,&h);
    assert(!NUMBER("alert"));   // a Spiny Shell is only a threat to the leader
    // In races with other people their items stay hidden
    u32_at(setup+0x44+0x1c*7,0);
    held(5,1,3,10);
    step(r,&h);
    assert(!NUMBER("alert") && !NUMBER("rowOn11") && NUMBER("rowOn4") && !NUMBER("cardRoll0"));
    u32_at(setup+0x44+0x1c*7,1);
    held(5,1,0,-1);

    // A torn read keeps the board, a lost scene clears it
    u32_at(rows[3]+0x40,0);
    step(r,&h);
    assert(NUMBER("live")==1);
    for (int i=0;i<KARTS;i++) kart(i,i,3.1f,120000+300*i,true);
    step(r,&h);
    SAYS("gap0","2:00.000"); SAYS("gap3","2:00.900"); SAYS("total","2:00.000"); SAYS("place","1"); SAYS("cardGap1","0.3s");
    assert(NUMBER("done11")==1 && NUMBER("leading")==1 && !NUMBER("card0"));
    heap[flow+0x180]=0;
    for (int i=0;i<4;i++) step(r,&h);
    assert(!NUMBER("live") && !NUMBER("on0") && !NUMBER("card1") && !NUMBER("myOn0"));

    // The next race of the same cup adds up, a cup joined halfway only shows this race
    race(28,2);
    for (int i=0;i<KARTS;i++) kart(i,KARTS-1-i,.02f,300,false);
    step(r,&h);
    SAYS("event","150cc  \xc2\xb7  Mushroom Cup  \xc2\xb7  Race 2 of 4"); SAYS("points11","16"); SAYS("points0","16"); SAYS("suffix","th");
    assert(NUMBER("totals")==1 && NUMBER("wide")==1 && NUMBER("trailing")==1);
    race(17,3);
    step(r,&h);
    SAYS("points11","+1");
    race(70,4);   // battle courses have no race board
    for (int i=0;i<4;i++) step(r,&h);
    assert(!NUMBER("live"));
    u32_at(setup+8,2);
    race(61,5);
    u32_at(setup+0x180,4);
    for (int i=0;i<4;i++) kart(i,i,.5f,20000,false);
    step(r,&h);
    SAYS("event","150cc  \xc2\xb7  Crossing Cup"); SAYS("myLap","1/7");
    race(16,6);
    u32_at(setup+0x180,1);
    step(r,&h);
    SAYS("event","Best 1:30.000  \xc2\xb7  Staff 1:31.000");
    assert(NUMBER("on0")==1 && !NUMBER("on1") && !NUMBER("card0") && !NUMBER("card1"));
    race(61,7);
    u32_at(setup+0x180,4);
    step(r,&h);
    assert(NUMBER("live")==1 && !NUMBER("totals") && NUMBER("on3")==1 && !NUMBER("on4"));
    destroy(r);
    puts("race ok");
}
