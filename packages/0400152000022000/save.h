#pragma once
// Trophies, coins and kart parts from the profile in use, and the names of the items.
enum { CLASSES=5, SPINY=6, LIGHTNING=10, ROLLING=-2 };

static uint64_t ref(const duo_host *h,uint64_t p) {
    uint64_t v;
    return p>=8 && h->read(h->ctx,p,&v,8)?v:0;
}
static uint32_t u32(const duo_host *h,uint64_t p) {
    uint32_t v;
    return p>=8 && h->read(h->ctx,p,&v,4)?v:0;
}

// Triples show how many are left.
static const char *item_art(int type,int count) {
    static const char *const fewer[4][2]={{"Mush","Mush2"},{"Banana","Banana2"},{"Koura","Koura2"},{"RedKoura","RedKoura2"}};
    int triple=type==7?0:type>=17 && type<=19?type-16:-1;
    return triple>=0 && (count==1 || count==2)?fewer[triple][count-1]:items[type];
}

static const PartName *const part_names[3]={bodies,tires,gliders};
static const int part_count[3]={sizeof bodies/sizeof *bodies,sizeof tires/sizeof *tires,sizeof gliders/sizeof *gliders};
static const char *const part_kind[3]={"Bodies","Tires","Gliders"};
enum { TRIALS=96 };         // courses with Time Trials: 48 of the base game, then 48 of the Booster Course Pass
typedef struct {
    bool ok,fresh,staffed;
    uint32_t best[2][TRIALS],staff[2][TRIALS];  // milliseconds at 150cc and 200cc, 0 for none
    uint8_t trophy[CLASSES][CUPS],stars[CLASSES][CUPS],part[3][64];
    int coins,from,next;    // coins at the last and the next new part
} Save;

// Coins needed for part number n+1, in the steps the game uses.
static int part_price(int n) { return n<15?30*n+30:n<36?50*n-250:100*n-2000; }

static int trial(int course) {
    return course>=16 && course<64?course-16:course>=75 && course<=122?course-27:course<=66 && course>=64?52-16:-1;
}
static uint32_t clock_ms(uint32_t packed) {
    return (packed&255)*60000+(packed>>8&255)*1000+(packed>>16);
}
static void read_trials(Save *s,const duo_host *h,uint64_t profiles,uint64_t record) {
    static const uint32_t own[2][2]={{0x16f0,0x13808},{0x17f0,0x138c8}},ghosts[2]={0xb6550,0xc0150};
    memset(s->best,0,sizeof s->best);
    for (int c=0;c<2;c++) for (int half=0;half<2;half++) {
        uint32_t *to=s->best[c]+48*half;
        if (!h->read(h->ctx,record+own[c][half],to,48*4)) memset(to,0,48*4);
        for (int i=0;i<48;i++) if (to[i]>=600000) to[i]=0;    // -1 until you finish a run
    }
    if (s->staffed) return;
    s->staffed=true;
    for (int c=0;c<2;c++) for (int i=0;i<TRIALS;i++) {
        uint32_t ms=clock_ms(u32(h,profiles+ghosts[c]+0x1a0*i));
        s->staff[c][i]=ms<600000?ms:0;
        if (!s->staff[c][i]) s->staffed=false;
    }
}

static void read_save(Save *s,const duo_host *h) {
    enum { STARS=0x588, TROPHIES=0x688, STEP=0x20, COINS=0x1914, PARTS=0x1f88, WON=52 };
    uint64_t game=ref(h,h->base+0x1358c70),profiles=ref(h,ref(h,ref(h,game+0x28)+0x190)+0x810);
    uint64_t record=ref(h,ref(h,profiles+0x158)+0x188);
    uint8_t cup[0x1a0],part[3][64];
    uint32_t won[WON][2];
    s->ok=false;
    if (!record || !h->read(h->ctx,record+STARS,cup,sizeof cup) || !h->read(h->ctx,record+PARTS,part,sizeof part) ||
        !h->read(h->ctx,h->base+0x135b150,won,sizeof won)) return;
    for (int c=0;c<CLASSES;c++) for (int i=0;i<CUPS;i++) {
        // A result also counts for the smaller engines: 150cc for 100cc and 50cc, 100cc for 50cc.
        int trophy=0,stars=0;
        for (int from=c;from<(c<3?3:c+1);from++) {
            int t=cup[TROPHIES-STARS+STEP*from+i],n=cup[STEP*from+i];
            if (t>3) return;
            if (t>trophy) trophy=t;
            if (n>stars) stars=n;
        }
        s->trophy[c][i]=trophy;
        s->stars[c][i]=stars>3?3:stars;
    }
    for (int k=0;k<3;k++) for (int i=0;i<64;i++) {
        if (part[k][i]>3) return;
        s->part[k][i]=part[k][i]>1;
    }
    int coins=u32(h,record+COINS),have=0;
    if (coins<0) return;
    for (int i=0;i<WON;i++) {
        if (won[i][0]<1 || won[i][0]>3 || won[i][1]>=64) return;
        have+=s->part[won[i][0]-1][won[i][1]];
    }
    read_trials(s,h,profiles,record);
    s->coins=coins;
    s->from=have?part_price(have-1):0;
    s->next=have<WON?part_price(have):0;
    s->ok=true;
}
