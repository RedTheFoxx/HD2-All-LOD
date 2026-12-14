#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(void*) == 4, "x86 only");
static HMODULE self;
static LONG started;
static WCHAR journal[MAX_PATH];
typedef unsigned (__fastcall *Selector)(BYTE *, const float *);
static Selector selectLOD;

static const float *lodScale;
static volatile LONG seen, confirmed;

static BOOL logLine(const char *msg, BOOL reset){
    HANDLE f=CreateFileW(journal,FILE_APPEND_DATA | (reset ? GENERIC_WRITE : 0),
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,
        reset ? CREATE_ALWAYS : OPEN_ALWAYS,0,NULL);
    if(f==INVALID_HANDLE_VALUE) return FALSE;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[384];
    int len=snprintf(line,sizeof line,"%04u-%02u-%02u %02u:%02u:%02u  %s\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,msg);
    DWORD written=0;
    BOOL ok=len>0 && len<(int)sizeof line &&
        WriteFile(f,line,(DWORD)len,&written,NULL) && written==(DWORD)len;
    CloseHandle(f);
    return ok;
}
static void report(const char *msg){logLine(msg,FALSE);}
static void once(volatile LONG *flag,const char *msg){
    if(!*flag && !InterlockedCompareExchange(flag,1,0) && !logLine(msg,FALSE))
        InterlockedExchange(flag,0);
}

static BOOL matches(HMODULE module){
    static const BYTE expected[32]={
        0x12,0xc6,0x1e,0xed,0x2a,0xec,0x0c,0x45,0x70,0x0a,0xd0,0xa5,0xdd,0xfd,0x7c,0xbb,
        0x3c,0xbf,0x0e,0xa1,0x5e,0xc6,0x7d,0xe1,0x55,0x79,0x0b,0xb2,0x4e,0x77,0x56,0xee};
    WCHAR path[MAX_PATH];
    DWORD n=GetModuleFileNameW(module,path,MAX_PATH);
    if(!n || n>=MAX_PATH) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(f==INVALID_HANDLE_VALUE) return FALSE;
    HCRYPTPROV provider=0;
    HCRYPTHASH hash=0;
    BYTE buf[8192],digest[32];
    DWORD len=sizeof digest;
    BOOL ok=FALSE;
    if(CryptAcquireContextW(&provider,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
       CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)){
        while(ReadFile(f,buf,sizeof buf,&n,NULL)){
            if(!n){
                ok=CryptGetHashParam(hash,HP_HASHVAL,digest,&len,0) &&
                   len==sizeof digest && !memcmp(expected,digest,len);
                break;
            }
            if(!CryptHashData(hash,buf,n,0)) break;
        }
    }
    if(hash) CryptDestroyHash(hash);
    if(provider) CryptReleaseContext(provider,0);
    CloseHandle(f);
    return ok;
}

// LS3DF passes the visual in ECX and a squared distance pointer in EDX.
// Keep the original selector's material handling and cached level updates.
static unsigned __fastcall nearLOD(BYTE *visual,const float *distance2){
    static const float zero=0;
    BYTE *mesh=*(BYTE **)(visual+0x1e0);
    if(mesh && *(DWORD *)(mesh+0x44)>1){
        BYTE *first=*(BYTE **)(mesh+0x48);
        if(first && *(DWORD *)(first+0x54) && *(DWORD *)(first+0x5c)){
            if(confirmed) return selectLOD(visual,&zero);
            // Compare against the first native threshold without running
            // the stateful engine selector twice. Exclude material overrides.
            double scale=(double)*lodScale * *(float *)(visual+0xfc);
            double limit=*(float *)(first+0x60);
            BOOL farEnough=scale>0 && limit>0 && *distance2>limit*scale*scale &&
                !(*(DWORD *)(visual+0x1d0)&0x10);
            unsigned level=selectLOD(visual,&zero);
            once(&seen,"[RENDU] Premier maillage cible detecte.");
            if(farEnough && level==0 && *(DWORD *)(visual+0x1e4)==0)
                once(&confirmed,"[OK] LOD 0 maintenu au-dela du premier seuil de distance.");
            return level;
        }
    }
    return selectLOD(visual,distance2);
}

__declspec(dllexport) void __cdecl InitializeASI(void){
    if(InterlockedExchange(&started,1)) return;
    WCHAR host[MAX_PATH];
    DWORD n=GetModuleFileNameW(NULL,host,MAX_PATH);
    if(!n || n>=MAX_PATH) return;
    WCHAR *name=wcsrchr(host,L'\\');
    if(!name || (_wcsicmp(name+1,L"HD2_SabreSquadron.exe") && _wcsicmp(name+1,L"hd2.exe"))) return;
    n=GetModuleFileNameW(self,journal,MAX_PATH);
    if(n<4 || n>=MAX_PATH) return;
    wcscpy(journal+n-4,L".log");
    logLine("[CHARGE] HD2.CharacterLOD 2.0",TRUE);
    HMODULE engine=GetModuleHandleW(L"LS3DF.dll");
    if(!engine || !matches(engine)){report("[INACTIF] LS3DF.dll absente ou empreinte SHA256 incompatible.");return;}
    BYTE *base=(BYTE *)engine;
    static const DWORD sites[]={0x7aa1,0x2989e,0x35d0e,0x36b2e,0x5354e};
    DWORD old[ARRAYSIZE(sites)],tmp;
    if(memcmp(base+0x5eb90,"\x83\xec\x08\x53\x8b\xd9",6)){
        report("[INACTIF] Selecteur incompatible.");return;
    }
    // Validate all calls and acquire all pages before changing any code.
    for(unsigned i=0;i<ARRAYSIZE(sites);i++){
        BYTE *site=base+sites[i];
        uint32_t offset;
        memcpy(&offset,site+1,4);
        if(site[0]!=0xe8 || offset!=0x5eb90-sites[i]-5){
            report("[INACTIF] Appel incompatible ou deja modifie.");return;
        }
    }
    lodScale=(const float *)(base+0xd1234);
    selectLOD=(Selector)(base+0x5eb90);
    unsigned count=0;
    for(;count<ARRAYSIZE(sites);count++){
        if(!VirtualProtect(base+sites[count],5,PAGE_EXECUTE_READWRITE,&old[count])) break;
    }
    BOOL ready=count==ARRAYSIZE(sites),ok=TRUE;
    if(ready){
        for(unsigned i=0;i<count;i++){
            BYTE *site=base+sites[i];
            uint32_t delta=(uintptr_t)nearLOD-(uintptr_t)(site+5);
            memcpy(site+1,&delta,4);
            if(!FlushInstructionCache(GetCurrentProcess(),site,5)) ok=FALSE;
        }
    }
    while(count){
        --count;
        if(!VirtualProtect(base+sites[count],5,old[count],&tmp)) ok=FALSE;
    }
    if(!ok) report("[ATTENTION] Erreur de protection memoire ou de cache.");
    report(ready ? "[ACTIF] 5/5 appels modifies, tous types de maillages." :
                   "[INACTIF] Echec de VirtualProtect.");
}

BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID unused){
    (void)unused;
    if(reason==DLL_PROCESS_ATTACH) self=module;
    return TRUE;
}
