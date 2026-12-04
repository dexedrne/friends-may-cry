#pragma once
#include <stddef.h>
#include <stdint.h>
enum { LOOK_KAIRI=5 };
void look_plan(void);
void look_frame(void);
void look_party_frame(void);
const char *look_request(int target,int save);
const char *look_reason(int save);
void look_reset(void);
void look_sora_guest_weapon(int active);
void look_blades_new(void);
void look_blades_snapshot(const unsigned char *save,int load);
int look_current(void);
int look_available(int target);
void look_save_open(void);
void look_shopface(char *path,size_t cap);
/* The Axel look's weapon: the chakram set is installed; the setting (0 Keyblade, 1 Chakrams); change it (NULL, or why not). */
int look_weapon_ready(void);
int look_weapon(void);
void look_refresh_weapon(void);
int look_axel_arena_chakrams_ready(void);
int look_axel_motion_owned(uint64_t bank);
int look_kairi_full_combo_owned(uint64_t bank);
int look_friends_blade_playing(uint64_t actor);
int look_xion_combo_bound(uint64_t actor);
const char *look_weapon_set(int value,int save);
int look_dds_game_format(const unsigned char *b,size_t n);   /* see look.c */
