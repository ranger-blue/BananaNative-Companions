#include <strings.h>
#include <stdarg.h>
#include "map.h"
#include "badges.h"

#ifdef SWITCH_TITLE
#define TITLE SWITCH_TITLE
#define BUILD "ff773e90972d544eb79406eaa65396d5"
#else
#define TITLE UINT64_C(0x040015100B514001)
#define BUILD "ec47e6f8846d2a7b6892e2682845c725"
#endif

enum { CARD, LIST, MAP, SHELF };
typedef struct {
    Glossary names;
    char titles[WORLDS][80];
    World world;
    Progress progress;
    int w, current, page, view, mapped, target, badge;
    Spot spots[3];
    bool dirty, valid, load;
    unsigned tick;
} Book;
static duo_bool accept(const char *id) {
    return id && !strncasecmp(id,BUILD,32);
}
static void *create(const duo_host *h,const char *json) {
    Book *b=calloc(1,sizeof *b);
    if (b) b->load=true;
    return b;
}
static void names(Book *b,const duo_host *h) {
    Bytes msg=unpack(h,GAME "Mals/USen.Product.120.sarc.zs",4<<20);
    glossary(&b->names,entry(msg,"GameMsg/Name_World.msbt"));
    for (int i=0;i<WORLDS;i++) {
        char label[32];
        snprintf(label,sizeof label,"WorldNameOrigin%03d",i+1);
        const char *name=lookup(&b->names,tag(label));
        if (i==7) name="Bowser's Castle";
        if (*name) snprintf(b->titles[i],80,"%s",name);
        else snprintf(b->titles[i],80,"Map %d",i+1);
    }
    glossary(&b->names,entry(msg,"GameMsg/Name_CourseRemoveLineFeed.msbt"));
    free((void*)msg.p);
}
static void text(const duo_host *h,const char *key,const char *fmt,...) {
    char value[192];
    va_list args;
    va_start(args,fmt);
    vsnprintf(value,sizeof value,fmt,args);
    va_end(args);
    h->string(h->ctx,key,value);
}
static int next_course(Book *b,bool missing) {
    for (int j=1;j<=b->world.size;j++) {
        int i=(b->current+j)%b->world.size;
        Course *c=&b->world.course[i];
        if (missing ? c->coins && (b->progress.mask[c->slot]&7)!=7 : !b->progress.exits[c->slot]) return i;
    }
    return -1;
}
// Open on the first coin still to collect unless one was picked.
static void show_map(Book *b,int target) {
    unsigned mask=b->progress.mask[b->world.course[b->current].slot]&7;
    if (target<0 && mask!=7) while (mask>>++target&1) {}
    b->target=target<0?0:target;
    b->view=MAP;
}
static duo_bool action(void *instance,const char *key,int64_t payload) {
    Book *b=instance;
    if (b->load) return false;
    int n=b->world.size;
    if (!strcmp(key,"left") || !strcmp(key,"right")) {
        if (b->view==SHELF) return false;
        b->w=(b->w+WORLDS+(*key=='l'?-1:1))%WORLDS;
        b->load=true;
        if (b->view==MAP) b->view=CARD;
    } else if (!n) return false;
    else if (!strcmp(key,"prev") || !strcmp(key,"next")) {
        int step=*key=='p'?-1:1;
        if (b->view==LIST) {
            int pages=(n+ROWS-1)/ROWS;
            b->page=(b->page+pages+step)%pages;
        } else if (b->view==SHELF) {
            b->badge=(b->badge+BADGES+step)%BADGES;
        } else {
            b->current=(b->current+n+step)%n;
            b->view=CARD;
        }
    } else if (!strcmp(key,"index")) {
        b->view=b->view==LIST?CARD:LIST;
        b->page=b->current/ROWS;
    } else if (!strncmp(key,"pick",4) && b->view==LIST) {
        if (key[4]<'0' || key[4]>='0'+ROWS || key[5]) return false;
        int k=b->page*ROWS+key[4]-'0';
        if (k>=n) return false;
        b->current=k;
        b->view=CARD;
    } else if (!strcmp(key,"badges")) {
        b->view=b->view==SHELF?CARD:SHELF;
        int i=b->progress.listed?next_badge(&b->progress,-1):-1;
        if (b->view==SHELF && i>=0) b->badge=i;
    } else if (!strcmp(key,"badge")) {
        if (b->view!=SHELF || payload<0 || payload>=BADGES) return false;
        b->badge=payload;
    } else if (!strcmp(key,"find") && b->view==SHELF) {
        int i=b->progress.listed?next_badge(&b->progress,b->badge):-1;
        b->badge=i<0?0:i;
    } else if (!strcmp(key,"find")) {
        int i=b->valid?next_course(b,true):-1;
        if (i<0 && b->valid) i=next_course(b,false);
        b->current=i<0?0:i;
        b->view=CARD;
    } else if (!strcmp(key,"middle")) {
        if (b->view==MAP) b->view=CARD;
        else if (b->view==CARD && b->world.course[b->current].coins) show_map(b,-1);
        else return false;
    } else if (!strncmp(key,"coin",4)) {
        if (key[4]<'0' || key[4]>'2' || key[5] || b->view==LIST || b->view==SHELF || !b->world.course[b->current].coins) return false;
        show_map(b,key[4]-'0');
    } else return false;
    b->dirty=true;
    return true;
}
// Collected badges in colour, the others pale.
static void shelf(Book *b,const duo_host *h,bool open) {
    bool known=b->progress.listed;
    h->integer(h->ctx,"has",open && known && owned(&b->progress,b->badge));
    h->integer(h->ctx,"lacks",open && known && !owned(&b->progress,b->badge));
    for (int i=0;i<BADGES;i++) {
        char key[24];
        snprintf(key,sizeof key,"icon%d",i);
        text(h,key,"module:badge%02d.%d",i,!known || owned(&b->progress,i));
        snprintf(key,sizeof key,"at%d",i);
        h->integer(h->ctx,key,open && i==b->badge);
    }
    if (!open) return;
    int got=found(&b->progress);
    text(h,"world","Badges");
    if (known) text(h,"summary","Last save   ·   %d of %d badges found",got,BADGES);
    else text(h,"summary","Badge guide   ·   %d badges",BADGES);
    text(h,"middle","Badge %d of %d",b->badge+1,BADGES);
    text(h,"find",known && got<BADGES?"Next missing":"First badge");
    h->integer(h->ctx,"badge",b->badge);
}
static void render(Book *b,const duo_host *h) {
    int n=b->world.size, cleared=0;
    for (int i=0;i<n;i++) cleared+=b->progress.exits[b->world.course[i].slot]!=0;
    Course *c=&b->world.course[b->current];
    bool card=n && b->view==CARD;
    h->integer(h->ctx,"card",card);
    h->integer(h->ctx,"photo",card && c->photo);
    h->integer(h->ctx,"coins",card && c->coins);
    h->integer(h->ctx,"noCoins",card && !c->coins);
    h->integer(h->ctx,"seeds",card && c->seeds>0);
    h->integer(h->ctx,"plan",n && b->view==MAP);
    h->integer(h->ctx,"emptyState",!n);
    h->integer(h->ctx,"shelf",n && b->view==SHELF);
    h->integer(h->ctx,"worlds",!n || b->view!=SHELF);
    text(h,"world","%s",b->world.title);
    text(h,"empty","Course data unavailable");
    if (!n) text(h,"summary","Course notebook");
    else if (b->valid) text(h,"summary","Last save   ·   %d of %d courses cleared",cleared,n);
    else text(h,"summary","Course guide   ·   %d courses",n);
    text(h,"index",b->view==LIST?"Course card":"Course list");
    text(h,"find",!b->valid?"First course":next_course(b,true)>=0?"Missing coins":
         next_course(b,false)>=0?"Next uncleared":"First course");
    bool toggle=n && (b->view==MAP || (card && c->coins));
    h->integer(h->ctx,"interactive",n>0);
    h->integer(h->ctx,"toggle",toggle);
    h->integer(h->ctx,"pageInfo",n && !toggle);
    if (b->view==LIST) text(h,"middle","Page %d of %d",b->page+1,(n+ROWS-1)/ROWS);
    else if (!toggle) text(h,"middle","Course %d of %d",b->current+1,n);
    else text(h,"middle",b->view==MAP?"Back to card":"Coin map");
    for (int i=0;i<ROWS;i++) {
        int j=b->page*ROWS+i;
        char key[24];
        snprintf(key,sizeof key,"row%d",i);
        bool show=b->view==LIST && j<n;
        h->integer(h->ctx,key,show);
        if (!show) continue;
        Course *row=&b->world.course[j];
        snprintf(key,sizeof key,"name%d",i);
        text(h,key,"%s",row->name);
        snprintf(key,sizeof key,"state%d",i);
        if (b->valid && row->coins) text(h,key,"%d / 3  ›",__builtin_popcount(b->progress.mask[row->slot]&7));
        else text(h,key,"%s  ›",b->valid && b->progress.exits[row->slot]?"Cleared":"Open");
    }
    // The marks of the coin map must not stay behind on other views.
    if (!n || b->view!=MAP) {
        h->integer(h->ctx,"unplaced",0);
        for (int i=0;i<3;i++) {
            char key[24];
            snprintf(key,sizeof key,"target%d",i);
            h->integer(h->ctx,key,0);
        }
    }
    text(h,"badges",b->view==SHELF?"Course card":"Badges");
    shelf(b,h,n && b->view==SHELF);
    if (!n || b->view==LIST || b->view==SHELF) return;
    text(h,"title","%s",c->name);
    text(h,"preview","module:stage%d",c->id);
    text(h,"placeholder","%s",c->photo?"":"No preview");
    text(h,"rating","%d / %d%s%s",b->current+1,n,*c->rating?"    ·    ":"",c->rating);
    text(h,"status",!b->valid?"Guide":b->progress.exits[c->slot]?"Cleared":"Not cleared");
    text(h,"target",c->seeds?"%d available":"—",c->seeds);
    unsigned mask=b->progress.mask[c->slot]&7;
    text(h,"collected",!c->coins?"":b->valid?"%d / 3 collected":"3 available",__builtin_popcount(mask));
    if (b->view==MAP && b->mapped!=c->id) {
        find_coins(h,c->id,b->spots);
        b->mapped=c->id;
    }
    const char *file=b->spots[b->target].file;
    if (b->view==MAP) text(h,"plan_image",*file?"module:map%03d_%s.%d.%u":"",c->id,file,b->target,mask);
    h->integer(h->ctx,"unplaced",b->view==MAP && !*file);
    for (int i=0;i<3;i++) {
        char key[24];
        bool got=mask>>i&1;
        snprintf(key,sizeof key,"got%d",i);
        h->integer(h->ctx,key,c->coins && got);
        snprintf(key,sizeof key,"missing%d",i);
        h->integer(h->ctx,key,c->coins && !got);
        snprintf(key,sizeof key,"target%d",i);
        h->integer(h->ctx,key,b->view==MAP && b->target==i);
        snprintf(key,sizeof key,"coin%d",i);
        text(h,key,got?"Collected":b->valid?"Missing":"Coin %d",i+1);
        snprintf(key,sizeof key,"where%d",i);
        const char *area=b->spots[i].file;
        text(h,key,!*area?"No fixed place":!strcmp(area,"Main") || !strcmp(area,"Course")?"Main route":"Side area");
    }
}
static void sample(void *instance,const duo_host *h) {
    Book *b=instance;
    if (b->load) {
        if (!b->names.count) {
            if (b->tick++%30) return;
            if (!h->rom(h->ctx,GAME "Mals/USen.Product.120.sarc.zs",0,NULL,0)) {
                h->integer(h->ctx,"emptyState",1);
                text(h,"world","Course notebook");
                text(h,"empty","Waiting for the base game files");
                text(h,"summary","Requires a loader with program 0 support");
                return;
            }
            names(b,h);
        }
        memset(&b->world,0,sizeof b->world);
        load_world(&b->world,b->w,h,&b->names,b->titles[b->w]);
    }
    if (b->load || !(b->tick++%120)) {
        Progress p={0};
        bool valid=saved(b->w,&p);
        if (b->load || valid!=b->valid || memcmp(&b->progress,&p,sizeof p)) {
            // Show a badge that was just collected.
            if (b->progress.listed) for (int i=0;i<BADGES;i++)
                if (owned(&p,i) && !owned(&b->progress,i)) b->badge=i;
            b->valid=valid;
            b->progress=p;
            b->dirty=true;
        }
    }
    if (b->load) {
        b->current=0;
        if (b->valid) while (b->current+1<b->world.size && b->progress.exits[b->world.course[b->current].slot]) b->current++;
        b->page=b->current/ROWS;
        b->load=false;
    }
    if (b->dirty) { render(b,h); b->dirty=false; }
}
#ifdef __ANDROID__
typedef struct { void *dst; duo_pixels send; } Sink;
static void faded(void *dst,uint32_t w,uint32_t height,const uint8_t *rgba,size_t n) {
    Sink *sink=dst;
    uint8_t *copy=malloc(n);
    if (!copy) return;
    memcpy(copy,rgba,n);
    fade(copy,n);
    sink->send(sink->dst,w,height,copy,n);
    free(copy);
}
static bool badge(const duo_host *h,int i,bool got,void *dst,duo_pixels send) {
    char path[96];
    if (i<0 || i>=BADGES) return false;
    Sink sink={dst,send};
    if (!got) { dst=&sink; send=faded; }
    if (badges[i].icon) {
        snprintf(path,sizeof path,GAME "UI/Tex/Icon/IconBadge%s.bntx.zs",badges[i].icon);
        return picture_order(h,path,NULL,dst,send,false);
    }
    uint8_t *rgba=malloc(4*DRAWN*DRAWN);
    if (!rgba) return false;
    flower(rgba);
    send(dst,DRAWN,DRAWN,rgba,4*DRAWN*DRAWN);
    free(rgba);
    return true;
}
#endif
static duo_bool image(void *instance,const duo_host *h,const char *key,void *dst,duo_pixels send) {
#ifdef __ANDROID__
    int id,got;
    if (sscanf(key,"module:badge%2d.%1d",&id,&got)==2) return badge(h,id,got,dst,send);
    if (sscanf(key,"module:stage%3d",&id)==1 && id>0) {
        char path[96];
        thumbnail(path,sizeof path,id);
        return picture_order(h,path,NULL,dst,send,false);
    }
    if (!strcmp(key,"module:coin"))
        return picture_order(h,GAME "Layout/LBigRandomCoinIcon.Nin_NX_NVN.blarc.zs","IconCoinRandomBig",dst,send,false);
    if (!strcmp(key,"module:seed")) return picture_order(h,GAME "UI/Tex/Icon/IconWonderFlower00.bntx.zs",NULL,dst,send,false);
#endif
    int course,target;
    unsigned mask;
    char file[25];
    if (sscanf(key,"module:map%3d_%24[A-Za-z0-9_].%1d.%1u",&course,file,&target,&mask)==4)
        return course>0 && target<3 && course_map(h,course,file,target,mask,dst,send);
    if (strcmp(key,"module:sky")) return false;
    uint8_t *rgba=malloc(620*540*4);
    if (!rgba) return false;
    for (int y=0;y<540;y++) for (int x=0;x<620;x++) {
        int dx=x%36-18,dy=y%36-18;
        int dot=dx*dx+dy*dy<12?12:0;
        bool water=y>80+8*sinf(x*.049f);
        uint8_t *p=rgba+4*(y*620+x);
        p[0]=water?24+y/10+dot:4;
        p[1]=water?165+y/10+dot:115;
        p[2]=water?192+dot:136;
        p[3]=255;
    }
    send(dst,620,540,rgba,620*540*4);
    free(rgba);
    return true;
}
const duo_extensions *eden_dsmod_get_extensions(uint32_t version,uint64_t hash) {
    static const duo_extensions ext={.header={1,sizeof ext,DUO_EXT},.action=action,.image=image};
    return version==1 && hash==DUO_EXT?&ext:NULL;
}
const duo_module *eden_dsmod_get_module(uint32_t version,uint64_t hash) {
    static const duo_module mod={.version=1,.size=sizeof mod,.hash=DUO_ABI,.title=TITLE,
        .name="Course notebook",.required=DUO_ROM|DUO_IMAGES,.accept=accept,.create=create,.destroy=free,.sample=sample};
    return version==1 && hash==DUO_ABI?&mod:NULL;
}
