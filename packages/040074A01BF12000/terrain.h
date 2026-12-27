#pragma once
#include "../../common/archive.h"
typedef struct { float x,y,z; } Point;

// A level is assembled from rotated blocks of terrain. Each block ships as 8x8x8
// chunks of density, compressed one by one. Keep a bit per cell, packed along Y so
// that a surface lookup only has to scan a few words.
typedef struct {
    char id[40];
    Point at;
    float cell,cs,sn;
    int n[3],row,floor;
    bool pitch;
    uint32_t *bits;
} Field;
enum { FIELDS=24, MAP=1536 };
#define SPAN 1843.2f   // World units shown by one map picture.

static uint8_t *raw(const duo_host *h,const char *path,size_t cap,size_t *n) {
    *n=h->rom(h->ctx,path,0,NULL,0);
    uint8_t *p=*n && *n<=cap?malloc(*n):NULL;
    if (p && h->rom(h->ctx,path,0,p,*n)==*n) return p;
    free(p);
    *n=0;
    return NULL;
}
static bool field_open(Field *f,const duo_host *h,const char *stage,Point at,Point turn) {
    char path[192];
    size_t n;
    snprintf(path,sizeof path,"Voxel/Const/%sScenario01/%s/Info.bin",stage,f->id);
    uint8_t *info=raw(h,path,64,&n);
    int size[3]={0};
    if (info && n>=36) {
        memcpy(size,info+12,12);
        memcpy(&f->cell,info+24,4);
    }
    free(info);
    if (!(f->cell>.1f && f->cell<100)) return false;
    for (int i=0;i<3;i++) if (size[i]<1 || size[i]>2048) return false;
    // Half turns about both X and Z are a mirrored yaw. One block lies on its side.
    float yaw=fabsf(fabsf(turn.x)-180)<1 && fabsf(fabsf(turn.z)-180)<1?180-turn.y:turn.y;
    f->pitch=fabsf(turn.x+90)<1;
    f->at=at;
    f->cs=cosf(yaw*.017453293f);
    f->sn=sinf(yaw*.017453293f);
    f->n[0]=size[0];
    f->n[1]=size[f->pitch?2:1];
    f->n[2]=size[f->pitch?1:2];
    f->row=(f->n[1]+31)/32;
    return true;
}
static bool field_load(Field *f,const duo_host *h,const char *stage) {
    char path[192];
    size_t heads,size;
    snprintf(path,sizeof path,"Voxel/Const/%sScenario01/%s/vhead.bin",stage,f->id);
    uint8_t *head=raw(h,path,1<<20,&heads);
    snprintf(path,sizeof path,"Voxel/Const/%sScenario01/%s/vbody.bin",stage,f->id);
    uint8_t *body=raw(h,path,32<<20,&size);
    int nx=f->n[0],ny=f->n[f->pitch?2:1],nz=f->n[f->pitch?1:2];
    unsigned cx=(nx+7)/8,cy=(ny+7)/8,cz=(nz+7)/8;
    if (head && body && heads*8>=(size_t)cx*cy*cz) f->bits=calloc((size_t)f->n[0]*f->n[2]*f->row,4);
    size_t at=0;
    uint8_t cells[4096];
    for (unsigned k=0;f->bits && k<cx*cy*cz;k++) {
        if (!(head[k/8]>>(7-k%8)&1)) continue;
        uint32_t n;
        if (at+4>size) break;
        memcpy(&n,body+at,4);
        at+=4;
        if (n>size-at) break;
        size_t got=ZSTD_decompress(cells,sizeof cells,body+at,n);
        at+=n;
        if (got!=sizeof cells) continue;
        int x0=k%cx*8,y0=k/cx%cy*8,z0=k/cx/cy*8;
        for (int i=0;i<512;i++) {
            if (cells[i*8]<128) continue;
            int x=x0+i%8,y=y0+i/8%8,z=z0+i/64;
            if (x>=nx || y>=ny || z>=nz) continue;
            int u=f->pitch?z:y,v=f->pitch?ny-1-y:z;
            f->bits[((size_t)v*nx+x)*f->row+u/32]|=1u<<(u%32);
        }
    }
    free(head);
    free(body);
    return f->bits!=NULL;
}

