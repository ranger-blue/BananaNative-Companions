// Lists and texts of Nintendo's little-endian BYML and MSBT files, on top of archive.h.
#pragma once
#include "archive.h"

enum { BY_TEXT=0xa0, BY_LIST=0xc0, BY_DICT=0xc1, BY_BOOL=0xd0, BY_INT=0xd1, BY_FLOAT=0xd2 };
static inline size_t by_root(Bytes b) {
    return b.n>=16 && b.p[0]=='Y' && b.p[1]=='B'?word(b,12):0;
}
// A list whose length does not fit into the file counts as empty.
static inline unsigned by_count(Bytes b,size_t list) {
    if (!list || !slice(b,list,4).p || b.p[list]!=BY_LIST) return 0;
    size_t n=word(b,list)>>8;
    return slice(b,list+4,((n+3)&~(size_t)3)+4*n).p?n:0;
}
// Entry i of a list, or 0 when it has another type.
static inline uint32_t by_item(Bytes b,size_t list,unsigned i,int type) {
    unsigned n=by_count(b,list);
    return i<n && b.p[list+4+i]==type?word(b,list+4+((n+3)&~3u)+4*i):0;
}
static inline const char *by_text(Bytes b,size_t list,unsigned i) {
    return by_string(b,word(b,8),by_item(b,list,i,BY_TEXT));
}
static inline Bytes find_member(Bytes arc,const char *want) {
    const char *name="";
    for (unsigned i=0;i<(word(arc,26)&65535);i++) {
        Bytes b=member(arc,i,&name);
        if (b.p && !strcmp(name,want)) return b;
    }
    return (Bytes){0};
}

// The text behind a label, as UTF-8 on one line and without the control codes for colours and pauses.
static inline bool message(Bytes b,const char *label,char *out,size_t cap) {
    size_t names=0,texts=0;
    *out=0;
    if (b.n<32 || memcmp(b.p,"MsgStdBn",8)) return false;
    for (size_t at=32;slice(b,at,16).p;at+=16+((word(b,at+4)+15ull)&~15ull)) {
        if (!memcmp(b.p+at,"LBL1",4)) names=at+16;
        else if (!memcmp(b.p+at,"TXT2",4)) texts=at+16;
    }
    if (!names || !texts) return false;
    size_t length=strlen(label);
    unsigned hash=0,buckets=word(b,names),found=~0u;
    for (const char *c=label;*c;c++) hash=hash*0x492+(uint8_t)*c;
    if (!buckets || buckets>4096) return false;
    size_t bucket=names+4+8ull*(hash%buckets),at=names+word(b,bucket+4);
    for (unsigned i=0,n=word(b,bucket);i<n && slice(b,at,1).p;i++) {
        unsigned size=b.p[at];
        if (!slice(b,at+1,size+4ull).p) return false;
        if (size==length && !memcmp(b.p+at+1,label,size)) { found=word(b,at+1+size); break; }
        at+=size+5;
    }
    if (found>=word(b,texts)) return false;
    size_t o=0;
    for (size_t p=texts+word(b,texts+4+4ull*found);slice(b,p,2).p;) {
        unsigned c=b.p[p]|b.p[p+1]<<8;
        p+=2;
        if (!c) break;
        if (c==0x0e) { if (!slice(b,p,6).p) break; p+=6+(b.p[p+4]|b.p[p+5]<<8); continue; }
        if (c==0x0f) { p+=4; continue; }
        if (c=='\n') c=' ';
        if (c>=0xd800 && c<0xe000) continue;
        if (o+4>cap) break;
        if (c<0x80) out[o++]=c;
        else if (c<0x800) { out[o++]=0xc0|c>>6; out[o++]=0x80|(c&63); }
        else { out[o++]=0xe0|c>>12; out[o++]=0x80|(c>>6&63); out[o++]=0x80|(c&63); }
    }
    out[o]=0;
    return o>0;
}
