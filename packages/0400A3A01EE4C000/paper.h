#pragma once
#include <math.h>

// Broad, overlapping washes behind the journal. Render once at half size.
static duo_bool paper(void *dst,duo_pixels send) {
    enum { W=620,H=540 };
    uint8_t *buf=malloc(W*H*4);
    if (!buf) return 0;
    for (int y=0;y<H;y++) for (int x=0;x<W;x++) {
        float u=x+6*sinf(y*.056f)+2*sinf((x+y)*.11f);
        float v=y+9*sinf(x*.041f)+3*sinf((x-y)*.09f);
        float lilac=expf(-((u-540)*(u-540)+(v-36)*(v-36))/65000);
        float pool=expf(-((u-44)*(u-44)+(v-408)*(v-408))/66000);
        float blush=expf(-((u-445)*(u-445)+(v-499)*(v-499))/35000);
        int grain=((x*317+y*253+x*y*3)%11)/3;
        uint8_t *p=buf+4*(y*W+x);
        p[0]=251-31*lilac-69*pool+grain;
        p[1]=244-41*lilac-11*pool-37*blush+grain;
        p[2]=221+24*lilac-10*blush+grain;
        p[3]=255;
    }
    send(dst,W,H,buf,W*H*4);
    free(buf);
    return 1;
}
