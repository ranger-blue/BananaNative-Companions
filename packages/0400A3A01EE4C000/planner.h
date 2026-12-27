#pragma once
#include <ctype.h>
#include "requirements.h"

static int contains(const char *title,const char *q) {
    if (!*q) return 1;
    for (;*title;title++) if (!strncasecmp(title,q,strlen(q))) return 1;
    return 0;
}
// A recipe may list the same item more than once.
static int craftable(const uint8_t *r,const int *have) {
    for (int i=0;i<6;i++) {
        if (!r[26+i]) continue;
        unsigned id=half(r+4+2*i);
        if (!id || id>=6000) return 0;
        int need=0;
        for (int k=0;k<=i;k++) if (half(r+4+2*k)==id) need+=r[26+k];
        if (need>have[id]) return 0;
    }
    return 1;
}
static void supplies(Journal *j) {
    memset(j->have,0,sizeof j->have);
    for (int i=0;i<j->count[INVENTORY];i++) {
        Row r=j->rows[INVENTORY][i];
        if (r.id<6000) j->have[r.id]+=r.count;
    }
    for (int i=0;i<BOXES*100;i++) {
        uint8_t *v=j->snapshot.boxes+i*5;
        unsigned id=half(v)&8191;
        if (!id || id>=6000 || !v[4]) continue;
        j->have[id]+=v[4];
        if (contains(name_for(j,INVENTORY,id),j->query))
            j->rows[BOX][j->count[BOX]++]=(Row){id,(i/100+1)*256+v[4]};
    }
    for (int i=1;i<j->recipes.rows;i++) {
        uint8_t *r=j->recipes.bytes+64+i*44;
        int id=half(r+18);
        if (!id || !r[33] || !*name_for(j,INVENTORY,id) || !r[26]) continue;
        if (j->all!=2 && !(j->common[0x406e9e + i*6+4]&2)) continue;
        if (j->all==1 && !craftable(r,j->have)) continue;
        j->recipe_ids[j->count[CRAFT]]=i;
        j->rows[CRAFT][j->count[CRAFT]++]=(Row){id,r[33]};
    }
}
static const Requirement *parts(const char *title) {
    char key[100]={0};
    unsigned k=0;
    for (const unsigned char *p=(const unsigned char *)title; *p && k<sizeof key-1;p++) {
        if (isalnum(*p)) key[k++]=tolower(*p);
        if (*p==195 && p[1]==169) key[k++]='e';
    }
    for (unsigned i=0;i<sizeof builds/sizeof *builds;i++)
        if (!strcmp(key,builds[i].key)) return builds[i].parts;
    return NULL;
}
// Match a plan's piece to item names. "Bed" stands for every item that ends in that
// word, so each item keeps a key for its whole name and for each shorter ending.
static uint32_t name_key(const char *s,size_t n) {
    uint32_t h=2166136261u,last=h;
    char c=0;
    for (size_t i=0;i<n;i++) {
        uint8_t b=s[i];
        if (b==0xc3 && i+1<n && (uint8_t)s[i+1]==0xa9) { b='e'; i++; }
        else if (b>127 || b=='\'' || b=='-' || b=='(' || b==')') continue;
        last=h;
        c=tolower(b);
        h=(h^(uint8_t)c)*16777619u;
    }
    return c=='s'?last:h;
}
static int seat(const char *s) {
    static const char *ends[]={"seat","chair","stool","sofa","bench"};
    for (int i=0;i<5;i++) {
        size_t n=strlen(s),m=strlen(ends[i]);
        if (n>=m && !strcasecmp(s+n-m,ends[i])) return 1;
    }
    return 0;
}
static void index_items(Journal *j) {
    for (int i=1;i<j->items.rows && i<6000;i++) {
        const char *s=name_for(j,INVENTORY,i),*word=s;
        for (int k=0;k<4 && *word;k++) {
            j->key_of[i][k]=name_key(word,strlen(word));
            word+=strcspn(word," ");
            while (*word==' ') word++;
        }
        j->seat[i]=seat(s);
    }
}
// Pieces in the bag and the area's boxes, or -1 for something that is not an item.
// *item receives one matching item for the recipe lookup.
static int owned(const Journal *j,const char *label,int *item) {
    size_t n=strcspn(label,"(/");
    while (n && label[n-1]==' ') n--;
    int any=!strncasecmp(label,"Seat",4) || !strcasecmp(label,"Wide seat"),total=0,found=0;
    uint32_t key=name_key(label,n);
    if (!strcasecmp(label,"Large table")) key=name_key("table",5);
    for (int i=1;i<6000;i++) {
        const uint32_t *keys=j->key_of[i];
        if (any?!j->seat[i]:keys[0]!=key && keys[1]!=key && keys[2]!=key && keys[3]!=key) continue;
        if (!found || (!j->have[*item] && j->have[i])) *item=i;
        found=1;
        total+=j->have[i];
    }
    return found?total:-1;
}
static int scenery(const char *label) {
    static const char *words[]={"water","location","tree","field"};
    for (int i=0;i<4;i++) if (contains(label,words[i])) return 1;
    return 0;
}
// 2 with everything in the bag, 1 with a known recipe, 0 otherwise.
static int obtainable(const Journal *j,int item) {
    int best=0;
    for (int i=1;i<j->recipes.rows;i++) {
        const uint8_t *r=j->recipes.bytes+64+i*44;
        if (half(r+18)!=item || !r[33] || !(j->common[0x406e9e + i*6+4]&2)) continue;
        if (craftable(r,j->have)) return 2;
        best=1;
    }
    return best;
}
// Every piece that is an item is at hand. Plants, water and trees are left to the player.
static int buildable(const Journal *j,const char *title) {
    const Requirement *r=parts(title);
    int items=0,item=0;
    for (int i=0;r && i<6 && r[i].need;i++) {
        int n=owned(j,r[i].label,&item);
        if (n<0?!scenery(r[i].label):n<r[i].need) return 0;
        items+=n>=0;
    }
    return items>0;
}
// The game day starts at 5:00.
static time_t morning(time_t now) {
    struct tm t;
    if (!localtime_r(&now,&t)) return 0;
    if (t.tm_hour>=5) t.tm_mday++;
    t.tm_hour=5; t.tm_min=t.tm_sec=0; t.tm_isdst=-1;
    return mktime(&t);
}
static int plan_action(Journal *j,const char *name,int64_t arg) {
    if (!strcmp(name,"letter") && arg>=0 && arg<=27) {
        size_t n=strlen(j->query);
        if (arg==27) j->query[0]=0;
        else if (arg==26 && n) j->query[n-1]=0;
        else if (arg<26 && n<sizeof j->query-1) j->query[n]='A'+arg,j->query[n+1]=0;
        j->page[BOX]=0;
    } else if (!strcmp(name,"all")) { j->all=(j->all+1)%3; j->page[CRAFT]=0; }
    else if (!strcmp(name,"dex")) { j->full_dex=(j->full_dex+1)%4; j->page[HABITAT]=0; }
    else if (!strcmp(name,"recipe") || !strcmp(name,"build")) {
        int tab=!strcmp(name,"recipe")?CRAFT:HABITAT;
        if (arg<0 || arg>=per_page[tab]) return 0;
        int index=j->page[tab]*per_page[tab]+arg;
        if (index>=j->count[tab]) return 0;
        if (tab==CRAFT) { j->recipe=j->recipe_ids[index]; j->batches=1; }
        else j->build=j->rows[tab][index].id;
    } else if (!strcmp(name,"batch") && (arg==-1 || arg==1)) {
        if (j->batches+arg>=1 && j->batches+arg<=99) j->batches+=arg;
    } else if (!strcmp(name,"check") && arg>=0 && arg<6) {
        const Requirement *r=parts(name_for(j,HABITAT,j->build));
        if (!r || !r[arg].need) return 0;
        uint8_t *done=&j->done[j->build][arg];
        *done=(*done+1)%(r[arg].need+1);
    } else if (!strcmp(name,"task") && arg>=0 && arg<TASKS) j->tasks^=1<<arg;
    else if (!strcmp(name,"timer") && arg>=0 && arg<12) {
        // The game's own building times: a quarter hour, an hour or the next morning.
        time_t now=time(NULL);
        j->due[arg/4]=(time_t[]){0,now+900,now+3600,morning(now)}[arg%4];
    } else return 0;
    return 1;
}
static void reminders(Journal *j,const duo_host *h) {
    time_t now=time(NULL);
    if (now==j->clock && !j->dirty) return;
    j->clock=now;
    time_t next=morning(now);
    if (next!=j->day) {
        if (j->day) j->tasks=0;
        j->day=next;
    }
    char key[32];
    int ready=0;
    for (int i=0;i<3;i++) {
        snprintf(key,sizeof key,"clock%d",i);
        long left=j->due[i]-now;
        if (!j->due[i]) text(h,key,"Not set");
        else if (left<=0) { text(h,key,"Ready"); ready++; }
        else text(h,key,"%02ld:%02ld:%02ld",left/3600,left/60%60,left%60);
    }
    int done=__builtin_popcount(j->tasks);
    if (ready) text(h,"today","%d build%s ready",ready,ready>1?"s":"");
    else text(h,"today","Today   %d / %d",done,TASKS);
    for (int i=0;i<TASKS;i++) {
        snprintf(key,sizeof key,"task%d",i);
        h->integer(h->ctx,key,j->tasks>>i&1);
    }
}
static void plans(Journal *j,const duo_host *h) {
    text(h,"query",*j->query?"Find   %s":"Find an item",j->query);
    text(h,"all",j->all==1?"Can make now":j->all==2?"All recipes":"Known recipes");
    text(h,"statusStorage","Area %02d   /   Last save",j->area);
    text(h,"statusRecipes","Bag + area %02d boxes",j->area);
    const uint8_t *r=j->recipe?j->recipes.bytes+64+j->recipe*44:NULL;
    const char *title=j->build?name_for(j,HABITAT,j->build):"Choose a habitat";
    const Requirement *req=parts(title);
    text(h,"planName","%c%s",toupper((uint8_t)*title),title+!!*title);
    h->integer(h->ctx,"planned",j->build>0);
    text(h,"planHint","%s",!j->build?"Tap a habitat in the Dex to plan it":req?"Tap a piece after placing it":"Use the Habitat Dex clue for this layout");
    title=r?name_for(j,INVENTORY,half(r+18)):"Choose a recipe";
    text(h,"craftName","%c%s",toupper((uint8_t)*title),title+!!*title);
    text(h,"quantity",r?"Batches %d   /   Makes %d":"Batch size",j->batches,r?r[33]*j->batches:0);
    int missing=0, remaining=0;
    for (int i=0;i<6;i++) {
        char key[32];
        snprintf(key,sizeof key,"showPart%d",i);
        h->integer(h->ctx,key,req && req[i].need);
        snprintf(key,sizeof key,"showIngredient%d",i);
        h->integer(h->ctx,key,r && r[26+i]);
        snprintf(key,sizeof key,"ingredient%d",i);
        if (r && r[26+i]) {
            int id=half(r+4+i*2), have=id<6000?j->have[id]:0, need=r[26+i]*j->batches;
            const char *label=name_for(j,INVENTORY,id);
            text(h,key,"%s   %d / %d",*label?label:"Special material",have,need);
            if (have<need) missing+=need-have;
        } else text(h,key,"");
        snprintf(key,sizeof key,"part%d",i);
        text(h,key,"%s",req && req[i].need?req[i].label:"");
        snprintf(key,sizeof key,"enough%d",i);
        h->integer(h->ctx,key,0);
        if (!req || !req[i].need) continue;
        int done=j->done[j->build][i],item=0,have=owned(j,req[i].label,&item);
        remaining+=req[i].need-done;
        snprintf(key,sizeof key,"count%d",i);
        text(h,key,"%d / %d",done,req[i].need);
        snprintf(key,sizeof key,"placed%d",i);
        h->integer(h->ctx,key,done==req[i].need);
        snprintf(key,sizeof key,"own%d",i);
        int make=have>=0 && have<req[i].need-done?obtainable(j,item):0;
        if (have<0) text(h,key,"%s",scenery(req[i].label)?"In the area":"Check your items");
        else if (make) text(h,key,"%d owned   /   %s",have,make==2?"can craft":"recipe known");
        else text(h,key,"%d owned",have);
        snprintf(key,sizeof key,"enough%d",i);
        h->integer(h->ctx,key,have<0?scenery(req[i].label):have>=req[i].need-done);
    }
    text(h,"missing",!r?"":missing?"Need %d more":"Materials ready",missing);
    text(h,"remaining",!req?"":remaining?"%d pieces left":"Checklist complete",remaining);
}
