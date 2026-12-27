#pragma once
enum { ATLAS_W=48*9, ATLAS_H=48*8 };
static void cell(void *dst,uint32_t w,uint32_t h,const uint8_t *rgba,size_t n) {
    uint8_t *out=dst;
    for (unsigned y=0;y<48;y++) for (unsigned x=0;x<48;x++) {
        uint8_t *q=out+4*(y*ATLAS_W+x);
        float d=hypotf(x-23.5f,y-23.5f);
        if (d>=24) continue;
        memcpy(q,d>21?"\x15\x3f\x3d\xff":"\xff\xf5\xd8\xff",4);
        if (x<6 || y<6 || x>=42 || y>=42) continue;
        const uint8_t *p=rgba+4*((y-6)*h/36*w+(x-6)*w/36);
        if (p[3]>120) memcpy(q,p,4);
    }
}
static int atlas(Journal *j,const duo_host *h,void *dst,duo_pixels send) {
    uint8_t *pixels=calloc(ATLAS_W*ATLAS_H,4);
    if (!pixels) return 0;
    symbol(0,pixels,cell);
    memset(j->slot,0,sizeof j->slot);
    for (int i=0;i<j->count[RESIDENT] && i<64;i++) {
        int id=j->rows[RESIDENT][i].id;
        char key[64];
        picture(j,id,key,sizeof key);
        int slot=i+1;
        if (icon(&j->art,h,key,pixels+4*48*(slot%9+ATLAS_W*(slot/9)),cell)) j->slot[id]=slot+1;
    }
    send(dst,ATLAS_W,ATLAS_H,pixels,ATLAS_W*ATLAS_H*4);
    free(pixels);
    return 1;
}
