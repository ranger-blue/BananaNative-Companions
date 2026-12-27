// Orthographic elevation map of the saved blocks. Keep only the upper surface.
#pragma once
#include "save.h"
enum { SIDE=2048, CHUNK=32*32*128*3 };
typedef struct { uint8_t y, kind; } Tile;

static int unpack(z_stream *z,FILE *f,uint8_t *dest,unsigned n,uint8_t *in) {
    z->next_out=dest;
    z->avail_out=n;
    while (z->avail_out) {
        if (!z->avail_in) {
            z->next_in=in;
            z->avail_in=fread(in,1,32768,f);
            if (!z->avail_in) return 0;
        }
        int r=inflate(z,Z_NO_FLUSH);
        if (r!=Z_OK) return r==Z_STREAM_END && !z->avail_out;
    }
    return 1;
}

static void surface(Tile *map,unsigned block,const uint8_t *chunk) {
    unsigned base=(block/64)*32*SIDE+(block%64)*32;
    for (unsigned i=0;i<1024;i++) {
        for (int y=127;y>0;y--) {
            unsigned id=half(chunk+3*(y*1024+i));
            if (!id || id==2047) continue; // a placed object can cover the ground
            unsigned kind=(id==37213 || id==24911) ? 1 :
                          (id==135 || id==146 || id==22) ? 2 : id==81 ? 3 : id==8 ? 4 : 5;
            map[base+(i/32)*SIDE+i%32]=(Tile){y,kind};
            break;
        }
    }
}

// Read the chunk directory, skip the object pools, then decode one chunk at a time.
enum { BOXES=54, STORAGE=0x56a1c9, ACTORS=0xa11c2-17*26 };
typedef struct { uint8_t boxes[BOXES*500], actors[1028*26]; } Snapshot;
static void capture(uint8_t *to,unsigned size,unsigned start,const uint8_t *buf,unsigned pos,unsigned n) {
    unsigned lo=start>pos?start:pos, hi=start+size<pos+n?start+size:pos+n;
    if (hi>lo) memcpy(to+(lo-start),buf+(lo-pos),hi-lo);
}
static Tile *terrain(int area,float *x,float *zpos,Snapshot *snapshot) {
    char path[1024];
    if (!path_for(path,area)) return NULL;
    FILE *f=fopen(path,"rb");
    if (!f) return NULL;
    Tile *map=NULL;
    uint8_t head[0x124], in[32768], *buf=malloc(CHUNK);
    z_stream z={0};
    if (!buf || fread(head,1,sizeof head,f)!=sizeof head || word(head+4)!=0x0300025d ||
        inflateInit(&z)!=Z_OK) goto done;
    if (!unpack(&z,f,buf,64,in)) goto bad;
    *x=1024+real(buf+16)/100;
    *zpos=1024+real(buf+24)/100;
    if (!(*x>=0 && *x<SIDE && *zpos>=0 && *zpos<SIDE)) goto bad;
    unsigned order[256]={0};
    for (unsigned pos=64;pos<GRID;) {
        unsigned end=pos<CHUNKS?CHUNKS:GRID;
        unsigned n=end-pos>CHUNK?CHUNK:end-pos;
        if (!unpack(&z,f,buf,n,in)) goto bad;
        capture(snapshot->boxes,sizeof snapshot->boxes,STORAGE,buf,pos,n);
        capture(snapshot->actors,sizeof snapshot->actors,ACTORS,buf,pos,n);
        if (pos==CHUNKS) {
            unsigned count=word(buf+8192);
            if (!count || count>256 || GRID+count*CHUNK>STAGE) goto bad;
            for (unsigned i=0;i<4096;i++) {
                unsigned j=half(buf+2*i);
                if (j==65535) continue;
                if (j>=count || order[j]) goto bad;
                order[j]=i+1;
            }
        }
        pos+=n;
    }
    map=calloc(SIDE*SIDE,sizeof(Tile));
    if (!map) goto bad;
    for (unsigned pos=GRID,j=0;pos<STAGE;pos+=CHUNK,j++) {
        unsigned n=STAGE-pos>CHUNK?CHUNK:STAGE-pos;
        if (!unpack(&z,f,buf,n,in)) goto bad;
        if (j<256 && order[j] && n==CHUNK) surface(map,order[j]-1,buf);
    }
    if (!z.avail_in) { z.next_in=in; z.avail_in=fread(in,1,sizeof in,f); }
    z.next_out=buf; z.avail_out=1;
    if (inflate(&z,Z_FINISH)!=Z_STREAM_END || !z.avail_out) goto bad;
    inflateEnd(&z);
    goto done;
bad:
    inflateEnd(&z);
    free(map); map=NULL;
done:
    fclose(f);free(buf);
    return map;
}

static uint8_t shade(unsigned color,int light) {
    int c=(int)(color&255)+light;
    return c<0?0:c>255?255:c;
}

static int paint_map(const Tile *tiles,void *dst,duo_pixels send) {
    if (!tiles) return 0;
    uint8_t *rgba=malloc(SIDE*SIDE*4);
    if (!rgba) return 0;
    static const unsigned colors[]={0x25564f,0x459fa7,0xe1c38a,0x96bd79,0xb89773,0xd3cd97};
    for (int i=0;i<SIDE*SIDE;i++) {
        Tile t=tiles[i];
        unsigned c=colors[t.kind];
        int delta=t.y-(i>=SIDE?tiles[i-SIDE].y:t.y);
        int light=t.kind>1 ? (int)t.y-45+(delta>0?14:delta<0?-27:0) : 0;
        rgba[4*i]=shade(c>>16,light); rgba[4*i+1]=shade(c>>8,light);
        rgba[4*i+2]=shade(c,light); rgba[4*i+3]=255;
    }
    send(dst,SIDE,SIDE,rgba,SIDE*SIDE*4);
    free(rgba);
    return 1;
}

// Draw the small home symbol and a teardrop whose tip marks the precise block.
static void symbol(int pin,void *dst,duo_pixels send) {
    uint8_t pixels[48*48*4]={0};
    for (int i=0;i<48*48;i++) {
        float x=fabsf(i%48-23.5f),y=i/48, r=hypotf(x,y-17);
        unsigned c=0;
        if (pin) {
            if (r<17 || (y>=22 && x<(48-y)*.57f)) c=0x143e3c;
            if (r<14 || (y>=22 && x<(43-y)*.57f)) c=0xfff0ad;
            if (r<7) c=0xd66547;
        } else {
            if ((x<17 && y>=19 && y<43) || (y>=x+2 && y<=25 && x<22)) c=0x143e3c;
            if (x<14 && y>=20 && y<40 && (x>4 || y<29)) c=0xfff5d8;
            if (x<18 && y>=x+6 && y<=24) c=0xe67954;
        }
        if (!c) continue;
        pixels[i*4]=c>>16; pixels[i*4+1]=c>>8; pixels[i*4+2]=c; pixels[i*4+3]=255;
    }
    send(dst,48,48,pixels,sizeof pixels);
}
