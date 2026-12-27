#pragma once
#include "../../common/words.h"

enum { PLACES=160, PLANS=64, MATERIALS=16, ENEMIES=64 };
typedef struct {
    char id[64],name[96];
    uint32_t hash,level,foes[8];
    int part,n;
} Raid;
typedef struct { uint32_t hash,drop; char id[48],name[80],tip[1024]; } Foe;
// Most materials exist in one quality. The other name stays empty.
typedef struct { uint32_t hash; char id[32],names[2][80]; } Material;
typedef struct { int index,rare,amount; } Need;
typedef struct {
    char name[96],art[48];
    uint32_t level,cost,id;
    int type,n;
    Need needs[4];
} Plan;
typedef struct {
    Raid raids[PLACES]; int count;
    Material items[MATERIALS]; int materials;
    Plan plans[PLANS]; int builds;
    Foe foes[ENEMIES]; int enemies;
} Guide;

static int material(Guide *g,uint32_t hash) {
    for (int i=0;i<g->materials;i++) if (g->items[i].hash==hash) return i;
    return -1;
}
static Foe *enemy(Guide *g,uint32_t hash) {
    for (int i=0;i<g->enemies;i++) if (g->foes[i].hash==hash) return g->foes+i;
    return NULL;
}
// Labels double as picture names. Keep them to plain file name characters.
static void label(char *out,size_t cap,const Glossary *t,uint32_t id) {
    *out=0;
    for (int i=0;i<t->count;i++) if (t->terms[i].id==id && strlen(t->terms[i].label)<cap &&
        strspn(t->terms[i].label,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==strlen(t->terms[i].label))
        strcpy(out,t->terms[i].label);
}
static void needs(Guide *g,Plan *plan,Bytes b,unsigned p) {
    plan->cost=field(b,p,"CoinNum",0xd1);
    unsigned list=field(b,p,"EnemyMaterial",0xc0);
    for (unsigned j=0;j<count(b,list,0xc0) && j<4;j++) {
        unsigned obj=element(b,list,j);
        Need *n=&plan->needs[plan->n++];
        n->index=material(g,field(b,obj,"Type",0xd3));
        n->rare=field(b,obj,"Rarity",0xd3)==tag("Rare");
        n->amount=field(b,obj,"Num",0xd1);
    }
}
static void workshop(Guide *g,Bytes pack,Bytes messages,Glossary *t) {
    Bytes camp=entry(pack,"Gyml/Singleton/spl__CampSeqParam.spl__CampSeqParam.bgyml");
    Bytes gadgets=entry(pack,"Gyml/Singleton/spl__GadgetCreateParam.spl__GadgetCreateParam.bgyml");
    unsigned data=field(camp,word(camp,12),"ShipLvData",0xc0);
    for (unsigned i=2;i<count(camp,data,0xc0) && g->builds<PLANS;i++) {
        Plan *p=g->plans+g->builds++;
        p->level=i-1;
        snprintf(p->name,sizeof p->name,"Ship level %u",i);
        strcpy(p->art,i>2?"CampShip/CampLv3":"CampShip/CampLv2");
        needs(g,p,camp,field(camp,element(camp,data,i),"NeedResource",0xc1));
    }
    for (int type=1;type<=2;type++) {
        Bytes b=type==1?camp:gadgets;
        unsigned map=field(b,word(b,12),type==1?"FeatureReleaseNeedResource":"Elem",0x20);
        glossary(t,entry(messages,type==1?"Glossary/CampShipFeatureName.msbt":"Glossary/GadgetName.msbt"));
        for (unsigned i=0;i<count(b,map,0x20) && g->builds<PLANS;i++) {
            uint32_t id=word(b,map+4+i*8),obj=word(b,map+8+i*8);
            const char *name=lookup(t,id);
            if (!*name) continue;
            Plan *p=g->plans+g->builds++;
            p->type=type; p->id=id;
            snprintf(p->name,sizeof p->name,"%s",name);
            char art[36];
            label(art,sizeof art,t,id);
            if (*art) snprintf(p->art,sizeof p->art,"%s/%s",type==1?"CampShip":"Gadget",art);
            if (type==2) p->level=field(b,obj,"CampShipLv",0xd1);
            else for (unsigned j=1;j<count(camp,data,0xc0);j++) {
                unsigned features=field(camp,element(camp,data,j),"AvailableFeature",0xc0);
                for (unsigned k=0;k<count(camp,features,0xc0);k++)
                    if (element(camp,features,k)==id) p->level=j;
            }
            needs(g,p,b,type==1?obj:field(b,obj,"NeedResource",0xc1));
            // Guides and other free rooms are not something to save up for.
            if (!p->cost && !p->n) { memset(p,0,sizeof *p); g->builds--; }
        }
    }
}
static int compare(const void *x,const void *y) {
    const Raid *a=x,*b=y;
    if (a->part!=b->part) return a->part-b->part;
    if (a->level!=b->level) return a->level<b->level?-1:1;
    return strcmp(a->id,b->id);
}
static void guide(Guide *g,const duo_host *h) {
    Glossary *t=calloc(1,sizeof *t);
    if (!t) return;
    Bytes msg=unpack(h,"Mals/USen.Product.110.sarc.zs",4<<20);
    glossary(t,entry(msg,"Glossary/DungeonName.msbt"));
    Bytes b=unpack(h,"RSDB/HuntDungeonInfo.Product.110.rstbl.byml.zs",4<<20);
    unsigned root=word(b,12);
    for (unsigned i=0;i<count(b,root,0xc0) && g->count<PLACES;i++) {
        unsigned obj=element(b,root,i);
        const char *id=property(b,obj,"__RowId"),*name=lookup(t,tag(id));
        if (!*name || !*id || strlen(id)>=64 || strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=strlen(id)) continue;
        Raid *r=g->raids+g->count++;
        strcpy(r->id,id);
        snprintf(r->name,sizeof r->name,"%s",name);
        r->hash=tag(id);
        r->level=hashed(b,field(b,obj,"Lv",0x20),tag("Normal"));
        r->part=!strncmp(id,"ph",2) && id[2]>='0' && id[2]<='9'?id[2]-'0':10;
        unsigned list=field(b,obj,"EnemyIcons",0xc0);
        for (unsigned j=0;j<count(b,list,0xc0) && r->n<8;j++) {
            uint32_t foe=element(b,list,j);
            bool twice=false;
            for (int k=0;k<r->n;k++) twice|=r->foes[k]==foe;
            if (!twice) r->foes[r->n++]=foe;
        }
    }
    free((void*)b.p);
    qsort(g->raids,g->count,sizeof(Raid),compare);
    glossary(t,entry(msg,"Glossary/EnemyName.msbt"));
    b=unpack(h,"RSDB/CoopEnemyInfo.Product.110.rstbl.byml.zs",1<<20);
    root=word(b,12);
    for (unsigned i=0;i<count(b,root,0xc0) && g->enemies<ENEMIES;i++) {
        unsigned obj=element(b,root,i);
        uint32_t id=field(b,obj,"Type",0xd3);
        if (!*lookup(t,id) || enemy(g,id)) continue;
        Foe *f=g->foes+g->enemies++;
        f->hash=id;
        f->drop=field(b,obj,"DropMaterial",0xd3);
        snprintf(f->name,sizeof f->name,"%s",lookup(t,id));
        label(f->id,sizeof f->id,t,id);
    }
    free((void*)b.p);
    glossary(t,entry(msg,"CommonMsg/Collection/CollectionEnemy.msbt"));
    for (int i=0;i<t->count;i++) {
        Term *a=t->terms+i;
        char *suffix=strstr(a->label,"_Defeat_00");
        if (!suffix) continue;
        *suffix=0;
        Foe *f=enemy(g,tag(a->label));
        if (f) strcpy(f->tip,a->name);
    }
    glossary(t,entry(msg,"Glossary/ItemName_EnemyMaterial.msbt"));
    for (int i=0;i<t->count;i++) {
        Term *a=t->terms+i;
        char *suffix=strrchr(a->label,'_');
        if (!suffix || (strcmp(suffix,"_00") && strcmp(suffix,"_01"))) continue;
        int rare=suffix[2]=='1';
        char id[32]="";
        if (strlen(a->label)<sizeof id && strspn(a->label,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==strlen(a->label)) strcpy(id,a->label);
        *suffix=0;
        int j=material(g,tag(a->label));
        if (j<0 && g->materials<MATERIALS) {
            j=g->materials++;
            g->items[j].hash=tag(a->label);
            strcpy(g->items[j].id,id);
        }
        if (j>=0) snprintf(g->items[j].names[rare],80,"%.79s",a->name);
    }
    b=unpack(h,"Pack/SingletonParam.pack.zs",4<<20);
    workshop(g,b,msg,t);
    free((void*)b.p);
    free((void*)msg.p);
    free(t);
}
