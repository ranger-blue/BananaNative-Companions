// Committed 3.0.0 game data. Never open the host's working save or any backup.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <sys/stat.h>
#include <zlib.h>
#include "duo_abi.h"

enum { COMMON=0x47baa5, BAG=0x479aa2, HOMES=0x79824, HABITATS=0x430030,
       STAGE=0x83ffdb8, CHUNKS=0x5907f2, GRID=0x23ffedc };
static unsigned half(const uint8_t *p) { return p[0] | p[1]<<8; }
static unsigned word(const uint8_t *p) { return half(p) | (unsigned)half(p+2)<<16; }
static float real(const uint8_t *p) { float f; memcpy(&f,p,4); return f; }

static int path_for(char path[1024], int area) {
    const char *root=getenv("DM_SAVE");
    if (!root || !*root || area<0 || area>99) return 0;
    int n=area ? snprintf(path,1024,"%s/G00/STGDAT%02d.BIN",root,area)
               : snprintf(path,1024,"%s/G00/CMNDAT.BIN",root);
    return n>0 && n<1024;
}

enum { NO_SAVE, OLDER, NEWER, SUPPORTED };
static int version(const uint8_t *head,int area) {
    if (word(head)!=0x31227687) return NO_SAVE;
    unsigned found=word(head+4),want=area?0x0300025d:0x02000258;
    return found==want?SUPPORTED:found<want?OLDER:NEWER;
}
// The game converts an older save the next time it saves.
static int save_state(void) {
    char path[1024];
    uint8_t head[8];
    FILE *f=path_for(path,0)?fopen(path,"rb"):NULL;
    int state=f && fread(head,1,8,f)==8?version(head,0):NO_SAVE;
    if (f) fclose(f);
    return state;
}

static uint8_t *saved(int area, unsigned need) {
    char path[1024];
    if (!path_for(path,area)) return NULL;
    FILE *f=fopen(path,"rb");
    if (!f) return NULL;
    uint8_t head[0x130], *data=NULL;
    unsigned n=area?0x124:0x130;
    if (fread(head,1,n,f)!=n || version(head,area)!=SUPPORTED) goto done;
    uint8_t buf[32768];
    z_stream z={0};
    if (inflateInit(&z)!=Z_OK) goto done;
    data=malloc(need);
    z.next_out=data; z.avail_out=need;
    int r=Z_OK;
    while (data && r==Z_OK && z.avail_out) {
        z.next_in=buf; z.avail_in=fread(buf,1,sizeof buf,f);
        if (!z.avail_in) break;
        r=inflate(&z,Z_NO_FLUSH);
    }
    if (z.avail_out || (need==COMMON ? r!=Z_STREAM_END : (r!=Z_OK && r!=Z_STREAM_END))) {
        free(data); data=NULL;
    }
    inflateEnd(&z);
done:
    fclose(f);
    return data;
}
