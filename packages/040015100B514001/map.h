#pragma once
#include "courses.h"

// A plan of the stretch of course around one 10-flower coin. Ground outlines,
// blocks, pipes and the goal come from the placement file of that area.
enum { MAP_W=1124, MAP_H=384, EDGES=1024 };
typedef struct { char file[25]; } Spot;
typedef struct { uint8_t *p; float x,y,scale; } Plan;
typedef struct { float x0,y0,x1,y1; } Edge;
typedef struct { Edge e[EDGES]; int n; } Shape;

static bool vector(Bytes b,unsigned obj,const char *key,float v[3]) {
    unsigned list=field(b,obj,key,0xc0);
    if (count(b,list,0xc0)!=3) return false;
    for (int i=0;i<3;i++) {
        uint32_t raw=element(b,list,i);
        memcpy(v+i,&raw,4);
        if (!isfinite(v[i])) return false;
    }
    return true;
}
static int coin(Bytes b,unsigned obj) {
    unsigned dyn=field(b,obj,"Dynamic",0xc1);
    if (!dyn || strcmp(property(b,obj,"Gyaml"),"ObjectBigTenLuckyCoin")) return -1;
    unsigned k=field(b,dyn,"SaveId",0xd1);
    return k<3?(int)k:-1;
}
// Areas have independent coordinates, so remember which file holds each coin.
static void find_coins(const duo_host *h,int id,Spot spots[3]) {
    char path[128],prefix[64],file[25]="Course";
    memset(spots,0,3*sizeof *spots);
    snprintf(path,sizeof path,GAME "BancMapUnit/Course%03d_Course.bcett.byml.zs",id);
    Bytes map=unpack(h,path,4<<20);
    unsigned refs=field(map,word(map,12),"RefStages",0xc0);
    snprintf(prefix,sizeof prefix,"Work/Stage/StageParam/Course%03d_",id);
    // Badge challenges and other one-area courses keep their objects in the course file.
    for (int i=-1;i<(int)count(map,refs,0xc0) && i<24;i++) {
        Bytes b=map;
        if (i>=0) {
            const char *s=by_string(map,word(map,8),element(map,refs,i));
            if (strncmp(s,prefix,strlen(prefix))) continue;
            s+=strlen(prefix);
            size_t n=strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
            if (!n || n>=sizeof file || s[n]!='.') continue;
            snprintf(file,sizeof file,"%.*s",(int)n,s);
            snprintf(path,sizeof path,GAME "BancMapUnit/Course%03d_%s.bcett.byml.zs",id,file);
            b=unpack(h,path,4<<20);
        }
        unsigned list=field(b,word(b,12),"Actors",0xc0);
        for (unsigned j=0;j<count(b,list,0xc0);j++) {
            int k=coin(b,element(b,list,j));
            if (k>=0) spots[k]=*(Spot*)file;
        }
        if (i>=0) free((void*)b.p);
    }
    free((void*)map.p);
}

