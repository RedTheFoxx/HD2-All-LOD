#ifdef NDEBUG
#undef NDEBUG
#endif
// Run only in a separate test folder with LS3DF.dll and the ASI.
// Build as hd2.exe to test the plugin host check.
#include <windows.h>
#include <stdio.h>
#include <assert.h>
typedef unsigned(__fastcall *Selector)(BYTE *, const float *);
static BYTE visual[0x300], mesh[128], levels[3][128];
int main(int argc, char **argv) {
    BYTE *base = (BYTE *)LoadLibraryExA("LS3DF.dll", NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!base) {
        printf("engine error %lu\n", GetLastError());
        return 2;
    }
    HMODULE plugin = LoadLibraryA("HD2.CharacterLOD.asi");
    if (!plugin) {
        printf("plugin error %lu\n", GetLastError());
        return 3;
    }
    void(__cdecl * init)(void) = (void *)GetProcAddress(plugin, "InitializeASI");
    assert(init);
    const DWORD sites[] = {0x7aa1, 0x2989e, 0x35d0e, 0x36b2e, 0x5354e};
    if (argc > 1 && !strcmp(argv[1], "conflict")) {
        DWORD old;
        BYTE *last = base + sites[4];
        assert(VirtualProtect(last, 5, PAGE_EXECUTE_READWRITE, &old));
        last[0] = 0x90;
        init();
        for (int i = 0; i < 4; i++)
            assert(sites[i] + 5 + *(DWORD *)(base + sites[i] + 1) == 0x5eb90);
        assert(last[0] == 0x90);
        puts("PASS conflict");
        return 0;
    }
    Selector original = (Selector)(base + 0x5eb90);
    init();
    init();
    for (unsigned j = 0; j < 5; j++) {
        BYTE *site = base + sites[j];
        printf("RVA %lx\n", sites[j]);
        Selector patched = (Selector)(site + 5 + *(int *)(site + 1));
        assert(patched != original);
        *(float *)(base + 0xd1234) = 1;
        *(float *)(visual + 0xfc) = 1;
        *(BYTE **)(visual + 0x1e0) = mesh;
        *(DWORD *)(mesh + 0x44) = 3;
        for (int i = 0; i < 3; i++) {
            *(BYTE **)(mesh + 0x48 + 4 * i) = levels[i];
            *(float *)(levels[i] + 0x60) = i == 2 ? 0.f : 100.f * (i + 1) * (i + 1);
            *(DWORD *)(levels[i] + 0x54) = 1;
            *(DWORD *)(levels[i] + 0x5c) = 1;
        }
        for (int t = 0; t < 16; t++) {
            *(WORD *)(visual + 0xfa) = t;
            for (int i = 0; i < 3; i++) {
                float d = (5 + 10 * i) * (5 + 10 * i);
                unsigned before = original(visual, &d), after = patched(visual, &d);
                printf("type %d distance^2 %.0f: %u -> %u\n", t, d, before, after);
                assert(before == (unsigned)i && after == 0);
                assert(*(DWORD *)(visual + 0x1e4) == after && d == (5 + 10 * i) * (5 + 10 * i));
            }
        }
        *(WORD *)(visual + 0xfa) = 2;
        float far2 = 900;
        *(DWORD *)(mesh + 0x44) = 1;
        assert(patched(visual, &far2) == original(visual, &far2));
        *(DWORD *)(mesh + 0x44) = 3;
        *(DWORD *)(levels[0] + 0x54) = 0;
        assert(patched(visual, &far2) == 2);
        *(DWORD *)(levels[0] + 0x54) = 1;
        *(DWORD *)(levels[0] + 0x5c) = 0;
        assert(patched(visual, &far2) == 2);
        *(DWORD *)(levels[0] + 0x5c) = 1;
        *(BYTE **)(mesh + 0x48) = NULL;
        assert(patched(visual, &far2) == 2);
    }
    puts("PASS");
    return 0;
}
