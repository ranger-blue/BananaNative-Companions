#pragma once
#include "archive.h"

// Game table identifiers are MurmurHash3 x86_32 of ASCII labels.
static uint32_t mix(uint32_t x) {
    x*=0xcc9e2d51u;
    return ((x<<15)|(x>>17))*0x1b873593u;
}
static uint32_t tag(const char *s) {
    uint32_t h=0,v=0;
    unsigned n=0;
    while (*s) {
        v|=(uint32_t)(uint8_t)*s++<<(8*(n++%4));
        if (!(n%4)) {
            h^=mix(v);
            h=((h<<13)|(h>>19))*5+0xe6546b64;
            v=0;
        }
    }
    h^=mix(v)^n;
    h=(h^(h>>16))*0x85ebca6b;
    h=(h^(h>>13))*0xc2b2ae35;
    return h^(h>>16);
}

static Bytes entry(Bytes arc,const char *label) {
    const char *name="";
    for (unsigned i=0;i<(word(arc,26)&65535);i++) {
        Bytes item=member(arc,i,&name);
        if (!strcmp(label,name)) return item;
    }
    return (Bytes){0};
}
static Bytes section(Bytes b,const char *id) {
    for (size_t p=32;p+16<=b.n;) {
        unsigned n=word(b,p+4);
        if (!memcmp(b.p+p,id,4)) return slice(b,p+16,n);
        p+=16+((n+15ull)&~15ull);
    }
    return (Bytes){0};
}
typedef struct { uint32_t id; char label[80],name[1024]; } Term;
typedef struct { int count; Term terms[384]; } Glossary;

// Decode the US English messages, removing layout commands and folding
// whitespace for the single-line fields used by the companion.
static void message(Bytes text,unsigned index,char *out,size_t cap) {
    if (index>=word(text,0) || index>=65536) return;
    size_t p=word(text,4+4*index),n=0;
    while (p+2<=text.n && n+1<cap) {
        unsigned c=text.p[p]|text.p[p+1]<<8;
        p+=2;
        if (!c) break;
        if (c==14) { p+=6+(word(text,p+4)&65535); continue; }
        if (c==15) { p+=4; continue; }
        if (c==0x2019) c=39;
        if (c==0x2014) c='-';
        if (c<32 || c>126) c=' ';
        if (c!=' ' || (n && out[n-1]!=' ')) out[n++]=c;
    }
    out[n]=0;
}
static inline void glossary(Glossary *g,Bytes file) {
    Bytes labels=section(file,"LBL1"),text=section(file,"TXT2");
    g->count=0;
    unsigned groups=word(labels,0);
    if (groups>4096 || !slice(labels,4,groups*8).p) return;
    for (unsigned i=0;i<groups;i++) {
        size_t p=word(labels,8+8*i);
        for (unsigned j=0;j<word(labels,4+8*i) && g->count<384;j++) {
            if (p>=labels.n) return;
            unsigned n=labels.p[p++];
            if (!slice(labels,p,n+4).p) return;
            if (n<80) {
                Term *t=g->terms+g->count++;
                memcpy(t->label,labels.p+p,n);
                t->label[n]=0;
                t->id=tag(t->label);
                t->name[0]=0;
                message(text,word(labels,p+n),t->name,sizeof t->name);
            }
            p+=n+4;
        }
    }
}
static inline const char *lookup(Glossary *g,uint32_t id) {
    for (int i=0;i<g->count;i++) if (g->terms[i].id==id) return g->terms[i].name;
    return "";
}
static inline unsigned count(Bytes b,unsigned p,unsigned type) {
    unsigned v=word(b,p);
    return p && (v&255)==type && (v>>8)<=4096?v>>8:0;
}
static inline unsigned element(Bytes b,unsigned p,unsigned i) {
    unsigned n=count(b,p,0xc0);
    return i<n?word(b,p+4+((n+3)&~3u)+i*4):0;
}
static inline unsigned hashed(Bytes b,unsigned p,uint32_t key) {
    for (unsigned i=0;i<count(b,p,0x20);i++)
        if (word(b,p+4+i*8)==key) return word(b,p+8+i*8);
    return 0;
}
