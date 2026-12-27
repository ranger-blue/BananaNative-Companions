// Pictures from the game files at run time: the kingdom maps with their Moons, and the icons of the menu fonts.
#pragma once
enum { SIDE=1024 };
// The colour of the Power Moons in every kingdom, in the order of the game's world list.
#define GOLD 0xffc928
static const uint32_t moon_tone[WORLDS]={GOLD,GOLD,0x9cde4e,0x306cf6,0xea84b4,GOLD,GOLD,0xe49066,0xb484f6,0xf09c36,0x66d2cc,GOLD,0xde5454,0xead87e,GOLD,GOLD,GOLD};
static const uint8_t plain[2][3]={{0xff,0xff,0xff},{0x55,0x5b,0x6b}},
                     stone[2][3]={{0xc3,0xc9,0xd4},{0x55,0x5b,0x6b}};

static void load_sheet(Sheet *s,const duo_host *h,const char *font,int cw,int ch) {
    if (s->p) return;
    Bytes arc=unpack(h,"LocalizedData/USen/LayoutData/FontData.szs",24<<20);
    unsigned w=0,high=0;
    s->p=decode_picture(pictures_in(find_member(arc,font)),NULL,false,&w,&high);
    s->w=w; s->h=high; s->cell[0]=cw; s->cell[1]=ch;
    free((void *)arc.p);
}
static const uint8_t *cell_at(const Sheet *s,int glyph,int x,int y) {
    int across=s->w/(s->cell[0]+1);
    int px=1+glyph%across*(s->cell[0]+1)+x,py=1+glyph/across*(s->cell[1]+1)+y;
    if (x<0 || y<0 || x>=s->cell[0] || y>=s->cell[1] || px>=s->w || py>=s->h) return NULL;
    return s->p+4*((s->h-1-py)*s->w+px);
}
// The icon font holds coverage: the rim at one half, the body above it.
static void stamp(uint8_t *to,int tw,int th,const Sheet *s,int glyph,float cx,float cy,float size,const uint8_t tone[2][3]) {
    if (!s->p) return;
    float k=s->cell[0]/size;
    int steps=k>1?(int)ceilf(k):1;
    for (int y=cy-size/2-1;y<=cy+size/2+1;y++) for (int x=cx-size/2-1;x<=cx+size/2+1;x++) {
        if (x<0 || y<0 || x>=tw || y>=th) continue;
        int sum=0;
        for (int j=0;j<steps;j++) for (int i=0;i<steps;i++) {
            const uint8_t *t=cell_at(s,glyph,(x+(i+.5f)/steps-cx+size/2)*k,(y+(j+.5f)/steps-cy+size/2)*k);
            if (t) sum+=t[3];
        }
        int v=sum/(steps*steps),a=v>=128?255:v*2,body=v>=128?(v-128)*2:0;
        uint8_t *p=to+4*(y*tw+x);
        int keep=p[3]*(255-a)/255;
        if (!a) continue;
        for (int c=0;c<3;c++) p[c]=((tone[1][c]*(255-body)+tone[0][c]*body)/255*a+p[c]*keep)/(a+keep);
        p[3]=a+keep;
    }
}
static int moon_glyph(int world) { return world==PEACH?16:22; }   // Power Stars in the Mushroom Kingdom
static void draw_moon(uint8_t *to,int w,int h,const Sheet *s,int world,int state,float cx,float cy,float size) {
    uint32_t c=moon_tone[world];
    const uint8_t body[3]={c>>16,c>>8,c},own[2][3]={{body[0],body[1],body[2]},{body[0]*.42f,body[1]*.36f,body[2]*.36f}};
    stamp(to,w,h,s,moon_glyph(world),cx,cy,size,state==1?own:state==2?stone:plain);
}

