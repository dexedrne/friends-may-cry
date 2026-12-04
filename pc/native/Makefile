# Fixed link timestamp so the DLL is byte-for-byte reproducible (lld reads SOURCE_DATE_EPOCH).
export SOURCE_DATE_EPOCH ?= 1795491610
KH_EXE ?= kh2fm.exe
EDITION ?= friends
ifeq ($(EDITION),roxas)
BUILD := run-native-roxas
else ifeq ($(EDITION),friends)
BUILD := run-native
else
$(error EDITION must be friends or roxas)
endif
DLL := $(BUILD)/rmc-native.dll
SITES := $(wildcard *.sites)
SRC := coop_guest.c settings.c menu_input.c names.c look.c campaign.c campaign_actor.c logo.c cheats.c native.c debug.c config.c gameplay.c difficulty.c heapflight.c tweaks.c $(filter-out %_test.c,$(wildcard tweaks_*.c))
MINGW ?= x86_64-w64-mingw32-gcc
WINE_DEV ?= /usr
CFLAGS_WIN := -std=gnu11 -O2 -Wall -Wextra -fno-strict-aliasing -I$(BUILD) -MMD -MP
ifeq ($(EDITION),roxas)
EDITION_FLAGS := -DRMC_ROXAS_ONLY=1
CFLAGS_WIN += $(EDITION_FLAGS)

endif
OBJ := $(SRC:%.c=$(BUILD)/%.o)
ifeq ($(shell command -v $(MINGW)),)
WINCC := clang --target=x86_64-w64-windows-gnu
CFLAGS_WIN += -isystem $(WINE_DEV)/include/wine/windows -isystem $(WINE_DEV)/include/wine/msvcrt -D_UCRT
LINK := $(WINCC) -fuse-ld=lld -nostdlib -shared -Wl,--entry,DllMain
LIBS := -L$(WINE_DEV)/lib/wine/x86_64-windows -lwinecrt0 -lucrtbase -luser32 -lkernel32 -lcompiler-rt
else
WINCC := $(MINGW)
LINK := $(WINCC) -shared -static-libgcc
LIBS := -luser32 -lkernel32
endif

all: $(DLL) $(BUILD)/NeverlandFly.dll
$(BUILD)/NeverlandFly.dll: $(BUILD)/neverland.o
	$(LINK) -o $@ $^ $(LIBS)
-include $(BUILD)/neverland.d
$(BUILD):
	mkdir -p $@
$(BUILD)/sites.inc: tools/sites.py $(SITES) $(KH_EXE) | $(BUILD)
	python3 $< "$(KH_EXE)" "$@" $(SITES)
$(BUILD)/look-test $(BUILD)/tweaks-test: party_profiles.inc
$(BUILD)/look-test: kairi_combo_data.h ../../fl/runtime/kairi_combo_timing.h ../../fl/runtime/xion_combo_timing.h form_combat.inc friends_test.inc friends.inc friends_menu.inc
$(BUILD)/native.o: $(BUILD)/sites.inc
$(BUILD)/%.o: %.c | $(BUILD)
	$(WINCC) $(CFLAGS_WIN) -c $< -o $@
$(DLL): $(OBJ)
	$(LINK) -o $@ $(OBJ) $(LIBS) -lws2_32 -lbcrypt
-include $(OBJ:.o=.d)

$(BUILD)/config-test: config.c config.h config_test.c config_fields.inc | $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 config.c config_test.c -o $@
$(BUILD)/heapflight-test.so: heapflight_test.c heapflight.c rmc.h | $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -shared -fPIC heapflight_test.c -o $@
test: $(BUILD)/config-test
	$(BUILD)/config-test
ifneq ($(GEN),)
check-heap: $(BUILD)/heapflight-test.so
	python3 heapflight_verify.py $(BUILD)/heapflight-test.so "$(KH_EXE)" "$(GEN)"

