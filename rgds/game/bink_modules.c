/* The diagnostic executable has no TESV entry point. */
#include "rt_table.h"
#include "rt.h"
#include <string.h>
extern const FnEntry g_fn_table_bink[];
extern const unsigned g_fn_count_bink;
extern const FnEntry g_fn_table_d3dx9[], g_fn_table_x3da[];
extern const unsigned g_fn_count_d3dx9, g_fn_count_x3da;
const FnModule g_modules[] = {
    {"binkw32.dll", g_fn_table_bink, 0},
    {"d3dx9_42.dll", g_fn_table_d3dx9, 0},
    {"X3DAudio1_7.dll", g_fn_table_x3da, 0},
};
const unsigned g_nmodules = sizeof g_modules / sizeof g_modules[0];
unsigned rt_module_count(unsigned index) {
    const unsigned counts[] = {g_fn_count_bink, g_fn_count_d3dx9, g_fn_count_x3da};
    return index < g_nmodules ? counts[index] : 0;
}

void rgds_check_libraries(CPU *cpu) {
    uint32_t v=gmalloc(32), out=v+16;
    MF32(v)=3; MF32(v+4)=4; MF32(v+8)=0;
    uint32_t args[]={out,v};
    rt_invoke(cpu, rt_import("d3dx9_42.dll","D3DXVec3Normalize"),2,args);
    if (!(MF32(out)>.5999f && MF32(out)<.6001f && MF32(out+4)>.7999f &&
          MF32(out+4)<.8001f && MF32(out+8)==0))
        rt_fatal("D3DX vector normalization failed");
    LOG("PASS D3DXVec3Normalize %.4f %.4f %.4f", MF32(out),MF32(out+4),MF32(out+8));
    uint32_t handle=gmalloc(32);
    memset(MEM+handle,0,32);
    float speed=343.5f;
    uint32_t audio[]={3,0,handle};
    memcpy(&audio[1],&speed,sizeof speed);
    rt_invoke(cpu,rt_import("X3DAudio1_7.dll","X3DAudioInitialize"),3,audio);
    if (M32(handle)!=3) rt_fatal("X3DAudio speaker mask mismatch (%x)",M32(handle));
    LOG("PASS X3DAudioInitialize mask=%u",M32(handle));
}
