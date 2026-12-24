#include <SDL2/SDL.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <csignal>
#include <d3d9.h>
extern "C" int rgds_finish();
extern "C" int rgds_open();
extern "C" void rgds_observe(int (*cb)(const char *,unsigned,unsigned));
static unsigned changed,prev;
static int check_pixels(const char *map,unsigned pitch,unsigned frame){
    uint32_t hash=2166136261u, bg=*(const uint32_t*)map & 0xffffff;
    int pixels=0;
    for(int y=0;y<480;y+=8)for(int x=0;x<640;x+=8){
        uint32_t rgb=*(const uint32_t*)(map+y*pitch+x*4)&0xffffff;
        pixels+=rgb!=bg;
        hash=(hash^rgb)*16777619u;
    }
    if(frame<3 || frame%15==0)
        printf("frame=%u background=%06x nonbg=%d/4800 hash=%08x\n",frame,bg,pixels,hash);
    if(frame && prev!=hash)changed++;
    prev=hash;
    return (bg==0x0a1226 || bg==0) && pixels>250 && pixels<4200;
}
static volatile sig_atomic_t stopped;
static void quit(int) { stopped=1; }
#define D9(x) do { HRESULT hr=(x); if(FAILED(hr)){fprintf(stderr,"%s failed: %08x\n",#x,(unsigned)hr);return 1;} } while(0)
struct Vertex {float x,y,z,rhw; uint32_t color;};
static void geometry(Vertex *out,float t) {
    // D3D9 pre-transformed vertices. Depth testing resolves all six faces.
    Vertex corners[8];
    float a=t*1.35f+.55f,b=.48f+.32f*sinf(t*.87f);
    for(int i=0;i<8;i++) {
        float x=(i&1)?1:-1,y=(i&2)?1:-1,z=(i&4)?1:-1;
        float X=x*cosf(a)-z*sinf(a),Z=x*sinf(a)+z*cosf(a);
        float Y=y*cosf(b)-Z*sinf(b),w=5+y*sinf(b)+Z*cosf(b);
        corners[i]={320+523*X/w,240+523*Y/w,1-1/w,1/w,0};
    }
    const int faces[][4]={{0,1,3,2},{4,5,7,6},{0,2,6,4},{1,3,7,5},{0,1,5,4},{2,3,7,6}};
    const uint32_t colors[]={0xff13cede,0xff995bff,0xffff4367,0xffff9740,0xffffdb56,0xff21da89};
    const int indices[]={0,1,2,0,2,3};
    for(int i=0;i<6;i++) for(int j:indices) {
        *out=corners[faces[i][j]];
        out++->color=colors[i];
    }
}
int main(int argc,char**argv) {
    setbuf(stdout,nullptr);
    const bool test=argc==2 && !strcmp(argv[1],"--offscreen");
    if(test) setenv("RGDS_OFFSCREEN","1",1); else unsetenv("RGDS_OFFSCREEN");
    signal(SIGTERM,quit); signal(SIGINT,quit);
    rgds_observe(check_pixels);
    if(!rgds_open())return 1;
    setenv("SDL_VIDEODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)) {puts(SDL_GetError());return 1;}
    SDL_Window *win=SDL_CreateWindow("Cube",0,0,640,480,SDL_WINDOW_HIDDEN);
    if(!win){puts(SDL_GetError());return 1;}
    SDL_GameController *pad=nullptr;
    for(int i=0;i<SDL_NumJoysticks() && !pad;i++) pad=SDL_GameControllerOpen(i);
    auto d=Direct3DCreate9(D3D_SDK_VERSION);
    if(!d || !d->GetAdapterCount()){puts("No D3D9 adapter");return 1;}
    D3DPRESENT_PARAMETERS pp={};
    pp.Windowed=TRUE; pp.hDeviceWindow=(HWND)win;
    pp.BackBufferWidth=640; pp.BackBufferHeight=480; pp.BackBufferCount=1;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8; pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.EnableAutoDepthStencil=TRUE; pp.AutoDepthStencilFormat=D3DFMT_D24S8;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9 *dev=nullptr;
    D9(d->CreateDevice(0,D3DDEVTYPE_HAL,(HWND)win,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&dev));
    puts("D3D9 HAL created, 640x480 D24S8");
    auto reset_state=[&]() -> int {
        D9(dev->SetRenderState(D3DRS_LIGHTING,FALSE));
        D9(dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE));
        D9(dev->SetRenderState(D3DRS_ZENABLE,TRUE));
        D9(dev->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE));
        D9(dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
        D9(dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE));
        return 0;
    };
    if(reset_state())return 1;
    unsigned start=SDL_GetTicks(),frames=0;
    while(!stopped) {
        unsigned ms=SDL_GetTicks()-start;
        if(test?frames>=60:ms>=15000) break;
        if(test && (frames==15 || frames==30 || frames==45)){
            pp.BackBufferWidth=frames==15?480:640;
            pp.BackBufferHeight=frames==45?480:360;
            D9(dev->Reset(&pp));
            if(reset_state())return 1;
        }
        SDL_PumpEvents();
        if(pad && SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_START) &&
           SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_BACK))break;
        Vertex v[36]; geometry(v,test?frames*.045f:ms*.001f);
        for(auto &point:v){
            point.x=(point.x-320)*pp.BackBufferHeight/480.f+pp.BackBufferWidth*.5f;
            point.y*=pp.BackBufferHeight/480.f;
        }
        D9(dev->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff0a1226,1,0));
        D9(dev->BeginScene());
        D9(dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST,12,v,sizeof(Vertex)));
        D9(dev->EndScene());
        D9(dev->Present(nullptr,nullptr,nullptr,nullptr));
        frames++;
    }
    unsigned elapsed=SDL_GetTicks()-start;
    printf("frames=%u elapsed=%ums FPS=%.2f\n",frames,elapsed,1000.*frames/(elapsed?elapsed:1));
    printf("changed=%u\n",changed);
    int pass=rgds_finish() && changed>5;
    dev->Release(); d->Release();
    if(pad) SDL_GameControllerClose(pad);
    SDL_DestroyWindow(win); SDL_Quit();
    return pass?0:2;
}
