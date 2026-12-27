// Read bounded SARC members and BYML values from mounted game files.
#pragma once
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "duo_abi.h"

extern size_t ZSTD_decompress(void *, size_t, const void *, size_t);
typedef struct { const uint8_t *p; size_t n; bool be; } Bytes;

static Bytes slice(Bytes b, size_t i, size_t n) {
    if (i > b.n || n > b.n-i) return (Bytes){0};
    return (Bytes){b.p+i,n,b.be};
}
static uint32_t word(Bytes b, size_t i) {
    uint32_t x;
    if (!slice(b,i,4).p) return 0;
    memcpy(&x,b.p+i,4);
    return b.be ? __builtin_bswap32(x) : x;
}
static const char *cstring(Bytes b, size_t i) {
    if (i >= b.n || !memchr(b.p+i,0,b.n-i)) return "";
    return (const char *)b.p+i;
}
// Nintendo's run-length format. A length of 0 means damaged data.
static inline size_t yaz0(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (n<16 || memcmp(src,"Yaz0",4)) return 0;
    size_t size=__builtin_bswap32(*(const uint32_t *)(src+4)), i=16, o=0;
    if (!size || size>cap) return 0;
    for (unsigned flags=0,left=0; o<size; flags<<=1,left--) {
        if (!left) {
            if (i>=n) return 0;
            flags=src[i++];
            left=8;
        }
        if (flags&128) {
            if (i>=n) return 0;
            dst[o++]=src[i++];
            continue;
        }
        if (n-i<2) return 0;
        unsigned a=src[i++], b=src[i++], back=((a&15)<<8|b)+1, run=(a>>4)+2;
        if (run==2) {
            if (i>=n) return 0;
            run=src[i++]+18;
        }
        if (back>o || run>size-o) return 0;
        for (;run;run--,o++) dst[o]=dst[o-back];
    }
    return size;
}
// Takes over src and returns what is inside it.
static inline Bytes inflate_bytes(uint8_t *src, size_t n, size_t cap) {
    if (n>=16 && !memcmp(src,"Yaz0",4)) cap=__builtin_bswap32(*(uint32_t *)(src+4))<cap?__builtin_bswap32(*(uint32_t *)(src+4)):cap;
    else if (n>=4 && (!memcmp(src,"SARC",4) || !memcmp(src,"BNTX",4))) return (Bytes){src,n,false};
    uint8_t *dst=malloc(cap);
    size_t size=!dst?0:!memcmp(src,"Yaz0",4)?yaz0(src,n,dst,cap):ZSTD_decompress(dst,cap,src,n);
    free(src);
    if (!size || size>cap) { free(dst); return (Bytes){0}; }
    return (Bytes){dst,size,dst[0]=='B' && size>=2 && dst[1]=='Y'};
}
static inline Bytes unpack(const duo_host *h, const char *path, size_t cap) {
    size_t n = h->rom(h->ctx,path,0,NULL,0);
    if (n<4 || n > cap) return (Bytes){0};
    uint8_t *src = malloc(n);
    if (!src || h->rom(h->ctx,path,0,src,n) != n) { free(src); return (Bytes){0}; }
    return inflate_bytes(src,n,cap);
}

// Only little-endian SARC and the two BYML byte orders used by the game.
static Bytes member(Bytes arc, unsigned i, const char **name) {
    unsigned count = word(arc,26)&65535;
    if (i >= count || !slice(arc,32,16*count+8).p) return (Bytes){0};
    unsigned node = 32+16*i, a = word(arc,node+8), b = word(arc,node+12);
    *name = cstring(arc,40+16*count+4*(word(arc,node+4)&0xffffff));
    return slice(arc,(size_t)word(arc,12)+a,b-a);
}
static const char *by_string(Bytes b, size_t base, unsigned i) {
    return cstring(b,base+word(b,base+4+4ull*i));
}
static uint32_t field(Bytes b, size_t obj, const char *key, int type) {
    if (!obj || !slice(b,obj,4).p || b.p[obj]!=0xc1) return 0;
    unsigned n = b.be ? word(b,obj)&0xffffff : word(b,obj)>>8;
    if (n>256 || !slice(b,obj+4,8*n).p) return 0;
    for (size_t j=obj+4; j<obj+4+8*n; j+=8) {
        unsigned idx = b.be ? word(b,j)>>8 : word(b,j)&0xffffff;
        if (b.p[j+3]==type && !strcmp(key,by_string(b,word(b,4),idx))) return word(b,j+4);
    }
    return 0;
}
static inline float number(Bytes b, unsigned obj, const char *key) {
    uint32_t v = field(b,obj,key,0xd2);
    float x;
    memcpy(&x,&v,4);
    return x;
}
static inline const char *property(Bytes b, unsigned obj, const char *key) {
    return by_string(b,word(b,8),field(b,obj,key,0xa0));
}
// Read one file of a large plain SARC without loading the rest.
static inline Bytes unpack_member(const duo_host *h, const char *path, const char *want, size_t cap) {
    uint8_t head[0x20];
    if (h->rom(h->ctx,path,0,head,sizeof head)!=sizeof head || memcmp(head,"SARC",4)) return (Bytes){0};
    size_t start=word((Bytes){head,sizeof head,false},12);
    uint8_t *table=start<sizeof head || start>4<<20?NULL:malloc(start), *src=NULL;
    size_t n=0;
    if (table && h->rom(h->ctx,path,0,table,start)==start) {
        Bytes t={table,start,false};
        unsigned count=word(t,26)&65535;
        for (unsigned i=0; i<count && slice(t,32,16*count+8).p; i++) {
            unsigned node=32+16*i, a=word(t,node+8), b=word(t,node+12);
            if (strcmp(cstring(t,40+16*count+4*(word(t,node+4)&0xffffff)),want)) continue;
            if (b>a && b-a<=cap && (src=malloc(b-a)) && h->rom(h->ctx,path,start+a,src,b-a)==b-a) n=b-a;
            break;
        }
    }
    free(table);
    if (n<4) { free(src); return (Bytes){0}; }
    return inflate_bytes(src,n,cap);
}
