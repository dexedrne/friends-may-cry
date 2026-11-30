#include "controller.h"
#include <stdint.h>
#include "flight.h"

typedef float *(*movement_fn)(void *,float *,void *,float);
static unsigned char *game;
static int speed;

static float *movement(void *action, float *out, unsigned char *actor, float dt, unsigned rva) {
    float *result = ((movement_fn)(game+rva))(action,out,actor,dt);
    unsigned place = *(uint16_t *)(game+0x717008);
    if ((place & 255)!=10 || place>>8>5 || actor!=*(void **)(game+0x2a11100) || game[0x9006b0])
        return result;
    XINPUT_GAMEPAD input = read_pad();
    if ((input.wButtons & 0xc0)!=0x40) return result;
    struct flight_pad pad = {input.wButtons,input.bLeftTrigger,input.bRightTrigger,input.sThumbLX,input.sThumbLY};
    unsigned index = *(unsigned *)(game+0xac1838);
    if (index>=16) return result;
    float *cam = (float *)(game+(game[0xac183c]?0xac1020:0xac1b50)+128*index);
    int motion = flight_move(place,speed,pad,cam[22]-cam[18],cam[24]-cam[20],dt,result);
    if (motion && (*(unsigned *)(actor+0x18c)&4))
        ((void (*)(void *,int,float,float))(game+0x3c6dc0))(actor+0x158,motion,20,0);
    return result;
}
#define MOVE(id) static float *move_##id(void *a,float *v,void *p,float dt) { \
    return movement(a,v,p,dt,0x##id); }
MOVE(422350)
MOVE(3cb360)
MOVE(423650)
MOVE(423920)
MOVE(424530)

#define SLOT(at,id) {0x##at,0x##id,move_##id}
static const struct { unsigned slot, original; movement_fn replacement; } slots[] = {
    SLOT(5ccef8,422350), SLOT(5ccfa8,422350), SLOT(5ccf50,3cb360),
    SLOT(5cd000,3cb360), SLOT(5cd270,3cb360), SLOT(5cdc30,423920),
    SLOT(5cdbd8,423650), SLOT(5cde48,424530)
};
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason!=DLL_PROCESS_ATTACH) return TRUE;
    char option[16]={0};
    DWORD n=GetEnvironmentVariableA("KHNMC_FLIGHT_SPEED",option,sizeof option);
    speed=flight_speed(n && n<sizeof option ? option : NULL);
    if (!speed) return TRUE;
    game=(unsigned char *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos=(void *)game;
    IMAGE_NT_HEADERS64 *nt=(void *)(game+dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp!=0x669e384a || nt->OptionalHeader.SizeOfImage!=0x2c2b000) return FALSE;
    for (unsigned i=0;i<sizeof slots/sizeof *slots;i++)
        if (*(void **)(game+slots[i].slot)!=game+slots[i].original) return FALSE;
    DWORD old, ignored;
    void *page=game+0x5cc000;
    if (!VirtualProtect(page,8192,PAGE_READWRITE,&old)) return FALSE;
    HMODULE pinned;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                            (LPCWSTR)module,&pinned)) {
        VirtualProtect(page,8192,old,&ignored);
        return FALSE;
    }
    for (unsigned i=0;i<sizeof slots/sizeof *slots;i++)
        InterlockedExchangePointer((void *volatile *)(game+slots[i].slot),(void *)slots[i].replacement);
    VirtualProtect(page,8192,old,&ignored);
    return TRUE;
}
