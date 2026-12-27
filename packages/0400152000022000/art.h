#pragma once
// Pictures come from the game files at run time. One archive stays open while a page fills up.
static Bytes shelf(Race *r,const duo_host *h,const char *archive,const char *name) {
    r->shelf.idle=0;
    if (strcmp(r->shelf.key,name)) {
        free((void *)r->shelf.file.p);
        snprintf(r->shelf.key,sizeof r->shelf.key,"%s",name);
        r->shelf.file=unpack_member(h,archive,name,16<<20);
    }
    return pictures_in(r->shelf.file);
}
// Trophies and parts you do not have yet are drawn as a flat shape.
static void outline(uint8_t *p,unsigned w,unsigned high) {
    for (uint8_t *end=p+4*w*high;p && p<end;p+=4) {
        p[0]=0xa6; p[1]=0xb9; p[2]=0xd8;
    }
}
static void load_track(Race *r,const duo_host *h) {
    char path[96];
    unsigned w=0,high=0;
    snprintf(path,sizeof path,"Course/%s/course_maptexture.bntx",courses[r->course-FIRST_COURSE].folder);
    Bytes file=unpack(h,path,4<<20);
    free(r->track.pixels);
    r->track=(Track){.pixels=decode_picture(file,NULL,false,&w,&high)};
    r->track.size=w;
    if (w!=high) { free(r->track.pixels); r->track=(Track){0}; }
    frame_track(&r->track);
    free((void *)file.p);
}
static duo_bool image(void *instance,const duo_host *h,const char *key,void *target,duo_pixels send) {
    static const char *const common="UI/cmn/common.sarc",*const menu="UI/cmn/menu.sarc",*const race="UI/cmn/race.sarc";
    Race *r=instance;
    char name[96];
    unsigned w=0,high=0;
    int a,b,c,used=0;
    uint8_t *p=NULL;
    if (strncmp(key,"module:",7)) return 0;
    key+=7;
    if (!strcmp(key,"logo")) p=decode_picture(shelf(r,h,menu,"mn_TitleScene_00.szs"),"TitleLogoDX_00",false,&w,&high);
    else if (!strcmp(key,"coin")) p=decode_picture(shelf(r,h,race,"rc_L_LapCoin_00.szs"),"ym_Coin_00",false,&w,&high);
    else if (sscanf(key,"track_%d_%d%n",&a,&b,&used)==2 && !key[used] && a==r->course && r->track.pixels) {
        const Track *t=&r->track;
        w=high=t->side;
        p=calloc(w*high,4);
        for (int y=0;p && y<t->side;y++) for (int x=0;x<t->side;x++) {
            int from=(b?t->side-1-x:x)+t->left,row=y+t->top;   // Mirror races flip the map
            if (from>=0 && row>=0 && from<t->size && row<t->size) memcpy(p+4*(y*t->side+x),t->pixels+4*(row*t->size+from),4);
        }
    } else if (sscanf(key,"course_%d%n",&a,&used)==1 && !key[used] && a>=FIRST_COURSE && a<=LAST_COURSE) {
        snprintf(name,sizeof name,"UI/cmn/menu/ym_CoursePict_%s_00^u.bntx",courses[a-FIRST_COURSE].picture);
        Bytes file=unpack(h,name,4<<20);
        p=decode_picture(file,NULL,false,&w,&high);
        free((void *)file.p);
    } else if (sscanf(key,"cup_%d_%d%n",&a,&b,&used)==2 && !key[used] && a>=0 && a<CUPS && b>=0 && b<4) {
        static const char *const metal[]={"Silver","Copper","Silver","Gold"};
        snprintf(name,sizeof name,"%s_%s_00",cups[a].trophy,metal[b]);
        p=decode_picture(shelf(r,h,menu,"mn_L_Trophy_00.szs"),name,false,&w,&high);
        if (!b) outline(p,w,high);
    } else if (sscanf(key,"star_%d%n",&a,&used)==1 && !key[used] && a>0 && a<4) {
        snprintf(name,sizeof name,"ym_RankStar_%02d",a);
        p=decode_picture(shelf(r,h,menu,"mn_L_Trophy_00.szs"),name,false,&w,&high);
    } else if (sscanf(key,"face_%d_%d%n",&a,&b,&used)==2 && !key[used] && a>=0 && a<(int)(sizeof drivers/sizeof *drivers)) {
        const Driver *d=drivers+a;
        Bytes file=shelf(r,h,common,"cm_L_CharaIcon_00.szs");
        if (d->looks) snprintf(name,sizeof name,"tc_MapChara_%s%02d",d->asset,b>=0 && b<d->looks?b:0);
        else snprintf(name,sizeof name,"tc_MapChara_%s",d->asset);
        if (*d->asset) p=decode_picture(file,name,false,&w,&high);
    } else if (!strncmp(key,"item_",5)) {
        snprintf(name,sizeof name,"tc_Item_%s",key+5);
        p=decode_picture(shelf(r,h,race,"rc_L_ItemBox_00.szs"),name,false,&w,&high);
    } else if (sscanf(key,"part_%d_%d_%d%n",&a,&b,&c,&used)==3 && !key[used] && a>=0 && a<3 && b>=0 && b<part_count[a]) {
        const char *part=part_names[a][b].asset;
        // Parts that come in several colours have a file of their own.
        if (strlen(part)>5) {
            snprintf(name,sizeof name,"UI/cmn/menu/tc_KP_%s^l.bntx",part);
            Bytes file=unpack(h,name,4<<20);
            p=decode_picture(file,NULL,false,&w,&high);
            free((void *)file.p);
        } else {
            snprintf(name,sizeof name,"tc_KP_%s",part);
            p=decode_picture(shelf(r,h,menu,"mn_L_KartParts_00.szs"),name,false,&w,&high);
        }
        if (!c) outline(p,w,high);
    }
    return send_picture(p,w,high,target,send);
}
