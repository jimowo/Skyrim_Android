// Optional 4x presentation. Only the presentation worker accesses this history.
#include <arm_neon.h>
static int intermediate(Slot *s){
    static uint32_t history[2][W*H];
    static int valid;
    static int offsets[H/16][W/16];
    if(!frames || s->render_ms<48 || s->render_ms>220){
        valid=0;
        return 1;
    }
    uint32_t *a=history[(frames+1)%2],*b=history[frames%2];
    for(int y=0;y<H;y++) memcpy(b+y*W,s->map+y*s->pitch,W*4);
    if(!valid){valid=1; return 1;}

    // Compare a 4x4 grid of green samples per tile. Reject scene cuts.
    int diff=0;
    for(int y=2;y<H;y+=4) for(int x=2;x<W;x+=4){
        int i=y*W+x;
        diff+=abs((int)((a[i]>>8)&255)-(int)((b[i]>>8)&255));
    }
    if(!diff || diff>36*(W*H/16)) return 1;
    for(int y=16;y<H-16;y+=16) for(int x=16;x<W-16;x+=16){
        int best=300,offset=0;
        for(int v=-2;v<=2;v++) for(int u=-2;u<=2;u++){
            int d=v*W+u,score=6*(abs(u)+abs(v));
            for(int j=2;j<16;j+=4) for(int i=2;i<16;i+=4){
                int k=(y+j)*W+x+i;
                score+=abs((int)((a[k-2*d]>>8)&255)-(int)((b[k+2*d]>>8)&255));
            }
            if(score<best){best=score; offset=d;}
        }
        offsets[y/16][x/16]=offset;
    }
    for(int t=1;t<=3;t++){
        Slot *out=&slots[2+(t&1)];
        for(int y=0;y<H;y++) for(int x=0;x<W;x+=16){
            int d=offsets[y/16][x/16];
            for(int i=x;i<x+16;i+=4){
                int k=y*W+i;
                uint8x16_t p=vld1q_u8((uint8_t*)(a+k-t*d));
                uint8x16_t q=vld1q_u8((uint8_t*)(b+k+(4-t)*d));
                uint8x16_t mid=vrhaddq_u8(p,q);
                if(t!=2) mid=vrhaddq_u8(mid,t==1?p:q);
                vst1q_u8((uint8_t*)out->map+y*out->pitch+4*i,mid);
            }
        }
        CHECK(display(out));
        generated++;
    }
    return 1;
}
