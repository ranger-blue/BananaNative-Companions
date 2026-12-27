#pragma once
enum { DRIVER_LEN=48 };
typedef struct { char asset[DRIVER_LEN], label[DRIVER_LEN]; } Driver;

static int driver_name(Driver *d,const char *src) {
    if (memcmp(src,"Driver_",7) || !memchr(src,0,DRIVER_LEN)) return 0;
    size_t n=strlen(src);
    if (n<11 || strcmp(src+n-3,"_00") || strspn(src+7,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")!=n-10)
        return 0;
    memcpy(d->asset,src,n+1);
    memcpy(d->label,src+7,n-10);
    d->label[n-10]=0;
    // The layout uses Japanese model identifiers for several characters.
    static const char *names[][2]={
        {"Basabasa","Swoop"},{"Catherine","Birdo"},{"Choropoo","Monty Mole"},
        {"Gamane","Coin Coffer"},{"Lifton","Dolphin"},{"Monte","Pianta"},
        {"Patatenten","Para-Biddybud"},{"Pukupuku","Cheep Cheep"},{"Sambo","Pokey"},
        {"Teren","Peepa"},{"Totten","Nabbit"},{"Poo","Rocky Wrench"},
        {"BabyRosetta","Baby Rosalina"},{"BabyDaisy","Baby Daisy"},{"BabyMario","Baby Mario"},
        {"BabyLuigi","Baby Luigi"},{"BabyPeach","Baby Peach"},{"KoopaJr","Bowser Jr."},
        {"Koopa","Bowser"},{"Nokonoko","Koopa Troopa"},{"Hacchin","Stingby"},
        {"Hanachan","Wiggler"},{"Kuribo","Goomba"},{"Gabon","Spike"},{"Poihana","Cataquack"},
        {"Karon","Dry Bones"},{"Kinopico","Toadette"},{"Kinopio","Toad"},{"Heyho","Shy Guy"},
        {"Rosetta","Rosalina"},{"KingTeresa","King Boo"},{"Jugem","Lakitu"},{"Crab","Sidestepper"},
        {"Bull","Chargin’ Chuck"},{"PackunFlower","Piranha Plant"},{"DK","Donkey Kong"},
        {"Mario","Mario"},{"Luigi","Luigi"},{"Waluigi","Waluigi"},{"Wario","Wario"},
        {"Peach","Peach"},{"Daisy","Daisy"},{"Yoshi","Yoshi"},{"Pauline","Pauline"},
    };
    for (unsigned i=0;i<sizeof names/sizeof *names;i++) {
        if (strncmp(d->label,names[i][0],strlen(names[i][0]))) continue;
        strcpy(d->label,names[i][1]);
        break;
    }
    return 1;
}

// The configuration stores the costume's ID. Resolve it using the mounted
// archive's model names, including outfit suffixes.
#ifdef __ANDROID__
static void roster(Bytes arc,const duo_host *h,uint64_t config,Driver *out) {
    const char prefix[]="Gyml/CustomizerDriverInfoGParam/";
    uint64_t list,slots[KARTS];
    uint32_t ids[KARTS]={0};
    memset(out,0,sizeof(Driver)*KARTS);
    if (!config || !h->read(h->ctx,config+0xc8,&list,8) ||
        list<h->start(h->ctx) || list>=h->end(h->ctx) ||
        !h->read(h->ctx,list,slots,sizeof slots)) return;
    for (int j=0;j<KARTS;j++) {
        if (slots[j]<h->start(h->ctx) || slots[j]>=h->end(h->ctx) ||
            !h->read(h->ctx,slots[j]+0x58,ids+j,4)) return;
    }
    for (unsigned i=0;i<(word(arc,26)&65535);i++) {
        const char *path="";
        member(arc,i,&path);
        if (strncmp(path,prefix,sizeof prefix-1)) continue;
        path+=sizeof prefix-1;
        size_t n=strcspn(path,".");
        char name[DRIVER_LEN]={0};
        if (n>=sizeof name) continue;
        memcpy(name,path,n);
        unsigned id=tag(name);
        for (int j=0;j<KARTS;j++) if (ids[j]==id) driver_name(out+j,name);
    }
}
#endif