$(BUILD)/tweak-check: tools/tweak_check.c tweaks.c config.c config_fields.inc tweaks_edits.inc $(GEN)/mod_static_table.h | $(BUILD)
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I"$(GEN)" tools/tweak_check.c tweaks.c config.c -o $@
check-tweaks: $(BUILD)/tweak-check
	$< "$(KH_EXE)"
test: check-tweaks check-heap
endif
.PHONY: all test check-heap check-tweaks
$(BUILD)/difficulty-test: config.c difficulty.c difficulty_test.c difficulty.h settings.h tweaks_game.h config_fields.inc | $(BUILD)
	$(CC) -std=c11 -O2 config.c difficulty.c difficulty_test.c -o $@
$(BUILD)/tweaks-test: tweaks_test.c tweaks_actor.c tweaks_menu.c tweaks_motion.c config.c config_fields.inc tweaks_game.h friends_menu.inc | $(BUILD)
	$(CC) -std=gnu11 -O2 tweaks_test.c tweaks_actor.c tweaks_menu.c tweaks_motion.c config.c -o $@
check-logic: $(BUILD)/difficulty-test $(BUILD)/tweaks-test
	$(BUILD)/difficulty-test
	$(BUILD)/tweaks-test
test: check-logic
.PHONY: check-logic
$(BUILD)/gameplay-test: gameplay_test.c gameplay.c script_entries.inc config.c config.h config_fields.inc rmc.h | $(BUILD)
	$(CC) -std=c11 -O2 -fno-strict-aliasing gameplay_test.c config.c -o $@
check-scripts: $(BUILD)/gameplay-test
	$<
test: check-scripts
.PHONY: check-scripts

$(BUILD)/debug-test: debug.c debug_test.c difficulty.h config.h | $(BUILD)
	$(CC) -std=gnu11 -I$(WINE_DEV)/include/wine/windows -O2 debug_test.c -o $@
check-debug: $(BUILD)/debug-test
	$< off
	$< on
	$< reset
test: check-debug
.PHONY: check-debug
$(BUILD)/branch-check: tools/branch_check.c branch.h site.h $(BUILD)/sites.inc | $(BUILD)
	$(CC) -std=c11 -O2 -I$(BUILD) tools/branch_check.c -o $@
check-branches: $(BUILD)/branch-check
	$< "$(KH_EXE)"
test: check-branches
.PHONY: check-branches
PLAN_SRC := $(filter-out coop_guest.c native.c menu_input.c debug.c,$(SRC))
$(BUILD)/combined-check: tools/combined_check.c $(PLAN_SRC) $(wildcard *.h *.inc) ../../fl/runtime/kairi_combo_timing.h ../../fl/runtime/xion_combo_timing.h ../../fl/runtime/arena_damage.h ../../fl/runtime/sora_combo.h $(BUILD)/sites.inc
	$(CC) $(EDITION_FLAGS) -std=gnu11 -O2 -fno-strict-aliasing -I$(BUILD) tools/combined_check.c $(PLAN_SRC) -o $@ -lm
check-combined: $(BUILD)/combined-check
	$< "$(KH_EXE)" 0
	$< "$(KH_EXE)" 1
test: check-combined
.PHONY: check-combined

$(BUILD)/cheats-test: cheats_test.c cheats.c config.c config.h config_fields.inc | $(BUILD)
	$(CC) -std=gnu11 -O2 cheats_test.c config.c -o $@
check-cheats: $(BUILD)/cheats-test
	$<
test: check-cheats
.PHONY: check-cheats

$(BUILD)/settings-test: settings_test.c arena_snapshot.h guest_dash.h guest_pad.h arena_defense.h settings.c practice_roster.inc multiplayer.h arena_roster.h guide.h guide_data.inc names.c config.c config_fields.inc settings.h campaign.h look.h ../../fl/runtime/arena_damage.h ../../fl/runtime/sora_combo.h | $(BUILD)
	$(CC) $(EDITION_FLAGS) -std=gnu11 -O2 -Wall -Wextra -Werror settings_test.c names.c config.c -o $@ -lm
