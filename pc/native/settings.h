#pragma once
#include <stddef.h>
#include <stdint.h>
extern const wchar_t *rmc_folder;
int settings_store(const char *section, const char *key, int value);
int rmc_player_weapon_allowed(void);
int rmc_player_blocks_drive(void);
int rmc_versus_axel_chakrams(void);
int rmc_practice_active(void);
int rmc_legacy_practice_damage(void);
uintptr_t mp_pc_axel_air_link_row(uintptr_t source,uintptr_t row);
uintptr_t mp_pc_roxas_aerial_row(uintptr_t source,uintptr_t row);
uintptr_t mp_pc_roxas_aerial_contact(uintptr_t row);
int mp_pc_roxas_aerial_copy(uintptr_t row);
void mp_pc_item_heal(uintptr_t sheet,int amount);
void settings_plan(void);
void cheats_frame(void);
void cheats_refresh(void);
void menu_encode(unsigned char *dst, const char *src);
const unsigned char *names_display(int id, const unsigned char *src);
void names_refresh(void);
/* logo.c: the title screens 0 Roxas May Cry, 1 Xion Knows Best, 2 Axel Won't Cry */
int title_screen(void);
int title_screen_available(int screen);
int title_screen_next(int screen);
int title_screen_cycle(void);

int title_prepared_rows(void);
int title_has_extras(void);
int title_screen_select(int screen);
