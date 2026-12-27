#pragma once
typedef struct { float x,z; int source; } Location;

static Location position(const uint8_t *v,int source,Tile *map) {
    float x=1024+real(v)/100,y=real(v+4)/100,z=1024+real(v+8)/100;
    if (map && x>=0 && x<SIDE && z>=0 && z<SIDE && y>0 && y<128 && map[(int)z*SIDE+(int)x].kind)
        return (Location){x,z,source};
    return (Location){0};
}

// Each row holds the species ID in several components. Require agreement
// between both IDs and nearby transform copies before trusting the location.
static void actors(Location *out,const duo_host *h,Tile *map) {
    uint64_t base=h->start(h->ctx);
    if (!base || !map) return;
    for (int i=0;i<64;i++) {
        uint8_t row[0x270];
        if (!h->read(h->ctx,base+0x8181b72c+i*0x3fe0,row,sizeof row)) break;
        unsigned id=half(row);
        if (id<4 || id>=1028 || half(row+0x10)!=id) continue;
        Location a=position(row+0x224,3,map),b=position(row+0x264,3,map);
        if (a.source && b.source && hypotf(a.x-b.x,a.z-b.z)<4) out[id]=b;
    }
}
