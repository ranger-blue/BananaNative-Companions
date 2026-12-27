#pragma once
#include "species.h"
#define BCDEC_IMPLEMENTATION
#include "../../third_party/bcdec.h"

#define ASSETS "motor_asset_re/KIDS_PLATFORM_OUNCE/"
enum { ICON_SIZE=65588 };
typedef struct { unsigned hash, offset, length, archive; } Asset;
typedef struct { Asset *assets; unsigned count; uint8_t index[360]; } Art;

// Name of the picture for the nth row called title. Empty when the game has none.
static void portrait(char *out,size_t n,const char *title,int nth) {
    const char *art=NULL;
    for (unsigned i=0;i<sizeof species/sizeof *species;i++)
        if (!strcmp(title,species[i].name)) {
            art=species[i].art;
            if (!nth--) break;
        }
    if (!art) *out=0;
    else if (*art=='#') snprintf(out,n,"icon_poke_%s",art);
    else snprintf(out,n,"icon_poke_%s%s",art,&"_00_00_00"[strlen(art)-4]);
}

// Only index single-layer 256 px G1T records. Read payloads on demand.
static void index_art(Art *a,const duo_host *h) {
    unsigned n=h->rom(h->ctx,ASSETS "root.rdb",0,NULL,0);
    if (n<64 || n>16000000 || h->rom(h->ctx,ASSETS "root.rdx",0,a->index,sizeof a->index)!=sizeof a->index) return;
    uint8_t *db=malloc(n);
    if (db && h->rom(h->ctx,ASSETS "root.rdb",0,db,n)==n && (a->assets=calloc(5000,sizeof(Asset)))) {
        for (unsigned off=32;off+48<=n && a->count<5000;) {
            uint8_t *p=db+off;
            unsigned size=word(p+8);
            if (memcmp(p,"IDRK",4) || size<48 || size>n-off) break;
            off+=(size+3)&~3u;
            if (word(p+40)!=0xafbec60c || word(p+24)!=ICON_SIZE || word(p+16)!=13 || size<61) continue;
            uint8_t *tail=p+size-13;
            if (half(tail+10)<sizeof a->index/8)
                a->assets[a->count++]=(Asset){word(p+36),word(tail+2),word(tail+6),half(tail+10)};
        }
    }
    free(db);
}

// KT resource IDs use a polynomial over the path, including the archive prefix.
static unsigned resource(const char *name,unsigned seed,int prefix) {
    unsigned scale=1;
    while (prefix--) scale*=31;
    while (*name) { seed+=scale*(unsigned char)*name++; scale*=31; }
    return seed;
}
static Asset *lookup(Art *a,const char *name,int resident) {
    unsigned key[4]={resource(name,resident?0x20ca3cbd:0x981104bd,39),resource(name,resident?0xfea637ad:0x46a4ffad,47),
        resource(name,resident?0xef773f0c:0x3776070c,47),resource(name,resident?0xe048466b:0x28470e6b,47)};
    if (resident && name[10]=='#') key[0]=key[1]=key[2]=key[3]=strtoul(name+11,NULL,16);
    for (unsigned i=0;i<a->count;i++) {
        Asset *s=&a->assets[i];
        if (s->archive<4 && s->hash==key[s->archive]) return s;
    }
    return NULL;
}
static int unpack_icon(uint8_t *dst,const uint8_t *src,unsigned n) {
    if (n<48 || memcmp(src,"IDRK",4) || word(src+8)!=n || word(src+24)!=ICON_SIZE) return 0;
    unsigned len=word(src+16), pos=0;
    if (len>n-48) return 0;
    src+=n-len;
    if (len==ICON_SIZE) { memcpy(dst,src,len); return 1; }
    while (len>=10 && pos<ICON_SIZE) {
        unsigned chunk=half(src);
        if (!chunk || chunk>len-10) return 0;
        uLongf amount=ICON_SIZE-pos;
        if (uncompress(dst+pos,&amount,src+10,chunk)!=Z_OK) return 0;
        pos+=amount; src+=chunk+10; len-=chunk+10;
    }
    return pos==ICON_SIZE;
}

static int icon(Art *art,const duo_host *h,const char *name,void *dst,duo_pixels send) {
    Asset *s=lookup(art,name,!strncmp(name,"icon_poke_",10));
    if (!s || s->length>70000) return 0;
    uint8_t *idx=art->index+8*s->archive;
    char path[128],dir[32]="";
    if (idx[2]!=255) snprintf(dir,sizeof dir,"MountPoint_%u/",idx[2]);
    snprintf(path,sizeof path,ASSETS "%s0x%08x.fdata",dir,word(idx+4));
    uint8_t *src=malloc(s->length), *data=malloc(ICON_SIZE), *rgba=calloc(256*256,4);
    int ok=0;
    if (!src || !data || !rgba || h->rom(h->ctx,path,s->offset,src,s->length)!=s->length ||
        !unpack_icon(data,src,s->length) || memcmp(data,"GT1G",4) || data[34]!=0x88 ||
        (data[33]!=0x62 && data[33]!=0x66)) goto done;
    for (unsigned y=0;y<64;y++) for (unsigned x=0;x<64;x++) {
        // NVN2 block-linear layout in units of one 16-byte BC block.
        unsigned off=(x/4)*256+(y/8)*32+(x%4/2)*16+(y%8/4)*8+(x%2)*4+y%4;
        uint64_t block[2];
        memcpy(block,data+52+16*off,16);
        uint8_t *out=rgba+4096*y+16*x;
        if (data[33]==0x62) bcdec_bc3(block,out,1024);
        else bcdec_bc7(block,out,1024);
    }
    // Models share a common framing rectangle. Crop transparent padding so
    // small species remain legible alongside much taller ones.
    int left=256,right=-1,top=256,bottom=-1;
    for (int y=0;y<256;y++) for (int x=0;x<256;x++) {
        if (rgba[4*(256*y+x)+3]<32) continue;
        if (x<left) left=x;
        if (x>right) right=x;
        if (y<top) top=y;
        if (y>bottom) bottom=y;
    }
    if (right<left) goto done;
    int side=1+(right-left>bottom-top?right-left:bottom-top);
    int x0=(right+left+1-side)/2,y0=(top+bottom+1-side)/2;
    if (x0<0) x0=0;
    if (y0<0) y0=0;
    if (x0>256-side) x0=256-side;
    if (y0>256-side) y0=256-side;
    for (int y=0;y<side;y++) memmove(rgba+4*y*side,rgba+4*((y+y0)*256+x0),4*side);
    send(dst,side,side,rgba,4*side*side); ok=1;
done:
    free(src); free(data); free(rgba);
    return ok;
}
