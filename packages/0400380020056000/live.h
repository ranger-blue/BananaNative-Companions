#pragma once
#include "guide.h"

// Read-only layout for main 663c2e08. Field locations and record types
// documented by Alpine build 797 (see README). Never call into the game.
typedef struct {
    uint32_t level,ship,shards,points,last;
    int cleared,scrolls,compasses,relics,gadgets,rooms;
    bool seen[PLACES],done[PLACES],owned[PLANS];
    uint32_t have[MATERIALS][2];
} Progress;

static bool read_at(const duo_host *h,uint64_t p,void *dst,size_t size) {
    return p && h->read(h->ctx,p,dst,size);
}
static uint64_t address(const duo_host *h,uint64_t p) {
    uint64_t a;
    return read_at(h,p,&a,8) && !(a&7) && a>=h->start(h->ctx) && a<h->end(h->ctx)?a:0;
}
static int location(Guide *g,uint32_t hash) {
    for (int i=0;i<g->count;i++) if (g->raids[i].hash==hash) return i;
    return -1;
}
typedef struct { uint64_t data; uint32_t capacity,start; } Ring;
static int flags(const duo_host *h,uint64_t p,int n) {
    Ring r;
    uint8_t bytes[32];
    if (!read_at(h,p,&r,sizeof r) || r.capacity<n || r.capacity>32 || r.start>=r.capacity ||
        !read_at(h,r.data,bytes,r.capacity)) return 0;
    int out=0;
    for (int i=0;i<n;i++) if (bytes[(r.start+i)%r.capacity]) out|=1<<i;
    return out;
}
static void owned(Guide *g,Progress *s,uint32_t id,int type) {
    for (int i=0;i<g->builds;i++) if (g->plans[i].type==type && g->plans[i].id==id) s->owned[i]=true;
}

enum Table { RAIDS, RELICS, SCROLLS, COMPASSES, BAG, GADGETS };
static bool table(const duo_host *h,Guide *g,Progress *s,enum Table kind,uint64_t p) {
    struct Header { uint64_t root,reserved[2]; uint32_t size,capacity; } head;
    if (!read_at(h,p,&head,sizeof head) || head.size>head.capacity || head.size>256) return false;
    if (!head.size) return true;
    uint64_t queue[256]={head.root};
    unsigned end=1;
    for (unsigned i=0;i<end;i++) {
        struct { uint64_t child[2],depth; uint32_t key,pad; } node;
        uint64_t a=queue[i];
        if ((a&7) || !read_at(h,a,&node,sizeof node)) return false;
        for (int j=0;j<2;j++) if (node.child[j]) {
            if (end>=head.size) return false;
            queue[end++]=node.child[j];
        }
        uint32_t id=node.key,v;
        switch (kind) {
        case RAIDS: {
            int k=location(g,id);
            if (k<0) break;
            Ring history;
            uint8_t open;
            if (!read_at(h,a+0x498,&open,1) || !read_at(h,a+0x120,&history,sizeof history)) return false;
            s->seen[k]=open&1;
            if (history.data && history.capacity<=8 && history.start<history.capacity) {
                for (unsigned j=0;j<3 && j<history.capacity;j++) {
                    uint64_t item=history.data+0x120*((history.start+j)%history.capacity);
                    uint8_t visited;
                    if (!read_at(h,item+0x71,&visited,1)) return false;
                    s->seen[k]|=visited&1;
                    s->done[k]|=flags(h,item+0x78,4)!=0;
                }
            }
            s->cleared+=s->done[k];
            break;
        }
        case RELICS: s->relics++; break;
        case SCROLLS:
        case COMPASSES:
            if (!read_at(h,a+(kind==SCROLLS?0x90:0x94),&v,4)) return false;
            if (kind==SCROLLS) s->scrolls+=v&1;
            else s->compasses+=v&1;
            break;
        case BAG: {
            if (id/10>=16 || id%10>1) break;
            if (!read_at(h,h->base+0x410e914+4*(id/10),&v,4)) return false;
            int k=material(g,v);
            if (k>=0 && !read_at(h,a+0x2d8,&s->have[k][id%10],4)) return false;
            break;
        }
        case GADGETS:
            if (id>=18 || !read_at(h,h->base+0x410ec14+4*id,&v,4)) return false;
            owned(g,s,v,2);
            s->gadgets++;
            break;
        }
    }
    struct Header check;
    return end==head.size && read_at(h,p,&check,sizeof check) && check.size==end && check.root==head.root;
}

static bool progress(const duo_host *h,Guide *g,Progress *s) {
    uint32_t guard;
    if (!read_at(h,h->base+0x41191b0,&guard,4) || guard!=tag("Invalid")) return false;
    uint64_t owner=address(h,h->base+0x4dfe5f8);
    if (!owner) return false;
    uint64_t record=address(h,owner+0x110);
    if (!record) return false;
    uint64_t bag=address(h,record+0x560),world=address(h,record+0x568),ship=address(h,record+0x1af8);
    if (!bag || !world || !ship || !read_at(h,record+0x140,&s->level,4) || s->level>9999 ||
        !read_at(h,ship+0x70,&s->ship,4) || s->ship>99 || !read_at(h,bag+0xe20d0,&s->shards,4) ||
        !read_at(h,record+0x348,&s->points,4) || !read_at(h,world+0x4b86c,&s->last,4)) return false;
    if (s->shards>INT32_MAX) s->shards=0;
    int rooms=flags(h,ship+0x78,13);
    for (unsigned i=0;i<13;i++) if (rooms&(1<<i)) {
        uint32_t id;
        if (!read_at(h,h->base+0x4119410+4*i,&id,4)) return false;
        owned(g,s,id,1);
        s->rooms++;
    }
    return table(h,g,s,RAIDS,world+0x48) && table(h,g,s,RELICS,bag+0xc9510) &&
        table(h,g,s,SCROLLS,bag+0xcaa90) && table(h,g,s,COMPASSES,bag+0xccbf0) &&
        table(h,g,s,BAG,bag+0xd6410) && table(h,g,s,GADGETS,bag+0x68498) &&
        address(h,owner+0x110)==record;
}