// The map picture is seen straight from above. Its matrix is stored beside it.
static bool load_map(Board *r,const duo_host *h) {
    Map *m=&r->map;
    const World *w=r->atlas.world+r->world;
    char name[64],plan[72];
    free(m->pixels);
    *m=(Map){.world=-1};
    Bytes arc=unpack(h,"ObjectData/Texture2dMap.szs",96<<20);
    // Some kingdoms look different during a chapter of the story.
    const char *stage=!strcmp(w->name,"Attack")?"BossRaid":w->name;
    snprintf(name,sizeof name,"%sWorldHomeStage%d",stage,r->save.scenario[r->world]);
    snprintf(plan,sizeof plan,"%s.byml",name);
    Bytes b=find_member(arc,plan);
    if (!b.p) {
        snprintf(name,sizeof name,"%sWorldHomeStage",stage);
        snprintf(plan,sizeof plan,"%s.byml",name);
        b=find_member(arc,plan);
    }
    size_t matrix=field(b,by_root(b),"ViewProjMatrix",BY_LIST);
    bool ok=by_count(b,matrix)==16;
    for (int i=0;ok && i<8;i++) {
        uint32_t v=by_item(b,matrix,i,BY_FLOAT);
        memcpy(m->view+i,&v,4);
    }
    unsigned wide=0,high=0;
    uint8_t *full=ok?decode_picture(pictures_in(find_member(arc,"Texture2dMap.bfres")),name,false,&wide,&high):NULL;
    free((void *)arc.p);
    if (full && wide==2*SIDE && high==2*SIDE && (m->pixels=malloc(4*SIDE*SIDE))) {
        for (int y=0;y<SIDE;y++) for (int x=0;x<SIDE;x++) for (int c=0;c<4;c++) {
            const uint8_t *p=full+4*(2*y*2*SIDE+2*x)+c;
            m->pixels[4*(y*SIDE+x)+c]=(p[0]+p[4]+p[8*SIDE]+p[8*SIDE+4]+2)/4;
        }
        m->world=r->world;
        m->scenario=r->save.scenario[r->world];
    }
    free(full);
    return m->world>=0;
}
static duo_bool image(void *instance,const duo_host *h,const char *key,void *target,duo_pixels send) {
    Board *r=instance;
    int a,b,used=0;
    if (strncmp(key,"module:",7)) return 0;
    key+=7;
    if (sscanf(key,"map_%d_%d%n",&a,&b,&used)==2 && !key[used] && a==r->world) {
        if ((r->map.world!=a || r->map.scenario!=r->save.scenario[a]) && !load_map(r,h)) return 0;
        load_sheet(&r->icons,h,"IconFont80.bffnt",76,77);
        uint8_t *p=malloc(4*SIDE*SIDE);
        if (!p) return 0;
        memcpy(p,r->map.pixels,4*SIDE*SIDE);
        place_moons(r);
        r->fresh=true;
        // What is still missing lies on top.
        for (int got=1;got>=0;got--) for (int i=0;i<r->atlas.world[a].moons;i++) {
            const Moon *m=r->atlas.world[a].moon+i;
            if (!r->map.shown[i] || has(&r->save,m)!=got) continue;
            draw_moon(p,SIDE,SIDE,&r->icons,a,look_of(r,a,m),r->map.spot[i].x*SIDE,r->map.spot[i].y*SIDE,m->flags&GRAND?58:42);
        }
        return send_picture(p,SIDE,SIDE,target,send);
    }
    if (sscanf(key,"moon_%d_%d%n",&a,&b,&used)==2 && !key[used] && a>=0 && a<WORLDS && b>=0 && b<3) {
        load_sheet(&r->icons,h,"IconFont80.bffnt",76,77);
        uint8_t *p=calloc(4,80*80);
        if (p) draw_moon(p,80,80,&r->icons,a,b,40,40,76);
        return send_picture(p,80,80,target,send);
    }
    if (sscanf(key,"icon_%d%n",&a,&used)==1 && !key[used] && a>=0 && a<80) {
        load_sheet(&r->pictures,h,"PictureFont80.bffnt",96,114);
        uint8_t *p=r->pictures.p?calloc(4,96*114):NULL;
        for (int y=0;p && y<114;y++) for (int x=0;x<96;x++) {
            const uint8_t *t=cell_at(&r->pictures,a,x,y);
            if (t) memcpy(p+4*(y*96+x),t,4);
        }
        return send_picture(p,96,114,target,send);
    }
    return 0;
}