// Highest filled cell at or below a height index.
static int below(const uint32_t *column,int y) {
    int w=y/32;
    uint32_t v=column[w]&(~0u>>(31-y%32));
    while (!v) {
        if (!w--) return -1;
        v=column[w];
    }
    return w*32+31-__builtin_clz(v);
}
static const uint32_t *column(const Field *f,float x,float z) {
    float dx=x-f->at.x,dz=z-f->at.z;
    int i=floorf((f->cs*dx-f->sn*dz)/f->cell+f->n[0]*.5f),j=floorf((f->sn*dx+f->cs*dz)/f->cell+f->n[2]*.5f);
    if (!f->bits || i<0 || j<0 || i>=f->n[0] || j>=f->n[2]) return NULL;
    return f->bits+((size_t)j*f->n[0]+i)*f->row;
}
static bool roofed(const Field *f,int count,Point p) {
    for (int i=0;i<count;i++) {
        const uint32_t *c=column(f+i,p.x,p.z);
        int y=floorf((p.y+10-f[i].at.y)/f[i].cell+f[i].n[1]*.5f);
        if (c && y<f[i].n[1] && below(c,f[i].n[1]-1)>=(y<0?0:y)) return true;
    }
    return false;
}
static void blend(float *a,const float *b,float t) {
    for (int i=0;i<3;i++) a[i]+=(b[i]-a[i])*t;
}

// Shade the highest ground at or below the cut. Rock crossing it is drawn as a wall.
static duo_bool relief(const Field *f,int count,Point center,float cut,const float *tint,void *dst,duo_pixels send) {
    const float VOID=-1e6f,step=SPAN/MAP;
    float *high=malloc(sizeof(float)*MAP*MAP);
    uint8_t *px=malloc(MAP*MAP*4),*wall=calloc(MAP,MAP);
    if (!high || !px || !wall) { free(high); free(px); free(wall); return 0; }
    for (int i=0;i<MAP*MAP;i++) high[i]=VOID;
    for (int k=0;k<count;k++) {
        int top=f[k].n[1]-1,y=cut>1e5f?top:(int)floorf((cut-f[k].at.y)/f[k].cell+f[k].n[1]*.5f);
        if (!f[k].bits || y<0) continue;
        bool sliced=y<top;
        if (!sliced) y=top;
        for (int j=0;j<MAP;j++) for (int i=0;i<MAP;i++) {
            const uint32_t *c=column(f+k,center.x+(i-MAP/2+.5f)*step,center.z+(j-MAP/2+.5f)*step);
            int g=c?below(c,y):-1;
            if (g<0) continue;
            float v=(g-f[k].n[1]*.5f+1)*f[k].cell+f[k].at.y;
            if (v>high[j*MAP+i]) { high[j*MAP+i]=v; wall[j*MAP+i]=sliced && g==y; }
        }
    }
    // Ignore the few highest and lowest cells when choosing the colour range.
    unsigned bins[2048]={0},total=0,seen=0;
    for (int i=0;i<MAP*MAP;i++) if (high[i]>VOID && !wall[i]) {
        int b=high[i]*.25f+1024;
        bins[b<0?0:b>2047?2047:b]++;
        total++;
    }
    float lo=0,hi=1;
    for (int b=0,start=1;b<2048;b++) {
        seen+=bins[b];
        if (start && seen>total/50) { lo=(b-1024)*4; start=0; }
        if (seen<=total-total/50) hi=(b-1020)*4;
    }
    if (hi<lo+24) hi=lo+24;
    for (int j=0;j<MAP;j++) for (int i=0;i<MAP;i++) {
        uint8_t *p=px+4*(j*MAP+i);
        float v=high[j*MAP+i],c[3]={19,18,30};
        p[3]=255;
        if (v>VOID && wall[j*MAP+i]) {
            c[0]=58; c[1]=40; c[2]=58;
            if ((i+j)%14<3) { c[0]=78; c[1]=54; c[2]=74; }
        } else if (v>VOID) {
            static const float night[]={26,30,58},cream[]={255,240,196},white[]={255,255,255};
            float t=(v-lo)/(hi-lo);
            t=t<0?0:t>1?1:t;
            for (int n=0;n<3;n++) c[n]=tint[n]*255;
            blend(c,night,t<.45f?(.45f-t)*1.35f:0);
            blend(c,cream,t>.45f?(t-.45f)*1.35f:0);
            float a=i+1<MAP?high[j*MAP+i+1]:v,b=j+1<MAP?high[(j+1)*MAP+i]:v;
            float s=a>VOID && b>VOID?(v-a)+(v-b):4;
            s=s<-5?-5:s>5?5:s;
            // Faint lines every 24 units make slopes readable at a glance.
            bool line=a>VOID && b>VOID && (floorf(v/24)!=floorf(a/24) || floorf(v/24)!=floorf(b/24));
            float k=1+.075f*s-(line?.16f:0);
            if (k>1) blend(c,white,(k-1)*.7f);
            else for (int n=0;n<3;n++) c[n]*=k;
        } else if (i%27==0 && j%27==0) { c[0]=62; c[1]=58; c[2]=84; }
        for (int n=0;n<3;n++) p[n]=c[n]<0?0:c[n]>255?255:c[n];
    }
    send(dst,MAP,MAP,px,MAP*MAP*4);
    free(high);
    free(px);
    free(wall);
    return 1;
}
