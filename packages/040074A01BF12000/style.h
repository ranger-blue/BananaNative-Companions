#pragma once
enum { INK=0xff17141c, CREAM=0xfffff8ea, GOLD=0xffffd21a, CELL=64, COLUMNS=12, TRAIL=10, RING=11, KONG=12 };

// Pictures are functions of a point in [-1,1]. Sixteen samples per pixel soften the edges.
typedef unsigned (*Shape)(int,float,float);
static void paint(uint8_t *buf,int stride,int w,int h,Shape shape,int arg) {
    float unit=2.f/(w>h?w:h);
    for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
        unsigned sum[4]={0};
        for (int k=0;k<16;k++) {
            unsigned c=shape(arg,(x+(k%4+.5f)/4-w*.5f)*unit,(y+(k/4+.5f)/4-h*.5f)*unit),a=c>>24;
            sum[0]+=(c>>16&255)*a; sum[1]+=(c>>8&255)*a; sum[2]+=(c&255)*a; sum[3]+=a;
        }
        uint8_t *p=buf+4*(y*stride+x);
        for (int i=0;i<3;i++) p[i]=sum[3]?sum[i]/sum[3]:0;
        p[3]=sum[3]/16;
    }
}
static bool box(float x,float y,float w,float h) { return fabsf(x)<w && fabsf(y)<h; }
static float disc(float x,float y) { return hypotf(x,y); }

// Two circles make the crescent. A short stem marks one tip.
static unsigned banana(float x,float y,unsigned skin) {
    float u=x*.86f+y*.5f,v=y*.86f-x*.5f;
    float outer=disc(u,v+.3f),inner=disc(u,v+.78f);
    bool stem=box(u-.74f,v+.42f,.12f,.2f);
    if (outer<.82f && inner>.86f) return inner<1.0f?0xfffff3a6:skin;
    if (stem) return 0xff6b4a22;
    if ((outer<.98f && inner>.70f && v>-.52f) || box(u-.74f,v+.42f,.25f,.33f)) return INK;
    return 0;
}
static unsigned symbol(int code,float x,float y) {
    static const unsigned face[]={0,0,0xffb98bff,0xffe9dcc0,0xff6fd6ff,0xffd98b4a,0xff7de3a4,0xffff86b4,0xffffa24d,0xffff5a4a};
    int kind=code%16,level=code/16;
    if (level) {
        // A corner tab tells whether the site is over or under DK.
        float u=x-.62f,v=(y+(level==1?.62f:-.62f))*(level==1?1:-1);
        if (disc(u,v)<.38f) return v>-.2f && v<.16f && fabsf(u)<(v+.2f)*.72f?CREAM:level==1?0xff2f7fd6:0xffc2413d;
    }
    float r=disc(x,y);
    switch (kind) {
        case BANANA: return banana(x*1.03f,y*1.03f,GOLD);
        case TRAIL: return r<.6f?0xffffe9a0:r<1?0x80ffd21a:0;
        case RING: return r<.98f && r>.78f?GOLD:r<1 && r>.7f?INK:0;
        case PIN: {
            float t=disc(x,y+.3f);
            if (t<.24f) return CREAM;
            if (t<.55f || (y>-.1f && fabsf(x)<(.86f-y)*.58f && y<.86f)) return 0xffff5a4a;
            return t<.7f || (y>-.1f && fabsf(x)<(1.06f-y)*.62f && y<1)?INK:0;
        }
        case KONG: return r<.8f?0xfffff1c4:r<.94f?0xfff64b34:r<1?INK:0;
    }
    if (kind<COURSE || kind>SHOP) return 0;
    // Rough eight-sided stones carry the other symbols.
    float a=fabsf(x),b=fabsf(y),rim=a>b?a+b*.42f:b+a*.42f;
    if (rim>=.98f) return 0;
    if (rim>.8f) return INK;
    bool on=false;
    switch (kind) {
        case COURSE: on=(y>-.12f && y<.5f && a<.36f) || (y<=-.12f && disc(x,y+.12f)<.36f); if (on && a<.15f && y>-.1f) on=false; break;
        case FOSSIL: { float t=r+atan2f(y,x)*.05f; on=(t<.52f && t>.36f) || t<.17f; break; }
        case CHIP: on=a+b<.52f && !(a+b<.24f); break;
        case CHEST: on=box(x,y,.46f,.36f) && !box(x,y+.02f,.46f,.05f) && !(box(x,y-.02f,.09f,.12f)); break;
        case WARP: on=(y<-.06f && y>-.52f && a<(y+.52f)*.9f) || (y>.06f && y<.52f && a<(.52f-y)*.9f); break;
        case GETAWAY: on=(y<-.02f && y>-.52f && a<(y+.54f)*1.1f) || (box(x,y-.22f,.36f,.27f) && !box(x,y-.32f,.1f,.18f)); break;
        case SHOP: { float t=disc(x,y+.2f); on=(y>-.16f && y<.48f && a<.34f+y*.2f) || (y<=-.16f && t<.28f && t>.17f); break; }
    }
    return on?INK:face[kind];
}
static unsigned pointer(int turn,float x,float y) {
    float a=turn*3.14159265f/8,u=x*cosf(a)+y*sinf(a),v=y*cosf(a)-x*sinf(a);
    for (int edge=0;edge<2;edge++) {
        float m=edge*.13f;
        bool head=v>-.86f-m*1.4f && v<.02f+m && fabsf(u)<(v+.86f)*.72f+m*1.25f;
        bool tail=v>-.1f && v<.72f+m && fabsf(u)<.24f+m;
        if (head || tail) return edge?INK:GOLD;
    }
    return 0;
}
static unsigned arrived(int arg,float x,float y) {
    float r=disc(x,y);
    if (r<.24f) return GOLD;
    if (r<.36f) return INK;
    return r>.55f && r<.8f?GOLD:r>.45f && r<.9f?INK:0;
}
static unsigned mark(int kind,float x,float y) {
    if (kind==1) return banana(x*1.03f,y*1.03f,GOLD);
    if (kind==3) return banana(x*1.03f,y*1.03f,0xff8d8795);
    float r=disc(x,y),u=x+.12f,v=y-.3f;
    bool tick=(fabsf(u-v)<.17f && u>-.42f && u<.1f) || (fabsf(u+v-.02f)<.17f && u>-.06f && u<.72f);
    return r<.78f?tick?CREAM:0xff3f9a63:r<.95f?INK:0;
}
static unsigned meter(int part,float x,float y) {
    float edge=1-fabsf(y)*.5f;
    if (fabsf(x)>edge) return 0;
    if (fabsf(y)>.055f || fabsf(x)>edge-.02f) return INK;
    return (x+1)*10<part?y<-.015f?0xffffe88a:GOLD:0xff4a3f4d;
}
static duo_bool picture_of(void *dst,duo_pixels send,int w,int h,Shape shape,int arg) {
    uint8_t *buf=calloc(w*h,4);
    if (!buf) return 0;
    paint(buf,w,w,h,shape,arg);
    send(dst,w,h,buf,w*h*4);
    free(buf);
    return 1;
}

