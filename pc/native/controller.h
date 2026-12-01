#pragma once
#include <windows.h>
#include <xinput.h>

static inline int game_window_focused(void){
    DWORD process=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&process);
    return process==GetCurrentProcessId();
}

static inline char keyboard_direction(void){
    for(const char *key="WASD";*key;key++)
        if(GetAsyncKeyState(*key)<0) return *key;
    return '.';
}

static inline void practice_keyboard(XINPUT_GAMEPAD *pad){
    char dir=keyboard_direction();
    if(dir!='.'){
        pad->sThumbLX=32767*((dir=='D')-(dir=='A'));
        pad->sThumbLY=32767*((dir=='W')-(dir=='S'));
    }
    if(GetAsyncKeyState(VK_RETURN)<0) pad->wButtons|=XINPUT_GAMEPAD_B;
    if(GetAsyncKeyState(VK_SPACE)<0) pad->wButtons|=XINPUT_GAMEPAD_A;
    if(GetAsyncKeyState('Q')<0) pad->wButtons|=XINPUT_GAMEPAD_Y;
    if(GetAsyncKeyState('R')<0) pad->wButtons|=XINPUT_GAMEPAD_RIGHT_THUMB;
    if(GetAsyncKeyState(VK_RSHIFT)<0) pad->wButtons|=XINPUT_GAMEPAD_X;
    if(GetAsyncKeyState(VK_LSHIFT)<0) pad->wButtons|=XINPUT_GAMEPAD_LEFT_SHOULDER;
    if(GetAsyncKeyState(VK_LCONTROL)<0) pad->bLeftTrigger=255;
    if(GetAsyncKeyState(VK_RCONTROL)<0) pad->bRightTrigger=255;
}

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