static void dot(Plan *m,int x,int y,uint32_t c) {
    if (x<0 || y<0 || x>=2*MAP_W || y>=2*MAP_H) return;
    uint8_t *p=m->p+3*(y*2*MAP_W+x);
    p[0]=c>>16; p[1]=c>>8; p[2]=c;
}
static void box(Plan *m,float x0,float y0,float x1,float y1,uint32_t c) {
    int left=fmaxf(0,x0),right=fminf(2*MAP_W,x1),low=fminf(2*MAP_H,y1);
    for (int y=fmaxf(0,y0);y<low;y++) for (int x=left;x<right;x++) dot(m,x,y,c);
}
static void disc(Plan *m,float cx,float cy,float r,uint32_t c) {
    for (int y=-r;y<=r;y++) for (int x=-r;x<=r;x++)
        if (x*x+y*y<=r*r) dot(m,cx+x,cy+y,c);
}
static float across(const Plan *m,float x) { return 2*(x-m->x)*m->scale; }
static float down(const Plan *m,float y) { return 2*(MAP_H-(y-m->y)*m->scale); }
static void edge(Shape *s,float x0,float y0,float x1,float y1) {
    if (s->n<EDGES && y0!=y1) s->e[s->n++]=(Edge){x0,y0,x1,y1};
}
static void fill(Plan *m,const Shape *s,uint32_t c) {
    for (int y=0;y<2*MAP_H;y++) {
        float cut[64],at=y+.5f;
        int n=0;
        for (int i=0;i<s->n && n<64;i++) {
            Edge e=s->e[i];
            if ((e.y0<=at)==(e.y1<=at)) continue;
            float x=e.x0+(at-e.y0)/(e.y1-e.y0)*(e.x1-e.x0);
            int j=n++;
            for (;j && cut[j-1]>x;j--) cut[j]=cut[j-1];
            cut[j]=x;
        }
        for (int i=0;i+1<n;i+=2) box(m,cut[i]+.5f,y,cut[i+1]+.5f,y+1,c);
    }
}
// Closed rails enclose ground. Open rails are thin ledges.
static void rail(Plan *m,Bytes b,unsigned obj,Shape *s,bool line,uint32_t c) {
    unsigned list=field(b,obj,"Points",0xc0),n=count(b,list,0xc0);
    bool closed=!line || field(b,obj,"IsClosed",0xd0);
    float first[2],last[2]={0};
    for (unsigned i=0;i<=n;i++) {
        float v[3],p[2];
        if (i==n) {
            if (n<2 || !closed) break;
            memcpy(p,first,sizeof p);
        } else {
            if (!vector(b,element(b,list,i),"Translate",v)) return;
            p[0]=across(m,v[0]);
            p[1]=down(m,v[1]);
        }
        if (!i) memcpy(first,p,sizeof p);
        else if (!line) edge(s,last[0],last[1],p[0],p[1]);
        else {
            float dx=p[0]-last[0],dy=p[1]-last[1],d=hypotf(dx,dy);
            if (d>0) {
                float ox=-dy/d*2.5f,oy=dx/d*2.5f;
                Shape bar={0};
                edge(&bar,last[0]+ox,last[1]+oy,p[0]+ox,p[1]+oy);
                edge(&bar,p[0]+ox,p[1]+oy,p[0]-ox,p[1]-oy);
                edge(&bar,p[0]-ox,p[1]-oy,last[0]-ox,last[1]-oy);
                edge(&bar,last[0]-ox,last[1]-oy,last[0]+ox,last[1]+oy);
                fill(m,&bar,c);
            }
        }
        memcpy(last,p,sizeof p);
    }
}
static void ground(Plan *m,Bytes b,bool front) {
    unsigned units=field(b,word(b,12),"BgUnits",0xc0);
    for (unsigned i=0;i<count(b,units,0xc0);i++) {
        unsigned unit=element(b,units,i);
        bool solid=!field(b,unit,"ModelType",0xd1);
        if (solid!=front) continue;
        unsigned walls=field(b,unit,"Walls",0xc0),belts=field(b,unit,"BeltRails",0xc0);
        for (unsigned j=0;j<count(b,walls,0xc0);j++) {
            unsigned wall=element(b,walls,j),holes=field(b,wall,"InternalRails",0xc0);
            Shape *s=calloc(1,sizeof *s);
            if (!s) return;
            rail(m,b,field(b,wall,"ExternalRail",0xc1),s,false,0);
            for (unsigned k=0;k<count(b,holes,0xc0);k++) rail(m,b,element(b,holes,k),s,false,0);
            fill(m,s,solid?0x067c89:0x9ccbbf);
            free(s);
        }
        for (unsigned j=0;j<count(b,belts,0xc0);j++)
            rail(m,b,element(b,belts,j),NULL,true,solid?0x8fd84e:0xbfe39a);
    }
}
static bool has(const char *s,const char *part) { return strstr(s,part)!=NULL; }
static bool pipe_end(const char *s) { return !strncmp(s,"Object",6) && has(s,"Dokan"); }
static bool block(const char *s) {
    return !strncmp(s,"BlockHatena",11) || !strncmp(s,"BlockRenga",10) ||
        !strncmp(s,"ObjectBlockSurprise",19) || !strncmp(s,"ObjectBlockHard",15);
}
static bool ledge(const char *s) {
    return strncmp(s,"DV",2) && (has(s,"Ashiba") || has(s,"Lift") || has(s,"Bridge") || !strncmp(s,"BlockCloud",10));
}
static bool goal(Bytes b,unsigned obj,const char *s) {
    return !strcmp(s,"ObjectGoalPole") && !field(b,field(b,obj,"Dynamic",0xc1),"GoalID",0xd1);
}
static void frame(Plan *m,Bytes b,int target) {
    unsigned list=field(b,word(b,12),"Actors",0xc0);
    float x0=1e9f,x1=-1e9f,y0=1e9f,y1=-1e9f,focus[3]={0};
    for (unsigned i=0;i<count(b,list,0xc0);i++) {
        unsigned o=element(b,list,i);
        const char *s=property(b,o,"Gyaml");
        float v[3];
        int k=coin(b,o);
        if ((k<0 && !pipe_end(s) && !block(s) && !goal(b,o,s) && strcmp(s,"PlayerLocator") &&
             strncmp(s,"ObjectCoin",10)) || !vector(b,o,"Translate",v)) continue;
        x0=fminf(x0,v[0]); x1=fmaxf(x1,v[0]);
        y0=fminf(y0,v[1]); y1=fmaxf(y1,v[1]);
        if (k==target) memcpy(focus,v,sizeof v);
    }
    x0-=6; x1+=6; y0-=6; y1+=9;
    // Show the whole area when it stays readable, otherwise follow the coin.
    m->scale=fminf(12,fmaxf(6,fminf(MAP_W/(x1-x0),MAP_H/(y1-y0))));
    float w=MAP_W/m->scale,h=MAP_H/m->scale;
    m->x=x1-x0<=w?(x0+x1-w)/2:fmaxf(x0,fminf(x1-w,focus[0]-w/2));
    m->y=y1-y0<=h?(y0+y1-h)/2:fmaxf(y0,fminf(y1-h,focus[1]-h/2));
}
static void medal(Plan *m,float x,float y,int k,bool got,bool target) {
    static const uint16_t digit[3]={0x2c97,0x73e7,0x73cf}; // 3 by 5 dots, top row first
    if (target) disc(m,x,y,50,0xffd548);
    disc(m,x,y,40,0x4d3384);
    disc(m,x,y,got?33:32,got?0x8b5be0:0xfffbed);
    for (int i=0;i<15;i++) if (digit[k]>>(14-i)&1) {
        float px=x-10.5f+i%3*7,py=y-17.5f+i/3*7;
        box(m,px,py,px+7,py+7,got?0xffffff:0x4d3384);
    }
}
static bool course_map(const duo_host *h,int id,const char *file,int target,unsigned mask,void *dst,duo_pixels send) {
    char path[128];
    snprintf(path,sizeof path,GAME "BancMapUnit/Course%03d_%s.bcett.byml.zs",id,file);
    Bytes b=unpack(h,path,4<<20);
    Plan m={.p=malloc(3*4*MAP_W*MAP_H)};
    uint8_t *rgba=malloc(4*MAP_W*MAP_H);
    bool ok=b.p && m.p && rgba;
    if (ok) {
        frame(&m,b,target);
        box(&m,0,0,2*MAP_W,2*MAP_H,0xcae9dd);
        ground(&m,b,false);
        ground(&m,b,true);
        unsigned list=field(b,word(b,12),"Actors",0xc0);
        for (int pass=0;pass<3;pass++) for (unsigned i=0;i<count(b,list,0xc0);i++) {
            unsigned o=element(b,list,i);
            const char *s=property(b,o,"Gyaml");
            float v[3],size[3];
            if (!vector(b,o,"Translate",v)) continue;
            float x=across(&m,v[0]),y=down(&m,v[1]),u=2*m.scale;
            int k=coin(b,o);
            if (pass==2) {
                if (k>=0 && k!=target) medal(&m,x,y,k,mask>>k&1,false);
            } else if (pass==1) {
                if (block(s) && fabsf(v[2])<4) {
                    box(&m,x-u/2,y-u,x+u/2,y,0xa86a10);
                    box(&m,x-u/2+2,y-u+2,x+u/2-2,y-2,0xffd548);
                } else if (goal(b,o,s)) {
                    box(&m,x-4,y-10*u,x+4,y,0x173757);
                    box(&m,x+4,y-10*u,x+4+3*u,y-8*u,0xe8433b);
                }
            } else if (fabsf(v[2])<4) {
                if (pipe_end(s) && vector(b,o,"Scale",size)) {
                    float tall=fmaxf(1,fabsf(size[1]))*u;
                    box(&m,x-u,y-tall,x+u,y,0x1d7a34);
                    box(&m,x-u+3,y-tall+3,x+u-3,y-3,0x4cc35c);
                } else if (ledge(s)) box(&m,x-u,y-u*.6f,x+u,y,0x5fae9f);
            }
        }
        for (unsigned i=0;i<count(b,list,0xc0);i++) {
            float v[3];
            unsigned o=element(b,list,i);
            if (coin(b,o)==target && vector(b,o,"Translate",v)) medal(&m,across(&m,v[0]),down(&m,v[1]),target,mask>>target&1,true);
        }
        for (int y=0;y<MAP_H;y++) for (int x=0;x<MAP_W;x++) {
            const uint8_t *p=m.p+3*(2*y*2*MAP_W+2*x);
            for (int c=0;c<3;c++) rgba[4*(y*MAP_W+x)+c]=(p[c]+p[c+3]+p[c+6*MAP_W]+p[c+6*MAP_W+3])/4;
            rgba[4*(y*MAP_W+x)+3]=255;
        }
        send(dst,MAP_W,MAP_H,rgba,4*MAP_W*MAP_H);
    }
    free((void*)b.p);
    free(m.p);
    free(rgba);
    return ok;
}
