// Read the current dump's course data. No course coordinates or textures in the package.
#pragma once
#include "../../common/words.h"

enum { MAPS=8, COURSE_ID=96 };
typedef struct {
    char id[COURSE_ID];
    float x,z,cosine,sine,scale;
    unsigned width,height;
    bool rotate;
} Course;
// A circuit has one map. A road adds the circuit at its end, a rally has a
// map for each leg.
typedef struct { char id[COURSE_ID]; int count; Course maps[MAPS]; } Route;

static Bytes param(Bytes arc,const char *kind,const char *id) {
    char path[256];
    snprintf(path,sizeof path,"Gyml/%s/%s.game__%s.bgyml",kind,id,kind);
    return entry(arc,path);
}
static unsigned child(Bytes b,const char *key) { return field(b,word(b,12),key,0xc1); }

// The start of each course. Names have a kind, a place and a variant.
static bool start_line(Bytes arc,unsigned i,char id[COURSE_ID],float *x,float *z) {
    const char prefix[]="Gyml/PreloadCourseGParam/",*name="";
    Bytes b=member(arc,i,&name);
    if (strncmp(name,prefix,sizeof prefix-1)) return false;
    name+=sizeof prefix-1;
    size_t n=strcspn(name,".");
    if (!n || n>=COURSE_ID || (strncmp(name,"Race_",5) && strncmp(name,"InterStageEx",12) && strncmp(name,"LongRally_",10))) return false;
    if (strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")<n) return false;
    unsigned p=child(b,"Position");
    if (!p) return false;
    memcpy(id,name,n);
    id[n]=0;
    *x=number(b,p,"X");
    *z=number(b,p,"Z");
    return true;
}
// The race settings name the course, wherever the kart is by now.
static bool named_course(Bytes arc,uint32_t wanted,char out[COURSE_ID]) {
    if (!wanted || !slice(arc,0,32).p || memcmp(arc.p,"SARC",4)) return false;
    float x,z;
    for (unsigned i=0;i<(word(arc,26)&65535);i++) if (start_line(arc,i,out,&x,&z) && tag(out)==wanted) return true;
    return false;
}
// Several routes leave from the same grid. Look for the ID of one of them
// anywhere in the settings, or accept a circuit that is clearly the nearest.
static bool find_course(Bytes arc,float x,float z,const uint32_t *ids,unsigned count,char out[COURSE_ID]) {
    float best=65*65,second=INFINITY;
    char id[COURSE_ID],circuit[COURSE_ID]="";
    if (!slice(arc,0,32).p || memcmp(arc.p,"SARC",4)) return false;
    for (unsigned i=0;i<(word(arc,26)&65535);i++) {
        float u,v;
        if (!start_line(arc,i,id,&u,&v)) continue;
        float d=(x-u)*(x-u)+(z-v)*(z-v);
        if (!(d<65*65)) continue;
        uint32_t wanted=tag(id);
        for (unsigned j=0;j<count;j++) if (ids[j]==wanted) { strcpy(out,id); return true; }
        if (strncmp(id,"Race_",5)) continue;
        if (d>=best) { second=fminf(second,d); continue; }
        second=best;
        best=d;
        strcpy(circuit,id);
    }
    if (!*circuit || best>=second) return false;
    strcpy(out,circuit);
    return true;
}

// Circuits are placed relative to a scene, roads use world coordinates.
static bool placement(Bytes arc,Bytes world,const char *course,const char *name,Course *out) {
    char key[COURSE_ID+16];
    snprintf(key,sizeof key,"MiniMap_%s",name);
    Bytes map=param(arc,"MiniMapCourseGParam",key),config=param(arc,"CourseGParam",course);
    unsigned pos=child(map,"CamPos"),rot=child(map,"CamRot"),size=child(map,"TexSize"),stage=0;
    float span=number(map,word(map,12),"CamSizeX"),angle=0;
    if (!pos || !rot || !size || !(span>0) || !isfinite(span) || strlen(name)>=COURSE_ID) return false;
    const char *parent=property(config,word(config,12),"WorldTransformParentFile");
    if (field(config,word(config,12),"WorldTransformParentFile",0xa0) && *parent) {
        size_t root=word(world,12);
        unsigned n=word(world,root)&0xffffff;
        if (!world.be || !n || n>16384 || !slice(world,root,4+((n+3)&~3u)+4*n).p || world.p[root]!=0xc0) return false;
        for (unsigned i=0;i<n && !stage;i++) {
            unsigned obj=word(world,root+4+((n+3)&~3u)+4*i);
            if (!strcmp(property(world,obj,"Resource"),parent)) stage=obj;
        }
        if (!stage) return false;
        angle=number(world,stage,"Rotation_y");
        if (cosf(number(world,stage,"Rotation_z"))<0) angle=(float)M_PI-angle;
    }
    float u=number(map,pos,"X"),v=number(map,pos,"Z");
    Course c={0};
    if (stage) { c.x=number(world,stage,"Position_x"); c.z=number(world,stage,"Position_z"); }
    c.x+=cosf(angle)*u+sinf(angle)*v;
    c.z+=cosf(angle)*v-sinf(angle)*u;
    angle+=number(map,rot,"Y")*((float)M_PI/180);
    c.rotate=number(map,word(map,12),"PaneRot")==90;
    if (c.rotate) angle-=(float)M_PI/2;
    c.cosine=cosf(angle);
    c.sine=sinf(angle);
    c.width=field(map,size,"X",0xd1);
    c.height=field(map,size,"Y",0xd1);
    if (!c.width || c.width>2048 || !c.height || c.height>2048) return false;
    c.scale=c.width/(span*fmaxf(c.width,c.height));
    if (!isfinite(c.x+c.z+angle+c.scale)) return false;
    strcpy(c.id,name);
    *out=c;
    return true;
}
static bool load_route(Bytes arc,Bytes world,const char *id,Route *r) {
    memset(r,0,sizeof *r);
    if (strlen(id)>=COURSE_ID) return false;
    strcpy(r->id,id);
    r->count=placement(arc,world,id,id,r->maps);
    for (int leg=0;!r->count || (leg && r->count==leg);leg++) {
        char name[COURSE_ID+16];
        snprintf(name,sizeof name,"%s_%02d",id,leg);
        if (r->count>=MAPS || !placement(arc,world,id,name,r->maps+r->count)) break;
        r->count++;
    }
    Bytes config=param(arc,"CourseGParam",id);
    unsigned list=field(config,word(config,12),"NormalCourseIdArray",0xc0);
    for (unsigned k=0;k<count(config,list,0xc0) && r->count<MAPS;k++) {
        uint32_t wanted=element(config,list,k);
        // The circuit at the finish has settings and a map, but no grid.
        const char prefix[]="Gyml/CourseGParam/",*path="";
        if (wanted) for (unsigned i=0;i<(word(arc,26)&65535);i++) {
            member(arc,i,&path);
            if (strncmp(path,prefix,sizeof prefix-1)) continue;
            char name[COURSE_ID];
            size_t n=strcspn(path+sizeof prefix-1,".");
            if (n>=sizeof name) continue;
            memcpy(name,path+sizeof prefix-1,n);
            name[n]=0;
            if (tag(name)!=wanted) continue;
            r->count+=placement(arc,world,name,name,r->maps+r->count);
            break;
        }
    }
    return r->count;
}

// "Race_WestCity_D_00" is Crown City, "InterStageEx1_AToB_A_00" joins two.
static const char *place(Glossary *g,const char *key,size_t n) {
    char prefix[COURSE_ID+16];
    int len=snprintf(prefix,sizeof prefix,"Name_Race_%.*s_",(int)n,key);
    for (int i=0;i<g->count;i++) if (!strncmp(g->terms[i].label,prefix,len)) return g->terms[i].name;
    return NULL;
}
static void course_name(Glossary *g,const char *id,char *out,size_t cap) {
    const char *key=strchr(id,'_');
    *out=0;
    if (!key++) return;
    size_t n=strcspn(key,"_");
    const char *one=place(g,key,n);
    if (one) { snprintf(out,cap,"%s",one); return; }
    for (size_t i=1;i+2<n;i++) {
        if (key[i]!='T' || key[i+1]!='o') continue;
        const char *from=place(g,key,i),*to=place(g,key+i+2,n-i-2);
        if (from && to) { snprintf(out,cap,"%s \xe2\x80\xba %s",from,to); return; }
    }
}

static Point project(const Course *c,Point p) {
    float x=p.x-c->x,z=p.z-c->z;
    return (Point){(x*c->cosine-z*c->sine)*c->scale,(x*c->sine+z*c->cosine)*c->scale};
}