$(BUILD)/logo-test: logo_test.c logo.c config.h settings.h | $(BUILD)
	$(CC) $(EDITION_FLAGS) -std=gnu11 -O2 -Wall -Wextra -Werror logo_test.c -o $@
$(BUILD)/practice-movement-test: practice_movement_test.c practice_roster.inc ../../fl/runtime/arena_shadow_counter.h ../../fl/runtime/kairi_combo_timing.h ../../fl/runtime/xion_combo_timing.h controller.h guest_pad.h guest_dash.h multiplayer.h arena_roster.h arena_defense.h tweaks_game.h look.h ../../fl/runtime/axel_combo.h ../../fl/runtime/sora_combo.h | $(BUILD)
	$(CC) -std=gnu11 -O2 -fshort-wchar -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -I$(WINE_DEV)/include/wine/windows $< -o $@ -lm
$(BUILD)/guest-combat-test: guest_combat_test.c coop_guest.c controller.h guest_pad.h guest_dash.h arena_defense.h arena_snapshot.h tweaks_game.h ../../fl/runtime/sora_combo.h | $(BUILD)
	$(CC) -std=gnu11 -O2 -fshort-wchar -ffunction-sections -fdata-sections -Wall -Wextra -Werror -I$(WINE_DEV)/include/wine/windows $< -o $@ -Wl,--gc-sections -lm
check-settings: $(BUILD)/settings-test $(BUILD)/logo-test $(BUILD)/practice-movement-test $(BUILD)/guest-combat-test
	python3 tools/check_arena_sites.py
	$(BUILD)/practice-movement-test
	$(BUILD)/guest-combat-test
	$(BUILD)/settings-test
	$(BUILD)/logo-test
test: check-settings
.PHONY: check-settings

$(BUILD)/campaign-test: campaign_test.c campaign.c campaign_actor.c campaign_fields.inc castle_rules.inc campaign.h tweaks_game.h | $(BUILD)
	$(CC) $(EDITION_FLAGS) -std=gnu11 -O2 -Wall -Wextra -Werror $< -o $@
$(BUILD)/look-test: look_test.c look.c keyblades.h look.h look_voice.inc tweaks_game.h | $(BUILD)
	$(CC) $(EDITION_FLAGS) -std=gnu11 -O2 -Wall -Wextra -Werror $< -o $@
check-character: $(BUILD)/campaign-test $(BUILD)/look-test
	$(BUILD)/campaign-test
	$(BUILD)/look-test
	$(BUILD)/look-test --keyblades
test: check-character
.PHONY: check-character

$(BUILD)/growth-test: growth_test.c tweaks_growth.c config.c config.h config_fields.inc tweaks_game.h | $(BUILD)
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Werror growth_test.c tweaks_growth.c config.c -o $@
check-growth: $(BUILD)/growth-test
	$< on
	$< off
	$< configured
	$< data; test $$? = 7
test: check-growth
.PHONY: check-growth

$(BUILD)/flight-test: flight_test.c flight.h | $(BUILD)
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $< -lm -o $@
check-flight: $(BUILD)/flight-test
	$<
test: check-flight
.PHONY: check-flight
$(BUILD)/flight-loader-test: flight_loader_test.c neverland.c flight.h controller.h | $(BUILD)
	$(CC) -std=gnu11 -O2 -fshort-wchar -I$(WINE_DEV)/include/wine/windows $< -lm -o $@
check-flight-loader: $(BUILD)/flight-loader-test
	$< "$(KH_EXE)"
test: check-flight-loader
.PHONY: check-flight-loader

check-edition: $(addprefix $(BUILD)/,campaign-test look-test logo-test settings-test)
	@set -e; for fixture in $^; do RMC_EDITION_TEST=1 "$$fixture"; done
.PHONY: check-edition
