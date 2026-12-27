#include <assert.h>
#include "wonder.c"

size_t ZSTD_decompress(void *out,size_t cap,const void *src,size_t n) { return 0; }

// Values keep until they are sent again, as in the app. Count the highlights that are on.
static struct { char key[24]; int64_t v; } marks[64];
static void integer(void *ctx,const char *key,int64_t v) {
    if (strncmp(key,"target",6) && strncmp(key,"at",2) && strcmp(key,"has") && strcmp(key,"lacks") && strcmp(key,"unplaced")) return;
    int i=0;
    while (*marks[i].key && strcmp(marks[i].key,key)) i++;
    assert(i<63);
    snprintf(marks[i].key,sizeof marks[i].key,"%s",key);
    marks[i].v=v;
}
static void string(void *ctx,const char *key,const char *v) {}
static size_t rom(void *ctx,const char *path,uint64_t at,void *out,size_t n) { return 0; }
static int64_t drawn_marks(Book *b,int view) {
    duo_host h={.integer=integer,.string=string,.rom=rom};
    int64_t on=0;
    b->view=view;
    render(b,&h);
    for (int i=0;i<64;i++) on+=marks[i].v;
    return on;
}

int main(void) {
    uint32_t file[180]={0x01020304,1,56};
    file[10]=columns[0][0]; file[11]=56;
    file[12]=columns[0][1]; file[13]=384;
    file[14]=file[96]=SLOTS;
    file[15+2]=1;
    file[97+2]=7;
    file[97+3]=5;
    Bytes bytes={(uint8_t*)file,sizeof file,false};
    Book b={0};
    assert(!decode(bytes,1,&b.progress));
    assert(decode(bytes,0,&b.progress));
    assert(b.progress.exits[2]==1 && b.progress.mask[3]==5);
    file[13]=UINT32_MAX;
    assert(!decode(bytes,0,&b.progress));
    assert(b.progress.mask[3]==5);
    file[13]=56;
    file[12]=columns[0][0];
    assert(!decode(bytes,0,&b.progress));

    // The badge list holds label hashes in the order they were found, then empty places.
    file[12]=columns[0][1]; file[13]=384;
    assert(decode(bytes,0,&b.progress) && !b.progress.listed);
    uint32_t more[190];
    memcpy(more,file,sizeof file);
    memmove(more+16,more+14,166*4);
    more[2]=64; more[11]=64; more[13]=392;
    more[14]=0xcfba9bf8; more[15]=182*4;
    more[182]=4; more[183]=tag("BadgeId35"); more[184]=tag("BadgeId04"); more[185]=more[186]=tag("Invalid");
    Bytes list={(uint8_t*)more,187*4,false};
    assert(decode(list,0,&b.progress) && b.progress.listed && b.progress.mask[3]==5);
    assert(found(&b.progress)==2 && owned(&b.progress,0) && !owned(&b.progress,1));
    assert(next_badge(&b.progress,-1)==1 && next_badge(&b.progress,BADGES-1)==1 && next_badge(&b.progress,0)==1);
    list.n-=4;
    assert(decode(list,0,&b.progress) && !b.progress.listed);
    list.n+=4;
    assert(decode(list,0,&b.progress));
    uint64_t all=0;
    for (int i=0;i<BADGES;i++) {
        assert(badges[i].id<64 && !(all>>badges[i].id&1));
        all|=UINT64_C(1)<<badges[i].id;
    }
    Progress full={.badges=all,.listed=1};
    uint8_t pixels[8]={255,40,10,255,0,0,0,0};
    static uint8_t drawn[4*DRAWN*DRAWN];
    flower(drawn);
    assert(!drawn[3] && drawn[4*(100*DRAWN+100)+3]==255);
    fade(pixels,sizeof pixels);
    assert(pixels[2]>pixels[0] && pixels[3]==191 && !pixels[7]);
    assert(found(&full)==BADGES && next_badge(&full,3)==-1);

    b.valid=true;
    b.world.size=6;
    b.world.course[0]=(Course){.slot=2,.coins=true};
    b.world.course[1]=(Course){.slot=3,.coins=true};
    assert(action(&b,"find",0) && b.current==1);
    b.progress.mask[3]=5;
    assert(action(&b,"middle",0) && b.view==MAP && b.target==1);
    assert(action(&b,"coin2",0) && b.target==2 && !action(&b,"coin3",0));
    b.progress.mask[3]=7;
    assert(action(&b,"middle",0) && b.view==CARD);
    assert(action(&b,"coin2",0) && b.view==MAP && b.target==2);
    assert(action(&b,"middle",0) && action(&b,"middle",0) && b.view==MAP && !b.target);
    assert(action(&b,"index",0) && b.view==LIST);
    assert(action(&b,"next",0) && b.page==1);
    assert(!action(&b,"pick1",0));
    assert(action(&b,"pick0",0) && b.current==5 && b.view==CARD);
    assert(action(&b,"next",0) && !b.current);
    assert(action(&b,"left",0) && b.w==WORLDS-1 && b.load);
    assert(!action(&b,"prev",0));
    assert(!accept("bad") && accept(BUILD));

    b.load=false;
    b.view=CARD;
    assert(!action(&b,"badge",0) && action(&b,"badges",0) && b.view==SHELF && b.badge==1);
    assert(!action(&b,"left",0) && !action(&b,"coin0",0) && !action(&b,"middle",0));
    assert(action(&b,"badge",BADGES-1) && action(&b,"next",0) && !b.badge);
    assert(!action(&b,"badge",BADGES) && !action(&b,"badge",-1));
    assert(action(&b,"find",0) && b.badge==1);
    assert(action(&b,"badges",0) && b.view==CARD);

    // The coin map marks a coin and that it has no place, the badges one badge and its state.
    assert(drawn_marks(&b,MAP)==2 && drawn_marks(&b,SHELF)==2);
    assert(!drawn_marks(&b,LIST) && drawn_marks(&b,MAP)==2 && !drawn_marks(&b,LIST) && !drawn_marks(&b,CARD));
    b.badge=0;   // collected
    assert(owned(&b.progress,0) && drawn_marks(&b,SHELF)==2 && !drawn_marks(&b,CARD));

    // A square with a hole, drawn at twice the final size.
    Plan plan={.p=calloc(12,MAP_W*MAP_H)};
    static Shape ring;
    for (int i=0;i<2;i++) {
        float a=i?20:10,z=i?30:40;
        edge(&ring,a,a,a,z); edge(&ring,a,z,z,z); edge(&ring,z,z,z,a); edge(&ring,z,a,a,a);
    }
    fill(&plan,&ring,0x102030);
    assert(plan.p[3*(15*2*MAP_W+15)]==0x10 && plan.p[3*(25*2*MAP_W+15)+2]==0x30);
    assert(!plan.p[3*(25*2*MAP_W+25)] && !plan.p[3*(5*2*MAP_W+15)] && !plan.p[3*(15*2*MAP_W+45)]);
    free(plan.p);
    return 0;
}
