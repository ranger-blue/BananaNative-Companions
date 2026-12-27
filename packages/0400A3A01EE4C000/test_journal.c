#include <assert.h>
#include "journal.c"

static uint8_t bag[16*120];
static uint64_t start(void *ctx) { return 1; }
static duo_bool get(void *ctx,uint64_t addr,void *out,size_t n) {
    if (addr!=0x7d8b86c8+1 || n!=sizeof bag) return 0;
    memcpy(out,bag,n);
    return 1;
}

int main(void) {
    assert(!accept(NULL) && !accept("24b7f2793553d9d20000000000000000"));
    assert(accept("24B7F2793553D9D274609FDD0DB4B90F"));
    Journal *j=calloc(1,sizeof *j);
    assert(j);
    j->common=calloc(1,COMMON);
    assert(j->common);
    j->common[HABITATS+36]=3;
    j->common[HABITATS+60]=1;
    j->common[17*374+1]=1;
    j->common[17*374+17]=25;
    duo_host h={.read=get,.start=start};
    for (int i=0;i<14;i++) {
        bag[i*16]=i+1;
        bag[i*16+4]=3;
        memcpy(j->common+BAG+i*5,bag+i*16,5);
    }
    assert(inventory(j,&h));
    j->live_bag=1;
    bag[4]=27;
    assert(inventory(j,&h));
    catalogue(j);
    assert(j->count[INVENTORY]==14 && j->rows[INVENTORY][0].count==27);
    assert(j->count[HABITAT]==2 && j->rows[HABITAT][1].id==5);
    assert(j->count[RESIDENT]==1 && j->rows[RESIDENT][0].count==25);
    assert(action(j,"Inventory",-1) && j->page[0]==1);
    assert(action(j,"Inventory",1) && j->page[0]==0);
    assert(!action(j,"pin",-1) && !action(j,"pin",1));
    memset(bag,0,sizeof bag);
    assert(!inventory(j,&h));
    char hint[]="Test<br>one\ntwo";
    clean(hint);
    assert(!strcmp(hint,"Test one two"));
    uint8_t fake[80]={0};
    Table t={fake,sizeof fake,1,8};
    fake[64]=8;
    memcpy(fake+72,"test",5);
    assert(!strcmp(entry(t,0),"test") && !*entry(t,1));
    fake[64]=80;
    assert(!*entry(t,0));
    j->map=calloc(SIDE*SIDE,sizeof(Tile));
    uint8_t *chunk=calloc(1,CHUNK);
    assert(chunk && j->map);
    chunk[3*1024*60]=81;
    surface(j->map,65,chunk);
    assert(j->map[32*SIDE+32].y==60);
    assert(action(j,"waypoint",0x40008000) && j->pin==-1);
    assert(fabsf(j->way_x-512)<1 && fabsf(j->way_z-1024)<1);
    assert(action(j,"focus",0) && !j->pin);
    // Boundaries of a streamed save and a match in the final box.
    uint8_t bytes[]={1,2,3,4};
    capture(j->snapshot.boxes,4,STORAGE,bytes,STORAGE-2,4);
    capture(j->snapshot.boxes,4,STORAGE,bytes,STORAGE+2,4);
    assert(!memcmp(j->snapshot.boxes,(uint8_t[]){3,4,1,2},4));
    uint8_t *last=j->snapshot.boxes+sizeof j->snapshot.boxes-5;
    last[0]=1; last[4]=4;
    catalogue(j);
    assert(j->count[BOX]==1 && j->rows[BOX][0].count==54*256+4);
    assert(j->have[1]==31);
    assert(contains("Eevee doll","VEE") && !contains("leaf","VEE"));
    assert(action(j,"letter",0) && !strcmp(j->query,"A"));
    assert(action(j,"letter",26) && !*j->query);
    assert(!action(j,"letter",28) && !action(j,"recipe",6));
    assert(action(j,"task",3) && j->tasks==8 && action(j,"task",3) && !j->tasks);
    assert(action(j,"timer",1) && j->due[0]>=time(NULL)+899 && j->due[0]<=time(NULL)+901);
    assert(action(j,"timer",3) && j->due[0]==morning(time(NULL)));
    assert(action(j,"timer",0) && !j->due[0] && !action(j,"timer",12) && !action(j,"task",6));
    struct tm late={.tm_year=126,.tm_mon=11,.tm_mday=26,.tm_hour=4,.tm_min=59,.tm_isdst=-1};
    time_t night=mktime(&late);
    assert(morning(night)==night+60 && morning(night+60)>night+80000);
    assert(name_key("Poké Ball beds",15)==name_key("poke ball bed",13) && name_key("bed",3)!=name_key("bead",4));
    j->key_of[1][0]=name_key("Tatami bed",10); j->key_of[1][1]=name_key("bed",3);
    j->key_of[2][0]=name_key("Bed frame",9);
    j->seat[2]=seat("Bar stool");
    int item=0;
    assert(owned(j,"Bed",&item)==31 && item==1 && owned(j,"Tatami beds",&item)==31);
    assert(owned(j,"Waterfall",&item)==-1 && owned(j,"Seat (wide)",&item)==j->have[2] && item==2);
    assert(scenery("Hot-spring Water") && scenery("Large Tree") && !scenery("Canvas") && !seat("Seat cushion"));
    assert(parts("Tall grass")[0].need==4 && !parts("unknown"));
    char art[32];
    portrait(art,sizeof art,"Squirtle",0); assert(!strcmp(art,"icon_poke_0007_00_00_00"));
    portrait(art,sizeof art,"Froakie",0); assert(!strcmp(art,"icon_poke_0723_00_00_00"));
    portrait(art,sizeof art,"Toxtricity",0); assert(!strcmp(art,"icon_poke_0922_11_00_00"));
    portrait(art,sizeof art,"Toxtricity",1); assert(!strcmp(art,"icon_poke_0922_12_00_00"));
    portrait(art,sizeof art,"Frillish",1); assert(!strcmp(art,"icon_poke_0592_01_00_00"));
    portrait(art,sizeof art,"Squirtle",1); assert(!strcmp(art,"icon_poke_0007_00_00_00"));
    portrait(art,sizeof art,"Wooper",0); assert(!strcmp(art,"icon_poke_0194_00_51_00"));
    portrait(art,sizeof art,"Mosslax",0); assert(!strcmp(art,"icon_poke_#eec04677"));
    portrait(art,sizeof art,"unknown",0); assert(!*art);
    assert(resource("icon_poke_0007_00_00_00",0x20ca3cbd,39)==0x28efc545);
    Asset one={.hash=0xeec04677,.archive=0};
    assert(lookup(&(Art){.assets=&one,.count=1},"icon_poke_#eec04677",1)==&one);
    uint8_t truncated[48]={0};
    assert(!unpack_icon(bytes,truncated,sizeof truncated));
    float coords[]={-1250,3700,10150};
    j->map[1125*SIDE+1011].kind=1;
    assert(position((uint8_t *)coords,2,j->map).source==2);
    coords[0]=NAN;
    assert(!position((uint8_t *)coords,2,j->map).source);
    uint8_t formula[44]={[4]=1,[6]=1,[26]=20,[27]=12};
    assert(!craftable(formula,j->have));
    formula[27]=11;
    assert(craftable(formula,j->have));
    assert(action(j,"all",0) && j->all==1);
    assert(action(j,"dex",0) && action(j,"dex",0));
    catalogue(j);
    assert(j->count[HABITAT]==1 && j->rows[HABITAT][0].id==5);
    assert(action(j,"dex",0) && j->full_dex==3);
    catalogue(j);
    assert(!j->count[HABITAT] && action(j,"dex",0) && !j->full_dex);
    // Follow the closer of two friends.
    j->pin=0; j->at_x=j->at_z=100;
    j->rows[RESIDENT][0].id=17; j->rows[RESIDENT][1].id=18; j->count[RESIDENT]=2;
    j->locations[17]=(Location){300,100,2}; j->locations[18]=(Location){110,100,3};
    assert(action(j,"focus",0) && j->pin==18 && action(j,"focus",0) && !j->pin);
    free(chunk);
    destroy(j);

    // An older save is named as such until the game writes a new one.
    char root[]="/tmp/journalXXXXXX",dir[64],path[96];
    assert(mkdtemp(root) && !setenv("DM_SAVE",root,1));
    snprintf(dir,sizeof dir,"%s/G00",root);
    snprintf(path,sizeof path,"%s/CMNDAT.BIN",dir);
    assert(!mkdir(dir,0700));
    Journal *old=calloc(1,sizeof *old);
    refresh(old);
    assert(!strcmp(missing_save(old),"No saved game yet"));
    uint8_t heads[][8]={{0x87,0x76,0x22,0x31,0x7d,1,0,2},{0x87,0x76,0x22,0x31,0x58,2,0,2},{0x87,0x76,0x22,0x31,0x59,2,0,2},{0}};
    for (int i=0;i<4;i++) {
        FILE *f=fopen(path,"wb");
        assert(f && fwrite(heads[i],1,8,f)==8 && !fclose(f));
        old->dirty=0;
        refresh(old);
        const int want[]={OLDER,SUPPORTED,NEWER,NO_SAVE};
        assert(old->state==want[i] && old->dirty && !old->common);
    }
    destroy(old);
    remove(path); remove(dir); remove(root);
}
