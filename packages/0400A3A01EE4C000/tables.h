// Look up English names in the mounted game's LINKDATA. No packaged game assets.
#pragma once
#include "save.h"
typedef struct { uint8_t *bytes; unsigned size, rows, stride; } Table;

static Table table(const duo_host *h, unsigned index, unsigned rows, unsigned stride) {
    Table result={0};
    uint8_t idx[32];
    if (h->rom(h->ctx,"LI_C0_R.IDX",32ull*index,idx,32)!=32 ||
        word(idx+4)||word(idx+12)||word(idx+20)||word(idx+24)!=1||word(idx+28)) return result;
    unsigned n=word(idx+8), packed=word(idx+16);
    if (n<64+rows*stride || n>524288 || packed<132 || packed>524288) return result;
    uint8_t *data=malloc(n), *blob=malloc(packed);
    if (!data || !blob || h->rom(h->ctx,"LD_C0_R.BIN",word(idx),blob,packed)!=packed ||
        word(blob)!=65536 || word(blob+4)!=(n+65535)/65536 || word(blob+8)!=n) goto done;
    unsigned pos=128;
    for (unsigned j=0;j<word(blob+4);j++) {
        unsigned size=word(blob+12+4*j);
        if (pos>packed || size>packed-pos || size<5) goto done;
        uLongf len=n-65536*j;
        if (len>65536) len=65536;
        if (word(blob+pos)==size-4) {
            uLongf want=len;
            if (uncompress(data+j*65536,&len,blob+pos+4,size-4)!=Z_OK || len!=want) goto done;
        } else if (size==len) memcpy(data+j*65536,blob+pos,size);
        else goto done;
        pos+=(size+127)&~127u;
    }
    if (word(data)==rows) {
        result=(Table){data,n,rows,stride};
        data=NULL;
    }
done:
    free(data); free(blob);
    return result;
}

static const char *entry(Table t, unsigned id) {
    if (id>=t.rows) return "";
    unsigned pos=64+id*t.stride, delta=word(t.bytes+pos);
    if (delta>=t.size-pos || pos+delta<64+t.rows*t.stride) return "";
    const char *text=(char *)t.bytes+pos+delta;
    const char *end=memchr(text,0,t.size-pos-delta);
    if (!end || end-text>512) return "";
    // The JNI string channel accepts at most three bytes per UTF-8 character.
    for (const unsigned char *p=(const unsigned char *)text; *p;) {
        if (*p<128) { p++; continue; }
        if (*p<194 || *p>=240 || (*p==224 && p[1]<160) || (*p==237 && p[1]>=160)) return "";
        int n=*p++<224?1:2;
        while (n--) if ((*p++&192)!=128) return "";
    }
    return text;
}
