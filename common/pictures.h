#pragma once
#include "archive.h"
#ifdef __ANDROID__
#include "astc.h"
#define BCDEC_IMPLEMENTATION
#include "../third_party/bcdec.h"

// The picture file of a layout archive, a model or a font. Some archives leave out the file names.
static Bytes pictures_in(Bytes file) {
    if (slice(file,0,4).p && !memcmp(file.p,"BNTX",4)) return file;
    if (slice(file,0,4).p && (!memcmp(file.p,"FRES",4) || !memcmp(file.p,"FFNT",4))) {
        for (size_t p=0;p+128<=file.n;p+=8) if (!memcmp(file.p+p,"BNTX",4)) return slice(file,p,file.n-p);
        return (Bytes){0};
    }
    Bytes found={0};
    const char *entry="";
    for (unsigned i=0;i<(word(file,26)&65535);i++) {
        Bytes b=member(file,i,&entry);
        if (!slice(b,0,4).p || memcmp(b.p,"BNTX",4)) continue;
        if (!found.p || !strcmp(entry,"timg/__Combined.bntx")) found=b;
    }
    return found;
}
// Find a picture by name, ignoring the sampler suffix after the caret, or take the first one.
// BC4 pictures are coverage masks and become white. The Switch 2 orders its texture blocks differently.
static uint8_t *decode_picture(Bytes b,const char *name,bool nvn2,unsigned *width,unsigned *height) {
    if (!slice(b,0,128).p || memcmp(b.p,"BNTX",4)) return NULL;
    for (unsigned p=0;p+128<=b.n;p+=8) {
        if (memcmp(b.p+p,"BRTI",4)) continue;
        const char *s=cstring(b,(size_t)word(b,p+96)+2);
        if (name && (strcspn(s,"^")!=strlen(name) || strncmp(s,name,strlen(name)))) continue;
        unsigned fmt=word(b,p+28)>>8,w=word(b,p+36),high=word(b,p+40);
        unsigned bytes=fmt==0x0b?4:fmt==0x1a || fmt==0x1d?8:fmt==0x1c || fmt==0x20 || fmt==0x2d?16:0,side=fmt==0x0b?1:4;
        if (!bytes || !w || !high || w>2048 || high>2048) return NULL;
        size_t off=word(b,word(b,p+112));
        unsigned th=word(b,p+52)&7,row=((w+side-1)/side)*bytes,rows=(high+side-1)/side;
        uint8_t *raw=malloc(row*rows),*rgba=NULL;
        if (!raw) return NULL;
        for (unsigned y=0;y<rows;y++) for (unsigned x=0;x<row;x+=bytes) {
            Bytes block=slice(b,off+nvn_bl_offset(x,y,0,row,rows,th,0,nvn2),bytes);
            if (!block.p) { free(raw); return NULL; }
            memcpy(raw+y*row+x,block.p,bytes);
        }
        *width=w;
        *height=high;
        if (side==1) return raw;
        if (fmt==0x2d) rgba=decode_astc(w,high,raw,row*rows);
        else if ((rgba=malloc(w*high*4))) {
            for (unsigned y=0;y<high;y+=4) for (unsigned x=0;x<w;x+=4) {
                uint8_t *block=raw+(y/4)*row+x/4*bytes,texel[64];
                if (fmt==0x1d) {
                    uint8_t mask[16];
                    bcdec_bc4(block,mask,4);
                    memset(texel,255,sizeof texel);
                    for (int i=0;i<16;i++) texel[4*i+3]=mask[i];
                } else if (fmt==0x1a) bcdec_bc1(block,texel,16);
                else if (fmt==0x1c) bcdec_bc3(block,texel,16);
                else bcdec_bc7(block,texel,16);
                for (unsigned j=0;j<4 && y+j<high;j++) memcpy(rgba+4*((y+j)*w+x),texel+16*j,4*(w-x<4?w-x:4));
            }
        }
        free(raw);
        return rgba;
    }
    return NULL;
}
static inline bool send_picture(uint8_t *rgba,unsigned w,unsigned height,void *dst,duo_pixels send) {
    if (!rgba) return false;
    send(dst,w,height,rgba,w*height*4);
    free(rgba);
    return true;
}
// Shared assets in a multi-program edition can still use the original order.
static inline bool picture_order(const duo_host *h,const char *path,const char *name,void *dst,duo_pixels send,bool nvn2) {
    Bytes file=unpack(h,path,16<<20);
    unsigned w=0,height=0;
    bool ok=send_picture(decode_picture(pictures_in(file),name,nvn2,&w,&height),w,height,dst,send);
    free((void*)file.p);
    return ok;
}
static inline bool picture(const duo_host *h,const char *path,const char *name,void *dst,duo_pixels send) {
    return picture_order(h,path,name,dst,send,true);
}
#endif