typedef struct { uint8_t *px; int w,h; } Image;
static inline void keep(void *dst,uint32_t w,uint32_t h,const uint8_t *px,size_t n) {
    Image *i=dst;
    if ((i->px=malloc(n))) { memcpy(i->px,px,n); i->w=w; i->h=h; }
}
static duo_bool atlas(void *dst,duo_pixels send,Image kong) {
    int w=COLUMNS*CELL,h=3*CELL;
    uint8_t *buf=calloc(w*h,4);
    if (!buf) return 0;
    for (int row=0;row<3;row++) for (int kind=1;kind<=COLUMNS;kind++)
        paint(buf+4*(row*CELL*w+(kind-1)*CELL),w,CELL,CELL,symbol,kind+16*row);
    // The Kong emblem from the map menu rides on DK's own marker.
    for (int y=0;kong.px && y<42;y++) for (int x=0;x<42;x++) {
        const uint8_t *s=kong.px+4*((y*kong.h/42)*kong.w+x*kong.w/42);
        uint8_t *p=buf+4*((y+11)*w+(KONG-1)*CELL+x+11);
        for (int i=0;i<3;i++) p[i]=(p[i]*(255-s[3])+s[i]*s[3])/255;
    }
    send(dst,w,h,buf,w*h*4);
    free(buf);
    return 1;
}
static void color(uint8_t *p,unsigned rgb) {
    p[0]=rgb>>16; p[1]=rgb>>8; p[2]=rgb; p[3]=255;
}
// Angular faces and chipped rims for the menu. The rock takes on the layer's colour.
// Kind 0 frames the map, 1 a list. 2 is bare, dimmer rock for screens of another shape.
static duo_bool frame(void *dst,duo_pixels send,int kind,unsigned tint) {
    enum { W=1240,H=1080 };
    uint8_t *buf=malloc(W*H*4);
    if (!buf) return 0;
    for (int y=0;y<H;y++) for (int x=0;x<W;x++) {
        int u=x+(y*3)/5,v=2*y-x/2+650,k=(u/144*29+v/132*21)%7;
        float shade=(.30f+.035f*k-(u%144+v%132<110?.05f:0))*(kind==2?.45f:1);
        unsigned rgb=0;
        for (int i=16;i>=0;i-=8) rgb|=(unsigned)(22+(tint>>i&255)*shade)<<i;
        bool panel=kind?x>23 && x<1217 && y>106 && y<936 && x+y>148 && x+y<2134:
            x>855 && x<1219 && y>106 && y<936 && x+y>990 && x+y<2134;
        if (kind==2) { color(buf+4*(y*W+x),rgb); continue; }
        if (y<96+(x/51)%3 || y>947-(x/79)%3 || panel) rgb=INK;
        if (!kind && x>23 && x<857 && y>106 && y<936) rgb=GOLD;
        color(buf+4*(y*W+x),rgb);
    }
    send(dst,W,H,buf,W*H*4);
    free(buf);
    return 1;
}
static duo_bool slab(void *dst,duo_pixels send) {
    enum { W=336,H=84 };
    uint8_t *buf=calloc(W*H,4);
    if (!buf) return 0;
    for (int y=0;y<H;y++) for (int x=0;x<W;x++) {
        if (x+y<16 || W-x+y<9 || W-x+H-y<16 || x+H-y<8 ||
            (abs(x-64)+y*2<9) || (abs(x-277)+(H-y)*2<12)) continue;
        color(buf+4*(y*W+x),y>H-6?0xaf8b6a:y>H-19 && x<137-y?0xeed4b4:0xfff8e9);
    }
    send(dst,W,H,buf,W*H*4);
    free(buf);
    return 1;
}
