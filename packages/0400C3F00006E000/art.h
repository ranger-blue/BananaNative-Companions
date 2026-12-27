#pragma once
#include "../../common/astc.h"

// The device reads the original BNTX image at run time, with the same NVN2
// block order as the presenter. Both supported formats use 4x4 blocks.
static uint8_t *texture(Bytes b, const Course *c, bool bc1) {
    unsigned w=c->width, height=c->height, bytes=bc1?8:16;
    if (!b.p || b.n<128 || memcmp(b.p,"BNTX",4)) return NULL;
    size_t p=0;
    while (p+128<=b.n) {
        if (!memcmp(b.p+p,"BRTI",4) && word(b,p+28)>>8==(bc1?0x1a:0x2d) &&
            word(b,p+36)==w && word(b,p+40)==height) break;
        p+=8;
    }
    if (p+128>b.n) return NULL;
    size_t off=word(b,word(b,p+112));
    unsigned th=word(b,p+52)&7, row=((w+3)/4)*bytes, rows=(height+3)/4;
    size_t size=row*rows;
    uint8_t *linear=malloc(size);
    if (!linear) return NULL;
    for (unsigned y=0;y<rows;++y) for (unsigned u=0;u<row;u+=bytes) {
        size_t a=off+nvn_bl_offset(u,y,0,row,rows,th,0,1);
        if (!slice(b,a,bytes).p) { free(linear); return NULL; }
        memcpy(linear+y*row+u,b.p+a,bytes);
    }
    if (!bc1) {
        uint8_t *rgba=decode_astc(w,height,linear,size);
        free(linear);
        return rgba;
    }
    uint8_t *rgba=malloc(w*height*4);
    if (rgba) for (unsigned y=0;y<rows;++y) for (unsigned u=0;u<row;u+=8) {
        uint8_t *block=linear+y*row+u;
        uint16_t color[2];
        memcpy(color,block,4);
        uint8_t palette[4][3];
        for (int i=0;i<2;++i) {
            palette[i][0]=(color[i]>>11)*255/31;
            palette[i][1]=((color[i]>>5)&63)*255/63;
            palette[i][2]=(color[i]&31)*255/31;
        }
        for (int j=0;j<3;++j) {
            int a=palette[0][j], d=palette[1][j];
            palette[2][j]=color[0]>color[1]?(2*a+d)/3:(a+d)/2;
            palette[3][j]=color[0]>color[1]?(a+2*d)/3:0;
        }
        for (unsigned j=0;j<4 && y*4+j<height;++j) for (unsigned i=0;i<4 && u/2+i<w;++i) {
            uint8_t *pixel=rgba+4*((y*4+j)*w+u/2+i);
            memcpy(pixel,palette[(block[4+j]>>(2*i))&3],3);
            pixel[3]=255;
        }
    }
    free(linear);
    return rgba;
}

static duo_bool artwork(const duo_host *h, bool bg, void *target, duo_pixels send) {
    Bytes arc=unpack(h,bg?"Layout/NowLoading_04.Nin_Ounce_NVN2.blarc.zs":
                          "Layout/DemoTitleLogo_00.Nin_Ounce_NVN2.blarc.zs",4<<20);
    Course c={.width=bg?1250:1578,.height=bg?1250:749};
    uint8_t *pixels=NULL;
    for (unsigned i=0;i<(word(arc,26)&65535);++i) {
        const char *name="";
        Bytes b=member(arc,i,&name);
        if (strcmp(name,"timg/__Combined.bntx")) continue;
        pixels=texture(b,&c,bg);
        break;
    }
    free((void *)arc.p);
    if (!pixels) return 0;
    send(target,c.width,c.height,pixels,c.width*c.height*4);
    free(pixels);
    return 1;
}

static uint8_t *track(const duo_host *h, const Course *c) {
    char path[180];
    snprintf(path,sizeof path,"Layout/MiniMap_%s.Nin_Ounce_NVN2.bntx.zs",c->id);
    Bytes b=unpack(h,path,8<<20);
    uint8_t *pixels=texture(b,c,false), *result;
    free((void *)b.p);
    if (!pixels) return NULL;
    unsigned w=c->width, height=c->height, side=w>height?w:height;
    result=calloc(side*side,4);
    if (!result) { free(pixels); return NULL; }
    for (unsigned y=0;y<height;++y) for (unsigned x=0;x<w;++x) {
        unsigned a=x+(side-w)/2, d=y+(side-height)/2;
        uint8_t *dst=result+4*(c->rotate?(side-1-a)*side+d:d*side+a);
        const uint8_t *src=pixels+4*(y*w+x);
        dst[0]=10; dst[1]=65+src[0]/3; dst[2]=109+src[0]/2; dst[3]=src[3];
    }

    free(pixels);
    return result;
}
