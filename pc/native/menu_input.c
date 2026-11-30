#define WIN32_LEAN_AND_MEAN
#include "controller.h"
#include <stdio.h>

/* 0 Shift (save point menu), 1 F2 (settings on the title), 2 F7 (cycle the title screen, like R3), 3 F1 (guide) */
int menu_key(int title) { return GetAsyncKeyState(title == 3 ? VK_F1 : title == 2 ? VK_F7 : title ? VK_F2 : VK_SHIFT) < 0; }

unsigned menu_buttons(void) { return read_pad().wButtons; }
void menu_pad_text(char *text, size_t cap, int row) {
    XINPUT_GAMEPAD pad = read_pad();
    if (!row)
        snprintf(text, cap, "Buttons %04X  LT %u  RT %u", pad.wButtons, pad.bLeftTrigger, pad.bRightTrigger);
    else if (row == 1)
        snprintf(text, cap, "Left %d / %d", pad.sThumbLX, pad.sThumbLY);
    else
        snprintf(text, cap, "Right %d / %d", pad.sThumbRX, pad.sThumbRY);
}
