/* Linux host loader fixture. Supply the Steam image as data, never execute game code. */
#include "neverland.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned char *image;
static int protections, pins;
static const char *setting;
DWORD WINAPI GetEnvironmentVariableA(const char *key,char *out,DWORD len) {
    assert(!strcmp(key,"KHNMC_FLIGHT_SPEED"));
    return (DWORD)snprintf(out,len,"%s",setting);
}
HMODULE WINAPI GetModuleHandleW(LPCWSTR name) { assert(!name); return (HMODULE)image; }
BOOL WINAPI VirtualProtect(void *addr,SIZE_T len,DWORD prot,DWORD *old) {
    assert(addr==image+0x5cc000 && len==8192);
    *old = prot==PAGE_READWRITE ? PAGE_READONLY : PAGE_READWRITE;
    protections++;
    return TRUE;
}
BOOL WINAPI GetModuleHandleExW(DWORD flags,LPCWSTR addr,HMODULE *module) {
    assert(flags==(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN));
    *module=(HMODULE)addr;
    pins++;
    return TRUE;
}
FARPROC WINAPI GetProcAddress(HMODULE module,LPCSTR name) {
    (void)module; (void)name;
    return NULL;
}

int main(int argc,char **argv) {
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");
    assert(f);
    image=calloc(1,0x2c2b000);
    assert(image && fread(image,1,4096,f)==4096);
    IMAGE_NT_HEADERS64 *nt=(void *)(image+((IMAGE_DOS_HEADER *)image)->e_lfanew);
    assert(nt->OptionalHeader.SizeOfImage==0x2c2b000);
    IMAGE_SECTION_HEADER *sec=IMAGE_FIRST_SECTION(nt);
    for (unsigned i=0;i<nt->FileHeader.NumberOfSections;i++) {
        assert(sec[i].VirtualAddress+sec[i].SizeOfRawData<=nt->OptionalHeader.SizeOfImage);
        assert(fseek(f,sec[i].PointerToRawData,SEEK_SET)==0);
        assert(fread(image+sec[i].VirtualAddress,1,sec[i].SizeOfRawData,f)==sec[i].SizeOfRawData);
    }
    fclose(f);
    for (unsigned i=0;i<sizeof slots/sizeof *slots;i++) {
        uintptr_t *p=(void *)(image+slots[i].slot);
        assert(*p==nt->OptionalHeader.ImageBase+slots[i].original);
        *p=(uintptr_t)image+slots[i].original;
    }
    setting="off";
    assert(DllMain(NULL,DLL_PROCESS_ATTACH,NULL) && !pins && !protections);
    setting="normal";
    nt->FileHeader.TimeDateStamp++;
    assert(!DllMain(NULL,DLL_PROCESS_ATTACH,NULL) && !protections);
    nt->FileHeader.TimeDateStamp--;
    uintptr_t *last=(void *)(image+slots[7].slot);
    (*last)++;
    assert(!DllMain(NULL,DLL_PROCESS_ATTACH,NULL) && !pins && !protections);
    (*last)--;
    assert(DllMain(NULL,DLL_PROCESS_ATTACH,NULL) && pins==1 && protections==2);
    for (unsigned i=0;i<sizeof slots/sizeof *slots;i++)
        assert(*(movement_fn *)(image+slots[i].slot)==slots[i].replacement);
    puts("Steam PE: eight relocated movement slots installed. Disabled, wrong build and occupied slot leave the table intact.");
    free(image);
}
