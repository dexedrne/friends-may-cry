#pragma once
#include <windows.h>
#include <xinput.h>

static inline XINPUT_GAMEPAD read_pad(void) {
    static DWORD(WINAPI * state)(DWORD, XINPUT_STATE *);
    if (!state) {
        const wchar_t *libs[] = {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"};
        for (unsigned i = 0; i < 3 && !state; ++i) {
            HMODULE lib = GetModuleHandleW(libs[i]);
            if (lib)
                state = (void *)GetProcAddress(lib, "XInputGetState");
        }
    }
    XINPUT_STATE pad;
    if (state)
        for (unsigned i = 0; i < 4; ++i)
            if (!state(i, &pad))
                return pad.Gamepad;
    return (XINPUT_GAMEPAD){0};
}
