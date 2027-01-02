/* Exercise the actual runtime hooks against synthetic game objects and pixels.
   No original executable, entry point or game function is loaded or called. */
#include <windows.h>
#include <stdbool.h>
#include "../castle_addresses.h"

static struct {
    uintptr_t renderer, scene, state, system_menu, ordinary_menu, command, cursor_sprite;
    uintptr_t background, fbx, camera_object, battle_menu, sprite_target[6];
    const uint8_t *battle_actors[BATTLE_ACTOR_COUNT];
    int32_t effect_state;
    int32_t camera[2];
    uintptr_t camera_target;
    int32_t script_event;
    const void *player;
    uint8_t portrait_frame, battle_running;
    int16_t brightness, fade_in, fade_out;
    uint16_t color;
    uint32_t timer_interval, timer_divisor;
    uint32_t threshold, progress, encounter_rolls;
} g_test_globals;

static int __cdecl TestEncounterInit(int enabled) {
    ++g_test_globals.encounter_rolls;
    g_test_globals.threshold = enabled ? 301 : 0;
    g_test_globals.progress = 0;
    return 0;
}

#undef ENCOUNTER_THRESHOLD_ADDRESS
#undef ENCOUNTER_PROGRESS_ADDRESS
#undef ENCOUNTER_INIT_FUNCTION_ADDRESS
#define ENCOUNTER_THRESHOLD_ADDRESS ((uintptr_t)&g_test_globals.threshold)
#define ENCOUNTER_PROGRESS_ADDRESS ((uintptr_t)&g_test_globals.progress)
#define ENCOUNTER_INIT_FUNCTION_ADDRESS ((uintptr_t)TestEncounterInit)

/* Only rebind globals; the runtime hook bodies and x86 object fields are real. */
#undef BATTLE_BACKGROUND_ADDRESS
#undef BATTLE_MENU_ADDRESS
#define BATTLE_MENU_ADDRESS ((uintptr_t)&g_test_globals.battle_menu)
#undef BATTLE_MENU_SELECT_ADDRESS
#undef BATTLE_MENU_CLOSE_ADDRESS
static uint8_t __fastcall TestSelectActor(void *menu, void *edx, int id);
static int __fastcall TestCloseMenu(void *menu);
#define BATTLE_MENU_SELECT_ADDRESS ((uintptr_t)TestSelectActor)
#define BATTLE_MENU_CLOSE_ADDRESS ((uintptr_t)TestCloseMenu)
#undef BATTLE_ACTOR_TABLE_ADDRESS
#define BATTLE_ACTOR_TABLE_ADDRESS ((uintptr_t)g_test_globals.battle_actors)
#undef BATTLE_RUNNING_ADDRESS
#define BATTLE_RUNNING_ADDRESS ((uintptr_t)&g_test_globals.battle_running)
static uint8_t __fastcall TestPlayUiSprite(void *sprite, void *edx, int frame);
#undef UI_SPRITE_PLAY_ADDRESS
#define UI_SPRITE_PLAY_ADDRESS ((uintptr_t)TestPlayUiSprite)
static int __fastcall TestGaugeTick(void *gauge);
static int __fastcall TestReadyEffect(void *actor, void *edx, int value);
static int __fastcall TestQueuePush(void *queue, void *edx, int slot);
#undef BATTLE_GAUGE_TICK_ADDRESS
#undef BATTLE_READY_EFFECT_ADDRESS
#undef BATTLE_QUEUE_PUSH_ADDRESS
#define BATTLE_GAUGE_TICK_ADDRESS ((uintptr_t)TestGaugeTick)
#define BATTLE_READY_EFFECT_ADDRESS ((uintptr_t)TestReadyEffect)
#define BATTLE_QUEUE_PUSH_ADDRESS ((uintptr_t)TestQueuePush)
#undef BATTLE_FBX_ADDRESS
#undef BATTLE_CAMERA_ADDRESS
#undef BATTLE_SPRITE_TARGET_ADDRESS
#define BATTLE_BACKGROUND_ADDRESS ((uintptr_t)&g_test_globals.background)
#define BATTLE_FBX_ADDRESS ((uintptr_t)&g_test_globals.fbx)
#define BATTLE_CAMERA_ADDRESS ((uintptr_t)&g_test_globals.camera_object)
#define BATTLE_SPRITE_TARGET_ADDRESS ((uintptr_t)g_test_globals.sprite_target)
#undef RENDERER_GLOBAL_ADDRESS
#undef CURRENT_MAP_SCENE_ADDRESS
#undef GAME_STATE_OBJECT_ADDRESS
#undef SYSTEM_MENU_OBJECT_ADDRESS
#undef ORDINARY_MENU_OBJECT_ADDRESS
#undef CURRENT_SCRIPT_COMMAND_ADDRESS
#undef MAP_EFFECT_STATE_ADDRESS
#undef MAP_EFFECT_BRIGHTNESS_ADDRESS
#undef MAP_EFFECT_FADE_IN_TARGET_ADDRESS
#undef MAP_EFFECT_FADE_OUT_TARGET_ADDRESS
#undef MAP_EFFECT_COLOR_ADDRESS
#undef TIMER_INTERVAL_ADDRESS
#undef TIMER_PRESENT_DIVISOR_ADDRESS
#undef MAP_CURSOR_SPRITE_POINTER_ADDRESS
#undef MAP_CAMERA_POSITION_ADDRESS
#undef DIALOG_PORTRAIT_FRAME_ADDRESS
#define RENDERER_GLOBAL_ADDRESS ((uintptr_t)&g_test_globals.renderer)
#define CURRENT_MAP_SCENE_ADDRESS ((uintptr_t)&g_test_globals.scene)
#define GAME_STATE_OBJECT_ADDRESS ((uintptr_t)&g_test_globals.state)
#define SYSTEM_MENU_OBJECT_ADDRESS ((uintptr_t)&g_test_globals.system_menu)
#define ORDINARY_MENU_OBJECT_ADDRESS ((uintptr_t)&g_test_globals.ordinary_menu)
#define CURRENT_SCRIPT_COMMAND_ADDRESS ((uintptr_t)&g_test_globals.command)
#define MAP_EFFECT_STATE_ADDRESS ((uintptr_t)&g_test_globals.effect_state)
#define MAP_EFFECT_BRIGHTNESS_ADDRESS ((uintptr_t)&g_test_globals.brightness)
#define MAP_EFFECT_FADE_IN_TARGET_ADDRESS ((uintptr_t)&g_test_globals.fade_in)
#define MAP_EFFECT_FADE_OUT_TARGET_ADDRESS ((uintptr_t)&g_test_globals.fade_out)
#define MAP_EFFECT_COLOR_ADDRESS ((uintptr_t)&g_test_globals.color)
#define TIMER_INTERVAL_ADDRESS ((uintptr_t)&g_test_globals.timer_interval)
#define TIMER_PRESENT_DIVISOR_ADDRESS ((uintptr_t)&g_test_globals.timer_divisor)
#define MAP_CURSOR_SPRITE_POINTER_ADDRESS ((uintptr_t)&g_test_globals.cursor_sprite)
#define MAP_CAMERA_POSITION_ADDRESS ((uintptr_t)g_test_globals.camera)
#undef MAP_CAMERA_TARGET_ADDRESS
#undef MAP_PLAYER_LOOKUP_ADDRESS
#undef SCRIPT_EVENT_ADDRESS
static const void *__cdecl TestPlayerLookup(void) { return g_test_globals.player; }
#define MAP_CAMERA_TARGET_ADDRESS ((uintptr_t)&g_test_globals.camera_target)
#define MAP_PLAYER_LOOKUP_ADDRESS ((uintptr_t)TestPlayerLookup)
#define SCRIPT_EVENT_ADDRESS ((uintptr_t)&g_test_globals.script_event)
#define DIALOG_PORTRAIT_FRAME_ADDRESS ((uintptr_t)&g_test_globals.portrait_frame)

static int32_t *g_test_party[8];
static uint8_t __fastcall TestSetPose(void *actor, void *edx, int pose, int a, int b);
#undef BATTLE_ACTOR_POSE_ADDRESS
#define BATTLE_ACTOR_POSE_ADDRESS ((uintptr_t)TestSetPose)
int TestSwitchInput(const void *menu, int click);
void TestSwitchCommand(void);
#undef BATTLE_SWITCH_COMMAND_ADDRESS
#define BATTLE_SWITCH_COMMAND_ADDRESS ((uintptr_t)TestSwitchCommand)
static int32_t __stdcall TestAttack(const int32_t *role) { return role[0] + (role[144] > 0 ? 30 : 0); }
static int32_t __stdcall TestDefense(const int32_t *role) { return role[1]; }
static int32_t __stdcall TestHit(const int32_t *role) { return role[2]; }
static int32_t __stdcall TestDodge(const int32_t *role) { return role[3]; }
static int32_t __stdcall TestModAttack(const int32_t *role) { return TestAttack(role) + 1; }
#undef BATTLE_ATTACK_ADDRESS
#undef BATTLE_DEFENSE_ADDRESS
#undef BATTLE_HIT_ADDRESS
#undef BATTLE_DODGE_ADDRESS
#undef MOD300_ATTACK_ADDRESS
#undef MOD300_DEFENSE_ADDRESS
#undef MOD300_DODGE_ADDRESS
#define BATTLE_ATTACK_ADDRESS ((uintptr_t)TestAttack)
#define BATTLE_DEFENSE_ADDRESS ((uintptr_t)TestDefense)
#define BATTLE_HIT_ADDRESS ((uintptr_t)TestHit)
#define BATTLE_DODGE_ADDRESS ((uintptr_t)TestDodge)
#define MOD300_ATTACK_ADDRESS ((uintptr_t)TestModAttack)
#define MOD300_DEFENSE_ADDRESS ((uintptr_t)TestDefense)
#define MOD300_DODGE_ADDRESS ((uintptr_t)TestDodge)
static uint8_t *g_test_map_block;
#undef MAP_SAVE_BUFFER_ADDRESS
#define MAP_SAVE_BUFFER_ADDRESS ((uintptr_t)&g_test_map_block)
#undef BATTLE_PARTY_RECORDS_ADDRESS
#define BATTLE_PARTY_RECORDS_ADDRESS ((uintptr_t)g_test_party)
static int __stdcall CollectTestTargets(int primary, int side, int area, int capacity, int32_t *targets);
#undef BATTLE_COLLECT_TARGETS_ADDRESS
#define BATTLE_COLLECT_TARGETS_ADDRESS ((uintptr_t)CollectTestTargets)
static uint8_t __fastcall RefreshTestEffects(void *actor, void *edx, int hide);
#undef BATTLE_EFFECT_REFRESH_ADDRESS
#define BATTLE_EFFECT_REFRESH_ADDRESS ((uintptr_t)RefreshTestEffects)
static const int32_t **test_misc_info;
static void __fastcall TestSkillFrame(void *sprite, void *edx, int frame) {
    (void)edx;
    *(int *)sprite = frame;
}
#undef BATTLE_SKILL_TAB_FRAME_ADDRESS
#define BATTLE_SKILL_TAB_FRAME_ADDRESS ((uintptr_t)TestSkillFrame)
void *TestSkillList(void *menu);
static void __fastcall TestFinishSummon(void *actor);
#undef MISC_INFO_ADDRESS
#undef SUMMON_FINISH_ADDRESS
#define MISC_INFO_ADDRESS ((uintptr_t)&test_misc_info)
#define SUMMON_FINISH_ADDRESS ((uintptr_t)TestFinishSummon)
static int __fastcall TestShopExit(void *shop);
#undef SHOP_EXIT_FUNCTION_ADDRESS
#define SHOP_EXIT_FUNCTION_ADDRESS ((uintptr_t)TestShopExit)

static DWORD g_test_tick;
static int64_t g_test_counter;
static bool g_test_counter_unavailable;
static SHORT g_test_keys[256];
static POINT g_test_screen_cursor;
static BOOL WINAPI ReadTestScreenCursor(LPPOINT point);
static DWORD WINAPI TestTickCount(void) { return g_test_tick; }
static SHORT WINAPI TestKeyState(int key) { return g_test_keys[key]; }
static BOOL WINAPI TestPerformanceCounter(LARGE_INTEGER *counter) {
    if (g_test_counter_unavailable) return FALSE;
    counter->QuadPart = g_test_counter;
    return TRUE;
}
static BOOL WINAPI TestPerformanceFrequency(LARGE_INTEGER *frequency) {
    frequency->QuadPart = 1000;
    return TRUE;
}
#define GetTickCount TestTickCount
#define GetKeyState TestKeyState
#define GetCursorPos ReadTestScreenCursor
#define SetCursorPos RuntimeSetCursorPos
#define QueryPerformanceCounter TestPerformanceCounter
#define QueryPerformanceFrequency TestPerformanceFrequency
#define ShaderPresentSurface TestShaderPresentSurface
#define ShaderHide TestShaderHide
#define DllMain CastleTestDllMain
#include "../runtime/runtime_dll.c"
#include "../runtime/battle_icons.c"
#include "../runtime/battle_weak_pose.c"
#include "../runtime/batch_refine.c"
#include "../runtime/battle_skills.c"
#include "../runtime/menu_input.c"
#include "../runtime/original_fixes.c"

static struct {
    uint32_t index, count, phase;
    uint8_t change, *script, *messages, *next_script, *next_messages;
    unsigned prepared, saved, calls, releases;
    bool block_start;
} story;
static void *__cdecl PrepareStoryTest(void);
static uint8_t __fastcall WriteStoryTest(void *state, void *edx, const char *name);
static void __cdecl ReleaseStoryTest(void *p);
#undef SCRIPT_COMMAND_INDEX_ADDRESS
#undef SCRIPT_COMMAND_COUNT_ADDRESS
#undef SCRIPT_COMMAND_PHASE_ADDRESS
#undef SCRIPT_CHANGE_PENDING_ADDRESS
#undef SCRIPT_BUFFER_ADDRESS
#undef SCRIPT_MESSAGES_ADDRESS
#undef SCRIPT_NEXT_BUFFER_ADDRESS
#undef SCRIPT_NEXT_MESSAGES_ADDRESS
#undef MAP_PREPARE_SAVE_ADDRESS
#undef MAP_SAVE_FILE_ADDRESS
#undef GAME_DELETE_ADDRESS
#define SCRIPT_COMMAND_INDEX_ADDRESS ((uintptr_t)&story.index)
#define SCRIPT_COMMAND_COUNT_ADDRESS ((uintptr_t)&story.count)
#define SCRIPT_COMMAND_PHASE_ADDRESS ((uintptr_t)&story.phase)
#define SCRIPT_CHANGE_PENDING_ADDRESS ((uintptr_t)&story.change)
#define SCRIPT_BUFFER_ADDRESS ((uintptr_t)&story.script)
#define SCRIPT_MESSAGES_ADDRESS ((uintptr_t)&story.messages)
#define SCRIPT_NEXT_BUFFER_ADDRESS ((uintptr_t)&story.next_script)
#define SCRIPT_NEXT_MESSAGES_ADDRESS ((uintptr_t)&story.next_messages)
#define MAP_PREPARE_SAVE_ADDRESS ((uintptr_t)PrepareStoryTest)
#define MAP_SAVE_FILE_ADDRESS ((uintptr_t)WriteStoryTest)
#define GAME_DELETE_ADDRESS ((uintptr_t)ReleaseStoryTest)
#include "../runtime/extended_save.c"
#undef DllMain
#undef ShaderHide
#undef ShaderPresentSurface
#undef GetTickCount
#undef GetKeyState
#undef GetCursorPos
#undef SetCursorPos
#undef QueryPerformanceCounter
#undef QueryPerformanceFrequency

#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

enum { BORDER_X = 64, BORDER_Y = 48, PITCH = 992, HEIGHT = 576, SIDE = 112 };
static uint8_t g_test_renderer[0x78];
static uint32_t g_test_mode[4];
static uint8_t g_test_scene[0x284];
static uint8_t g_test_state[0x180];
static uint8_t g_test_menu[0x660];
static uint8_t g_test_mask[0x588];
static uint8_t g_test_child[0x580];
static uint8_t g_test_sprites[3][0x364];
static uint16_t g_test_map[HEIGHT][PITCH];
static uint16_t g_test_original[HEIGHT][PITCH];
static uint16_t g_test_output[480][864];
static int g_test_draws[3], g_test_pixels[3], g_test_frames[3];
static int g_test_effect_calls, g_test_resumes, g_test_releases, g_test_loads;

static void SetTestPointer(void *base, size_t offset, const void *value) {
    *(uintptr_t *)((uint8_t *)base + offset) = (uintptr_t)value;
}

static uint16_t GrayPixel(uint16_t pixel, bool rgb565) {
    uint32_t r = (pixel >> (rgb565 ? 11 : 10)) & 31u;
    uint32_t g = (pixel >> 5) & (rgb565 ? 63u : 31u);
    uint32_t b = pixel & 31u;
    r = (r << 3) | (r >> 2);
    g = rgb565 ? (g << 2) | (g >> 4) : (g << 3) | (g >> 2);
    b = (b << 3) | (b >> 2);
    uint32_t gray = ((77u * r + 150u * g + 29u * b + 128u) >> 8) / 2;
    return (uint16_t)(((gray >> 3) << 11) | ((gray >> 2) << 5) | (gray >> 3));
}

static void ClearVisibleMap(uint16_t pixel) {
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        for (size_t x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) {
            g_test_map[BORDER_Y + y][BORDER_X + x] = pixel;
        }
    }
}

static int __cdecl TestOriginalEffect(void) {
    ++g_test_effect_calls;
    int state = *(const int32_t *)MAP_EFFECT_STATE_ADDRESS;
    if (state == 7) ClearVisibleMap(0);
    return 17;
}

static uint8_t __cdecl TestFadeIn(int16_t step, int16_t delay) {
    (void)step; (void)delay;
    *(int32_t *)MAP_EFFECT_STATE_ADDRESS = 2;
    return 0;
}

static int __fastcall TestResume(void *scene) {
    ++g_test_resumes;
    ((uint8_t *)scene)[MAP_SCENE_RENDER_SUPPRESSED_OFFSET] = 0;
    return 3;
}

static int __fastcall TestSuspend(void *scene) {
    ((uint8_t *)scene)[MAP_SCENE_RENDER_SUPPRESSED_OFFSET] = 1;
    return 4;
}

static void __fastcall TestRelease(void *menu) {
    (void)menu;
    ++g_test_releases;
    *(uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS = 0;
    /* Reproduce the empty draw between UI destruction and the next map tick. */
    ClearVisibleMap(0);
}

static void __fastcall TestSystemRelease(void *menu) {
    (void)menu;
    ++g_test_releases;
    *(uintptr_t *)SYSTEM_MENU_OBJECT_ADDRESS = 0;
    ClearVisibleMap(0);
}

static int __fastcall TestLoad(void *scene, void *unused_edx, const char *path) {
    (void)scene; (void)unused_edx; (void)path;
    ++g_test_loads;
    return 5;
}

static int TestSpriteIndex(void *sprite) {
    for (int i = 0; i < 3; ++i) if (sprite == g_test_sprites[i]) return i;
    REQUIRE(false);
    return 0;
}

static uint16_t MenuBackgroundPixel(size_t x, size_t y) {
    return (uint16_t)((0x0315u + x * 7u + y * 11u) & 0x7FFFu);
}

static uint8_t __fastcall TestSpriteBlit(void *sprite, void *unused_edx, uintptr_t destination,
                                     int32_t x, int32_t y, int32_t mode,
                                     int32_t a6, int32_t a7, int32_t a8) {
    (void)unused_edx; (void)destination; (void)x; (void)y; (void)mode;
    (void)a6; (void)a7; (void)a8;
    int index = TestSpriteIndex(sprite);
    ++g_test_pixels[index];
    if (index == 0) {
        for (size_t row = 0; row < GAME_CLIENT_HEIGHT; ++row) {
            for (size_t column = 0; column < GAME_CLIENT_WIDTH; ++column) {
                g_test_map[BORDER_Y + row][BORDER_X + column] = MenuBackgroundPixel(column, row);
            }
        }
    } else if (index == 1) {
        for (size_t row = 0; row < GAME_CLIENT_HEIGHT; ++row) {
            memset(&g_test_map[BORDER_Y + row][BORDER_X], 0, GAME_CLIENT_WIDTH * sizeof(uint16_t));
        }
    } else {
        g_test_map[BORDER_Y + 24][BORDER_X + 24] = 0xFFFF;
    }
    return 1;
}

static uint8_t __fastcall TestUiDraw(void *object) {
    uintptr_t sprite = *(const uintptr_t *)((uint8_t *)object + UI_OBJECT_SPRITE_OFFSET);
    int index = TestSpriteIndex((void *)sprite);
    ++g_test_draws[index];
    /* Model the native call order: prepare frame, draw pixels, then advance. */
    (void)RuntimeUiSpriteBlit((void *)sprite, NULL, (uintptr_t)g_test_renderer, 0, 0, 1, 0, 0, 0);
    ++g_test_frames[index];
    return (uint8_t)(index + 1);
}

static void Setup(bool rgb565) {
    CancelFixedTransition(&g_transition);
    ResetMapBackdrop();
    memset(&g_frame_layout, 0, sizeof(g_frame_layout));
    memset(g_test_renderer, 0, sizeof(g_test_renderer));
    memset(g_test_scene, 0, sizeof(g_test_scene));
    memset(g_test_state, 0, sizeof(g_test_state));
    memset(g_test_menu, 0, sizeof(g_test_menu));
    memset(g_test_mask, 0, sizeof(g_test_mask));
    memset(g_test_child, 0, sizeof(g_test_child));
    memset(g_test_draws, 0, sizeof(g_test_draws));
    memset(g_test_pixels, 0, sizeof(g_test_pixels));
    memset(g_test_frames, 0, sizeof(g_test_frames));
    g_test_effect_calls = g_test_resumes = g_test_releases = g_test_loads = 0;
    g_test_tick = 1000;
    g_logic_updated = false;
    g_map_frame = g_map_frame_suppressed = g_frame_upload_prepared = 0;
    g_map_active = g_cursor_map_active = 0;
    g_suppress_ui_sprite = false;
    g_factory_opcode = UINT32_MAX;
    g_test_mode[1] = WIDESCREEN_CLIENT_WIDTH;
    g_test_mode[2] = GAME_CLIENT_HEIGHT;
    SetTestPointer(g_test_renderer, RENDERER_MODE_OFFSET, g_test_mode);
    SetTestPointer(g_test_renderer, RENDERER_PIXELS_OFFSET, g_test_map);
    *(int32_t *)(g_test_renderer + RENDERER_BUFFER_WIDTH_OFFSET) = PITCH;
    *(int32_t *)(g_test_renderer + RENDERER_BUFFER_HEIGHT_OFFSET) = HEIGHT;
    *(int32_t *)(g_test_renderer + RENDERER_BORDER_X_OFFSET) = BORDER_X;
    *(int32_t *)(g_test_renderer + RENDERER_BORDER_Y_OFFSET) = BORDER_Y;
    *(uint32_t *)(g_test_renderer + RENDERER_PIXEL_BYTES_OFFSET) = 2;
    *(uint32_t *)(g_test_renderer + RENDERER_PIXEL_FORMAT_OFFSET) = rgb565 ? 16 : 15;
    *(uintptr_t *)RENDERER_GLOBAL_ADDRESS = (uintptr_t)g_test_renderer;
    *(uintptr_t *)CURRENT_MAP_SCENE_ADDRESS = (uintptr_t)g_test_scene;
    *(uintptr_t *)GAME_STATE_OBJECT_ADDRESS = (uintptr_t)g_test_state;
    *(uintptr_t *)SYSTEM_MENU_OBJECT_ADDRESS = 0;
    *(uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS = 0;
    *(uintptr_t *)CURRENT_SCRIPT_COMMAND_ADDRESS = 0;
    *(int32_t *)MAP_EFFECT_STATE_ADDRESS = 1;
    *(int16_t *)MAP_EFFECT_BRIGHTNESS_ADDRESS = 15;
    *(int16_t *)MAP_EFFECT_FADE_IN_TARGET_ADDRESS = 15;
    *(int16_t *)MAP_EFFECT_FADE_OUT_TARGET_ADDRESS = 0;
    *(uint16_t *)MAP_EFFECT_COLOR_ADDRESS = 1;
    uint8_t *objects[] = {g_test_menu, g_test_mask, g_test_child};
    for (size_t i = 0; i < _countof(objects); ++i) {
        SetTestPointer(objects[i], UI_OBJECT_SPRITE_OFFSET, g_test_sprites[i]);
        objects[i][UI_OBJECT_ENABLED_OFFSET] = objects[i][UI_OBJECT_VISIBLE_OFFSET] = 1;
    }
    SetTestPointer(g_test_menu, SYSTEM_MENU_RETURN_MASK_OFFSET, g_test_mask);
    for (size_t y = 0; y < HEIGHT; ++y) {
        for (size_t x = 0; x < PITCH; ++x) {
            g_test_map[y][x] = (uint16_t)(0x2108u | ((x * 37u + y * 101u) & (rgb565 ? 0xFFFFu : 0x7FFFu)));
        }
    }
    memcpy(g_test_original, g_test_map, sizeof(g_test_map));
    CaptureMapBackdrop((uintptr_t)g_test_renderer, (uintptr_t)g_test_scene);
    g_original_map_effect = TestOriginalEffect;
    g_original_fade_in = TestFadeIn;
    g_original_map_resume = TestResume;
    g_original_map_suspend = TestSuspend;
    g_original_menu_release = TestRelease;
    g_original_system_menu_release = TestSystemRelease;
    g_original_map_load = TestLoad;
    g_original_ui_object_draw = TestUiDraw;
    g_original_ui_sprite_blit = TestSpriteBlit;
}

static void BeginGrayMenu(uint32_t target) {
    g_widescreen = true;
    BeginFixedTransition(&g_transition, (uintptr_t)g_test_scene, target);
    REQUIRE(MapTransitionColor(&g_transition, (uintptr_t)g_test_scene, 3, 0, g_test_tick) == 0);
    REQUIRE(g_transition.phase == CASTLE_TRANSITION_FIXED);
    *(int32_t *)MAP_EFFECT_STATE_ADDRESS = target == 0x36u ? 1 : 7;
    *(int16_t *)MAP_EFFECT_BRIGHTNESS_ADDRESS = target == 0x36u ? 15 : 0;
}

static void CheckGrayFrame(bool rgb565, bool child_pixel) {
    REQUIRE(ComposeFixedFrame((uintptr_t)g_test_renderer, g_test_globals.scene,
                              g_test_output, sizeof(g_test_output[0])));
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        for (size_t x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) {
            uint16_t expected = GrayPixel(g_test_original[BORDER_Y + y][BORDER_X + x], rgb565);
            if (child_pixel && y == 24 && x == SIDE + 24) expected = 0xFFFF;
            uint16_t actual = g_test_output[y][x];
            if (!rgb565 && x >= SIDE && x < SIDE + GAME_CLIENT_WIDTH &&
                !(child_pixel && y == 24 && x == SIDE + 24)) {
                actual = (uint16_t)(((actual & 0x7FE0u) << 1) | (actual & 31u));
                expected = (uint16_t)((expected & 0xFFC0u) | (expected & 31u));
            }
            REQUIRE(actual == expected);
        }
    }
}

static void CheckMenuFrame(bool rgb565) {
    REQUIRE(ComposeFixedFrame((uintptr_t)g_test_renderer, g_test_globals.scene,
                              g_test_output, sizeof(g_test_output[0])));
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        for (size_t x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) {
            uint16_t expected;
            if (x >= SIDE && x < SIDE + GAME_CLIENT_WIDTH) {
                expected = y == 24 && x == SIDE + 24 ? 0xFFFF : MenuBackgroundPixel(x - SIDE, y);
            } else {
                expected = GrayPixel(g_test_original[BORDER_Y + y][BORDER_X + x], rgb565);
            }
            REQUIRE(g_test_output[y][x] == expected);
        }
    }
}

static int g_layer_draws, g_battle_blits, g_battle_blit_x, g_first_blit_x;
static bool g_fail_layer;

/* Each decoded pixel records its original column and row. */
static uint8_t __fastcall TestBattleBlit(void *resource, void *edx, uintptr_t destination,
                                     int x, int y, int mode, int a, int b, int c) {
    (void)resource; (void)edx; (void)mode; (void)a; (void)b; (void)c;
    if (destination == BATTLE_SPRITE_TARGET_ADDRESS) {
        if (g_battle_blits == 0) g_first_blit_x = x;
        ++g_battle_blits;
        g_battle_blit_x = x;
        ClearVisibleMap(0x1234);
        g_test_map[BORDER_Y][BORDER_X] = g_test_map[BORDER_Y][BORDER_X + 639] = 0x7FFF;
        return 1;
    }
    const uintptr_t *target = (const uintptr_t *)destination;
    REQUIRE(target[0] == 64 && target[1] == 48 && target[3] == 576);
    REQUIRE(target[4] != (uintptr_t)g_test_map && x == 0 && target[2] == 1024 && mode == 0);
    ++g_layer_draws;
    if (g_fail_layer) return 0;
    for (int j = 0; j < 480; ++j) {
        uint16_t *row = (uint16_t *)target[4] + (j + 48) * target[2] + 64;
        for (int i = 0; i < 800; ++i) {
            REQUIRE(row[i] == 0);
            row[i] = (uint16_t)(i - x + j - y);
        }
    }
    return 1;
}

static uint16_t *__cdecl TestWideUpload(int32_t stride, int32_t height, const uint16_t *source,
                                        int32_t x, int32_t y, int32_t width, int32_t rows, uint16_t *dest,
                                        int32_t dx, int32_t dy, int32_t right, int32_t bottom,
                                        int32_t pitch, int32_t conversion) {
    REQUIRE(BattleFramePresented() && stride == PITCH && height == HEIGHT);
    REQUIRE(dx == 0 && dy == 0 && right == width - 1 && bottom == rows - 1 && conversion == 15);
    for (int j = 0; j < rows; ++j)
        memcpy((uint8_t *)dest + j * pitch, source + (j + y) * stride + x, width * sizeof(uint16_t));
    return dest;
}

static void UploadBattle(bool updated, int left, int right, int shift) {
    g_original_frame_copy = TestWideUpload;
    g_logic_updated = updated;
    g_frame_upload_prepared = 0;
    REQUIRE(RuntimeFrameCopy(PITCH, HEIGHT, &g_test_map[0][0], BORDER_X, BORDER_Y, 864, 480,
                             &g_test_output[0][0], 0, 0, 863, 479, 1728, 15) == &g_test_output[0][0]);
    REQUIRE(!IsMapActive() && !IsCursorMapActive());
    REQUIRE(BattleFramePresented() == (left >= 0));
    for (int y = 0; y < 480; ++y) {
        uint16_t *row = g_test_output[y];
        if (left < 0) {
            REQUIRE(!memcmp(row + SIDE, g_test_map[BORDER_Y + y] + BORDER_X, 640 * sizeof(uint16_t)));
            REQUIRE(row[0] == GrayPixel(g_test_original[BORDER_Y + y][BORDER_X], true));
            REQUIRE(row[863] == GrayPixel(g_test_original[BORDER_Y + y][BORDER_X + 863], true));
        } else {
            REQUIRE(row[0] == left + y && row[863] == right + y);
            for (int i = 0; i < GAME_CLIENT_WIDTH; ++i)
                REQUIRE(row[SIDE + i] == 80 + i + y + 60 - shift);
            REQUIRE(row[111] == 79 + 60 + y - shift && row[752] == 720 + 60 + y - shift);
            for (int i = 1; i < SIDE; ++i) {
                REQUIRE(row[i] >= row[i - 1] && row[i] <= row[i - 1] + 1);
                REQUIRE(row[752 + i] >= row[751 + i] && row[752 + i] <= row[751 + i] + 1);
            }
        }
    }
}

static uint8_t __fastcall ReadPanelX(void *panel);
static void TestBattleUi(void *sf2);
static void TestSettlementPanels(void *sf2);

static int __stdcall TestBattleClip(int left, int top, int right, int bottom, int pitch, int height) {
    if (pitch == PITCH)
        REQUIRE(!left && !top && right == PITCH && bottom == HEIGHT);
    else
        REQUIRE(left == 160 && top == 120 && right == 480 && bottom == 360);
    return height;
}

static void TestBattleCamera(uint8_t *sf2, uint8_t *camera) {
    g_original_battle_clip = TestBattleClip;
    REQUIRE(RuntimeBattleClip(160, 120, 480, 360, PITCH, HEIGHT) == HEIGHT);
    REQUIRE(RuntimeBattleClip(160, 120, 480, 360, 768, HEIGHT) == HEIGHT);
    int32_t *zoom = (int32_t *)(camera + BATTLE_CAMERA_ZOOM_OFFSET);
    *zoom = 320;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    uint8_t effect[0x134] = {0};
    RuntimeUiSpriteBlit(effect, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 23, 14, 0, 0, 0, 0);
    REQUIRE(g_battle_blit_x == SIDE + 23);
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 864; ++x)
            g_test_map[BORDER_Y + y][BORDER_X + x] = (uint16_t)(x + y * 113);
    REQUIRE(RuntimeBattleCamera(camera, NULL));
    REQUIRE(DrawingBattleFrame(g_test_globals.renderer));
    for (int y = 0; y < 480; ++y) {
        uint16_t *row = g_test_map[BORDER_Y + y] + BORDER_X;
        for (int x = 0; x < 864; ++x)
            REQUIRE(row[x] == (216 + x / 2) + (120 + y / 2) * 113);
        REQUIRE(row[-1] == g_test_original[BORDER_Y + y][BORDER_X - 1]);
        REQUIRE(row[864] == g_test_original[BORDER_Y + y][BORDER_X + 864]);
    }
    REQUIRE(!ZoomBattleWorld(g_test_globals.renderer, 0));
    REQUIRE(!ZoomBattleWorld(g_test_globals.renderer, 640));
    PrepareBattleBackdrop(g_test_globals.renderer, false);

    /* The target of EFF3065 can be 219 pixels off center. Both extremes
       must be covered even though a 280 zoom crops just 189 columns. */
    *zoom = 280;
    for (int shift = -219; shift <= 219; shift += 438) {
        RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80 + shift, -60, 0, 0, 0, 0);
        REQUIRE(RuntimeBattleCamera(camera, NULL));
        for (int y = 0; y < 480; ++y) {
            uint16_t *row = g_test_map[BORDER_Y + y] + BORDER_X;
            REQUIRE(row[0] && row[863]);
            REQUIRE(row[432] == 400 - shift + 60 + 105 + y * 270 / 480);
        }
        PrepareBattleBackdrop(g_test_globals.renderer, false);
    }
    *zoom = 0;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 720, -60, 0, 0, 0, 0);
    REQUIRE(!g_test_map[BORDER_Y][BORDER_X + 863]);
    g_drawing_battle_ui = true;
    RuntimeUiSpriteBlit(effect, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 759, 100, 0, 0, 0, 0);
    REQUIRE(g_battle_blit_x == 759);
    memcpy(effect + BATTLE_SF2_PATH_OFFSET, "FIGHT\\Other\\FANIN.SF2", sizeof("FIGHT\\Other\\FANIN.SF2"));
    g_battle_blits = 0;
    RuntimeUiSpriteBlit(effect, NULL, BATTLE_SPRITE_TARGET_ADDRESS, SIDE, 0, 1, 8, 0, 0);
    REQUIRE(g_battle_blits == 2 && g_first_blit_x == 640 && g_battle_blit_x == 0);
    RuntimeUiSpriteBlit(effect, NULL, BATTLE_SPRITE_TARGET_ADDRESS, SIDE, 0, 0, 0, 0, 0);
    g_drawing_battle_ui = false;
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    ClearVisibleMap(0x0421);
    /* Hidden UI objects must not clear the post-fade hold; a visible non-wide
       screen (such as Game Over) must clear it and center its 640x480 content. */
    uint8_t ui[0x580] = {0};
    g_original_ui_object_draw = ReadPanelX;
    REQUIRE(RuntimeUiObjectDraw(ui, NULL) == 42);
    REQUIRE(ComposeFixedFrame(g_test_globals.renderer, g_test_globals.scene, g_test_output, 1728));
    REQUIRE(g_test_output[0][0] == 0x0421 && g_test_output[479][863] == 0x0421);
    ui[UI_OBJECT_ENABLED_OFFSET] = ui[UI_OBJECT_VISIBLE_OFFSET] = 1;
    REQUIRE(RuntimeUiObjectDraw(ui, NULL) == 42);
    REQUIRE(ComposeFixedFrame(g_test_globals.renderer, g_test_globals.scene, g_test_output, 1728));
    REQUIRE(g_test_output[0][SIDE] == 0x0421 &&
            g_test_output[0][0] == GrayPixel(g_test_original[BORDER_Y][BORDER_X], true));
}

static int g_original_fragment_draws;

static void __cdecl TestOriginalFragments(int width, int height, const uint8_t *data, const uint16_t *snapshot,
                                         int pitch, int rows, uint16_t *target, int x, int y) {
    (void)width; (void)height; (void)data; (void)snapshot; (void)pitch;
    (void)rows; (void)target; (void)x; (void)y;
    ++g_original_fragment_draws;
}

static void TestBattleFragments(uint8_t *sf2, uint8_t *fbx) {
    enum { SIZE = 480 * 10 * 5 };
    static uint32_t table[5 + SIZE / 4] = {1, 640, 480, SIZE, 20};
    uint8_t *data = (uint8_t *)(table + 5);
    for (uint32_t i = 0; i < 480 * 10; ++i) {
        data[i * 5] = 63;
        uint32_t index = 64 * i;
        memcpy(data + i * 5 + 1, &index, sizeof(index));
    }
    SetTestPointer(fbx, BATTLE_FBX_TABLE_OFFSET, table);
    SetTestPointer(fbx, BATTLE_FBX_FRAME_OFFSET, table + 1);
    *(uint32_t *)(fbx + BATTLE_FBX_COUNT_OFFSET) = 1;
    fbx[BATTLE_FBX_PLAYING_OFFSET] = 1;
    g_original_fragments = TestOriginalFragments;
    g_original_fragment_draws = 0;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    /* A wide battle must not forward corrupt frame metadata or a mismatched
       target to the original decoder, which has no stream length argument. */
    ClearVisibleMap(0x1234);
    RuntimeFragments(640, 480, data, &g_test_original[0][0], PITCH - 1, HEIGHT, &g_test_map[0][0], BORDER_X, BORDER_Y);
    REQUIRE(!g_original_fragment_draws);
    table[0] = 2;
    RuntimeFragments(640, 480, data, &g_test_original[0][0], PITCH, HEIGHT, &g_test_map[0][0], BORDER_X, BORDER_Y);
    REQUIRE(g_test_map[BORDER_Y][BORDER_X] == 0x1234 && !g_original_fragment_draws);
    table[0] = 1;
    RuntimeFragments(640, 480, data, &g_test_original[0][0], PITCH, HEIGHT, &g_test_map[0][0], BORDER_X, BORDER_Y);
    for (int y = 0; y < 480; ++y)
        REQUIRE(!memcmp(g_test_map[BORDER_Y + y] + BORDER_X, g_test_original[BORDER_Y + y] + BORDER_X,
                        864 * sizeof(uint16_t)));

    /* No map snapshot. Leave holes and invalid indices over the battle.
       A truncated second row must leave that whole row untouched. */
    static const uint8_t runs[] = {
        0x7F, 0xFF, 9, 0, 0, 0, 0x81, 5, 0, 0, 0, 6, 0, 0, 0, 0x3D, 255, 255, 255, 255,
        0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x80, 0
    };
    ClearVisibleMap(0x1234);
    DrawBattleFragments(g_test_globals.renderer, 0, runs, sizeof(runs), &g_test_original[0][0],
                        &g_test_map[0][0], PITCH, HEIGHT, BORDER_X, BORDER_Y);
    uint16_t *row = g_test_map[BORDER_Y] + BORDER_X;
    REQUIRE(row[86] == 0x1234 && row[87] == g_test_original[0][9]);
    REQUIRE(row[173] == g_test_original[0][5] && row[175] == g_test_original[0][6]);
    REQUIRE(row[176] == 0x1234 && row[863] == 0x1234 && row[PITCH] == 0x1234);
    fbx[BATTLE_FBX_PLAYING_OFFSET] = 0;
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    HoldBattleEntry();
    RuntimeFragments(640, 480, data, &g_test_original[0][0], PITCH, HEIGHT, &g_test_map[0][0], BORDER_X, BORDER_Y);
    REQUIRE(g_original_fragment_draws == 1);
    REQUIRE(ComposeFixedFrame(g_test_globals.renderer, g_test_globals.scene, g_test_output, 1728));
    REQUIRE(g_test_output[0][0] == GrayPixel(g_test_original[BORDER_Y][BORDER_X], true));
}

static void TestBattleBackdrop(void) {
    Setup(true);
    g_widescreen = g_frame_pacing = true;
    g_test_scene[MAP_SCENE_RENDER_SUPPRESSED_OFFSET] = 1;
    uint8_t manager[0x3A4] = {0}, slot[0x24] = {0}, sprite[0x364] = {0}, sf2[0x134] = {0};
    uint8_t fbx[0x258] = {0}, camera[0x294] = {0};
    const uint8_t *slots[4] = {slot, NULL, NULL, slot};
    uint8_t header[12] = {0};
    header[7] = 64;
    header[9] = 48;
    uint32_t layer[] = {0x000D000D, 800, 600}, next[] = {0x000D000D, 800, 596};
    *(uintptr_t *)manager = BATTLE_BACKGROUND_VTABLE;
    SetTestPointer(manager, BATTLE_BACKGROUND_SLOTS_OFFSET, slots);
    SetTestPointer(slot, BATTLE_SLOT_SPRITE_OFFSET, sprite);
    SetTestPointer(sprite, BATTLE_SPRITE_RESOURCE_OFFSET, sf2);
    SetTestPointer(sf2, BATTLE_SF2_HEADER_OFFSET, header);
    SetTestPointer(sf2, BATTLE_SF2_LAYER_OFFSET, layer);
    sf2[BATTLE_SF2_BACKGROUND_OFFSET] = 1;
    memcpy(sf2 + BATTLE_SF2_PATH_OFFSET, "FIGHT\\flr\\flr6001.sf2", sizeof("FIGHT\\flr\\flr6001.sf2"));
    g_test_globals.background = (uintptr_t)manager;
    g_test_globals.fbx = (uintptr_t)fbx;
    g_test_globals.camera_object = (uintptr_t)camera;
    uintptr_t target[] = {64, 48, PITCH, HEIGHT, (uintptr_t)g_test_map, 16};
    memcpy(g_test_globals.sprite_target, target, sizeof(target));
    g_original_ui_sprite_blit = TestBattleBlit;
    g_layer_draws = 0;
    HoldBattleEntry();
    ClearVisibleMap(0);
    REQUIRE(ComposeFixedFrame(g_test_globals.renderer, g_test_globals.scene, g_test_output, 1728));
    for (int y = 0; y < 480; ++y)
        REQUIRE(!memcmp(g_test_output[y], g_test_original[y + BORDER_Y] + BORDER_X, sizeof(g_test_output[y])));
    /* An empty-background battle (e.g. group 201) never calls DrawBattleLayer;
       its first non-wide framebuffer sprite must release HOLD_MAP. */
    uint8_t actor_sprite[0x134] = {0};
    RuntimeUiSpriteBlit(actor_sprite, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 0, 0, 0, 0, 0, 0);
    REQUIRE(ComposeFixedFrame(g_test_globals.renderer, g_test_globals.scene, g_test_output, 1728));
    REQUIRE(g_test_output[0][0] == GrayPixel(g_test_original[BORDER_Y][BORDER_X], true));
    REQUIRE(g_test_output[0][SIDE] == 0x7FFF);
    HoldBattleEntry();
    fbx[BATTLE_FBX_ENABLED_OFFSET] = 1;
    fbx[BATTLE_FBX_PLAYING_OFFSET] = 1;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    UploadBattle(true, 16 + 60, 783 + 60, 0);
    REQUIRE(g_layer_draws == 1);
    fbx[BATTLE_FBX_PLAYING_OFFSET] = 0;
    UploadBattle(false, 16 + 60, 783 + 60, 0);
    REQUIRE(g_layer_draws == 1);
    /* A skipped logic tick cannot reuse the layout on a new surface. */
    SetTestPointer(g_test_renderer, RENDERER_PIXELS_OFFSET, g_test_original);
    PrepareBattleBackdrop(g_test_globals.renderer, true);
    REQUIRE(!BattleFramePresented());
    SetTestPointer(g_test_renderer, RENDERER_PIXELS_OFFSET, g_test_map);
    SetTestPointer(sf2, BATTLE_SF2_LAYER_OFFSET, next);
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    UploadBattle(true, 16 + 60, 783 + 60, 0);
    REQUIRE(g_layer_draws == 2);
    UploadBattle(true, -1, -1, 0);
    manager[BATTLE_BACKGROUND_ACTIVE_OFFSET] = 3;
    memcpy(sf2 + BATTLE_SF2_PATH_OFFSET, "FIGHT\\FLR\\FLR7043.SF2", sizeof("FIGHT\\FLR\\FLR7043.SF2"));
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    UploadBattle(true, 57 + 60, 783 + 60, 0);
    TestSettlementPanels(sf2);
    manager[BATTLE_BACKGROUND_ACTIVE_OFFSET] = 1; /* empty slot */
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    /* A native draw replaced the wide pixels even without a logic tick. */
    REQUIRE(BattleFramePresented()); /* input still sees the previous upload */
    UploadBattle(false, -1, -1, 0);
    manager[BATTLE_BACKGROUND_ACTIVE_OFFSET] = 0;
    /* A failed draw after an accepted layer in the same frame must
       discard the first layer's wide layout, even on a skipped tick. */
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    REQUIRE(DrawingBattleFrame(g_test_globals.renderer));
    g_fail_layer = true;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    REQUIRE(!DrawingBattleFrame(g_test_globals.renderer));
    UploadBattle(false, -1, -1, 0);
    g_fail_layer = false;
    for (int shift = -8; shift <= 8; shift += 8) {
        RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80 + shift, -60, 0, 0, 0, 0);
        UploadBattle(true, 57 + 60, 783 + 60, shift);
    }
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -660, 0, 0, 0, 0);
    REQUIRE(DrawingBattleFrame(g_test_globals.renderer));
    REQUIRE(!g_test_map[BORDER_Y][BORDER_X] && !g_test_map[BORDER_Y + 479][BORDER_X + 863]);
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    next[1] = 640;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    UploadBattle(true, -1, -1, 0);
    next[1] = 800;
    TestBattleCamera(sf2, camera);
    TestBattleFragments(sf2, fbx);
    slots[1] = slot;
    manager[BATTLE_BACKGROUND_ACTIVE_OFFSET] = 1;
    sf2[BATTLE_SF2_BACKGROUND_OFFSET] = 0;
    memcpy(sf2 + BATTLE_SF2_PATH_OFFSET, "FIGHT\\FLR\\FLR2442.SF2", sizeof("FIGHT\\FLR\\FLR2442.SF2"));
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -94, -75, 0, 0, 0, 0);
    uint16_t *row = g_test_map[BORDER_Y] + BORDER_X;
    REQUIRE(row[0] && row[112] == 94 + 75 && row[863] == 783 + 75);
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    slots[2] = slot;
    manager[BATTLE_BACKGROUND_ACTIVE_OFFSET] = 2;
    memcpy(sf2 + BATTLE_SF2_PATH_OFFSET, "FIGHT\\FLR\\FLR0025.SF2", sizeof("FIGHT\\FLR\\FLR0025.SF2"));
    /* An equal mix of source column 80 + 60 and white in both pixel formats. */
    for (int format = 15; format <= 16; ++format) {
        *(uint32_t *)(g_test_renderer + RENDERER_PIXEL_FORMAT_OFFSET) = format;
        g_test_globals.sprite_target[5] = format;
        ClearVisibleMap(format == 15 ? 0x7FFF : 0xFFFF);
        RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 1, 8, 0, 0);
        REQUIRE(row[SIDE] == (format == 15 ? 0x3E35 : 0x7C35));
        REQUIRE(row[0] != row[SIDE] && row[863] != row[SIDE]);
        PrepareBattleBackdrop(g_test_globals.renderer, false);
    }
    uint32_t flash[] = {0x000A000A, 640, 480};
    SetTestPointer(sf2, BATTLE_SF2_LAYER_OFFSET, flash);
    memcpy(sf2 + BATTLE_SF2_PATH_OFFSET, "FIGHT\\FLR\\FLR0020.SF2", sizeof("FIGHT\\FLR\\FLR0020.SF2"));
    /* FLR0020 with background clear enabled must fall back instead of wiping the right strip. */
    sf2[BATTLE_SF2_BACKGROUND_OFFSET] = 1;
    g_battle_blits = 0;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 0, 0, 1, 4, 0, 0);
    REQUIRE(g_battle_blits == 1 && !DrawingBattleFrame(g_test_globals.renderer));
    sf2[BATTLE_SF2_BACKGROUND_OFFSET] = 0;
    g_battle_blits = 0;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 0, 0, 1, 4, 0, 0);
    REQUIRE(g_battle_blits == 2 && g_first_blit_x == 640 && g_battle_blit_x == 0);
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    PrepareBattleBackdrop(g_test_globals.renderer, false);
    manager[BATTLE_BACKGROUND_ACTIVE_OFFSET] = 0;
    sf2[BATTLE_SF2_BACKGROUND_OFFSET] = 1;
    SetTestPointer(sf2, BATTLE_SF2_LAYER_OFFSET, next);
    memcpy(sf2 + BATTLE_SF2_PATH_OFFSET, "FIGHT\\FLR\\FLR7043.SF2", sizeof("FIGHT\\FLR\\FLR7043.SF2"));
    TestBattleUi(sf2);
    g_original_frame_copy = NULL;
    g_test_globals.background = 0;
    g_test_globals.camera_object = g_test_globals.fbx = 0;
    g_widescreen = g_frame_pacing = false;
}

static void TestSystemMenuReturn(bool rgb565, bool paced) {
    Setup(rgb565);
    BeginGrayMenu(0x35);
    g_frame_pacing = paced;
    g_test_scene[MAP_SCENE_RENDER_SUPPRESSED_OFFSET] = 1;
    *(uintptr_t *)SYSTEM_MENU_OBJECT_ADDRESS = (uintptr_t)g_test_menu;
    /* Stage 0 still renders the original menu background. */
    REQUIRE(RuntimeUiObjectDraw(g_test_menu, NULL) == 1);
    REQUIRE(g_test_pixels[0] == 1);
    for (int tick = 0; tick < 10; ++tick) {
        *(int32_t *)(g_test_menu + SYSTEM_MENU_EXIT_PHASE_OFFSET) = tick == 0 ? 1 : 2;
        ClearVisibleMap(0);
        REQUIRE(RuntimeUiObjectDraw(g_test_menu, NULL) == 1);
        REQUIRE(RuntimeUiObjectDraw(g_test_child, NULL) == 3);
        REQUIRE(RuntimeUiObjectDraw(g_test_mask, NULL) == 2);
        REQUIRE(g_test_pixels[0] == tick + 2 && g_test_pixels[1] == 0);
        REQUIRE(g_test_pixels[2] == tick + 1);
        REQUIRE(g_test_frames[0] == tick + 2 && g_test_frames[1] == tick + 1);
        PrepareWidescreenFrame();
        REQUIRE(!IsMapActive() && !g_transition.awaiting_map_frame && !g_transition.timed_fade);
        CheckMenuFrame(rgb565);
    }
    /* Menu destruction precedes queue resume and the first visible map frame. */
    *(int32_t *)(g_test_menu + SYSTEM_MENU_EXIT_PHASE_OFFSET) = 3;
    RuntimeSystemMenuRelease(g_test_menu, NULL);
    REQUIRE(g_test_releases == 1 && g_transition.awaiting_map_frame);
    REQUIRE(g_transition.phase == CASTLE_TRANSITION_FIXED);
    PrepareWidescreenFrame();
    REQUIRE(!IsMapActive());
    CheckGrayFrame(rgb565, false);
    REQUIRE(RuntimeMapResume(g_test_scene, NULL) == 3);
    REQUIRE(g_transition.phase == CASTLE_TRANSITION_RETURNING && g_transition.awaiting_map_frame);
    ClearVisibleMap(0);
    PrepareWidescreenFrame();
    REQUIRE(!IsMapActive());
    REQUIRE(!g_transition.timed_fade);
    CheckGrayFrame(rgb565, false);
    REQUIRE(RuntimeFadeIn(4, 0) == 0);
    memcpy(g_test_map, g_test_original, sizeof(g_test_map));
    MarkMapFrame((uintptr_t)g_test_scene);
    REQUIRE(RuntimeMapEffect() == 0);
    REQUIRE(!g_transition.awaiting_map_frame && g_test_effect_calls == 0);
    PrepareWidescreenFrame();
    REQUIRE(IsMapActive());
    *(int16_t *)MAP_EFFECT_BRIGHTNESS_ADDRESS = 15;
    memcpy(g_test_map, g_test_original, sizeof(g_test_map));
    REQUIRE(RuntimeMapEffect() == 0);
    REQUIRE(g_transition.phase == CASTLE_TRANSITION_NONE);
    REQUIRE(memcmp(g_test_map, g_test_original, sizeof(g_test_map)) == 0);
}

static void TestOrdinaryMenuReturn(bool paced) {
    Setup(true);
    BeginGrayMenu(0x36);
    *(uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS = (uintptr_t)g_test_menu;
    g_frame_pacing = paced;
    g_map_frame = 1;
    PrepareWidescreenFrame();
    REQUIRE(!IsMapActive());
    RuntimeMenuRelease(g_test_menu, NULL);
    REQUIRE(g_test_releases == 1 && g_transition.awaiting_map_frame);
    for (int skipped = 0; skipped < 3; ++skipped) {
        ClearVisibleMap(0);
        PrepareWidescreenFrame();
        REQUIRE(!IsMapActive() && !g_transition.timed_fade);
        CheckGrayFrame(true, false);
    }
    for (int tick = 0; tick <= 4; ++tick) {
        g_test_tick = 2000 + (DWORD)tick * 50;
        memcpy(g_test_map, g_test_original, sizeof(g_test_map));
        MarkMapFrame((uintptr_t)g_test_scene);
        REQUIRE(RuntimeMapEffect() == 0);
        PrepareWidescreenFrame();
        REQUIRE(IsMapActive());
        for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
            for (size_t x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) {
                REQUIRE(g_test_map[BORDER_Y + y][BORDER_X + x] != 0);
            }
        }
    }
    REQUIRE(g_test_effect_calls == 0 && g_transition.phase == CASTLE_TRANSITION_NONE);
    REQUIRE(memcmp(g_test_map, g_test_original, sizeof(g_test_map)) == 0);
}

static void TestOriginalDestinations(void) {
    const size_t flags[] = {GAME_STATE_MENU_EVENT_OFFSET, GAME_STATE_MENU_LOAD_OFFSET, GAME_STATE_MENU_TITLE_OFFSET};
    for (size_t i = 0; i < _countof(flags); ++i) {
        Setup(true);
        BeginGrayMenu(0x35);
        *(uintptr_t *)SYSTEM_MENU_OBJECT_ADDRESS = (uintptr_t)g_test_menu;
        *(int32_t *)(g_test_menu + SYSTEM_MENU_EXIT_PHASE_OFFSET) = 2;
        *(int32_t *)(g_test_state + flags[i]) = 1;
        REQUIRE(RuntimeUiObjectDraw(g_test_mask, NULL) == 2);
        REQUIRE(g_test_pixels[1] == 1);
    }
    Setup(true);
    BeginGrayMenu(0x35);
    REQUIRE(RuntimeMapLoad(g_test_scene, NULL, "another map") == 5);
    REQUIRE(g_test_loads == 1 && g_transition.phase == CASTLE_TRANSITION_NONE);
    RuntimeMapSceneRelease(g_test_scene, NULL);
    *(int32_t *)MAP_EFFECT_STATE_ADDRESS = 7;
    REQUIRE(RuntimeMapEffect() == 17 && g_test_effect_calls == 1);
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        for (size_t x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) REQUIRE(g_test_map[BORDER_Y + y][BORDER_X + x] == 0);
    }
    /* A battle-only UI uses the original draw and pixel paths. */
    Setup(true);
    REQUIRE(RuntimeUiObjectDraw(g_test_mask, NULL) == 2);
    REQUIRE(g_test_pixels[1] == 1 && g_test_frames[1] == 1);
    /* Random battle entry must cancel any pending menu return, in all phases. */
    for (int phase = CASTLE_TRANSITION_ENTERING; phase <= CASTLE_TRANSITION_RETURNING; ++phase) {
        Setup(true);
        BeginGrayMenu(0x36);
        g_transition.phase = (CastleTransitionPhase)phase;
        REQUIRE(RuntimeMapSuspend(g_test_scene, NULL) == 4);
        REQUIRE(g_transition.phase == CASTLE_TRANSITION_NONE);
        REQUIRE(RuntimeMapResume(g_test_scene, NULL) == 3);
        *(int32_t *)MAP_EFFECT_STATE_ADDRESS = 7;
        REQUIRE(RuntimeMapEffect() == 17 && g_test_effect_calls == 1);
    }
    Setup(true);
    BeginGrayMenu(0x35);
    g_factory_opcode = 0x35;
    REQUIRE(RuntimeMapSuspend(g_test_scene, NULL) == 4);
    REQUIRE(g_transition.phase == CASTLE_TRANSITION_FIXED);
    CheckGrayFrame(true, false);
}

static int g_dialog_draws;

static int __fastcall TestMapUiSprite(int32_t *position, void *unused_edx, uintptr_t map,
                                     int mode, int a, int b, int c) {
    (void)unused_edx;
    REQUIRE(map == 0 && b == 0 && c == 0);
    REQUIRE((mode == -1 && a == 0) || (mode == 1 && (a == 14 || a == 10 || a == 4)));
    REQUIRE(position[1] == 345);
    ++g_dialog_draws;
    return position[0];
}

static void TestDialogSprites(bool wide) {
    g_widescreen = wide;
    g_original_map_ui_sprite = TestMapUiSprite;
    /* Return sites for the nameplate and body in sub_404800. */
    const uintptr_t plate = DIALOG_DRAW_ADDRESS + 0x9Eu;
    const uintptr_t body = DIALOG_DRAW_ADDRESS + 0x73u;
    static const int32_t x[][4] = {{0, 2, -96, -131}, {456, 454, 552, 587}};
    static const int opacity[] = {0, 14, 10, 4};
    for (size_t side = 0; side < _countof(x); ++side) {
        g_test_globals.portrait_frame = side ? 0x10 : 0x0F;
        int32_t position[] = {x[side][0], 345};
        g_dialog_draws = 0;
        for (int draw = 0; draw < 3; ++draw) {
            REQUIRE(DrawMapUiSprite(plate, position, 0, -1, 0, 0, 0)
                    == x[side][0] + (wide ? SIDE : 0));
            REQUIRE(position[0] == x[side][0]);
        }
        for (int stage = 1; stage <= 3; ++stage) {
            position[0] = x[side][stage];
            REQUIRE(DrawMapUiSprite(DIALOG_EMPTY_NAME_RETURN_ADDRESS, position,
                                    0, 1, opacity[stage], 0, 0) == 0);
            REQUIRE(position[0] == x[side][stage]);
        }
        REQUIRE(g_dialog_draws == 3);
        position[0] = 100;
        REQUIRE(DrawMapUiSprite(body, position, 0, -1, 0, 0, 0) == 100 + (wide ? SIDE : 0));
        for (size_t i = 0; i < _countof(opacity); ++i) {
            REQUIRE(DrawMapUiSprite(DIALOG_PORTRAIT_RETURN_ADDRESS, position,
                                    0, i == 0 ? -1 : 1, opacity[i], 0, 0)
                    == 100 + (wide && side ? 2 * SIDE : 0));
            REQUIRE(position[0] == 100);
        }
        REQUIRE(RuntimeMapUiSprite(position, NULL, 0, -1, 0, 0, 0) == 100);
        REQUIRE(position[0] == 100 && g_dialog_draws == 9);
    }
    g_widescreen = false;
}

typedef struct TestCursorInput {
    uint8_t padding[UI_CURSOR_POSITION_OFFSET];
    POINT position;
    POINT drawn;
    unsigned draws;
} TestCursorInput;

static void __fastcall TestDrawCursor(void *manager) {
    TestCursorInput *input = manager;
    input->drawn = input->position;
    ++input->draws;
}

static void CheckCursorDraw(TestCursorInput *input, LONG x, LONG y, LONG drawn_x) {
    input->position = (POINT){x, y};
    input->draws = 0;
    RuntimeUiCursorDraw(input, NULL);
    REQUIRE(input->draws == (drawn_x >= 0 ? 1u : 0u));
    if (input->draws != 0) REQUIRE(input->drawn.x == drawn_x && input->drawn.y == y);
    REQUIRE(input->position.x == x && input->position.y == y);
}

static void TestUiCursorBounds(void) {
    TestCursorInput input = {0};
    g_original_ui_cursor_draw = TestDrawCursor;
    g_widescreen = true;
    g_map_frame = 1;
    g_cursor_map_active = 0;
    *(uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS = 0;
    /* The startup crash entered this shift with the fixed viewport's sentinel. */
    CheckCursorDraw(&input, -1, -1, -1);
    CheckCursorDraw(&input, 0, 0, SIDE);
    CheckCursorDraw(&input, GAME_CLIENT_WIDTH - 1, GAME_CLIENT_HEIGHT - 1,
                    GAME_CLIENT_WIDTH - 1 + SIDE);
    CheckCursorDraw(&input, GAME_CLIENT_WIDTH, 0, -1);

    g_cursor_map_active = 1;
    CheckCursorDraw(&input, WIDESCREEN_CLIENT_WIDTH - 1, 0, WIDESCREEN_CLIENT_WIDTH - 1);
    CheckCursorDraw(&input, WIDESCREEN_CLIENT_WIDTH, 0, -1);
    CheckCursorDraw(&input, 100, -1, -1);
    CheckCursorDraw(&input, 100, GAME_CLIENT_HEIGHT, -1);

    g_widescreen = false;
    g_map_frame = g_cursor_map_active = 0;
    CheckCursorDraw(&input, -1, 0, -1);
    CheckCursorDraw(&input, 100, 100, 100);
}

static void __fastcall TestDrawMapSprite(void *sprite, void *unused_edx, int mode) {
    (void)unused_edx;
    REQUIRE(sprite == g_test_sprites[1] && mode == 7);
    ++g_test_draws[1];
}

static void TestSystemCursor(void) {
    TestCursorInput input = {0};
    g_original_ui_cursor_draw = TestDrawCursor;
    g_test_globals.renderer = 0;
    g_display_mode = CASTLE_WINDOWED;
    g_cursor_lock = false;
    CheckCursorDraw(&input, 100, 100, -1);
    g_cursor_lock = true;
    CheckCursorDraw(&input, 100, 100, 100);
    g_cursor_lock = false;

    g_original_map_sprite_draw = TestDrawMapSprite;
    g_test_globals.cursor_sprite = (uintptr_t)g_test_sprites[0];
    g_test_draws[1] = 0;
    RuntimeMapSpriteDraw(g_test_sprites[0], NULL, 7);
    REQUIRE(g_test_draws[1] == 0);
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    REQUIRE(g_test_draws[1] == 1);

    /* The shared wide map hook also runs with the native in-game cursor. */
    g_widescreen = true;
    g_test_globals.cursor_sprite = (uintptr_t)g_test_sprites[1];
    g_cursor_lock = true;
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    g_cursor_lock = false;
    g_display_mode = CASTLE_FULLSCREEN;
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    REQUIRE(g_test_draws[1] == 3);
    g_test_globals.cursor_sprite = 0;
    g_widescreen = false;
}

static int CameraOperand(uintptr_t address) {
    for (size_t i = 0; i < _countof(camera_offsets); ++i)
        if (camera_offsets[i].address == address) return camera_offsets[i].wide;
    REQUIRE(false);
    return 0;
}

/* Model sub_44B360 using the operands actually installed by the runtime. */
static int FollowCamera(int x, int target, int right) {
    if (target < x + CameraOperand(MAP_CAMERA_LEFT_ADDRESS))
        x = target + CameraOperand(MAP_CAMERA_LEFT_REPOSITION_ADDRESS);
    if (target > x + CameraOperand(MAP_CAMERA_RIGHT_ADDRESS))
        x = target + CameraOperand(MAP_CAMERA_RIGHT_REPOSITION_ADDRESS);
    if (x < 0) x = 0;
    if (x + WIDESCREEN_CLIENT_WIDTH > right) x = right - WIDESCREEN_CLIENT_WIDTH;
    return x;
}

static void TestCameraFollow(void) {
    RuntimeCameraResetLeft();
    int initial = g_test_globals.camera[0];
    REQUIRE(FollowCamera(initial, 718, 3840) == 334 - SIDE); /* Jiuquan */
    REQUIRE(FollowCamera(initial, 444, 960) == 0);          /* Inn */
    REQUIRE(FollowCamera(initial, 1600, 1920) == 1920 - WIDESCREEN_CLIENT_WIDTH);
    RuntimeCameraResetRight();
    REQUIRE(FollowCamera(g_test_globals.camera[0], 1100, 1920)
            == 800 - SIDE);

    /* Turn around at each edge. The camera holds for 128 pixels. */
    int x = FollowCamera(initial, 713, 1920);
    for (int target = 713; target <= 851; ++target) {
        x = FollowCamera(x, target, 1920);
        REQUIRE(x == target - 384 - SIDE);
    }
    for (int target = 851; target >= 677; --target) {
        x = FollowCamera(x, target, 1920);
        REQUIRE(x == (target >= 723 ? 851 - 384 : target - 256) - SIDE);
    }
    for (int target = 677; target <= 833; ++target) {
        x = FollowCamera(x, target, 1920);
        REQUIRE(x == (target <= 805 ? 677 - 256 : target - 384) - SIDE);
    }
}

static int __cdecl TestCameraUpdate(void) { return 42; }

static uint8_t __cdecl TestEndEvent(void) {
    g_test_globals.script_event = 0;
    return 1;
}

static uintptr_t __cdecl TestActorCommand(const void *record) {
    return (uintptr_t)record;
}

static uintptr_t __cdecl TestBounds(int left, int top, int right, int bottom, int width, int height) {
    REQUIRE(top == 0 && bottom == 480 && height == 480 && width == 864);
    REQUIRE((left == 0 && right == 960) || (left == -112 && right == 752));
    return 1;
}

static int g_actor_blits, g_actor_calls;

static int __fastcall CountActorBlit(int32_t *image, void *edx, uintptr_t map,
                                     int mode, int a, int b, int c) {
    (void)image; (void)edx; (void)map; (void)mode; (void)a; (void)b; (void)c;
    ++g_actor_blits;
    return 1;
}

static void __fastcall DrawTestActor(void *sprite, void *edx, int mode) {
    (void)edx; (void)mode;
    int32_t *image = *(int32_t **)((uint8_t *)sprite + MAP_SPRITE_IMAGE_OFFSET);
    DrawMapUiSprite(MAP_SPRITE_EXTRA_CALL_ADDRESS + 5, image, 0, 0, 0, 0, 0);
    DrawMapUiSprite(MAP_SPRITE_BODY_CALL_ADDRESS + 5, image, 0, 0, 0, 0, 0);
    ++g_actor_calls; /* Native sound dispatch still runs. */
}

static void CheckActor(void *sprite, bool visible) {
    g_actor_calls = g_actor_blits = 0;
    RuntimeMapSpriteDraw(sprite, NULL, 0);
    REQUIRE(g_actor_calls == 1 && g_actor_blits == (visible ? 2 : 0));
    REQUIRE(!g_hidden_map_image);
}

static void TestScriptActors(void) {
    Setup(true);
    g_widescreen = true;
    g_original_map_bounds = TestBounds;
    g_original_camera_update = TestCameraUpdate;
    g_original_script_end = TestEndEvent;
    g_original_command_factory = TestActorCommand;
    g_original_map_sprite_draw = DrawTestActor;
    g_original_map_ui_sprite = CountActorBlit;
    uint8_t target[MAP_SPRITE_SIZE] = {0}, sprite[MAP_SPRITE_SIZE] = {0};
    uint8_t record[551] = "actor", image[132] = {0}, resource[256] = "SF2";
    int32_t *focus = (int32_t *)(target + MAP_SPRITE_X_OFFSET);
    int32_t *x = (int32_t *)image;
    int32_t *done = (int32_t *)(sprite + MAP_SPRITE_MOVE_DONE_OFFSET);
    int32_t *dest = (int32_t *)(sprite + MAP_SPRITE_DEST_X_OFFSET);
    SetTestPointer(sprite, MAP_SPRITE_RECORD_OFFSET, record);
    SetTestPointer(sprite, MAP_SPRITE_IMAGE_OFFSET, image);
    record[MAP_RECORD_DIRECTIONS_OFFSET] = 8;
    SetTestPointer(image, MAP_IMAGE_DATA_OFFSET, resource);
    SetTestPointer(image, MAP_IMAGE_FRAMES_OFFSET, resource + 64);
    *(uint32_t *)(image + MAP_IMAGE_FRAME_OFFSET) = 1;
    *(uint32_t *)(image + MAP_IMAGE_EXTRA_OFFSET) = 1;
    *(uint16_t *)(resource + 20) = 2;
    *(uint32_t *)(resource + 22) = 64;
    *(uint32_t *)(resource + 26) = 192;
    *(uint32_t *)(resource + 64) = 80;
    *(uint32_t *)(resource + 68) = 180;
    const int32_t shadow[] = {302, 253, 37, 15}, body[] = {310, 178, 22, 87};
    memcpy(resource + 80, shadow, sizeof(shadow));
    memcpy(resource + 180, body, sizeof(body));
    *x = 820 - 320;
    *done = 1;
    g_test_globals.player = sprite;
    g_test_globals.camera_target = (uintptr_t)target;
    g_test_globals.cursor_sprite = 0;
    g_test_globals.script_event = 10;
    REQUIRE(RuntimeMapLoad(g_test_scene, NULL, "map") == 5 && g_view);
    RuntimeMapBounds(0, 0, 960, 480, 864, 480);
    RuntimeCameraResetLeft();
    MarkMapFrame((uintptr_t)g_test_scene);
    CheckActor(sprite, true); /* No camera tick yet. */
    REQUIRE(RuntimeCameraUpdate() == 42 && g_view->x == 0);
    CheckActor(sprite, false);
    *x = 657 - 320;
    CheckActor(sprite, true); /* Just one column of the shadow remains. */
    *x += 1;
    CheckActor(sprite, false);
    ++g_test_globals.camera[0]; /* Shake only this frame. */
    CheckActor(sprite, true);
    --g_test_globals.camera[0];
    *x = 820 - 320;
    *focus = 900;
    g_test_globals.camera[0] = 96;
    REQUIRE(RuntimeCameraUpdate() == 42 && g_view->x == 320);
    CheckActor(sprite, true);
    *x = 100 - 320;
    CheckActor(sprite, false); /* Left margin at the right clamp. */
    *focus = 400;
    RuntimeCameraUpdate();
    REQUIRE(g_view->x == 144);
    RuntimeCameraResetLeft();
    RuntimeCameraUpdate();
    REQUIRE(g_view->x == 64);
    RuntimeCameraResetRight();
    REQUIRE(g_view->x == 800 && g_test_globals.camera[0] == 688);
    RuntimeCameraResetLeft();
    *focus = 0;
    RuntimeCameraUpdate();
    *x = 820 - 320;
    g_test_globals.player = target;
    CheckActor(sprite, true); /* Ordinary NPC. */
    struct { uint32_t op; char name[20]; } command = {11, "ACTOR"};
    RuntimeCommandFactory(&command);
    CheckActor(sprite, false); /* Spawn at the default map position. */
    record[MAP_RECORD_DIRECTIONS_OFFSET] = 0;
    CheckActor(sprite, true); /* Independent animation. */
    record[MAP_RECORD_DIRECTIONS_OFFSET] = 4;
    *done = 0;
    dest[0] = 780;
    dest[1] = 306;
    CheckActor(sprite, false);
    dest[0] = 550;
    CheckActor(sprite, true);
    dest[0] = 780;
    CheckActor(sprite, true); /* Continuous exit. */
    *done = 1;
    CheckActor(sprite, false);
    command.op = 12;
    RuntimeCommandFactory(&command);
    CheckActor(sprite, false); /* Removal can fade out over multiple frames. */
    command.op = 1;
    RuntimeCommandFactory(&command);
    CheckActor(sprite, true);
    command.op = 20;
    RuntimeCommandFactory(&command);
    CheckActor(sprite, false);
    uint8_t other[sizeof(g_test_scene)] = {0};
    RuntimeMapLoad(other, NULL, "second");
    RuntimeMapBounds(0, 0, 640, 480, 864, 480);
    RuntimeCameraUpdate();
    REQUIRE(g_view->left == 0 && g_view->right == 640 && g_view->x == 0);
    MarkMapFrame((uintptr_t)other);
    CheckActor(sprite, true);
    RuntimeMapSceneRelease(other, NULL);
    RuntimeMapResume(g_test_scene, NULL);
    MarkMapFrame((uintptr_t)g_test_scene);
    CheckActor(sprite, false);
    resource[0] = 0;
    CheckActor(sprite, true);
    resource[0] = 'S';
    REQUIRE(RuntimeScriptEnd() == 1 && g_view->count == 0);
    g_test_globals.player = sprite;
    CheckActor(sprite, true);
    /* Reloading into the same scene reuses its view without leaking duplicates. */
    REQUIRE(RuntimeMapLoad(g_test_scene, NULL, "reload") == 5 && g_view && !g_view->next);
    RuntimeMapSceneRelease(g_test_scene, NULL);
    REQUIRE(!g_view && !g_views);
    g_test_globals.player = NULL;
    g_test_globals.camera_target = 0;
}

static void __fastcall TestDrawNight(void *sprite, void *unused_edx, int mode) {
    TestDrawMapSprite(sprite, unused_edx, mode);
    /* The opaque night sprite now leaves equal margins on both sides. */
    for (int y = 0; y < GAME_CLIENT_HEIGHT; ++y)
        for (int x = SIDE; x < SIDE + GAME_CLIENT_WIDTH; ++x)
            g_test_map[y + BORDER_Y][x + BORDER_X] = 0x2108u;
}

static void TestJiuquanNight(bool rgb565) {
    Setup(rgb565);
    static const char night[] = "MP0801A\\POOL1A.SF2";
    char record[MAP_RECORD_SPRITE_PATH_OFFSET + 100] = {0};
    char *path = record + MAP_RECORD_SPRITE_PATH_OFFSET;
    SetTestPointer(g_test_sprites[1], MAP_SPRITE_RECORD_OFFSET, record);
    g_original_map_sprite_draw = TestDrawMapSprite;
    memcpy(path, night, sizeof(night));
    g_widescreen = false;
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    g_widescreen = true;
    path[sizeof(night) - 1] = 'x';
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    REQUIRE(g_test_draws[1] == 2 && memcmp(g_test_map, g_test_original, sizeof(g_test_map)) == 0);

    path[sizeof(night) - 1] = '\0';
    MarkMapFrame((uintptr_t)g_test_scene);
    g_original_map_sprite_draw = TestDrawNight;
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    REQUIRE(g_test_draws[1] == 3);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < PITCH; ++x) {
            uint16_t p = g_test_original[y][x];
            if (y >= BORDER_Y && y < BORDER_Y + GAME_CLIENT_HEIGHT &&
                x >= BORDER_X && x < BORDER_X + WIDESCREEN_CLIENT_WIDTH) {
                int r = (p >> (rgb565 ? 11 : 10)) & 31;
                int g = (p >> (rgb565 ? 6 : 5)) & 31;
                int b = p & 31;
                p = x >= BORDER_X + SIDE && x < BORDER_X + SIDE + GAME_CLIENT_WIDTH ? 0x2108u :
                    (uint16_t)(((r / 4) << (rgb565 ? 11 : 10)) |
                               ((g / 4) << (rgb565 ? 6 : 5)) | ((b + 1) / 4));
            }
            REQUIRE(g_test_map[y][x] == p);
        }
    }
    g_original_map_sprite_draw = TestDrawMapSprite;
    static const int trees[] = {1, 2, 6, 8, 9};
    for (size_t i = 0; i < _countof(trees); ++i) {
        sprintf_s(path, 100, "Mp0801a\\nn0801a-%02d.SF2", trees[i]);
        RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    }
    REQUIRE(g_test_draws[1] == 3);
    strcpy_s(path, 100, "Mp0801a\\nn0801a-07.SF2");
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    REQUIRE(g_test_draws[1] == 4);
    MarkMapFrame((uintptr_t)g_test_scene);
    strcpy_s(path, 100, "Mp0801a\\nn0801a-08.SF2");
    RuntimeMapSpriteDraw(g_test_sprites[1], NULL, 7);
    REQUIRE(g_test_draws[1] == 5);
    SetTestPointer(g_test_sprites[1], MAP_SPRITE_RECORD_OFFSET, NULL);
    g_widescreen = false;
}

static void TestBattleCapture(void) {
    Setup(true);
    MarkMapFrame((uintptr_t)g_test_scene);
    PrepareWidescreenFrame();
    for (int wide_map = 1; wide_map >= 0; --wide_map) {
        int32_t stride = GAME_CLIENT_WIDTH + 2 * BORDER_X;
        int32_t x = BORDER_X;
        AdjustBattleCapture(&stride, &x);
        REQUIRE(stride == PITCH && x == BORDER_X + wide_map * SIDE);
        /* Match the game's snapshot copy across every row, including the bottom. */
        for (size_t row = 0; row < GAME_CLIENT_HEIGHT; ++row) {
            size_t offset = (row + BORDER_Y) * (size_t)stride + (size_t)x;
            const uint8_t *source = (const uint8_t *)g_test_map + offset * sizeof(uint16_t);
            REQUIRE(memcmp(source, &g_test_original[row + BORDER_Y][BORDER_X + wide_map * SIDE],
                           GAME_CLIENT_WIDTH * sizeof(uint16_t)) == 0);
        }
        g_test_scene[MAP_SCENE_RENDER_SUPPRESSED_OFFSET] = 1;
        PrepareWidescreenFrame();
    }
}

static void TestCursorOutputSize(void) {
    Setup(true);
    static const struct { int height, size; DWORD hotspot; } outputs[] = {
        {1080, 9, 6}, {2160, 18, 13}, {1000, 8, 6},
    };
    /* A single pixel three places above and left of the hotspot gives a
       4x4 sprite. Reuse it to exercise the cache across monitor changes. */
    for (size_t i = 0; i < _countof(outputs); ++i) {
        REQUIRE(BeginWindowedCursorFrame((uintptr_t)g_test_renderer, 100, 100));
        size_t pixel = (BORDER_Y + 97) * PITCH + BORDER_X + 97;
        WindowedCursorPixels(false)[pixel] = WindowedCursorPixels(true)[pixel] = 0xF800;
        EndWindowedCursorFrame();
        PresentWindowedCursor(NULL, outputs[i].height);
        ICONINFO icon;
        BITMAP bitmap;
        REQUIRE(GetIconInfo(GetWindowedCursor(), &icon));
        REQUIRE(GetObjectW(icon.hbmColor, sizeof(bitmap), &bitmap) == sizeof(bitmap));
        REQUIRE(bitmap.bmWidth == outputs[i].size && bitmap.bmHeight == outputs[i].size);
        REQUIRE(icon.xHotspot == outputs[i].hotspot && icon.yHotspot == outputs[i].hotspot);
        DeleteObject(icon.hbmMask);
        DeleteObject(icon.hbmColor);
    }
    ReleaseWindowedCursor();
}

static void TestLogicPacing(void) {
    g_frame_pacing = true;
    const uint32_t stopped = 0, running = 1;
    const int render_periods[] = {20, 25, 40, 60};
    for (size_t i = 0; i < _countof(render_periods); ++i) {
        g_test_globals.timer_interval = 10;
        g_test_globals.timer_divisor = 5;
        g_test_counter = 0;
        PrepareFrameTimer(&stopped);
        REQUIRE(g_test_globals.timer_interval == 4);
        PrepareFrameTimer(&running);
        REQUIRE(g_test_globals.timer_interval == 4);

        int updates = 0;
        int step = render_periods[i];
        for (g_test_counter = step; g_test_counter <= 2000; g_test_counter += step) {
            updates += ShouldRunGameLogic();
        }
        /* Even at 25 presents/sec, retain 20 updates/sec. If work takes over
           50ms, update on each available frame without running extra ticks. */
        REQUIRE(updates == (step <= 50 ? 40 : 2000 / step));
    }
    g_test_counter += 2000;
    REQUIRE(ShouldRunGameLogic());
    g_test_counter += 20;
    REQUIRE(!ShouldRunGameLogic());
}

static int g_test_logic_calls;
static void __cdecl CountLogicTick(void) { ++g_test_logic_calls; }

static void TestGameSpeed(void) {
    g_frame_pacing = true;
    const uint32_t stopped = 0, running = 1;
    const int rates[] = {20, 25, 30, 35, 40, 45, 50, 55, 60, 10, 15};
    g_display_mode = CASTLE_WINDOWED;
    g_dynamic_game_speed = true;
    g_test_keys[VK_CONTROL] = INT16_MIN;
    g_original_game_logic_tick = CountLogicTick;
    for (int fallback = 0; fallback <= 1; ++fallback) {
        g_test_counter_unavailable = fallback != 0;
        g_test_counter = 0;
        g_test_globals.timer_interval = 10;
        g_test_globals.timer_divisor = 5;
        PrepareFrameTimer(&stopped);
        REQUIRE(g_test_globals.timer_interval == 3);
        const int step = g_test_globals.timer_interval * g_test_globals.timer_divisor;
        for (size_t i = 0; i < _countof(rates); ++i) {
            g_test_logic_calls = 0;
            /* Three seconds per speed, without restarting the timer on changes. */
            for (int ms = step; ms <= 3000; ms += step) {
                g_test_counter += step;
                PrepareFrameTimer(&running);
                GameLogicTickHook();
            }
            REQUIRE(g_test_logic_calls == 3 * rates[i]);
            REQUIRE(RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F9, 0) == 0);
            REQUIRE(RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F9, 1u << 30) == 0);
        }
        REQUIRE(g_game_speed_x4 == NORMAL_SPEED_X4);
    }
    g_original_game_logic_tick = NULL;
    g_frame_pacing = false;
    g_test_counter_unavailable = false;
    g_dynamic_game_speed = false;
    g_test_keys[VK_CONTROL] = 0;
}

static BOOL WINAPI ReadTestScreenCursor(LPPOINT point) {
    *point = g_test_screen_cursor;
    return TRUE;
}

static BOOL WINAPI WriteTestScreenCursor(int x, int y) {
    g_test_screen_cursor = (POINT){x, y};
    return TRUE;
}

static const struct { uint32_t scale2; LONG width, wide_width, height; } sizes[] = {
    {2, 640, 864, 480}, {3, 960, 1280, 720}, {4, 1280, 1712, 960},
    {5, 1600, 2144, 1200}, {6, 1920, 2560, 1440}, {7, 1440, 1920, 1080},
};

static int g_drawn_panel_x;

static uint8_t __fastcall ReadPanelX(void *panel) {
    g_drawn_panel_x = *(int32_t *)((uint8_t *)panel + UI_OBJECT_X_OFFSET);
    return 42;
}

static void CheckPanel(uint8_t *panel, uintptr_t vtable, int x, int expected) {
    *(uintptr_t *)panel = vtable;
    *(int32_t *)(panel + UI_OBJECT_X_OFFSET) = x;
    REQUIRE(RuntimeUiObjectDraw(panel, NULL) == 42);
    REQUIRE(g_drawn_panel_x == expected && *(int32_t *)(panel + UI_OBJECT_X_OFFSET) == x);
}

static unsigned pose_changes, archive_registers;
static uint8_t __fastcall TestRegisterArchive(void *manager, void *edx, const char *path, const char *key) {
    (void)manager;
    (void)edx;
    (void)path;
    (void)key;
    ++archive_registers;
    return 1;
}

static int __fastcall TestActorUpdate(void *actor) {
    (void)actor;
    return 42;
}

static uint8_t __fastcall TestSetPose(void *actor, void *edx, int pose, int a, int b) {
    (void)edx;
    REQUIRE(pose == 103 && !a && !b);
    ++pose_changes;
    const char *name = IdlePoseName(actor);
    sprintf_s((char *)actor + 0xBA8, 64, "FIGHT\\%.3s\\%s.SF2", name, name);
    return 1;
}

static void TestBattleWeakPose(void) {
    int32_t data[0xDE4 / 4] = {0};
    uint8_t *actor = (uint8_t *)data;
    int32_t *role = data + 0x84C / 4;
    memcpy(actor + 0xAD4, "STN0080", 8);
    memcpy(actor + 0xAE8, "WEK0080", 8);
    memcpy(actor + 0xBA8, "FIGHT\\stn\\STN0080.SF2", sizeof("FIGHT\\stn\\STN0080.SF2"));
    register_archive = TestRegisterArchive;
    update_actor = TestActorUpdate;
    archive_registers = 0;
    REQUIRE(RegisterBattleArchive(NULL, NULL, "StnDir.DAT", "stn") == 1 && weak_archive_loaded && archive_registers == 2);
    REQUIRE(RegisterBattleArchive(NULL, NULL, "StnDir.DAT", "stn") == 1 && archive_registers == 3);
    weak_archive_loaded = false;
    role[0] = 8;
    role[11] = 803;
    role[12] = 100;
    data[0xCEC / 4] = 103;
    REQUIRE(UpdateBattlePose(actor) == 42 && !pose_changes);
    weak_archive_loaded = true;
    data[0xCEC / 4] = 104;
    REQUIRE(UpdateBattlePose(actor) == 42 && !pose_changes);
    data[0xCEC / 4] = 103;
    role[0] = 9;
    REQUIRE(UpdateBattlePose(actor) == 42 && !pose_changes);
    role[0] = 8;
    role[12] = 0;
    REQUIRE(UpdateBattlePose(actor) == 42 && !pose_changes);
    role[12] = 100;
    actor[0xBA8] = '\0';
    REQUIRE(UpdateBattlePose(actor) == 42 && !pose_changes);
    memcpy(actor + 0xBA8, "OTHER\\STN0080.SF2", sizeof("OTHER\\STN0080.SF2"));
    REQUIRE(UpdateBattlePose(actor) == 42 && !pose_changes);
    memcpy(actor + 0xBA8, "FIGHT\\stn\\STN0080.SF2", sizeof("FIGHT\\stn\\STN0080.SF2"));
    REQUIRE(UpdateBattlePose(actor) == 42 && pose_changes == 1);
    REQUIRE(!strcmp((char *)actor + 0xBA8, "FIGHT\\WEK\\WEK0080.SF2"));
    REQUIRE(UpdateBattlePose(actor) == 42 && pose_changes == 1);
    role[12] = 101;
    memcpy(actor + 0xAD4, "BAD0080", 8);
    REQUIRE(UpdateBattlePose(actor) == 42 && pose_changes == 1);
    memcpy(actor + 0xAD4, "STN0080", 8);
    REQUIRE(UpdateBattlePose(actor) == 42 && pose_changes == 2);
    REQUIRE(!strcmp((char *)actor + 0xBA8, "FIGHT\\STN\\STN0080.SF2"));
    weak_archive_loaded = false;
    register_archive = NULL;
    update_actor = NULL;
}

static void TestBattleIcons(uint8_t *menu) {
    uint8_t party[0x5C0] = {0}, inspect[0x580] = {0}, status[0x5C4] = {0}, left[0x59C] = {0};
    uint8_t control[32] = {0}, sprite[0x360] = {0}, resource[0x134] = {0}, data[512] = "SF2";
    int32_t role[149] = {0}, enemy[149] = {0};
    uint8_t frames[STATUS_SLOTS];
    role[12] = enemy[12] = 1;
    icons_mode = ICONS_STANDARD;
    role[135] = 1;
    REQUIRE(ActiveBattleIcons(role, frames) == 0);
    role[141] = 1;
    REQUIRE(ActiveBattleIcons(role, frames) == 1 && frames[0] == 15);
    icons_mode = ICONS_MOD300;
    REQUIRE(ActiveBattleIcons(role, frames) == 2 && frames[0] == 21 && frames[1] == 15);
    icons_mode = ICONS_STANDARD;
    for (int i = 122; i <= 148; ++i) role[i] = 1;
    static const uint8_t full[] = {1, 2, 7, 17, 14, 10, 5, 18, 8, 20, 15, 9, 16, 22};
    REQUIRE(ActiveBattleIcons(role, frames) == STATUS_SLOTS && !memcmp(frames, full, sizeof(full)));
    icons_mode = ICONS_MOD300;
    role[136] = role[124] = 0;
    REQUIRE(ActiveBattleIcons(role, frames) == STATUS_SLOTS);
    REQUIRE(frames[7] == 21 && frames[10] == 15 && frames[11] == 24 && frames[13] == 23);
    icons_mode = ICONS_OFF;
    memset(role + 122, 0, 27 * sizeof(*role));
    role[141] = enemy[141] = 1;
    g_test_party[3] = role;
    *(uintptr_t *)menu = BATTLE_DIAL_VTABLE;
    *(uintptr_t *)status = BATTLE_STATUS_VTABLE;
    *(uintptr_t *)left = BATTLE_STATUS_LEFT_VTABLE;
    SetTestPointer(menu, BATTLE_STATUS_MENU_OFFSET, status);
    SetTestPointer(status, BATTLE_STATUS_LEFT_OFFSET, left);
    SetTestPointer(left, BATTLE_STATUS_FIRST_ICON_OFFSET, control);
    SetTestPointer(control, UI_CONTROL_SPRITE_OFFSET, sprite);
    SetTestPointer(sprite, BATTLE_SPRITE_RESOURCE_OFFSET, resource);
    SetTestPointer(resource, BATTLE_SF2_HEADER_OFFSET, data);
    sprite[8] = resource[BATTLE_SF2_LOADED_OFFSET] = 1;
    *(uint32_t *)(resource + BATTLE_SF2_SIZE_OFFSET) = sizeof(data);
    data[7] = 64; data[9] = 48;
    /* All frames reference a single 25x25 image in a 64x48 tile. */
    data[20] = 25; data[22] = 64; data[26] = 196;
    for (int i = 0; i < 25; ++i) data[64 + i * 4] = 164;
    data[164 + 84] = 1;
    data[30] = 1; *(uint32_t *)(data + 32) = 260; data[36] = 30;
    *(uint32_t *)(data + 260) = 264;
    data[264] = data[266] = 1; data[268] = data[272] = ICON_SIZE;
    data[40] = 2; *(uint32_t *)(data + 42) = 292; data[46] = 84;
    *(uint32_t *)(data + 292) = 300;
    for (int i = 0; i < ICON_SIZE; ++i) {
        data[300 + 3 * i] = 0xFF;
        data[301 + 3 * i] = 0x34;
        data[302 + 3 * i] = 0x12;
    }
    party[UI_OBJECT_ENABLED_OFFSET] = party[UI_OBJECT_VISIBLE_OFFSET] = 1;
    inspect[UI_OBJECT_ENABLED_OFFSET] = inspect[UI_OBJECT_VISIBLE_OFFSET] = 1;
    *(int32_t *)(party + BATTLE_PARTY_PANEL_INDEX_OFFSET) = 3;
    *(int32_t *)(party + UI_OBJECT_Y_OFFSET) = 18;
    *(int32_t *)(inspect + UI_OBJECT_Y_OFFSET) = 355;
    for (int wide = 0; wide <= 1; ++wide) {
        g_widescreen = wide != 0;
        int x = 14 + (wide ? SIDE : 0);
        uint16_t *face = &g_test_map[BORDER_Y + 60][BORDER_X + x];
        uint16_t *below = &g_test_map[BORDER_Y + 94][BORDER_X + x];
        uint16_t *right = &g_test_map[BORDER_Y + 362][BORDER_X + 259];
        face[1] = face[30 * PITCH + 1] = below[1] = below[PITCH + 1] = *right = 0x5678;
        CheckPanel(party, BATTLE_PARTY_PANEL_VTABLE, 14, x);
        REQUIRE(below[PITCH + 1] == 0x5678);
        icons_mode = ICONS_STANDARD;
        *(uint32_t *)(data + 296) = 374; /* Truncated last row must not borrow the next tile. */
        CheckPanel(party, BATTLE_PARTY_PANEL_VTABLE, 14, x);
        REQUIRE(below[PITCH + 1] == 0x5678);
        *(uint32_t *)(data + 296) = 375;
        CheckPanel(party, BATTLE_PARTY_PANEL_VTABLE, 14, x);
        REQUIRE(face[1] == 0x5678 && face[30 * PITCH + 1] == 0x5678);
        REQUIRE(below[1] == 0 && below[PITCH + 1] == 0x1234 && below[25 * PITCH + 25] == 0x1234);
        below[PITCH + 1] = 0x5678;
        role[141] = 0;
        CheckPanel(party, BATTLE_PARTY_PANEL_VTABLE, 14, x);
        REQUIRE(below[PITCH + 1] == 0x5678);
        role[141] = 1;
        CheckPanel(inspect, BATTLE_INSPECT_VTABLE, 5, 5);
        REQUIRE(*right == 0x5678);
        SetTestPointer(inspect, BATTLE_INSPECT_ROLE_OFFSET, enemy);
        enemy[122] = enemy[125] = enemy[127] = 1;
        right[26] = right[78 * PITCH] = 0x5678;
        CheckPanel(inspect, BATTLE_INSPECT_VTABLE, 5, 5);
        REQUIRE(*right == 0x1234 && right[78 * PITCH] == 0x1234 && right[26] == 0x5678);
        status[UI_OBJECT_VISIBLE_OFFSET] = 1;
        enemy[126] = 1;
        *right = right[26 * PITCH + 26] = 0x5678;
        CheckPanel(inspect, BATTLE_INSPECT_VTABLE, 5, 5);
        REQUIRE(*right == 0x1234 && right[26] == 0x1234 && right[26 * PITCH + 26] == 0x5678);
        for (int i = 122; i <= 148; ++i) role[i] = enemy[i] = 1;
        below[79 * PITCH + 53] = right[26 * PITCH + 78] = right[52 * PITCH + 78] = 0x5678;
        CheckPanel(party, BATTLE_PARTY_PANEL_VTABLE, 14, x);
        CheckPanel(inspect, BATTLE_INSPECT_VTABLE, 5, 5);
        REQUIRE(face[1] == 0x5678 && face[30 * PITCH + 1] == 0x5678);
        REQUIRE(below[PITCH + 79] == 0x1234 && below[27 * PITCH + 1] == 0x1234);
        REQUIRE(below[79 * PITCH + 27] == 0x1234 && below[79 * PITCH + 53] == 0x5678);
        REQUIRE(right[26 * PITCH + 78] == 0x1234 && right[52 * PITCH + 78] == 0x5678);
        memset(role + 122, 0, 27 * sizeof(*role));
        memset(enemy + 122, 0, 27 * sizeof(*enemy));
        role[141] = enemy[141] = 1;
        enemy[12] = 0;
        status[UI_OBJECT_VISIBLE_OFFSET] = 0;
        *right = 0x5678;
        CheckPanel(inspect, BATTLE_INSPECT_VTABLE, 5, 5);
        REQUIRE(*right == 0x5678);
        enemy[12] = 1;
        SetTestPointer(inspect, BATTLE_INSPECT_ROLE_OFFSET, NULL);
        icons_mode = ICONS_OFF;
    }
    g_test_party[3] = NULL;
    *(uintptr_t *)menu = 0;
    SetTestPointer(menu, BATTLE_STATUS_MENU_OFFSET, NULL);
}

static void TestBattleInspectPanel(void) {
    uint8_t panel[0x580] = {0}, other[0x580] = {0};
    int32_t actor[0xDE4 / 4] = {0};
    int32_t *action = &actor[BATTLE_ACTOR_ACTION_OFFSET / 4];
    int32_t *phase = &actor[BATTLE_ACTOR_PHASE_OFFSET / 4];
    panel[UI_OBJECT_ENABLED_OFFSET] = panel[UI_OBJECT_VISIBLE_OFFSET] = 1;
    g_original_ui_object_draw = ReadPanelX;
    for (int wide = 0; wide <= 1; ++wide) {
        g_widescreen = wide != 0;
        CheckPanel(panel, BATTLE_INSPECT_VTABLE, 5, 5);
        for (unsigned slot = 0; slot < BATTLE_ACTOR_COUNT; ++slot) {
            g_test_globals.battle_actors[slot] = (const uint8_t *)actor;
            *action = 3003; /* normal attack */
            *phase = 1003;
            CheckPanel(panel, BATTLE_INSPECT_VTABLE, 5, 5);
            *action = 3004;
            for (int frame = 1002; frame <= 1004; ++frame) {
                *phase = frame;
                g_drawn_panel_x = -1;
                REQUIRE(!RuntimeUiObjectDraw(panel, NULL) && g_drawn_panel_x == -1);
                REQUIRE(panel[UI_OBJECT_VISIBLE_OFFSET] && panel[UI_OBJECT_ENABLED_OFFSET]);
                CheckPanel(other, BATTLE_COMMAND_VTABLE, 535, wide ? 535 + 2 * SIDE : 535);
            }
            *phase = 1005;
            CheckPanel(panel, BATTLE_INSPECT_VTABLE, 5, 5);
            *action = 3009;
            CheckPanel(panel, BATTLE_INSPECT_VTABLE, 5, 5); /* item queued */
            *phase = 1006;
            REQUIRE(!RuntimeUiObjectDraw(panel, NULL));
            *phase = 1007;
            REQUIRE(!RuntimeUiObjectDraw(panel, NULL));
            actor[BATTLE_ACTOR_ID_OFFSET / 4] = -1; /* removed before the next tick */
            CheckPanel(panel, BATTLE_INSPECT_VTABLE, 5, 5);
            actor[BATTLE_ACTOR_ID_OFFSET / 4] = 0;
            *phase = 1001; /* mod returns to 1001, original to 1005 */
            CheckPanel(panel, BATTLE_INSPECT_VTABLE, 5, 5);
            g_test_globals.battle_actors[slot] = NULL;
        }
        /* A target dismissed by the game must stay hidden after playback. */
        g_test_globals.battle_actors[8] = (const uint8_t *)actor;
        *action = 3004;
        *phase = 1003;
        REQUIRE(!RuntimeUiObjectDraw(panel, NULL));
        panel[UI_OBJECT_VISIBLE_OFFSET] = 0;
        *phase = 1005;
        RuntimeUiObjectDraw(panel, NULL);
        REQUIRE(!panel[UI_OBJECT_VISIBLE_OFFSET]);
        g_test_globals.battle_actors[8] = NULL;
        panel[UI_OBJECT_VISIBLE_OFFSET] = 1;
    }
}

static void TestSettlementPanels(void *sf2) {
    uint8_t loot[0x580] = {0}, level[0x580] = {0};
    /* Both pages can be visible during the handoff to the level-up screen. */
    static const uint8_t visible[][2] = {{1, 0}, {1, 1}, {0, 1}};
    g_original_ui_object_draw = ReadPanelX;
    for (size_t i = 0; i < _countof(visible); ++i) {
        loot[UI_OBJECT_ENABLED_OFFSET] = loot[UI_OBJECT_VISIBLE_OFFSET] = visible[i][0];
        level[UI_OBJECT_ENABLED_OFFSET] = level[UI_OBJECT_VISIBLE_OFFSET] = visible[i][1];
        RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
        if (visible[i][0]) CheckPanel(loot, 0, 90, 90 + SIDE);
        if (visible[i][1]) CheckPanel(level, 0, 90, 90 + SIDE);
        const uint16_t *row = g_test_map[BORDER_Y] + BORDER_X;
        REQUIRE(row[0] == 57 + 60 && row[863] == 783 + 60);
        REQUIRE(row[SIDE] == 140 && row[SIDE + 639] == 779);
        g_logic_updated = true;
        PrepareWidescreenFrame();
        REQUIRE(BattleFramePresented());
        PrepareWidescreenFrame(); /* Hold the same layout between logic updates. */
        REQUIRE(BattleFramePresented());
    }
}

static uint8_t __fastcall HitCommand(void *button) {
    POINT p;
    REQUIRE(RuntimeGetCursorPos(&p));
    int top = *(int *)((uint8_t *)button + 56);
    return p.x >= 548 && p.x <= 638 && p.y >= top && p.y <= top + 30;
}

static uint8_t __stdcall SetTestPosition(int x, int y) {
    return RuntimeSetCursorPos(x, y) != FALSE;
}

static uint8_t __fastcall FinishTestCommand(void *object) {
    uint8_t *menu = object;
    const uint8_t *command = *(const uint8_t *const *)(menu + BATTLE_MENU_RESULT_OFFSET);
    menu[BATTLE_MENU_READY_OFFSET] = command[0];
    menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = 0;
    *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) = -1;
    return 42;
}

static void TestBattleCommandCursor(void) {
    uint8_t menu[0x600] = {0};
    int32_t command[26] = {0};
    SetTestPointer(menu, BATTLE_MENU_RESULT_OFFSET, command);
    g_original_battle_menu_update = FinishTestCommand;
    menu[BATTLE_DIAL_PLAYING_OFFSET] = 1;
    g_test_globals.battle_running = 1;
    /* The game already positions the cursor when reopening the bar. Only
       count moves made by the patch after the menu update returns. */
    static const struct {
        int32_t submenu, action;
        bool accepted, move;
    } cases[] = {
        {0, 1, true, true},   /* attack */
        {1, 7, true, true},   /* item */
        {2, 2, true, true},   /* skill */
        {3, 0, false, false}, /* status */
        {0, 1, false, false}, /* cancelled, stale action */
        {1, 7, false, false},
        {2, 2, false, false},
        {-1, 4, true, true},  /* direct commands */
        {-1, 2, true, true},
        {-1, 8, true, false}, /* switch */
        {2, 8, true, false},  /* actor became unavailable */
    };
    for (int wide = 0; wide <= 1; ++wide) {
        g_widescreen = wide != 0;
        g_display_mode = wide ? CASTLE_WINDOWED : CASTLE_BORDERLESS;
        g_original_ui_set_position = wide ? SetTestPosition : NULL;
        for (int realtime = 0; realtime <= 1; ++realtime) {
            g_full_realtime_battle = realtime != 0;
            for (size_t i = 0; i < ARRAYSIZE(cases); ++i) {
                command[0] = cases[i].accepted;
                command[23] = cases[i].action;
                menu[BATTLE_MENU_READY_OFFSET] = 0;
                menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = cases[i].submenu >= 0;
                *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) = cases[i].submenu;
                g_test_screen_cursor = (POINT){500, 400};
                REQUIRE(RuntimeBattleMenuUpdate(menu) == 42);
                if (cases[i].move) {
                    REQUIRE(g_test_screen_cursor.x == (wide ? 1878 : 1635) && g_test_screen_cursor.y == 315);
                } else {
                    REQUIRE(g_test_screen_cursor.x == 500 && g_test_screen_cursor.y == 400);
                }
                /* A pending command must not pull the mouse back every tick. */
                g_test_screen_cursor = (POINT){600, 200};
                REQUIRE(RuntimeBattleMenuUpdate(menu) == 42);
                REQUIRE(g_test_screen_cursor.x == 600 && g_test_screen_cursor.y == 200);
            }
        }
    }
    g_full_realtime_battle = false;
    g_original_battle_menu_update = NULL;
}

static int __fastcall ClickMask(void *button) {
    return RuntimeUiHitTest(button, NULL);
}

static uint8_t __fastcall CheckCursorTarget(void *sprite, void *edx, uintptr_t destination,
                                       int x, int y, int mode, int a, int b, int c) {
    (void)sprite; (void)edx; (void)mode; (void)a; (void)b; (void)c;
    const uintptr_t *target = (const uintptr_t *)destination;
    REQUIRE(target[0] == BORDER_X && target[1] == BORDER_Y && target[4] == (uintptr_t)g_test_map);
    REQUIRE(x == 684 && y == -3);
    return 1;
}

static void __fastcall DrawStartupCursor(void *input) {
    TestDrawCursor(input);
    REQUIRE(RuntimeUiSpriteBlit(NULL, NULL, BATTLE_SPRITE_TARGET_ADDRESS, 684, -3, 0, 0, 0, 0));
}

static void TestBattleUi(void *sf2) {
    uint8_t panel[0x600] = {0}, commands[0x5A8] = {0}, buttons[6][0x48] = {0}, mask[0x48] = {0};
    g_test_globals.battle_menu = (uintptr_t)panel;
    SetTestPointer(panel, BATTLE_COMMAND_MENU_OFFSET, commands);
    *(uintptr_t *)commands = BATTLE_COMMAND_VTABLE;
    for (int i = 0; i < 6; ++i) {
        SetTestPointer(buttons[i], UI_BUTTON_PARENT_X_OFFSET, commands + UI_OBJECT_X_OFFSET);
        *(int *)(buttons[i] + 56) = 125 + 31 * i;
    }
    *(int *)(mask + UI_BUTTON_WIDTH_OFFSET) = 640;
    *(int *)(mask + UI_BUTTON_HEIGHT_OFFSET) = 480;
    mask[UI_BUTTON_ENABLED_OFFSET] = 1;
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1920, 1080,
                                  NULL, NULL, GetModuleHandleW(NULL), NULL);
    REQUIRE(window);
    WriteRuntimeWindow(window);
    g_display_mode = CASTLE_WINDOWED;
    g_cursor_lock = true;
    g_original_get_cursor_pos = ReadTestScreenCursor;
    g_original_set_cursor_pos = WriteTestScreenCursor;
    g_original_ui_set_position = SetTestPosition;
    g_original_ui_hit_test = HitCommand;
    g_original_ui_object_draw = ReadPanelX;
    g_original_ui_cursor_draw = TestDrawCursor;
    /* Deferring auto-position must work even while IsMapActive() is still true. */
    g_map_active = 1;
    REQUIRE(SetUiPosition(BATTLE_COMMAND_POSITION_CALL + 5, 620, 140));
    REQUIRE(g_test_screen_cursor.x == 1627);
    g_map_active = 0;

    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    TestBattleInspectPanel();
    TestBattleIcons(panel);
    CheckPanel(panel, BATTLE_DIAL_VTABLE, 0, 224);
    CheckPanel(panel, BATTLE_COMMAND_VTABLE, 0, 224);
    CheckPanel(panel, 0, 5, SIDE + 5);
    CheckPanel(panel, BATTLE_INSPECT_VTABLE, -400, -400);
    CheckPanel(panel, 0, 260, 372);
    CheckPanel(panel, 0, -300, -300);
    CheckPanel(panel, 0, 700, 924);
    CheckPanel(panel, BATTLE_ITEM_LIST_VTABLE, -300, -300);
    CheckPanel(panel, BATTLE_ITEM_LIST_VTABLE, 292, 516);
    CheckPanel(panel, BATTLE_ITEM_TABS_VTABLE, 520, 744);
    CheckPanel(panel, BATTLE_ITEM_DESCRIPTION_VTABLE, 15, 239);
    CheckPanel(panel, BATTLE_ITEM_IMAGE_VTABLE, 98, 322);
    CheckPanel(panel, BATTLE_SKILL_DESCRIPTION_VTABLE, 30, 254);
    CheckPanel(panel, BATTLE_SKILL_LIST_VTABLE, 260, 484);
    CheckPanel(panel, BATTLE_SKILL_TABS_VTABLE, 520, 744);
    CheckPanel(panel, BATTLE_STATUS_LEFT_VTABLE, 26, 250);
    CheckPanel(panel, BATTLE_STATUS_RIGHT_VTABLE, 283, 507);
    *(uintptr_t *)panel = BATTLE_DIAL_VTABLE;
    /* Off-screen slide interpolation must be strictly monotonic with no jump. */
    int prev = -501;
    for (int sx = -500; sx <= 800; ++sx) {
        int drawn = sx + BattleUiOffset(0, sx);
        REQUIRE(drawn > prev && drawn - prev <= 3);
        prev = drawn;
    }
    uint16_t *row = &g_test_map[BORDER_Y][BORDER_X];
    REQUIRE(row[111] == 139 && row[112] == 140 && row[751] == 779 && row[752] == 780);
    TestCursorInput cursor = {0};
    CheckCursorDraw(&cursor, -112, 0, 0);
    CheckCursorDraw(&cursor, -1, 0, 111);
    CheckCursorDraw(&cursor, -1, -1, -1);
    CheckCursorDraw(&cursor, 751, 479, 863);
    CheckCursorDraw(&cursor, 752, 479, -1);
    /* First battle frame straight from wide map already carries [0, 864) cursor coords. */
    g_cursor_map_active = 1;
    CheckCursorDraw(&cursor, 760, 100, 760);
    CheckCursorDraw(&cursor, 863, 479, 863);
    g_cursor_map_active = 0;
    g_logic_updated = true;
    PrepareWidescreenFrame();
    REQUIRE(BattleFramePresented() && g_test_screen_cursor.x == 1878);
    REQUIRE(RuntimeUiHitTest(buttons[0], NULL));
    TestBattleCommandCursor();
    for (size_t i = 0; i < _countof(sizes); ++i) {
        RECT view = {-15, 5, sizes[i].wide_width - 15, sizes[i].height + 5};
        for (int x = -SIDE; x < GAME_CLIENT_WIDTH + SIDE; ++x)
            REQUIRE(BattleCursorX(view, BattleOutputX(view, x)) == x);
    }
    /* A 4:3 viewport has zero-width side strips; BattleOutputX stays inside it. */
    RECT square = {10, 20, 650, 500};
    REQUIRE(BattleOutputX(square, -SIDE) == 10 && BattleOutputX(square, GAME_CLIENT_WIDTH) == 649);
    REQUIRE(!RuntimeUiHitTest(NULL, NULL));
    for (int i = 0; i < 6; ++i) {
        REQUIRE(RuntimeSetCursorPos(585, 140 + 31 * i));
        REQUIRE(!RuntimeUiHitTest(buttons[i], NULL)); /* old position */
        REQUIRE(RuntimeSetCursorPos(585 + SIDE, 140 + 31 * i));
        for (int j = 0; j < 6; ++j)
            REQUIRE(RuntimeUiHitTest(buttons[j], NULL) == (i == j));
        POINT point;
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == 585 + SIDE);
    }
    uint8_t submenu[0x784] = {0}, child[0x580] = {0}, button[0x48] = {0};
    SetTestPointer(button, UI_BUTTON_PARENT_X_OFFSET, child + UI_OBJECT_X_OFFSET);
    *(int *)(button + 56) = 125;
    for (int skill = 0; skill <= 1; ++skill) {
        size_t owner = skill ? BATTLE_SKILLS_MENU_OFFSET : BATTLE_ITEMS_MENU_OFFSET;
        SetTestPointer(panel, owner, submenu);
        for (int tab = 0; tab <= 1; ++tab) {
            size_t slot = skill ? (tab ? BATTLE_SKILL_TABS_OFFSET : BATTLE_SKILL_LIST_OFFSET)
                                : (tab ? BATTLE_ITEM_TABS_OFFSET : BATTLE_ITEM_LIST_OFFSET);
            SetTestPointer(submenu, slot, child);
            REQUIRE(RuntimeSetCursorPos(585, 140) && !RuntimeUiHitTest(button, NULL));
            REQUIRE(RuntimeSetCursorPos(585 + SIDE, 140) && RuntimeUiHitTest(button, NULL));
            SetTestPointer(submenu, slot, NULL);
            REQUIRE(!RuntimeUiHitTest(button, NULL));
        }
        int x = skill ? 430 : 462;
        REQUIRE(SetUiPosition((skill ? BATTLE_SKILL_POSITION_CALL : BATTLE_ITEM_POSITION_CALL) + 5, x, 184));
        POINT point;
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == x + SIDE && point.y == 184);
        SetTestPointer(panel, owner, NULL);
    }
    REQUIRE(RuntimeSetCursorPos(-110, 0) && RuntimeUiHitTest(mask, NULL));
    /* Settlement uses the same 640x480 mask as cancel controls, but only
       a left click should advance a page from outside the center. */
    g_original_ui_click = ClickMask;
    uint32_t *keys = (uint32_t *)(mask + UI_BUTTON_PREVIOUS_KEYS_OFFSET);
    *keys = 1;
    REQUIRE(!PollUiClick(LOOT_CLICK_RETURN_ADDRESS, mask));
    *keys = UI_BUTTON_LEFT_MASK;
    REQUIRE(PollUiClick(LEVEL_UP_CLICK_RETURN_ADDRESS, mask));
    *keys = 0;
    REQUIRE(RuntimeUiHitTest(mask, NULL));
    g_original_ui_click = NULL;
    mask[UI_BUTTON_DISABLED_OFFSET] = 1;
    REQUIRE(!RuntimeUiHitTest(mask, NULL));
    REQUIRE(SetUiPosition(0, 182, 220) && g_test_screen_cursor.x == 650);
    REQUIRE(SetUiPosition(BATTLE_COMMAND_POSITION_CALL + 5, 620, 140) && g_test_screen_cursor.x == 1878);
    PrepareWidescreenFrame(); /* retained pixels */
    REQUIRE(BattleFramePresented());
    int32_t sx = 64, stride = 0;
    AdjustBattleCapture(&stride, &sx);
    REQUIRE(sx == 176 && stride == PITCH);
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    /* Selector runs after the new background but before the next HUD. */
    int32_t event[] = {182, 220, 182, 220, 2};
    REQUIRE(AllowUiEvent(BATTLE_TARGET_EVENT_CALL + 5, event));
    event[0] = -1;
    REQUIRE(!AllowUiEvent(BATTLE_TARGET_EVENT_CALL + 5, event));
    event[0] = 182;
    event[2] = 640;
    REQUIRE(!AllowUiEvent(BATTLE_TARGET_EVENT_CALL + 5, event));
    event[4] = 1;
    REQUIRE(AllowUiEvent(BATTLE_TARGET_EVENT_CALL + 5, event));
    PrepareWidescreenFrame();
    REQUIRE(BattleFramePresented()); /* Background-only draw also uses wide input. */
    g_logic_updated = true;
    PrepareWidescreenFrame();
    REQUIRE(!BattleFramePresented());
    /* Moving the cursor manually must cancel a deferred command reposition. */
    REQUIRE(SetUiPosition(BATTLE_COMMAND_POSITION_CALL + 5, 620, 140));
    g_test_screen_cursor.x -= 5;
    RuntimeUiSpriteBlit(sf2, NULL, BATTLE_SPRITE_TARGET_ADDRESS, -80, -60, 0, 0, 0, 0);
    g_logic_updated = true;
    PrepareWidescreenFrame();
    REQUIRE(BattleFramePresented() && g_test_screen_cursor.x == 1630);
    g_logic_updated = true;
    PrepareWidescreenFrame();
    REQUIRE(!BattleFramePresented());
    /* Reproduce the zero-origin target used before the title screen. */
    g_test_globals.sprite_target[0] = g_test_globals.sprite_target[1] = 0;
    g_original_ui_sprite_blit = CheckCursorTarget;
    g_original_ui_cursor_draw = DrawStartupCursor;
    g_map_frame = 1;
    CheckCursorDraw(&cursor, 571, 25, 683);
    REQUIRE(!g_test_globals.sprite_target[0] && !g_test_globals.sprite_target[1]);
    g_test_globals.sprite_target[0] = g_test_globals.sprite_target[1] = 1;
    CheckCursorDraw(&cursor, 571, 25, 683);
    REQUIRE(g_test_globals.sprite_target[0] == 1 && g_test_globals.sprite_target[1] == 1);
    g_test_globals.sprite_target[0] = g_test_globals.sprite_target[1] = 0;
    g_map_frame = 0;
    g_test_globals.battle_menu = 0;
    WriteRuntimeWindow(NULL);
    REQUIRE(DestroyWindow(window));
}

static void TestScaledWindow(void) {
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0,
                                  NULL, NULL, GetModuleHandleW(NULL), NULL);
    REQUIRE(window != NULL);
    g_display_mode = CASTLE_WINDOWED;
    g_widescreen = true;
    REQUIRE(CastleScale4(1) == 4 && CastleScale4(8) == 4);
    for (size_t i = 0; i < _countof(sizes); ++i) {
        RECT client;
        g_scale4 = CastleScale4(sizes[i].scale2);
        ResizeGameWindow(window);
        REQUIRE(GetClientRect(window, &client));
        REQUIRE(client.right == sizes[i].wide_width && client.bottom == sizes[i].height);
    }

    WriteRuntimeWindow(window);
    g_original_get_cursor_pos = ReadTestScreenCursor;
    g_original_set_cursor_pos = WriteTestScreenCursor;
    POINT origin = {0}, point;
    REQUIRE(ClientToScreen(window, &origin));
    g_map_active = g_cursor_map_active = 1;
    g_test_screen_cursor = (POINT){origin.x + 1919, origin.y + 1079};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == 863 && point.y == 479);

    /* A skipped map update still displays the uniformly scaled 864 pixels. */
    g_cursor_map_active = 0;
    g_test_screen_cursor = (POINT){origin.x + 248, origin.y};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
    REQUIRE(RuntimeSetCursorPos(0, 0) && g_test_screen_cursor.x == origin.x + 249);
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == 0 && point.y == 0);

    g_map_active = 0;
    for (LONG x = 239; x <= 1680; ++x) {
        g_test_screen_cursor = (POINT){origin.x + x, origin.y + 1079};
        REQUIRE(RuntimeGetCursorPos(&point));
        if (x < 240 || x >= 1680) REQUIRE(point.x == -1 && point.y == -1);
        else REQUIRE(point.x == (x - 240) * 640 / 1440 && point.y == 479);
    }
    for (int x = 0; x < GAME_CLIENT_WIDTH; ++x) {
        REQUIRE(RuntimeSetCursorPos(x, 0) && g_test_screen_cursor.x == origin.x + 240 + (x * 9 + 3) / 4);
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == x && point.y == 0);
    }

    g_widescreen = false;
    ResizeGameWindow(window);
    RECT client;
    REQUIRE(GetClientRect(window, &client) && client.right == 1440 && client.bottom == 1080);
    origin = (POINT){0};
    REQUIRE(ClientToScreen(window, &origin));
    g_test_screen_cursor = (POINT){origin.x - 1, origin.y};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
    g_display_mode = CASTLE_FULLSCREEN;
    WriteRuntimeWindow(NULL);
    REQUIRE(DestroyWindow(window));
}

static struct {
    SIZE screen;
    SIZE supported;
    DWORD bits;
    int attempts, clears, blits, draws, flips;
    RECT dest, source, bars[2];
    RECT sources[3], destinations[3];
    HRESULT blit_result, lock_result, dc_result;
    DDSURFACEDESC2 frame;
    HDC dc;
    int locks, unlocks, releases;
} g_display;

static HRESULT WINAPI ReadTestMode(LPDIRECTDRAW4 draw, LPDDSURFACEDESC2 desc) {
    (void)draw;
    REQUIRE(desc->dwSize == sizeof(*desc));
    desc->dwWidth = g_display.screen.cx;
    desc->dwHeight = g_display.screen.cy;
    return DD_OK;
}

static HRESULT WINAPI TryTestMode(LPDIRECTDRAW4 draw, DWORD width, DWORD height, DWORD bits,
                                  DWORD frequency, DWORD flags) {
    (void)draw;
    REQUIRE(frequency == 0 && flags == 0);
    ++g_display.attempts;
    if (width != (DWORD)g_display.supported.cx || height != (DWORD)g_display.supported.cy ||
        bits != g_display.bits) return DDERR_UNSUPPORTEDMODE;
    g_display.screen = g_display.supported;
    return DD_OK;
}

static IDirectDrawSurface4 g_test_surface;
static struct {
    LPDIRECTDRAWSURFACE4 surface;
    RECT source, dest;
    FrameColumns columns;
    const void *bgra;
    int calls, hides;
    bool success, vsync;
} g_shader;

bool TestShaderPresentSurface(HWND window, LPDIRECTDRAWSURFACE4 surface,
                              const RECT *source, const RECT *destination, const FrameColumns *columns,
                              bool vsync, const void **bgra) {
    REQUIRE(window == ReadRuntimeWindow() && source);
    REQUIRE((bgra != NULL) == g_gdi_scaling);
    if (bgra && g_shader.success) {
        REQUIRE(g_shader.bgra && !vsync);
        *bgra = g_shader.bgra;
    }
    g_shader.surface = surface;
    g_shader.source = *source;
    g_shader.dest = destination ? *destination : (RECT){0};
    g_shader.columns = columns ? *columns : (FrameColumns){0};
    g_shader.vsync = vsync;
    ++g_shader.calls;
    return g_shader.success;
}

void TestShaderHide(void) {
    ++g_shader.hides;
}

static HRESULT WINAPI TestDisplayBlit(LPDIRECTDRAWSURFACE4 back, LPRECT dest,
                                      LPDIRECTDRAWSURFACE4 frame, LPRECT source,
                                      DWORD flags, LPDDBLTFX fx) {
    REQUIRE(back != NULL && back != &g_test_surface);
    if (flags & DDBLT_COLORFILL) {
        REQUIRE(!frame && dest && !IsRectEmpty(dest) && !source);
        REQUIRE(fx && fx->dwSize == sizeof(*fx) && !fx->dwFillColor);
        g_display.bars[g_display.clears++ % 2] = *dest;
        return DD_OK;
    }
    REQUIRE(frame == &g_test_surface && source && dest && flags == DDBLT_WAIT);
    g_display.source = *source;
    g_display.dest = *dest;
    g_display.sources[g_display.blits % 3] = *source;
    g_display.destinations[g_display.blits % 3] = *dest;
    ++g_display.blits;
    if (SUCCEEDED(g_display.blit_result) && source->left == 0) ++g_display.draws;
    return g_display.blit_result;
}

static void CheckFixedBlits(int before, RECT viewport, LONG width) {
    REQUIRE(g_display.blits == before + 3);
    LONG left = viewport.left + (viewport.right - viewport.left - width) / 2;
    LONG src[] = {0, 112, 752, 864};
    LONG dst[] = {viewport.left, left, left + width, viewport.right};
    for (int i = 0; i < 3; ++i) {
        RECT source = {src[i], 0, src[i + 1], 480};
        RECT dest = {dst[i], viewport.top, dst[i + 1], viewport.bottom};
        REQUIRE(EqualRect(&g_display.sources[(before + i) % 3], &source));
        REQUIRE(EqualRect(&g_display.destinations[(before + i) % 3], &dest));
    }
}

static HRESULT WINAPI TestFrameLock(LPDIRECTDRAWSURFACE4 surface, LPRECT rect,
                                    LPDDSURFACEDESC2 desc, DWORD flags, HANDLE event) {
    REQUIRE(surface == &g_test_surface && !rect && !event && desc->dwSize == sizeof(*desc));
    REQUIRE(flags == (DDLOCK_READONLY | DDLOCK_WAIT) && g_display.locks == g_display.unlocks);
    if (FAILED(g_display.lock_result)) return g_display.lock_result;
    *desc = g_display.frame;
    ++g_display.locks;
    return DD_OK;
}

static HRESULT WINAPI TestFrameUnlock(LPDIRECTDRAWSURFACE4 surface, LPRECT rect) {
    REQUIRE(surface == &g_test_surface && !rect && g_display.locks == g_display.unlocks + 1);
    ++g_display.unlocks;
    return DD_OK;
}

static HRESULT WINAPI TestBackDC(LPDIRECTDRAWSURFACE4 surface, HDC *dc) {
    REQUIRE(surface != &g_test_surface && g_display.locks == g_display.unlocks);
    REQUIRE(g_display_mode == CASTLE_FULLSCREEN && g_display.dc);
    *dc = g_display.dc;
    return g_display.dc_result;
}

static HRESULT WINAPI TestReleaseBackDC(LPDIRECTDRAWSURFACE4 surface, HDC dc) {
    REQUIRE(surface != &g_test_surface && dc == g_display.dc);
    ++g_display.releases;
    ++g_display.draws;
    return DD_OK;
}

static HRESULT __fastcall TestFullscreenFlip(void *renderer) {
    REQUIRE(renderer == g_test_renderer && g_display.draws == g_display.flips + 1);
    ++g_display.flips;
    return DD_OK;
}

static IDirectDraw4Vtbl draw_methods = {.GetDisplayMode = ReadTestMode, .SetDisplayMode = TryTestMode};
static IDirectDraw4 draw = {&draw_methods};
static IDirectDrawSurface4Vtbl back_methods = {
    .Blt = TestDisplayBlit, .GetDC = TestBackDC, .ReleaseDC = TestReleaseBackDC
};
static IDirectDrawSurface4Vtbl frame_methods = {.Lock = TestFrameLock, .Unlock = TestFrameUnlock};
static IDirectDrawSurface4 back = {&back_methods};

static void SetupDisplay(CastleDisplayMode mode, bool shader) {
    Setup(true);
    memset(&g_display, 0, sizeof(g_display));
    memset(&g_shader, 0, sizeof(g_shader));
    g_display_mode = mode;
    g_gdi_scaling = false;
    g_test_surface.lpVtbl = &frame_methods;
    g_widescreen = g_fullscreen_vsync = g_cursor_lock = false;
    g_shader_enabled = g_shader.success = shader;
    g_original_present = TestFullscreenFlip;
    g_original_get_cursor_pos = ReadTestScreenCursor;
    g_original_set_cursor_pos = WriteTestScreenCursor;
    if (mode == CASTLE_FULLSCREEN) {
        SetTestPointer(g_test_renderer, RENDERER_BACK_SURFACE_OFFSET, &back);
        SetTestPointer(g_test_renderer, RENDERER_OFFSCREEN_SURFACE_OFFSET, &g_test_surface);
    } else {
        SetTestPointer(g_test_renderer, RENDERER_PRIMARY_SURFACE_OFFSET, &back);
        SetTestPointer(g_test_renderer, RENDERER_BACK_SURFACE_OFFSET, &g_test_surface);
    }
}

/* Model the game's release edge and its reset on a missed hit test. */
static int __fastcall TestUiClick(void *button) {
    uint32_t *previous = (uint32_t *)((uint8_t *)button + UI_BUTTON_PREVIOUS_KEYS_OFFSET);
    POINT point;
    RECT area = {0, 0, GAME_CLIENT_WIDTH, GAME_CLIENT_HEIGHT};
    REQUIRE(RuntimeGetCursorPos(&point));
    if (!PtInRect(&area, point)) {
        *previous = 0;
        return 0;
    }
    uint32_t keys = g_test_keys[VK_LBUTTON] < 0 ? 2u : 0u;
    int released = (int)(*previous & ~keys);
    *previous = keys;
    return released;
}

static void CheckSettlementClick(uintptr_t caller, POINT down, POINT up, bool accepted) {
    uint32_t button[UI_BUTTON_PREVIOUS_KEYS_OFFSET / sizeof(uint32_t) + 1] = {0};
    g_test_screen_cursor = down;
    g_test_keys[VK_LBUTTON] = -1;
    REQUIRE(PollUiClick(caller, button) == 0);
    REQUIRE(PollUiClick(caller, button) == 0);
    REQUIRE(g_battle_hit_area == BATTLE_CENTER);
    g_test_screen_cursor = up;
    g_test_keys[VK_LBUTTON] = 0;
    REQUIRE(PollUiClick(caller, button) == (accepted ? 2 : 0));
    REQUIRE(PollUiClick(caller, button) == 0);
    REQUIRE(g_battle_hit_area == BATTLE_CENTER);
}

static void TestSettlementClicks(void) {
    SetupDisplay(CASTLE_FULLSCREEN, false);
    WriteRuntimeWindow(GetDesktopWindow());
    g_original_ui_click = TestUiClick;
    g_cursor_map_active = 0;
    const uintptr_t loot = LOOT_CLICK_RETURN_ADDRESS, level = LEVEL_UP_CLICK_RETURN_ADDRESS;
    POINT corner = {0, 0}, other = {3439, 1439}, side = {500, 720}, center = {1720, 720};
    g_fullscreen.screen = (SIZE){3440, 1440};
    g_fullscreen.viewport = CastleFitViewport(g_fullscreen.screen, false);
    CheckSettlementClick(loot, corner, corner, true);
    CheckSettlementClick(level, other, other, true);
    CheckSettlementClick(loot, center, other, true);
    CheckSettlementClick(level, corner, center, true);
    CheckSettlementClick(loot, corner, (POINT){3440, 0}, false);
    CheckSettlementClick(level, (POINT){-1, 0}, center, false);
    g_widescreen = true;
    g_fullscreen.viewport = CastleFitViewport(g_fullscreen.screen, true);
    CheckSettlementClick(loot, side, side, true);
    CheckSettlementClick(level, other, side, true);
    CheckSettlementClick(0, side, side, false);
    CheckSettlementClick(0, corner, corner, false);
    CheckSettlementClick(0, center, center, true);
    /* A right-button release still misses the side panel. */
    uint32_t button[UI_BUTTON_PREVIOUS_KEYS_OFFSET / sizeof(uint32_t) + 1] = {0};
    button[UI_BUTTON_PREVIOUS_KEYS_OFFSET / sizeof(uint32_t)] = 1;
    g_test_screen_cursor = side;
    REQUIRE(PollUiClick(loot, button) == 0);
    g_original_ui_click = NULL;
    WriteRuntimeWindow(NULL);
}

static void TestFullscreen(void) {
    SetupDisplay(CASTLE_FULLSCREEN, false);
    POINT point;
    REQUIRE(RuntimeSetCursorPos(77, 88) && RuntimeGetCursorPos(&point) && point.x == 77 && point.y == 88);
    WriteRuntimeWindow(GetDesktopWindow());
    for (int wide = 0; wide < 2; ++wide) {
        g_widescreen = wide != 0;
        for (size_t i = 0; i < _countof(sizes); ++i) {
            LONG width = wide ? sizes[i].wide_width : sizes[i].width;
            RECT full = {0, 0, width, sizes[i].height};
            g_scale4 = CastleScale4(sizes[i].scale2);
            g_display.supported = (SIZE){width, sizes[i].height};
            g_display.bits = 16;
            g_display.attempts = 0;
            REQUIRE(SetFullscreenMode(&draw) == DD_OK && g_display.attempts == 1);
            REQUIRE(EqualRect(&g_fullscreen.viewport, &full));
            if (wide) MarkMapFrame((uintptr_t)g_test_scene);
            REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_display.clears == 0);
            REQUIRE(EqualRect(&g_display.dest, &full));
            REQUIRE(g_display.source.right == (wide ? 864 : 640) && g_display.source.bottom == 480);
            if (wide) {
                int before = g_display.blits;
                g_logic_updated = true;
                REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
                if (width == WIDESCREEN_CLIENT_WIDTH) {
                    REQUIRE(g_display.blits == before + 1 && EqualRect(&g_display.dest, &full));
                } else {
                    CheckFixedBlits(before, full, sizes[i].width);
                }
            }
        }
    }
    REQUIRE(g_display.flips == 18);
    g_scale4 = 8;
    g_display.attempts = 0;
    g_display.screen = g_display.supported = (SIZE){3440, 1440};
    g_display.bits = 32;
    REQUIRE(SetFullscreenMode(&draw) == DD_OK && g_display.attempts == 4);
    RECT map = {440, 0, 3000, 1440}, video = {760, 0, 2680, 1440};
    REQUIRE(EqualRect(&g_fullscreen.viewport, &map));
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK && g_display.clears == 2);
    REQUIRE(EqualRect(&g_display.dest, &video) && g_display.source.right == 640);
    RECT left = {0, 0, 760, 1440}, right = {2680, 0, 3440, 1440};
    REQUIRE(EqualRect(&g_display.bars[0], &left) && EqualRect(&g_display.bars[1], &right));
    int before = g_display.blits;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_display.clears == 4);
    CheckFixedBlits(before, map, 1920);
    left.right = 440;
    right.left = 3000;
    REQUIRE(EqualRect(&g_display.bars[0], &left) && EqualRect(&g_display.bars[1], &right));

    g_cursor_map_active = 1;
    g_test_screen_cursor = (POINT){439, 500};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
    g_test_screen_cursor = (POINT){440, 0};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == 0 && point.y == 0);
    g_test_screen_cursor = (POINT){2999, 1439};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == 863 && point.y == 479);
    g_cursor_map_active = 0;
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
    REQUIRE(RuntimeSetCursorPos(0, 0) && g_test_screen_cursor.x == 760);
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == 0 && point.y == 0);
    REQUIRE(RuntimeSetCursorPos(639, 479) && RuntimeGetCursorPos(&point) && point.x == 639 && point.y == 479);

    g_display.screen = g_display.supported = (SIZE){1024, 768};
    REQUIRE(SetFullscreenMode(&draw) == DD_OK);
    RECT letterbox = {0, 96, 1024, 672};
    REQUIRE(EqualRect(&g_fullscreen.viewport, &letterbox));
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_display.clears == 6);
    RECT top = {0, 0, 1024, 96}, bottom = {0, 672, 1024, 768};
    REQUIRE(EqualRect(&g_display.bars[0], &top) && EqualRect(&g_display.bars[1], &bottom));
    g_test_screen_cursor = (POINT){512, 95};
    REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
    REQUIRE(RuntimeSetCursorPos(320, 1) && RuntimeGetCursorPos(&point) && point.x == 320 && point.y == 1);

    /* Neither the requested size nor the desktop mode is available. */
    g_display.supported = (SIZE){640, 480};
    g_display.attempts = 0;
    REQUIRE(SetFullscreenMode(&draw) == DD_OK && g_display.attempts == 6);
    REQUIRE(RuntimeSetCursorPos(320, 479) && g_test_screen_cursor.y == 419);
    REQUIRE(PtInRect(&g_fullscreen.viewport, g_test_screen_cursor));

    g_widescreen = false;
    g_display.screen = g_display.supported = (SIZE){1920, 1080};
    REQUIRE(SetFullscreenMode(&draw) == DD_OK);
    RECT normal = {240, 0, 1680, 1080};
    REQUIRE(EqualRect(&g_fullscreen.viewport, &normal));
    REQUIRE(RuntimeSetCursorPos(0, 0) && g_test_screen_cursor.x == 240);
    REQUIRE(RuntimeSetCursorPos(639, 479) && RuntimeGetCursorPos(&point) && point.x == 639 && point.y == 479);
    g_display.screen = g_display.supported = (SIZE){1441, 1080};
    REQUIRE(SetFullscreenMode(&draw) == DD_OK);
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_display.clears == 7);
    RECT edge = {1440, 0, 1441, 1080};
    REQUIRE(EqualRect(&g_display.bars[0], &edge));
    g_display.blit_result = DDERR_SURFACELOST;
    int flips = g_display.flips;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DDERR_SURFACELOST && g_display.flips == flips);
    g_display.supported = (SIZE){0};
    REQUIRE(SetFullscreenMode(&draw) == DDERR_UNSUPPORTEDMODE);
    g_display.screen = (SIZE){640, 480};
    g_display.attempts = 0;
    REQUIRE(SetFullscreenMode(&draw) == DDERR_UNSUPPORTEDMODE && g_display.attempts == 4);
    g_original_present = NULL;
    WriteRuntimeWindow(NULL);
}

static void SetupGdiFrame(void) {
    g_gdi_scaling = true;
    DDSURFACEDESC2 *frame = &g_display.frame;
    frame->dwSize = sizeof(*frame);
    frame->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    frame->ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    frame->dwWidth = WIDESCREEN_CLIENT_WIDTH;
    frame->dwHeight = GAME_CLIENT_HEIGHT;
    frame->lPitch = sizeof(g_test_map[0]);
    frame->lpSurface = &g_test_map[BORDER_Y][BORDER_X];
    ApplySurfaceFormat(frame);
    REQUIRE((frame->dwFlags & DDSD_PIXELFORMAT) && (frame->ddsCaps.dwCaps & DDSCAPS_SYSTEMMEMORY));
    ClearVisibleMap(0x07E0);
    for (int y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        for (int x = 0; x < GAME_CLIENT_WIDTH; ++x)
            g_test_map[BORDER_Y + y][BORDER_X + x] = y < 240 ? 0xF800 : 0x001F;
    }
}

static void CheckScaledPixels(HDC dc) {
    /* A line and a column marker every few pixels expose even one-pixel
       errors in non-integer sampling, repeated rows or the Bink crop. */
    SetupGdiFrame();
    g_display.blit_result = DD_OK;
    for (int y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        for (int x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) {
            g_test_map[BORDER_Y + y][BORDER_X + x] =
                (uint16_t)(((x & 31) << 11) | ((y & 63) << 5) | ((x + y) & 31));
        }
    }
    static const struct { LONG input, width, height; } cases[] = {
        {864, 1920, 1080}, {640, 1440, 1080}, {864, 640, 360}, {864, 1281, 721},
    };
    for (size_t i = 0; i < ARRAYSIZE(cases); ++i) {
        RECT source = {0, 0, cases[i].input, GAME_CLIENT_HEIGHT};
        RECT dest = {0, 0, cases[i].width, cases[i].height};
        REQUIRE(CastleBlitFrame(NULL, &back, &g_test_surface, source, dest, dest, NULL, true, NULL) == DD_OK);
        for (LONG y = 0; y < dest.bottom; y += 17) {
            for (LONG x = 0; x < dest.right; x += 13) {
                LONG sx = x * source.right / dest.right, sy = y * source.bottom / dest.bottom;
                int r = sx & 31, g = sy & 63, b = (sx + sy) & 31;
                REQUIRE(GetPixel(dc, x, y) == RGB(r * 8 + r / 4, g * 4 + g / 16, b * 8 + b / 4));
            }
        }
        if (i == 1) CastleReleaseScaleBuffer();
    }
    CastleReleaseScaleBuffer();
}

static void TestGdiScaling(void) {
    SetupDisplay(CASTLE_FULLSCREEN, false);
    SetupGdiFrame();
    DDSURFACEDESC2 primary = {.dwFlags = DDSD_CAPS, .ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE};
    ApplySurfaceFormat(&primary);
    REQUIRE(primary.dwFlags == DDSD_CAPS && primary.ddsCaps.dwCaps == DDSCAPS_PRIMARYSURFACE);
    g_widescreen = true;
    g_scale4 = CastleScale4(CASTLE_SCALE2_225);
    g_display.supported = (SIZE){1920, 1080};
    g_display.bits = 32;
    REQUIRE(SetFullscreenMode(&draw) == DD_OK && g_display.attempts == 1);
    HDC dc = g_display.dc = CreateCompatibleDC(NULL);
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = 1920,
        .biHeight = -1080, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
    void *bits;
    HBITMAP output = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    REQUIRE(dc && output);
    HGDIOBJ old = SelectObject(dc, output);
    REQUIRE(old);
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
    REQUIRE(GetPixel(dc, 0, 0) == RGB(255, 0, 0) && GetPixel(dc, 0, 1079) == RGB(0, 0, 255));
    REQUIRE(GetPixel(dc, 1919, 1079) == RGB(0, 255, 0));

    /* Crop the padded wide surface for video and clear both bars. */
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK);
    REQUIRE(GetPixel(dc, 239, 0) == 0 && GetPixel(dc, 1680, 1079) == 0);
    REQUIRE(GetPixel(dc, 240, 0) == RGB(255, 0, 0) && GetPixel(dc, 1679, 1079) == RGB(0, 0, 255));
    REQUIRE(!g_display.blits && g_display.flips == 2 && g_display.releases == 2);

    /* Reproduce a failed hardware stretch. Draw and flip this very frame. */
    g_gdi_scaling = false;
    g_display.blit_result = DDERR_NOSTRETCHHW;
    g_display.frame.lpSurface = &g_test_map[BORDER_Y + GAME_CLIENT_HEIGHT - 1][BORDER_X];
    g_display.frame.lPitch = -g_display.frame.lPitch;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
    REQUIRE(GetPixel(dc, 0, 0) == RGB(0, 0, 255) && GetPixel(dc, 0, 1079) == RGB(255, 0, 0));
    REQUIRE(g_display.blits == 1 && g_display.flips == 3 && g_display.releases == 3);

    g_gdi_scaling = true;
    g_display.blit_result = DD_OK;
    g_display.dc_result = DDERR_UNSUPPORTED;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
    CheckFixedBlits(1, g_fullscreen.viewport, 1440);
    REQUIRE(g_display.flips == 4 && g_display.releases == 3);
    g_display.lock_result = DDERR_SURFACELOST;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DDERR_SURFACELOST);
    REQUIRE(g_display.flips == 4 && g_display.locks == 4 && g_display.unlocks == 4);

    /* Invalid source pitch and failed DirectDraw fallback must never flip stale pixels. */
    g_display.lock_result = DD_OK;
    g_display.frame.lPitch = 8;
    g_display.blit_result = DDERR_UNSUPPORTED;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DDERR_UNSUPPORTED);
    REQUIRE(g_display.unlocks == 5 && g_display.releases == 3 && g_display.flips == 4);

    /* A shaded frame is already scaled. Keep it out of the window swap chain,
       and present the bottom-up BGRA pixels with exactly one original Flip. */
    g_shader_enabled = g_shader.success = g_fullscreen_vsync = true;
    uint32_t *shaded = calloc(1440 * 1080, sizeof(*shaded));
    REQUIRE(shaded);
    shaded[1079 * 1440] = 0x00FF0000;
    shaded[1439] = 0x000000FF;
    g_shader.bgra = shaded;
    g_display.dc_result = DD_OK;
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK);
    REQUIRE(GetPixel(dc, 239, 0) == 0 && GetPixel(dc, 1680, 1079) == 0);
    REQUIRE(GetPixel(dc, 240, 0) == RGB(255, 0, 0) && GetPixel(dc, 1679, 1079) == RGB(0, 0, 255));
    REQUIRE(g_display.locks == 5 && g_display.releases == 4 && g_display.flips == 5);
    free(shaded);
    g_shader_enabled = g_fullscreen_vsync = false;

    /* Measure the composed 640-pixel panel after the final 2.25x stretch. */
    SetupGdiFrame();
    REQUIRE(ComposeFixedFrame((uintptr_t)g_test_renderer, g_test_globals.scene,
                              g_test_output, sizeof(g_test_output[0])));
    g_display.frame.lpSurface = g_test_output;
    g_display.frame.lPitch = sizeof(g_test_output[0]);
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
    LONG left = 0, right = 1920;
    while (left < right && GetPixel(dc, left, 0) != RGB(255, 0, 0)) ++left;
    while (right > left && GetPixel(dc, right - 1, 0) != RGB(255, 0, 0)) --right;
    REQUIRE(left == 240 && right == 1680);
    REQUIRE(GetPixel(dc, 240, 1079) == RGB(0, 0, 255) && GetPixel(dc, 1679, 1079) == RGB(0, 0, 255));
    FrameColumns invalid = {{0, 112, 752, 864}, {0, 240, 1680, 1921}};
    RECT source = {0, 0, 864, 480}, dest = {0, 0, 1920, 1080};
    REQUIRE(CastleBlitFrame(NULL, &back, &g_test_surface, source, dest, dest, &invalid, true, NULL)
            == DDERR_INVALIDRECT);

    g_widescreen = false;
    g_display.attempts = 0;
    g_display.supported = (SIZE){1440, 1080};
    g_display.bits = 16;
    REQUIRE(SetFullscreenMode(&draw) == DD_OK && g_display.attempts == 2);
    CheckScaledPixels(dc);
    REQUIRE(SelectObject(dc, old) && DeleteObject(output) && DeleteDC(dc));
}

static void TestFullscreenShader(void) {
    SetupDisplay(CASTLE_FULLSCREEN, true);
    WriteRuntimeWindow(GetDesktopWindow());

    g_scale4 = 4;
    g_display.bits = 32;
    g_display.supported = (SIZE){640, 480};
    REQUIRE(SetFullscreenMode(&draw) == DD_OK && g_display.attempts == 1);
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_shader.calls == 1);
    RECT normal = {0, 0, 640, 480};
    REQUIRE(g_shader.surface == &g_test_surface && !g_shader.vsync);
    REQUIRE(EqualRect(&g_shader.source, &normal) && EqualRect(&g_shader.dest, &normal));

    g_widescreen = g_fullscreen_vsync = true;
    g_scale4 = 8;
    g_display.screen = g_display.supported = (SIZE){3440, 1440};
    REQUIRE(SetFullscreenMode(&draw) == DD_OK);
    RECT wide = {0, 0, 864, 480}, map = {440, 0, 3000, 1440}, video = {760, 0, 2680, 1440};
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK && g_shader.calls == 2);
    REQUIRE(EqualRect(&g_shader.source, &normal) && EqualRect(&g_shader.dest, &video));
    REQUIRE(g_shader.columns.output[3] == 0);
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_shader.calls == 3);
    REQUIRE(g_shader.surface == &g_test_surface && g_shader.vsync);
    REQUIRE(EqualRect(&g_shader.source, &wide) && EqualRect(&g_shader.dest, &map));
    REQUIRE(g_shader.columns.source[1] == 112 && g_shader.columns.source[2] == 752);
    REQUIRE(g_shader.columns.output[1] == 320 && g_shader.columns.output[2] == 2240);
    REQUIRE(!g_display.clears && !g_display.blits && !g_display.flips && !g_shader.hides);

    /* A failed pass must hide the GL window and present that same frame via DirectDraw. */
    g_shader.success = false;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_shader.hides == 1);
    CheckFixedBlits(0, map, 1920);
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK && g_shader.hides == 2);
    REQUIRE(EqualRect(&g_display.source, &normal) && EqualRect(&g_display.dest, &video));
    REQUIRE(g_display.flips == 2 && g_display.clears == 4);

    WriteRuntimeWindow(NULL);
}

static void TestWindowedPresentation(void) {
    SetupDisplay(CASTLE_WINDOWED, true);
    g_widescreen = g_cursor_lock = true;
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 10, 20, 1280, 720,
                                  NULL, NULL, GetModuleHandleW(NULL), NULL);
    REQUIRE(window != NULL);
    WriteRuntimeWindow(window);
    RECT normal = {0, 0, 640, 480}, wide = {0, 0, 864, 480};
    MarkMapFrame((uintptr_t)g_test_scene);
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_shader.calls == 1);
    REQUIRE(g_shader.surface == &g_test_surface && !g_shader.vsync && IsRectEmpty(&g_shader.dest));
    REQUIRE(EqualRect(&g_shader.source, &wide) && !g_display.flips && !g_shader.columns.output[3]);
    g_logic_updated = true;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && g_shader.calls == 2);
    REQUIRE(g_shader.columns.output[1] == 160 && g_shader.columns.output[2] == 1120);
    g_shader.success = false;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK && !g_display.flips);
    POINT origin = {0};
    REQUIRE(ClientToScreen(window, &origin));
    RECT full = {origin.x, origin.y, origin.x + 1280, origin.y + 720};
    CheckFixedBlits(0, full, 960);
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK && g_display.clears == 2);
    RECT movie = {160, 0, 1120, 720}, left = {0, 0, 160, 720}, right = {1120, 0, 1280, 720};
    REQUIRE(EqualRect(&g_shader.dest, &movie));
    OffsetRect(&movie, origin.x, origin.y);
    OffsetRect(&left, origin.x, origin.y);
    OffsetRect(&right, origin.x, origin.y);
    REQUIRE(EqualRect(&g_display.dest, &movie) && EqualRect(&g_display.source, &normal));
    REQUIRE(EqualRect(&g_display.bars[0], &left) && EqualRect(&g_display.bars[1], &right));
    REQUIRE(DestroyWindow(window));
    g_display_mode = CASTLE_FULLSCREEN;
    g_shader_enabled = g_widescreen = g_cursor_lock = false;
    g_original_present = NULL;
    WriteRuntimeWindow(NULL);
}

static void TestBorderless(void) {
    SetupDisplay(CASTLE_BORDERLESS, false);
    g_original_ui_click = TestUiClick;
    g_scale4 = 4;
    REQUIRE(UsesDisplayHooks());
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 640, 480,
                                  NULL, NULL, GetModuleHandleW(NULL), NULL);
    REQUIRE(window != NULL);
    WriteRuntimeWindow(window);
    MONITORINFO monitor = {.cbSize = sizeof(monitor)};
    REQUIRE(GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor));
    RECT actual;
    for (size_t i = 0; i < _countof(sizes); ++i) {
        g_scale4 = CastleScale4(sizes[i].scale2);
        ResizeGameWindow(window);
        REQUIRE(GetWindowRect(window, &actual) && EqualRect(&actual, &monitor.rcMonitor));
    }

    /* Vary the client size and origin without changing the desktop. */
    static const struct { LONG width, height; bool wide; RECT viewport; } cases[] = {
        {1920, 1080, false, {240, 0, 1680, 1080}},
        {1920, 1080, true, {0, 0, 1920, 1080}},
        {3440, 1440, true, {440, 0, 3000, 1440}},
        {1024, 768, true, {0, 96, 1024, 672}},
        {1080, 1920, false, {0, 555, 1080, 1365}},
    };
    for (size_t i = 0; i < _countof(cases); ++i) {
        g_widescreen = cases[i].wide;
        REQUIRE(MoveWindow(window, 17, 31, cases[i].width, cases[i].height, FALSE));
        POINT origin = {0}, point;
        REQUIRE(ClientToScreen(window, &origin));
        RECT expected = cases[i].viewport;
        OffsetRect(&expected, origin.x, origin.y);
        g_shader_enabled = false;
        int clears = g_display.clears;
        if (g_widescreen) MarkMapFrame((uintptr_t)g_test_scene);
        REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
        REQUIRE(EqualRect(&g_display.dest, &expected));
        REQUIRE(g_display.source.right == (g_widescreen ? 864 : 640));
        REQUIRE(g_display.clears - clears == (expected.left == origin.x && expected.top == origin.y ? 0 : 2));
        g_shader_enabled = g_shader.success = true;
        if (g_widescreen) MarkMapFrame((uintptr_t)g_test_scene);
        REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
        REQUIRE(EqualRect(&g_shader.dest, &cases[i].viewport) && EqualRect(&g_shader.source, &g_display.source));
        REQUIRE(g_shader.surface == &g_test_surface && !g_shader.vsync);
        REQUIRE(g_shader.columns.output[3] == 0);
        g_cursor_map_active = 1;
        g_test_screen_cursor = (POINT){expected.left - 1, expected.top};
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
        g_test_screen_cursor = (POINT){expected.left, expected.top - 1};
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == -1 && point.y == -1);
        g_test_screen_cursor = (POINT){expected.left, expected.top};
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == 0 && point.y == 0);
        g_logic_updated = true;
        REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
        if (g_widescreen) {
            LONG width = (expected.bottom - expected.top) * 4 / 3;
            REQUIRE(g_shader.columns.output[2] - g_shader.columns.output[1] == width);
        }
        REQUIRE(RuntimeSetCursorPos(320, 240) && PtInRect(&expected, g_test_screen_cursor));
        REQUIRE(RuntimeGetCursorPos(&point) && point.x == 320 && point.y == 240);
        CheckSettlementClick(LOOT_CLICK_RETURN_ADDRESS, origin, origin, true);
        CheckSettlementClick(LEVEL_UP_CLICK_RETURN_ADDRESS, origin, (POINT){origin.x - 1, origin.y}, false);
    }
    g_original_ui_click = NULL;
    REQUIRE(MoveWindow(window, 0, 0, 1920, 1080, FALSE));
    g_shader.success = false;
    g_widescreen = true;
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK && g_shader.hides == 1);
    REQUIRE(g_display.source.right == 640 && EqualRect(&g_shader.dest, &cases[0].viewport));
    REQUIRE(EqualRect(&g_display.dest, &g_shader.dest));
    REQUIRE(!g_display.attempts && !g_display.flips);
    SetupGdiFrame();
    int blits = g_display.blits;
    REQUIRE(PresentFrame(g_test_renderer, TRUE) == DD_OK);
    REQUIRE(g_display.locks == 1 && g_display.unlocks == 1 && g_display.blits == blits);
    g_shader.success = true;
    void *shaded = calloc(1920 * 1080, sizeof(uint32_t));
    REQUIRE(shaded);
    g_shader.bgra = shaded;
    REQUIRE(RuntimePresent(g_test_renderer, NULL) == DD_OK);
    free(shaded);
    REQUIRE(g_display.locks == 1 && g_display.blits == blits && !g_display.flips);
    CastleReleaseScaleBuffer();
    g_gdi_scaling = false;
    REQUIRE(DestroyWindow(window));
    WriteRuntimeWindow(NULL);
    g_display_mode = CASTLE_FULLSCREEN;
    g_shader_enabled = g_widescreen = false;
    g_original_present = NULL;
}

static int g_test_wndproc_calls;
static LRESULT CALLBACK TestOriginalWindowProc(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    (void)window; (void)message; (void)w_param; (void)l_param;
    ++g_test_wndproc_calls;
    return 42;
}

static int __cdecl TestOriginalMapMoveKey(int x, int y, int mx, int my, int *cursor_direction) {
    if (mx == x && my == y - 64) return 0;
    REQUIRE(x == 100 && y == 200 && mx == 300 && my == 400);
    *cursor_direction = 2;
    if (g_test_keys[VK_RBUTTON] < 0) return VK_RIGHT;
    for (int key = VK_DOWN; key >= VK_PRIOR; --key)
        if (g_test_keys[key] < 0) return key;
    return 0;
}

static void CheckMapMoveKey(int expected) {
    int direction = -1;
    REQUIRE(RuntimeMapMoveKey(100, 200, 300, 400, &direction) == expected);
    REQUIRE(direction == 2);
}

static void TestMapMovement(void) {
    static const struct { int vertical, horizontal, diagonal; } pairs[] = {
        {VK_UP, VK_LEFT, VK_HOME}, {VK_UP, VK_RIGHT, VK_PRIOR},
        {VK_DOWN, VK_LEFT, VK_END}, {VK_DOWN, VK_RIGHT, VK_NEXT},
    };
    g_original_map_move_key = TestOriginalMapMoveKey;
    for (size_t i = 0; i < _countof(pairs); ++i) {
        int vertical = pairs[i].vertical, horizontal = pairs[i].horizontal, diagonal = pairs[i].diagonal;
        g_test_keys[diagonal] = INT16_MIN;
        CheckMapMoveKey(diagonal);
        g_test_keys[diagonal] = 0;
        g_test_keys[vertical] = INT16_MIN;
        CheckMapMoveKey(vertical);
        g_test_keys[horizontal] = INT16_MIN;
        CheckMapMoveKey(diagonal);
        CheckMapMoveKey(diagonal);  /* Held across consecutive polls. */
        int direction = -1;
        REQUIRE(RuntimeMapMoveKey(100, 200, 100, 136, &direction) == 0 && direction == -1);
        g_test_keys[VK_RBUTTON] = INT16_MIN;
        CheckMapMoveKey(VK_RIGHT);
        g_test_keys[VK_RBUTTON] = 0;
        g_test_keys[vertical] = 0;
        CheckMapMoveKey(horizontal);
        g_test_keys[vertical] = INT16_MIN;
        CheckMapMoveKey(diagonal);
        g_test_keys[horizontal] = g_test_keys[vertical] = 0;
        CheckMapMoveKey(0);
    }
    g_test_keys[VK_LEFT] = g_test_keys[VK_RIGHT] = INT16_MIN;
    CheckMapMoveKey(VK_RIGHT);
    g_test_keys[VK_UP] = INT16_MIN;
    CheckMapMoveKey(VK_RIGHT);
    g_test_keys[VK_DOWN] = INT16_MIN;
    CheckMapMoveKey(VK_DOWN);
    memset(g_test_keys, 0, sizeof(g_test_keys));
}

static void TestEncounterRates(void) {
    enum { ENABLED = ENCOUNTER_MAP_ENABLED_OFFSET / sizeof(uint32_t) };
    uint32_t map[ENABLED + 1] = {0};
    g_display_mode = CASTLE_WINDOWED;
    g_dynamic_encounter_rate = true;
    g_test_keys[VK_CONTROL] = INT16_MIN;
    map[ENABLED] = 300;
    TestEncounterInit(1);
    ApplyEncounterInitialRate((uintptr_t)map);
    g_test_globals.progress = 101;
    /* Repeated hotkeys without movement must not change the remaining distance. */
    for (int i = 0; i < 5; ++i) {
        REQUIRE(RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F12, 0) == 0);
        REQUIRE(g_test_globals.threshold == 201 && g_test_globals.progress == 67);
        REQUIRE(RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F10, 0) == 0);
        REQUIRE(g_test_globals.threshold == 301 && g_test_globals.progress == 101);
    }
    REQUIRE(g_test_globals.encounter_rolls == 1);
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F11, 0);
    REQUIRE(g_test_globals.threshold == 402 && g_test_globals.progress == 134);
    g_test_globals.progress += 4;
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F10, 0);
    REQUIRE(g_test_globals.threshold == 301 && g_test_globals.progress == 104);
    for (int i = 0; i < 3; ++i) RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F11, 0);
    REQUIRE(GetEncounterRate() == 0 && !g_test_globals.threshold && !g_test_globals.progress);
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F11, 0);
    REQUIRE(GetEncounterRate() == 300 && g_test_globals.encounter_rolls == 2);
    REQUIRE(g_test_globals.threshold == 101 && !g_test_globals.progress);
    g_test_globals.threshold = 200;
    ApplyEncounterThresholdRate();
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F10, 0);
    REQUIRE(g_test_globals.threshold == 200 && !g_test_globals.progress);
    g_test_globals.progress = 200;
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F10, 0);
    REQUIRE(g_test_globals.progress == 200); /* Same rate leaves a pending encounter alone. */
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F12, 0);
    REQUIRE(g_test_globals.threshold == 134 && g_test_globals.progress == 133);
    g_test_globals.progress = UINT32_MAX;
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F10, 0);
    REQUIRE(g_test_globals.encounter_rolls == 3 && g_test_globals.threshold == 301 && !g_test_globals.progress);
    map[ENABLED] = 0;
    ApplyEncounterInitialRate((uintptr_t)map);
    for (int i = 0; i < 4; ++i) RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F11, 0);
    REQUIRE(GetEncounterRate() == 300 && g_test_globals.encounter_rolls == 3);
    REQUIRE(!g_test_globals.threshold && !g_test_globals.progress);
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F10, 0);
    g_dynamic_encounter_rate = false;
    g_test_keys[VK_CONTROL] = 0;
}

static void TestWindowHotkeys(void) {
    g_test_keys[VK_CONTROL] = INT16_MIN;
    g_dynamic_encounter_rate = false;
    g_encounter_index = DEFAULT_ENCOUNTER_INDEX;
    g_original_window_proc = TestOriginalWindowProc;
    g_test_wndproc_calls = 0;
    REQUIRE(RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_F11, 0) == 42);
    REQUIRE(g_test_wndproc_calls == 1 && GetEncounterRate() == 100);
    g_test_keys[VK_CONTROL] = 0;
    g_display_mode = CASTLE_FULLSCREEN;
    g_scale4 = 8;
    REQUIRE(RuntimeWindowProcedure(NULL, WM_SYSKEYUP, VK_RETURN, 0) == 0);
    REQUIRE(g_test_wndproc_calls == 1);
    g_scale4 = 4;
    REQUIRE(RuntimeWindowProcedure(NULL, WM_SYSKEYUP, VK_RETURN, 0) == 42);
    REQUIRE(g_test_wndproc_calls == 2);
    g_display_mode = CASTLE_BORDERLESS;
    REQUIRE(RuntimeWindowProcedure(NULL, WM_SYSKEYUP, VK_RETURN, 0) == 0);
    REQUIRE(g_test_wndproc_calls == 2);
    /* Title restore timer must survive GetTickCount() + 1500 wrapping to 0. */
    HWND window = CreateWindowExW(0, L"STATIC", L"Castle", WS_POPUP, 0, 0, 16, 16,
                                  NULL, NULL, GetModuleHandleW(NULL), NULL);
    REQUIRE(window != NULL);
    WriteRuntimeWindow(window);
    g_display_mode = CASTLE_WINDOWED;
    g_test_tick = (DWORD)(0u - 1500u);
    ShowEncounterRateFeedback(75);
    REQUIRE(g_title_restore_due == 1);
    wchar_t title[64] = L"";
    REQUIRE(GetWindowTextW(window, title, (int)_countof(title)) > 0 && wcscmp(title, L"遇敌率：75%") == 0);
    g_test_tick = 0;
    REQUIRE(RuntimeWindowProcedure(window, WM_TIMER, HOTKEY_FEEDBACK_TIMER_ID, 0) == 0);
    REQUIRE(g_title_restore_due == 1);
    g_test_tick = 1;
    REQUIRE(RuntimeWindowProcedure(window, WM_TIMER, HOTKEY_FEEDBACK_TIMER_ID, 0) == 0);
    REQUIRE(g_title_restore_due == 0);
    REQUIRE(GetWindowTextW(window, title, (int)_countof(title)) > 0 && wcscmp(title, L"Castle") == 0);
    REQUIRE(RuntimeWindowProcedure(window, WM_TIMER, HOTKEY_FEEDBACK_TIMER_ID, 0) == 42);
    g_test_keys[VK_CONTROL] = INT16_MIN;
    REQUIRE(RuntimeWindowProcedure(window, WM_KEYDOWN, VK_F9, 0) == 42);
    g_test_keys[VK_CONTROL] = 0;
    g_dynamic_game_speed = true;
    REQUIRE(RuntimeWindowProcedure(window, WM_KEYDOWN, VK_F9, 0) == 42);
    REQUIRE(g_game_speed_x4 == NORMAL_SPEED_X4 && !g_title_restore_due);
    REQUIRE(SetWindowTextW(window, L"Updated"));
    ShowEncounterRateFeedback(150);
    g_test_tick += 1000;
    g_test_keys[VK_CONTROL] = INT16_MIN;
    g_dynamic_encounter_rate = true;
    REQUIRE(RuntimeWindowProcedure(window, WM_SYSKEYDOWN, VK_F9, 0) == 0);
    REQUIRE(GetWindowTextW(window, title, (int)_countof(title)) > 0 && wcscmp(title, L"游戏速度：1.25×") == 0);
    REQUIRE(GetEncounterRate() == 100);
    g_test_keys[VK_CONTROL] = 0;
    g_dynamic_game_speed = g_dynamic_encounter_rate = false;
    g_game_speed_x4 = NORMAL_SPEED_X4;
    ShowEncounterRateFeedback(200);
    g_test_tick += 500;
    RuntimeWindowProcedure(window, WM_TIMER, HOTKEY_FEEDBACK_TIMER_ID, 0);
    REQUIRE(GetWindowTextW(window, title, (int)_countof(title)) > 0 && wcscmp(title, L"遇敌率：200%") == 0);
    g_test_tick += 1000;
    RuntimeWindowProcedure(window, WM_TIMER, HOTKEY_FEEDBACK_TIMER_ID, 0);
    REQUIRE(GetWindowTextW(window, title, (int)_countof(title)) > 0 && wcscmp(title, L"Updated") == 0);
    WriteRuntimeWindow(NULL);
    REQUIRE(DestroyWindow(window));
    g_display_mode = CASTLE_FULLSCREEN;
    g_original_window_proc = NULL;
}

static void TestFullscreenBackgroundErase(void) {
    /* Match MainWnd's class brush. Use a memory DC to observe the pixels
       between two presentations without taking over the desktop. */
    WNDCLASSW klass = {
        .lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(NULL),
        .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1),
        .lpszClassName = L"CastleTest.Background",
    };
    REQUIRE(RegisterClassW(&klass));
    HWND window = CreateWindowW(klass.lpszClassName, L"", WS_POPUP, 0, 0, 16, 16,
                                NULL, NULL, klass.hInstance, NULL);
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bitmap = CreateBitmap(16, 16, 1, 32, NULL);
    REQUIRE(window && dc && bitmap);
    HGDIOBJ previous = SelectObject(dc, bitmap);
    REQUIRE(previous);
    COLORREF brush = GetSysColor(COLOR_WINDOW);
    COLORREF frame = brush ^ 0x00FFFFFFu;
    REQUIRE(SetPixel(dc, 8, 8, frame) == frame);
    REQUIRE(SendMessageW(window, WM_ERASEBKGND, (WPARAM)dc, 0));
    REQUIRE(GetPixel(dc, 8, 8) == brush);

    g_original_window_proc = (WNDPROC)SetWindowLongPtrW(window, GWLP_WNDPROC,
                                                       (LONG_PTR)RuntimeWindowProcedure);
    REQUIRE(g_original_window_proc);
    g_shader_enabled = false;
    const struct {
        CastleDisplayMode mode;
        uint32_t scale4;
        bool wide, keep_frame;
    } cases[] = {
        {CASTLE_FULLSCREEN, 8, false, true},
        {CASTLE_FULLSCREEN, 4, true, true},
        {CASTLE_BORDERLESS, 4, false, true},
        {CASTLE_BORDERLESS, 4, true, true},
        {CASTLE_WINDOWED, 8, true, false},
        {CASTLE_FULLSCREEN, 4, false, false}, /* Native 1x, no display hooks. */
    };
    for (size_t i = 0; i < _countof(cases); ++i) {
        g_display_mode = cases[i].mode;
        g_scale4 = cases[i].scale4;
        g_widescreen = cases[i].wide;
        REQUIRE(SetPixel(dc, 8, 8, frame) == frame);
        REQUIRE(SendMessageW(window, WM_ERASEBKGND, (WPARAM)dc, 0));
        REQUIRE(GetPixel(dc, 8, 8) == (cases[i].keep_frame ? frame : brush));
    }
    /* WM_DESTROY would call the game's video shutdown code. */
    REQUIRE(SetWindowLongPtrW(window, GWLP_WNDPROC, (LONG_PTR)g_original_window_proc));
    g_original_window_proc = NULL;
    REQUIRE(SelectObject(dc, previous));
    REQUIRE(DeleteObject(bitmap) && DeleteDC(dc));
    REQUIRE(DestroyWindow(window));
    REQUIRE(UnregisterClassW(klass.lpszClassName, klass.hInstance));
}

static void TestWindowClassAtom(void) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSA klass = {
        .lpfnWndProc = DefWindowProcA, .hInstance = instance,
        .lpszClassName = "CastleTest.WindowAtom",
    };
    ATOM atom = RegisterClassA(&klass);
    REQUIRE(atom != 0);
    g_original_create_window_ex_a = CreateWindowExA;
    HWND window = RuntimeCreateWindowExA(0, MAKEINTRESOURCEA(atom), "", WS_POPUP,
                                       0, 0, 1, 1, NULL, NULL, instance, NULL);
    REQUIRE(window != NULL && ReadRuntimeWindow() == NULL);
    REQUIRE(DestroyWindow(window));
    REQUIRE(UnregisterClassA(klass.lpszClassName, instance));
}

static LRESULT CALLBACK TestGameWindowProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    return DefWindowProcA(window, message, wp, lp);
}

static void TestGameWindowTitle(void) {
    WNDCLASSA klass = {
        .lpfnWndProc = TestGameWindowProc, .hInstance = GetModuleHandleW(NULL),
        .lpszClassName = "MainWnd",
    };
    REQUIRE(RegisterClassA(&klass));
    g_original_create_window_ex_a = CreateWindowExA;
    g_display_mode = CASTLE_WINDOWED;
    static const char big5[] = " \xAB\xD5  \xAB\xB0  \xA4\xDB  \xBC\x43   \xBF\xFD ";
    static const wchar_t expected[] = L" 幽  城  幻  劍   錄 ";
    HWND window = RuntimeCreateWindowExA(0, klass.lpszClassName, big5, WS_POPUP,
                                         0, 0, 640, 480, NULL, NULL, klass.hInstance, NULL);
    REQUIRE(window && ReadRuntimeWindow() == window);
    wchar_t title[64];
    REQUIRE(GetWindowTextW(window, title, _countof(title)) && wcscmp(title, expected) == 0);
    ShowEncounterRateFeedback(75);
    REQUIRE(GetWindowTextW(window, title, _countof(title)) && wcscmp(title, L"遇敌率：75%") == 0);
    g_test_tick += 1500;
    SendMessageW(window, WM_TIMER, HOTKEY_FEEDBACK_TIMER_ID, 0);
    REQUIRE(GetWindowTextW(window, title, _countof(title)) && wcscmp(title, expected) == 0);

    /* A custom Unicode caption must survive the ANSI window procedure.
       The simplified GBK title is also a valid but unrelated Big5 string. */
    static const wchar_t custom[] = L"Castle \U0001F3EF";
    REQUIRE(SetWindowTextW(window, custom));
    FixGameWindowTitle(window, "\xD3\xC4\xB3\xC7\xBB\xC3\xBD\xA3\xC2\xBC");
    REQUIRE(GetWindowTextLengthW(window) == _countof(custom) - 1);
    REQUIRE(GetWindowTextW(window, title, _countof(title)) && wcscmp(title, custom) == 0);

    /* WM_DESTROY would call the game's video shutdown code. */
    REQUIRE(SetWindowLongPtrW(window, GWLP_WNDPROC, (LONG_PTR)g_original_window_proc));
    g_original_window_proc = NULL;
    WriteRuntimeWindow(NULL);
    REQUIRE(DestroyWindow(window));
    REQUIRE(UnregisterClassA(klass.lpszClassName, klass.hInstance));
    g_display_mode = CASTLE_FULLSCREEN;
}

static int __fastcall TakeConfirmation(void *dialog) {
    int32_t *answer = (int32_t *)((uint8_t *)dialog + 0x5B0);
    int result = *answer;
    *answer = -1;
    return result;
}

static int shop_exits;
static bool show_item_description;

static int __fastcall TestShopExit(void *shop) {
    REQUIRE((uintptr_t)shop == g_test_globals.ordinary_menu);
    ++shop_exits;
    *(int32_t *)((uint8_t *)shop + SHOP_ANIMATION_OFFSET) = 2;
    return 2;
}

static void __fastcall TestShopUpdate(void *shop) {
    if (show_item_description) {
        uint8_t *description = *(uint8_t **)((uint8_t *)shop + SHOP_DESCRIPTION_OFFSET);
        *(int32_t *)(description + SHOP_DESCRIPTION_ANIMATION_OFFSET) = 1;
        show_item_description = false;
    }
}

static void TestShopShortcuts(void) {
    uint8_t shop[0x5F0] = {0}, quantity[0x5E0] = {0}, description[0x59C] = {0};
    int32_t *animation = (int32_t *)(shop + SHOP_ANIMATION_OFFSET);
    g_original_shop_update = TestShopUpdate;
    g_test_globals.ordinary_menu = (uintptr_t)shop;
    shop[UI_OBJECT_VISIBLE_OFFSET] = 1;
    SetTestPointer(shop, SHOP_QUANTITY_OFFSET, quantity);
    SetTestPointer(shop, SHOP_DESCRIPTION_OFFSET, description);
    *(int32_t *)(description + SHOP_DESCRIPTION_HIDDEN_Y_OFFSET) = 620;
    *(int32_t *)(description + UI_OBJECT_Y_OFFSET) = 620;
    shop_exits = 0;
    g_test_screen_cursor = (POINT){10, 10};

    /* The shop opens the description on release, before we decide whether to exit. */
    g_test_keys[VK_RBUTTON] = INT16_MIN;
    RuntimeShopUpdate(shop);
    REQUIRE(!shop_exits);
    show_item_description = true;
    g_test_keys[VK_RBUTTON] = 0;
    RuntimeShopUpdate(shop);
    REQUIRE(!show_item_description && !shop_exits);
    *(int32_t *)(description + SHOP_DESCRIPTION_ANIMATION_OFFSET) = 0;
    *(int32_t *)(description + UI_OBJECT_Y_OFFSET) = 354;
    g_test_keys[VK_RBUTTON] = INT16_MIN;
    RuntimeShopUpdate(shop);
    g_test_keys[VK_RBUTTON] = 0;
    RuntimeShopUpdate(shop);
    REQUIRE(!shop_exits);

    *(int32_t *)(description + UI_OBJECT_Y_OFFSET) = 620;
    /* Neither dragging outside nor pressing outside and returning is a click. */
    for (int inside = 0; inside <= 1; ++inside) {
        g_test_screen_cursor = inside ? (POINT){12, 8} : (POINT){-1, -1};
        g_test_keys[VK_RBUTTON] = INT16_MIN;
        RuntimeShopUpdate(shop);
        g_test_screen_cursor = inside ? (POINT){-1, -1} : (POINT){12, 8};
        g_test_keys[VK_RBUTTON] = 0;
        RuntimeShopUpdate(shop);
        REQUIRE(!shop_exits);
    }
    g_test_screen_cursor = (POINT){10, 10};
    g_test_keys[VK_RBUTTON] = INT16_MIN;
    RuntimeShopUpdate(shop);
    RuntimeShopUpdate(shop);
    REQUIRE(!shop_exits);
    g_test_keys[VK_RBUTTON] = 0;
    RuntimeShopUpdate(shop);
    REQUIRE(shop_exits == 1 && *animation == 2);
    g_test_keys[VK_ESCAPE] = INT16_MIN;
    RuntimeShopUpdate(shop);
    g_test_keys[VK_ESCAPE] = 0;
    RuntimeShopUpdate(shop);
    REQUIRE(shop_exits == 1);

    *animation = 0;
    quantity[UI_OBJECT_VISIBLE_OFFSET] = 1;
    g_test_keys[VK_ESCAPE] = g_test_keys[VK_RBUTTON] = INT16_MIN;
    RuntimeShopUpdate(shop);
    quantity[UI_OBJECT_VISIBLE_OFFSET] = 0;
    g_test_keys[VK_RBUTTON] = 0;
    RuntimeShopUpdate(shop);
    REQUIRE(shop_exits == 1);
    g_test_keys[VK_ESCAPE] = 0;
    RuntimeShopUpdate(shop);
    g_test_keys[VK_ESCAPE] = INT16_MIN;
    RuntimeShopUpdate(shop);
    REQUIRE(shop_exits == 2 && *animation == 2);
    g_test_keys[VK_ESCAPE] = 0;
    g_test_globals.ordinary_menu = 0;
    RuntimeShopUpdate(shop);
}

static void ClickRefineNumber(RefineSelector *s, int button) {
    g_test_keys[button] = INT16_MIN;
    RefineInput(s, RefineTarget(s->prompt), RefineButtons());
    g_test_keys[button] = 0;
    RefineInput(s, RefineTarget(s->prompt), RefineButtons());
}

static void TestBatchRefine(void) {
    RefineBag bags[6] = {0};
    uint8_t menu[0x5F0] = {0};
    int32_t *first = (int32_t *)(menu + REFINE_FIRST_SELECTION_OFFSET);
    int32_t *second = (int32_t *)(menu + REFINE_SECOND_SELECTION_OFFSET);
    int32_t *products = (int32_t *)(menu + REFINE_RESULTS_OFFSET);
    first[0] = 4;
    first[1] = 2;
    first[3] = 1;
    second[1] = 1;
    products[1] = 286;
    bags[5].used = 12;
    bags[5].ids[11] = 308;
    bags[5].counts[11] = 7;
    bags[0].used = 2;
    bags[0].ids[1] = 310;
    bags[0].counts[1] = 4;
    bags[4].used = 1;
    bags[4].ids[0] = 310;
    bags[4].counts[0] = 20;
    RefineSelector s = {.quantity = 1};
    REQUIRE(ReadRecipe(menu, bags, &s.recipe) && s.recipe.limit == 4);
    REQUIRE(s.recipe.first.category == 1 && s.recipe.second.category == 5 && s.recipe.product == 286);
    RefineInput(&s, REFINE_LESS, VK_LBUTTON);
    RefineInput(&s, REFINE_LESS, 0);
    REQUIRE(s.quantity == 1);
    RefineInput(&s, REFINE_MORE, VK_LBUTTON);
    RefineInput(&s, REFINE_MORE, 0);
    REQUIRE(s.quantity == 2);
    for (int i = 0; i < 30; ++i) RefineInput(&s, REFINE_MORE, VK_LBUTTON);
    RefineInput(&s, REFINE_MORE, 0);
    REQUIRE(s.quantity == 4);
    RefineInput(&s, REFINE_LESS, VK_LBUTTON);
    RefineInput(&s, 0, 0);
    REQUIRE(s.quantity == 4);
    /* Dragging into an arrow from outside or the other arrow must not fire. */
    RefineInput(&s, 0, VK_LBUTTON);
    for (int i = 0; i < 25; ++i) RefineInput(&s, REFINE_LESS, VK_LBUTTON);
    RefineInput(&s, REFINE_LESS, 0);
    REQUIRE(s.quantity == 4);
    RefineInput(&s, REFINE_MORE, VK_LBUTTON);
    RefineInput(&s, REFINE_LESS, VK_LBUTTON);
    RefineInput(&s, REFINE_LESS, 0);
    REQUIRE(s.quantity == 4);
    s.buttons = VK_LBUTTON;
    RefineInput(&s, REFINE_LESS, VK_LBUTTON);
    RefineInput(&s, REFINE_LESS, 0);
    REQUIRE(s.quantity == 4);

    uint8_t prompt[0x594] = {0};
    s.prompt = prompt;
    *(int32_t *)(prompt + UI_OBJECT_X_OFFSET) = 420;
    *(int32_t *)(prompt + UI_OBJECT_Y_OFFSET) = 320;
    g_test_screen_cursor = (POINT){490, 320};
    ClickRefineNumber(&s, VK_LBUTTON);
    ClickRefineNumber(&s, VK_RBUTTON);
    REQUIRE(s.quantity == 4);
    ClickRefineNumber(&s, VK_RBUTTON);
    REQUIRE(s.quantity == 1);
    RefineInput(&s, REFINE_NUMBER, VK_LBUTTON);
    RefineInput(&s, REFINE_MORE, 0);
    ClickRefineNumber(&s, VK_LBUTTON);
    REQUIRE(s.quantity == 1 && s.click_frames == 20);
    ClickRefineNumber(&s, VK_LBUTTON);
    REQUIRE(s.quantity == 4 && !s.click_frames);
    s.recipe.limit = 125;
    ClickRefineNumber(&s, VK_LBUTTON);
    REQUIRE(s.quantity == 4);
    ClickRefineNumber(&s, VK_LBUTTON);
    REQUIRE(s.quantity == 125);
    s.recipe.limit = 4;
    Recipe current;
    REQUIRE(ReadRecipe(menu, bags, &current) && CanRefine(&s.recipe, &current, 4, &bags[4]));
    bags[5].used = 13;
    bags[5].ids[12] = 308;
    bags[5].counts[12] = 1;
    REQUIRE(!ReadRecipe(menu, bags, &current));
    bags[5].used = 12;
    bags[5].counts[11] = 1;
    REQUIRE(ReadRecipe(menu, bags, &current) && current.limit == 1);
    REQUIRE(!CanRefine(&s.recipe, &current, 4, &bags[4]));
    bags[4].used = 500;
    REQUIRE(!CanRefine(&s.recipe, &current, 1, &bags[4]));
    bags[4].ids[1] = 286;
    bags[4].counts[1] = INT32_MAX;
    REQUIRE(!CanRefine(&s.recipe, &current, 1, &bags[4]));
    bags[4].counts[1] = 8;
    REQUIRE(CanRefine(&s.recipe, &current, 1, &bags[4]));
    bags[4].ids[2] = 286;
    bags[4].counts[2] = INT32_MAX;
    REQUIRE(!CanRefine(&s.recipe, &current, 1, &bags[4]));
    first[0] = 5;
    first[3] = 0;
    REQUIRE(ReadRecipe(menu, bags, &current) && current.first.id == current.product);
    REQUIRE(CanRefine(&current, &current, 1, &bags[4])); /* Debit precedes credit. */
    second[1] = 9;
    REQUIRE(!ReadRecipe(menu, bags, &current));
}

static void TestShopConfirmation(void) {
    int32_t dialog[0x5E0 / 4] = {0}, quantity[0x48 / 4] = {0}, bag[0x5DE8 / 4] = {0};
    uint8_t state[0x180] = {0};
    original_confirm = TakeConfirmation;
    g_test_globals.state = (uintptr_t)state;
    SetTestPointer(state, 0x90, bag);
    SetTestPointer(dialog, 0x598, quantity);
    dialog[0x5D8 / 4] = 1;
    dialog[0x5DC / 4] = 100;
    dialog[0x5D0 / 4] = 2;
    quantity[0x44 / 4] = 2;
    dialog[0x5B0 / 4] = 1;
    REQUIRE(ConfirmShopQuantity(dialog) == 0); /* stale positive quantity with no money */
    REQUIRE(ConfirmShopQuantity(dialog) == -1);
    bag[0x5DD8 / 4] = 200;
    dialog[0x5B0 / 4] = 1;
    REQUIRE(ConfirmShopQuantity(dialog) == 1);
    dialog[0x5D0 / 4] = 1;
    dialog[0x5B0 / 4] = 1;
    REQUIRE(ConfirmShopQuantity(dialog) == 0);
    dialog[0x5D0 / 4] = 2;
    dialog[0x5DC / 4] = INT32_MAX;
    dialog[0x5B0 / 4] = 1;
    REQUIRE(ConfirmShopQuantity(dialog) == 0);
    dialog[0x5D8 / 4] = 0;
    dialog[0x5B0 / 4] = 1;
    REQUIRE(ConfirmShopQuantity(dialog) == 1); /* selling */
    dialog[0x5D8 / 4] = 1;
    dialog[0x5B0 / 4] = 1;
    g_test_globals.state = 0;
    REQUIRE(ConfirmShopQuantity(dialog) == 0);
    g_test_globals.state = (uintptr_t)state;
    SetTestPointer(dialog, 0x598, NULL);
    dialog[0x5B0 / 4] = 1;
    REQUIRE(ConfirmShopQuantity(dialog) == 0);
    g_test_globals.state = 0;
}

static uint8_t __fastcall QueueFieldEvent(void *state, void *unused, int32_t *command) {
    (void)state;
    (void)unused;
    command[2] = 12;
    return 1;
}

static void TestFieldSpell(void) {
    static int32_t spells[(TELEPORT_SPELL + 1) * SPELL_SIZE / 4];
    int32_t roles[9 * ROLE_SIZE / 4] = {0}, state[0x180 / 4] = {0};
    int32_t command[] = {TELEPORT_SPELL, 3, 0};
    int32_t *spell = &spells[TELEPORT_SPELL * SPELL_SIZE / 4];
    int32_t *mp = &roles[(3 * ROLE_SIZE + 0x38) / 4];
    original_field_spell = QueueFieldEvent;
    state[0xA0 / 4] = 9;
    state[0xB0 / 4] = TELEPORT_SPELL + 1;
    SetTestPointer(state, 0xA4, roles);
    SetTestPointer(state, 0xB4, spells);
    spell[0x1EC / 4] = 12;
    spell[0x38 / 4] = 10;
    *mp = 9;
    REQUIRE(!CastFieldSpell(state, NULL, command) && *mp == 9 && command[2] == 0);
    *mp = 10;
    REQUIRE(CastFieldSpell(state, NULL, command) && *mp == 0 && command[2] == 12);
    *mp = 25;
    spell[0x38 / 4] = 15;
    REQUIRE(CastFieldSpell(state, NULL, command) && *mp == 10);
    spell[0x1EC / 4] = 0;
    REQUIRE(CastFieldSpell(state, NULL, command) && *mp == 10);
    spell[0x1EC / 4] = 12;
    SetTestPointer(state, 0xB4, NULL);
    REQUIRE(!CastFieldSpell(state, NULL, command));
    SetTestPointer(state, 0xB4, spells);
    SetTestPointer(state, 0xA4, NULL);
    REQUIRE(!CastFieldSpell(state, NULL, command));
}

static int status_draw_count;
static int __fastcall ReadStatusId(void *object) {
    ++status_draw_count;
    return ((int32_t *)object)[0x588 / 4];
}

static uint8_t __fastcall TestStatusTick(void *object) {
    (void)object;
    return 1;
}

static unsigned living_slots, target_queries;

/* Slots 8..15 occupy two rows of four in this fixture. */
static int __stdcall CollectTestTargets(int primary, int side, int area, int capacity, int32_t *targets) {
    REQUIRE(primary == 9 && side == 0 && capacity == 16);
    ++target_queries;
    int count = 0;
    for (int slot = 8; slot < 16; ++slot) {
        if (!(living_slots & (1u << slot))) continue;
        if (area == 1 && slot % 4 != primary % 4) continue;
        if (area == 2 && slot / 4 != primary / 4) continue;
        targets[count++] = slot;
    }
    return count;
}

static uint8_t __fastcall CheckTestAction(void *object) {
    /* Capture the count as seen by the original release check, before fallback targeting. */
    return (uint8_t)((int32_t *)object)[0xC8 / 4];
}

static uint8_t __fastcall ReadTestCommand(void *menu, void *edx, int32_t *command) {
    (void)edx;
    (void)command;
    return ((uint8_t *)menu)[0x5A4];
}

void TestSpellRoll(uint8_t *result, const int32_t *spell, int hit);
int TestDamageText(const uint8_t *result, const void *actor, int miss);

static void TestThunderText(void) {
    uint8_t first[80] = {0}, second[80] = {0};
    int32_t actor[0xDD4 / 4] = {0}, spell = 418;
    actor[0xDD0 / 4] = -1;
    SetTestPointer(actor, 0x848, &spell);

    /* Two targets in one row. Neither took damage, only the second evaded. */
    TestSpellRoll(first, &spell, 1);
    TestSpellRoll(second, &spell, 0);
    REQUIRE(TestDamageText(first, actor, 1) == 0);
    REQUIRE(TestDamageText(second, actor, 1) == 1);
    REQUIRE(first[0] == 0 && second[0] == 0);

    /* Item commands bypass the roll and can still have the old spell pointer. */
    actor[0xDD0 / 4] = 0;
    REQUIRE(TestDamageText(first, actor, 1) == 1);
    actor[0xDD0 / 4] = -1;
    spell = 419;
    TestSpellRoll(first, &spell, 1);
    REQUIRE(TestDamageText(first, actor, 1) == 1);
    SetTestPointer(actor, 0x848, NULL);
    REQUIRE(TestDamageText(first, actor, 1) == 1);
    spell = 418;
    SetTestPointer(actor, 0x848, &spell);
    TestSpellRoll(first, &spell, 0);
    REQUIRE(TestDamageText(first, actor, 1) == 1);
    first[0] = 1;
    first[4] = 7;
    TestSpellRoll(first, &spell, 1);
    REQUIRE(TestDamageText(first, actor, 0) == 0 && first[0] == 1 && first[4] == 7);
    g_original_spell_roll = g_original_damage_text = NULL;
}

static uint8_t menu_input_clock, menu_output_clock;
static int32_t next_submenu;
static unsigned dial_starts, dial_stops;

static int32_t arrow_sprite[16];
static uint8_t __fastcall TestPlayUiSprite(void *sprite, void *edx, int frame) {
    (void)edx;
    REQUIRE(frame == 0);
    if (sprite == arrow_sprite) {
        REQUIRE(arrow_sprite[7] == 3);
        arrow_sprite[7] = 5;
    } else {
        REQUIRE(sprite == &dial_starts);
        ++dial_starts;
    }
    return 1;
}

static uint8_t __fastcall TestMenuUpdate(void *object) {
    uint8_t *menu = object;
    menu_input_clock = g_test_globals.battle_running;
    /* Native update compares the dial flag to the clock before handling input. */
    if (menu[BATTLE_DIAL_PLAYING_OFFSET] != menu_input_clock) {
        if (menu_input_clock) ++dial_starts;
        else ++dial_stops;
        menu[BATTLE_DIAL_PLAYING_OFFSET] = menu_input_clock;
    }
    *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) = next_submenu;
    menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = next_submenu >= 0;
    g_test_globals.battle_running = menu_output_clock;
    return 42;
}

static uint8_t __fastcall NativeSkillResult(void *object, void *edx, int32_t *command) {
    (void)edx;
    uint8_t *menu = object;
    if (!menu[0x59C]) return 0;
    menu[0x59C] = 0;
    memcpy(command, menu + 0x5A4, 104);
    command[23] = 2;
    return 1;
}

static void ConfirmSkill(uint8_t *menu, int32_t id, bool accepted) {
    int32_t command[26] = {0};
    menu[0x59C] = 1;
    menu[0x5A4] = accepted;
    *(int32_t *)(menu + 0x5A8) = *(int32_t *)(menu + SKILL_ACTOR);
    *(int32_t *)(menu + 0x604) = id;
    REQUIRE(ReadSkillResult(menu, NULL, command));
    REQUIRE(command[23] == 2 && command[24] == id);
    REQUIRE(!ReadSkillResult(menu, NULL, command));
}

static void TestBattleSkills(void) {
    uint8_t menu[0x790] = {0}, tabs[0x588] = {0};
    int32_t frame = 0;
    uint32_t *actor = (uint32_t *)(menu + SKILL_ACTOR);
    uint32_t *tab = (uint32_t *)(tabs + SKILL_TAB_INDEX_OFFSET);
    uint32_t *count = (uint32_t *)(menu + SKILL_COUNT);
    int32_t *ids = (int32_t *)(menu + SKILL_IDS);
    SetTestPointer(menu, BATTLE_SKILL_TABS_OFFSET, tabs);
    SetTestPointer(tabs, TAB_SPRITE, &frame);
    original_skill_result = NativeSkillResult;
    REQUIRE(!histories[1].tab && !histories[1].recent[1][0]);
    *actor = 2;
    *tab = 1;
    SelectSkillTab(menu, BATTLE_SKILL_TAB_CALL_ADDRESS + 5);
    menu[SKILL_FILTER] = 1;
    const int32_t native[] = {11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
    *count = ARRAYSIZE(native);
    memcpy(ids, native, sizeof(native));
    ConfirmSkill(menu, 19, true);  /* first row of the second page */
    ConfirmSkill(menu, 13, true);
    ConfirmSkill(menu, 20, false);
    ConfirmSkill(menu, 999, true); /* missing from this menu */
    REQUIRE(TestSkillList(menu) == menu);
    const int32_t expected[] = {13, 19, 11, 12, 14, 15, 16, 17, 18, 20};
    REQUIRE(!memcmp(ids, expected, sizeof(expected)));
    ConfirmSkill(menu, 19, true);
    TestSkillList(menu);
    REQUIRE(ids[0] == 19 && ids[1] == 13 && *count == ARRAYSIZE(native));
    *actor = 8; /* different actor with the same portrait */
    *tab = 1;
    *(int32_t *)(menu + BATTLE_SKILL_PAGE_OFFSET) = 1;
    *(int32_t *)(menu + SKILL_ROW) = 3;
    SelectSkillTab(menu, BATTLE_SKILL_OPEN_CALL_ADDRESS + 5);
    REQUIRE(!*tab && !frame && !*(int32_t *)(menu + BATTLE_SKILL_PAGE_OFFSET) && !*(int32_t *)(menu + SKILL_ROW));
    memcpy(ids, native, sizeof(native));
    TestSkillList(menu);
    REQUIRE(!memcmp(ids, native, sizeof(native)));
    menu[SKILL_FILTER] = 0;
    ConfirmSkill(menu, 15, true);
    *actor = 2;
    SelectSkillTab(menu, BATTLE_SKILL_OPEN_CALL_ADDRESS + 5);
    REQUIRE(*tab == 1 && frame == 1);
    *tab = 0; /* empty-tab fallback and ordinary page changes do not save */
    SelectSkillTab(menu, 0);
    TestSkillList(menu);
    REQUIRE(!memcmp(ids, native, sizeof(native)));
    ConfirmSkill(menu, 12, true);
    /* Casting after automatic fallback reorders that list only. Reopening
       with both lists available must restore the explicit choice. */
    SelectSkillTab(menu, BATTLE_SKILL_OPEN_CALL_ADDRESS + 5);
    REQUIRE(*tab == 1 && histories[1].recent[0][0] == 12);
    *tab = 0;
    SelectSkillTab(menu, BATTLE_SKILL_TAB_CALL_ADDRESS + 5);
    REQUIRE(histories[1].tab == 0);
    *tab = 1;
    SelectSkillTab(menu, BATTLE_SKILL_TAB_CALL_ADDRESS + 5); /* exit without casting */
    *actor = 11;
    menu[SKILL_FILTER] = 0;
    ConfirmSkill(menu, 20, true);
    REQUIRE(histories[10].recent[0][0] == 20);
    REQUIRE(histories[1].tab == 1 && histories[1].recent[0][0] == 12);
    REQUIRE(histories[7].recent[0][0] == 15);
    /* A new battle recreates the menu and tab control, not the history. */
    uint8_t next_menu[0x790] = {0}, next_tabs[0x588] = {0};
    SetTestPointer(next_menu, BATTLE_SKILL_TABS_OFFSET, next_tabs);
    *(int32_t *)(next_menu + SKILL_ACTOR) = 2;
    SelectSkillTab(next_menu, BATTLE_SKILL_OPEN_CALL_ADDRESS + 5);
    REQUIRE(*(int32_t *)(next_tabs + SKILL_TAB_INDEX_OFFSET) == 1);
    next_menu[SKILL_FILTER] = 1;
    *(int32_t *)(next_menu + SKILL_COUNT) = ARRAYSIZE(native);
    memcpy(next_menu + SKILL_IDS, native, sizeof(native));
    TestSkillList(next_menu);
    REQUIRE(*(int32_t *)(next_menu + SKILL_IDS) == 19);
    REQUIRE(*(int32_t *)(next_menu + SKILL_IDS + 4) == 13);
    *actor = 2;
    menu[SKILL_FILTER] = 1;
    const int32_t older[] = {31, 13, 11, 380, 490};
    *count = ARRAYSIZE(older);
    memcpy(ids, older, sizeof(older));
    int32_t misc[90] = {0};
    misc[0x138 / 4 + 1] = 380;
    const int32_t *info[] = {NULL, misc};
    test_misc_info = info;
    ConfirmSkill(menu, 380, true);
    ConfirmSkill(menu, 490, true);
    test_misc_info = NULL;
    TestSkillList(menu);
    REQUIRE(ids[0] == 13 && ids[1] == 31 && !memcmp(ids + 2, older + 2, 3 * sizeof(*ids)));
    REQUIRE(histories[1].recent[1][0] == 19 && histories[1].recent[1][1] == 13);
    memcpy(ids, older, sizeof(older));
    *count = SKILL_CAPACITY + 1;
    TestSkillList(menu);
    *count = ARRAYSIZE(older);
    *actor = UINT32_MAX;
    TestSkillList(menu);
    REQUIRE(!memcmp(ids, older, sizeof(older)));
    memset(histories, 0, sizeof(histories));
    original_skill_result = NULL;
    g_original_skill_list = NULL;
}

static int switch_click, switch_result, mod_key;

static uint8_t __fastcall TestSwitchMenuUpdate(void *menu) {
    switch_result = TestSwitchInput(menu, switch_click);
    mod_key = ModSwitchKey();
    return 42;
}

static void CheckSwitch(uint8_t *menu, bool q, int click, int expected, int key) {
    g_test_keys['Q'] = q ? INT16_MIN : 0;
    switch_click = click;
    REQUIRE(RuntimeBattleMenuUpdate(menu) == 42);
    REQUIRE(switch_result == expected && mod_key == key && !ModSwitchKey());
}

static void TestBattleSwitch(void) {
    uint8_t menu[0x600] = {0}, panel[0x590] = {0}, result[0x60] = {0};
    int32_t *actor = (int32_t *)(menu + BATTLE_MENU_ACTOR_OFFSET);
    int32_t *animation = (int32_t *)(panel + BATTLE_COMMAND_ANIMATION_OFFSET);
    SetTestPointer(menu, BATTLE_COMMAND_MENU_OFFSET, panel);
    SetTestPointer(menu, BATTLE_MENU_RESULT_OFFSET, result);
    menu[UI_OBJECT_VISIBLE_OFFSET] = panel[UI_OBJECT_VISIBLE_OFFSET] = 1;
    *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) = -1;
    g_test_globals.battle_running = 1;
    g_original_battle_menu_update = TestSwitchMenuUpdate;
    *actor = 1;
    for (int realtime = 0; realtime <= 1; ++realtime) {
        g_full_realtime_battle = realtime != 0;
        *animation = 1;
        CheckSwitch(menu, false, 0, 10, 0);
        CheckSwitch(menu, false, 2, 12, 0);
        CheckSwitch(menu, false, 1, 8, 0);
        CheckSwitch(menu, true, 0, 8, 1);
        *actor = 2;
        CheckSwitch(menu, true, 0, 10, 0);
        *animation = 0;
        CheckSwitch(menu, true, 0, 10, 0);
        CheckSwitch(menu, false, 1, 11, 0); /* native settled click */
        CheckSwitch(menu, true, 1, 8, 1);
        CheckSwitch(menu, true, 0, 10, 0);
        CheckSwitch(menu, false, 0, 10, 0);
        CheckSwitch(menu, true, 0, 8, 1);
        CheckSwitch(menu, false, 0, 10, 0);
        *animation = 2;
        CheckSwitch(menu, true, 1, 11, 0);
        *animation = 1;
        CheckSwitch(menu, true, 0, 10, 0);
        CheckSwitch(menu, false, 0, 10, 0);
        g_test_globals.battle_running = 0;
        CheckSwitch(menu, true, 0, 10, 0);
        g_test_globals.battle_running = 1;
        CheckSwitch(menu, true, 0, 10, 0);
        CheckSwitch(menu, false, 0, 10, 0);
        menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = 1;
        *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) = 0;
        CheckSwitch(menu, true, 1, 11, 0);
        menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = 0;
        *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) = -1;
        CheckSwitch(menu, true, 0, 10, 0);
        CheckSwitch(menu, false, 0, 10, 0);
        *actor = -1;
        CheckSwitch(menu, true, 1, 11, 0);
        *actor = 1;
        CheckSwitch(menu, false, 0, 10, 0);
        result[0] = 1;
        CheckSwitch(menu, true, 1, 11, 0);
        result[0] = 0;
        CheckSwitch(menu, false, 0, 10, 0);
    }
    g_full_realtime_battle = false;
    g_original_switch_input = NULL;
}

static uint8_t battle_state[0xE57C], gauge_actors[5][0xDE4];
static int gauge_ticks, ready_effects, queued, selected_slot;

static int __fastcall TestGaugeTick(void *gauge) {
    REQUIRE(gauge == gauge_actors[1] + BATTLE_GAUGE_OFFSET);
    return ++gauge_ticks == 1 ? 1 : 2;
}

static int __fastcall TestReadyEffect(void *actor, void *edx, int value) {
    REQUIRE(actor == gauge_actors[1] && !edx && !value);
    ++ready_effects;
    return 1;
}

static int __fastcall TestQueuePush(void *queue, void *edx, int slot) {
    REQUIRE(queue == battle_state + BATTLE_READY_QUEUE_OFFSET && !edx && slot == 1);
    return ++queued;
}

static uint8_t __fastcall TestDispatch(uint8_t *battle) {
    if (*(int32_t *)(battle + BATTLE_EFFECT_SLOT_OFFSET) != -1) return 0;
    REQUIRE(!battle[BATTLE_SAVED_INPUT_OFFSET]);
    if (queued) *(int32_t *)(battle + BATTLE_INPUT_SLOT_OFFSET) = selected_slot;
    return 42;
}

static void TestRealtimeDispatch(void) {
    original_dispatch = TestDispatch;
    for (int saved = 0; saved <= 1; ++saved) {
        for (int i = 0; i < (int)BATTLE_ACTOR_COUNT; ++i) g_test_globals.battle_actors[i] = NULL;
        for (int i = 0; i < 5; ++i) {
            g_test_globals.battle_actors[i] = gauge_actors[i];
            int32_t *role = (int32_t *)(gauge_actors[i] + BATTLE_ACTOR_ROLE_OFFSET);
            role[12] = i == 2 ? 0 : 10;
            role[131] = i == 4 ? 10 : 0;
            *(int32_t *)(gauge_actors[i] + BATTLE_GAUGE_PHASE_OFFSET) = i == 3 ? 2006 : 2001;
        }
        int32_t *playing = (int32_t *)(battle_state + BATTLE_EFFECT_SLOT_OFFSET);
        int32_t *backup = (int32_t *)(battle_state + BATTLE_SAVED_SLOT_OFFSET);
        *playing = 0;
        *backup = -1;
        battle_state[BATTLE_SAVED_INPUT_OFFSET] = (uint8_t)saved;
        gauge_ticks = ready_effects = queued = 0;
        g_test_globals.battle_running = 0;
        REQUIRE(!RealtimeDispatch(battle_state) && !gauge_ticks);
        g_test_globals.battle_running = 1;
        battle_state[BATTLE_END_OFFSET] = 1;
        REQUIRE(!RealtimeDispatch(battle_state) && !gauge_ticks);
        battle_state[BATTLE_END_OFFSET] = 0;
        selected_slot = 1;
        REQUIRE(RealtimeDispatch(battle_state) == 42 && gauge_ticks == 1 && !queued);
        int32_t *queue = (int32_t *)(battle_state + BATTLE_READY_QUEUE_OFFSET);
        queue[0] = queue[7] = 1;
        REQUIRE(RealtimeDispatch(battle_state) == 42 && !queued && !ready_effects);
        REQUIRE(*(int32_t *)(gauge_actors[1] + BATTLE_GAUGE_PHASE_OFFSET) == 2001);
        queue[7] = 0;
        REQUIRE(RealtimeDispatch(battle_state) == 42 && queued == 1 && ready_effects == 1);
        REQUIRE(*playing == 0 && battle_state[BATTLE_SAVED_INPUT_OFFSET] == saved);
        REQUIRE(*backup == (saved ? 1 : -1));
        selected_slot = -1;
        REQUIRE(RealtimeDispatch(battle_state) == 42 && gauge_ticks == 3 && queued == 1);
        REQUIRE(*playing == 0 && *backup == -1);
    }
    for (int i = 0; i < (int)BATTLE_ACTOR_COUNT; ++i) g_test_globals.battle_actors[i] = NULL;
    original_dispatch = NULL;
}

static uint8_t __fastcall TestSelectActor(void *menu, void *edx, int id) {
    REQUIRE(!edx);
    *(int32_t *)((uint8_t *)menu + BATTLE_MENU_ACTOR_OFFSET) = id;
    return 1;
}

static int __fastcall TestCloseMenu(void *menu) {
    REQUIRE(*(int32_t *)((uint8_t *)menu + BATTLE_MENU_ACTOR_OFFSET) == -1);
    ((uint8_t *)menu)[BATTLE_SUBMENU_ACTIVE_OFFSET] = 0;
    return 0;
}

static void TestBattleReady(void) {
    int32_t bar[0x5C0 / 4] = {0};
    int32_t *index = &bar[BATTLE_PORTRAIT_INDEX_OFFSET / 4];
    original_select_portrait = TestSelectActor;
    *index = 2;
    REQUIRE(SelectBattlePortrait((uint8_t *)bar, NULL, 3) && *index == 2);
    REQUIRE(SelectBattlePortrait((uint8_t *)bar, NULL, -1) && *index == -1);
    original_select_portrait = NULL;

    memset(battle_state, 0, sizeof(battle_state));
    uint8_t *caster = battle_state + BATTLE_ACTORS_OFFSET;
    uint8_t *actor = caster + BATTLE_ACTOR_SIZE;
    int32_t spell = 454, slots[50] = {1, 3};
    slots[49] = 2;
    SetTestPointer(caster, 0x848, &spell);
    *(int32_t *)actor = 1;
    g_test_globals.battle_actors[1] = actor;
    *(int32_t *)(actor + BATTLE_ACTOR_ROLE_OFFSET + 4) = 1;
    int32_t *timer = (int32_t *)(actor + BATTLE_GAUGE_OFFSET);
    int32_t *phase = (int32_t *)(actor + BATTLE_GAUGE_PHASE_OFFSET);
    timer[1] = timer[3] = 176000;
    int32_t *queue = (int32_t *)(battle_state + BATTLE_INPUT_QUEUE_OFFSET);
    queue[0] = ARRAYSIZE(slots);
    SetTestPointer((uint8_t *)queue, 4, slots);
    queue[5] = 2;
    queue[6] = 49;
    queue[7] = 3;
    int32_t *saved = (int32_t *)(battle_state + BATTLE_SAVED_SLOT_OFFSET);
    battle_state[BATTLE_SAVED_INPUT_OFFSET] = 1;
    *saved = 1;
    *phase = 2002;
    CancelLuanshenReady(caster, timer, 0);
    REQUIRE(*phase == 2002 && queue[7] == 3);
    spell = 455;
    *phase = 2004;
    CancelLuanshenReady(caster, timer, 88000);
    REQUIRE(*phase == 2004 && queue[7] == 3);
    *phase = 2002;
    CancelLuanshenReady(caster, timer, 88000);
    REQUIRE(*phase == 2001 && *saved == -1 && battle_state[BATTLE_SAVED_INPUT_OFFSET]);
    REQUIRE(queue[5] == 1 && queue[6] == 49 && queue[7] == 2 && slots[49] == 2 && slots[0] == 3);

    uint8_t menu[0x600] = {0}, panel[0x590] = {0};
    g_test_globals.battle_menu = (uintptr_t)menu;
    SetTestPointer(menu, BATTLE_COMMAND_MENU_OFFSET, panel);
    SetTestPointer(menu, BATTLE_PORTRAITS_OFFSET, bar);
    menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = panel[UI_OBJECT_VISIBLE_OFFSET] = 1;
    *(int32_t *)(menu + BATTLE_TARGET_RESUME_OFFSET) = 1;
    *(int32_t *)(panel + BATTLE_COMMAND_ANIMATION_OFFSET) = 1;
    int32_t *input = (int32_t *)(battle_state + BATTLE_INPUT_SLOT_OFFSET);
    *input = battle_state[BATTLE_INPUT_ACTIVE_OFFSET] = 1;
    *phase = 2002;
    *index = 2;
    CancelLuanshenReady(caster, timer, 0);
    REQUIRE(*input == -1 && *index == -1 && !battle_state[BATTLE_INPUT_ACTIVE_OFFSET]);
    REQUIRE(!menu[BATTLE_SUBMENU_ACTIVE_OFFSET] && !panel[UI_OBJECT_VISIBLE_OFFSET]);
    REQUIRE(*(int32_t *)(menu + BATTLE_TARGET_RESUME_OFFSET) == -1);
    g_test_globals.battle_menu = 0;
    g_test_globals.battle_actors[1] = NULL;
    memset(battle_state, 0, sizeof(battle_state));
}

static void TestRealtimeBattle(void) {
    uint8_t menu[0x600] = {0}, dial[0x2C] = {0};
    SetTestPointer(menu, BATTLE_DIAL_CONTROL_OFFSET, dial);
    SetTestPointer(dial, UI_CONTROL_SPRITE_OFFSET, &dial_starts);
    menu[BATTLE_DIAL_PLAYING_OFFSET] = 1;
    g_original_battle_menu_update = TestMenuUpdate;
    g_full_realtime_battle = false;
    g_test_globals.battle_running = 1;
    next_submenu = 2;
    menu_output_clock = 0;
    RuntimeBattleMenuUpdate(menu);
    REQUIRE(!g_test_globals.battle_running);
    menu[BATTLE_SUBMENU_ACTIVE_OFFSET] = 0;
    g_full_realtime_battle = true;
    for (int mod = 0; mod <= 1; ++mod) {
        g_attack_pauses = mod != 0;
        for (int command = 0; command <= 3; ++command) {
            bool pauses = mod || command != 0;
            g_test_globals.battle_running = 1;
            next_submenu = command;
            menu_output_clock = pauses ? 0 : 1;
            REQUIRE(RuntimeBattleMenuUpdate(menu) == 42);
            REQUIRE(menu_input_clock == 1 && g_test_globals.battle_running == 1);
            /* The next tick must leave the list open without interrupting combat. */
            RuntimeBattleMenuUpdate(menu);
            REQUIRE(menu_input_clock == menu_output_clock && g_test_globals.battle_running == 1);
            next_submenu = -1;
            menu_output_clock = 1;
            RuntimeBattleMenuUpdate(menu);
            REQUIRE(menu_input_clock == !pauses && g_test_globals.battle_running == 1);
            REQUIRE(menu[BATTLE_DIAL_PLAYING_OFFSET] && !dial_starts && !dial_stops);
        }
    }
    g_attack_pauses = false;
    /* Stop and resume exactly once for a real action with the same list open. */
    next_submenu = 2;
    menu_output_clock = 0;
    RuntimeBattleMenuUpdate(menu);
    g_test_globals.battle_running = 0;
    RuntimeBattleMenuUpdate(menu);
    RuntimeBattleMenuUpdate(menu);
    REQUIRE(!menu[BATTLE_DIAL_PLAYING_OFFSET] && !dial_starts && dial_stops == 1);
    g_test_globals.battle_running = 1;
    RuntimeBattleMenuUpdate(menu);
    RuntimeBattleMenuUpdate(menu);
    REQUIRE(menu[BATTLE_DIAL_PLAYING_OFFSET] && dial_starts == 1 && dial_stops == 1);
    /* Closing a submenu during a special action must not release its pause. */
    g_test_globals.battle_running = 0;
    next_submenu = -1;
    menu_output_clock = 1;
    RuntimeBattleMenuUpdate(menu);
    REQUIRE(!menu_input_clock && !g_test_globals.battle_running);
    REQUIRE(!menu[BATTLE_DIAL_PLAYING_OFFSET] && dial_stops == 2);
    /* Changes outside submenus belong to the game. */
    RuntimeBattleMenuUpdate(menu);
    REQUIRE(g_test_globals.battle_running == 1);
    next_submenu = 4;
    menu_output_clock = 0;
    RuntimeBattleMenuUpdate(menu);
    REQUIRE(!g_test_globals.battle_running);
    g_full_realtime_battle = false;
}

static int __fastcall OrdinaryPrompt(void *prompt) {
    (void)prompt;
    return 17;
}

static int __fastcall TestConfirmResult(void *prompt) {
    int32_t *slot = (int32_t *)((uint8_t *)prompt + CONFIRM_RESULT_OFFSET);
    int result = *slot;
    *slot = -1;
    return result;
}

static void TestAdjacentButtons(void) {
    fix_selection = true;
    g_battle_hit_area = BATTLE_CENTER;
    for (int row = 0; row < 9; ++row) {
        for (int dy = 0; dy < 25; ++dy) {
            g_test_screen_cursor = (POINT){7, 53 + row * 25 + dy};
            BeginMenuInput();
            for (int i = 0; i < 9; ++i) {
                REQUIRE(ButtonContainsCursor(7, 207, 53 + 25 * i, 78 + 25 * i) == (i == row));
                g_test_screen_cursor.y += 25; /* A prompt may warp the cursor mid-scan. */
            }
        }
    }
    g_test_screen_cursor = (POINT){228, 94};
    BeginMenuInput();
    REQUIRE(!ButtonContainsCursor(128, 228, 0, 95) && ButtonContainsCursor(228, 328, 0, 95));
    g_battle_hit_area = BATTLE_RIGHT;
    g_test_screen_cursor = (POINT){7, 81};
    REQUIRE(!ButtonContainsCursor(7, 207, 56, 81) && ButtonContainsCursor(7, 207, 81, 106));
    g_battle_hit_area = BATTLE_CENTER;
    REQUIRE(ButtonContainsCursor(228, 328, 0, 95));
    uint8_t menu[0x600] = {0}, slot[0x590] = {0};
    *(int32_t *)(menu + 0x5D0) = 2;
    QueueMenuKey('X');
    BeginMenuInput();
    REQUIRE(ButtonContainsCursor(0, 420, 0, 480));
    g_test_screen_cursor.x = 500;
    REQUIRE(ApplyMenuShortcut(SHOP_BUY_NEXT, NULL, menu, 0) == 2);

    uint32_t a = 2, b = 2;
    g_test_keys[VK_LBUTTON] = INT16_MIN;
    BeginMenuInput();
    REQUIRE(!FilterButtonRelease(&a, 0, 0) && a == 2);
    BeginMenuInput();
    REQUIRE(!FilterButtonRelease(&a, 2, 0) && a == 2);
    REQUIRE(!FilterButtonRelease(&b, 0, 0) && b == 0);
    g_test_keys[VK_LBUTTON] = 0;
    BeginMenuInput();
    REQUIRE(FilterButtonRelease(&a, 2, 2) == 2);
    REQUIRE(FilterButtonRelease(&b, 1, 1) == 1);
    BeginMenuInput();
    REQUIRE(!FilterButtonRelease(&b, 2, 2));
    REQUIRE(FilterButtonRelease(&b, 3, 3) == 1);

    SetTestPointer(menu, SAVE_ROW_PANELS_OFFSET, slot);
    SetTestPointer(slot, SAVE_ROW_BUTTON_OFFSET, &a);
    int32_t *timer = (int32_t *)(menu + SAVE_CLICK_TIMER_OFFSET);
    *timer = 3;
    REQUIRE(ApplyMenuShortcut(SAVE_ROW_INPUT, &a, menu, 2) == 2 && *timer == 3);
    REQUIRE(ApplyMenuShortcut(SAVE_ROW_INPUT, &b, menu, 2) == 2 && *timer == SAVE_CLICK_TIMEOUT);
    *timer = 2;
    extended_slots = true;
    SetTestPointer(menu, 0x5AC, slot);
    slot[UI_OBJECT_VISIBLE_OFFSET] = 1;
    QueueMenuKey('Z');
    BeginMenuInput();
    REQUIRE(!ApplyMenuShortcut(SAVE_LIST_PREV, NULL, menu, 0));
    REQUIRE(!ApplyMenuShortcut(SAVE_LIST_NEXT, NULL, menu, 2));
    REQUIRE(!*(int32_t *)(menu + 0x598) && *timer == 2);
    slot[UI_OBJECT_VISIBLE_OFFSET] = 0;
    g_test_keys[VK_LBUTTON] = INT16_MIN;
    QueueMenuKey('X');
    BeginMenuInput();
    REQUIRE(ApplyMenuShortcut(SAVE_LIST_NEXT, NULL, menu, 0) == 2 && *timer == SAVE_CLICK_TIMEOUT);
    g_test_keys[VK_LBUTTON] = 0;
    BeginMenuInput();
    REQUIRE(!FilterButtonRelease(&a, 2, 2));
    extended_slots = false;
    fix_selection = false;
    REQUIRE(FilterButtonRelease(&a, 2, 2) == 2);
    *timer = 3;
    REQUIRE(ApplyMenuShortcut(SAVE_ROW_INPUT, &b, menu, 2) == 2 && *timer == 3);
}

static void TestMenuInput(void) {
    uint8_t menu[0x800] = {0}, tabs[0x590] = {0}, second[0x580] = {0};
    int32_t first_button, second_button;
    SetTestPointer(tabs, 0x57C, &first_button);
    SetTestPointer(tabs, 0x580, &second_button);
    SetTestPointer(menu, 0x5E4, tabs);
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_TAB, 0);
    BeginMenuInput();
    REQUIRE(!TabShortcut(menu, &second_button, BATTLE_SKILL_TAB_INPUT));
    SetTestPointer(menu, 0x780, tabs);
    REQUIRE(!TabShortcut(menu, &first_button, BATTLE_SKILL_TAB_INPUT));
    REQUIRE(ApplyMenuShortcut(BATTLE_SKILL_TAB_INPUT, &second_button, menu, 0) == 2);
    REQUIRE(ApplyMenuShortcut(BATTLE_SKILL_TAB_INPUT, &second_button, menu, 0) == 0);
    QueueMenuKey(VK_TAB);
    BeginMenuInput();
    *(uint32_t *)(tabs + 0x584) = 1;
    REQUIRE(TabShortcut(menu, &first_button, FIELD_SKILL_TAB_INPUT));
    REQUIRE(!TabShortcut(menu, &second_button, FIELD_SKILL_TAB_INPUT));
    REQUIRE(ApplyMenuShortcut(FIELD_SKILL_TAB_INPUT, &first_button, menu, 1) == 1 && !menu_key);
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, VK_TAB, 1u << 30);
    BeginMenuInput();
    REQUIRE(!menu_key);
    RuntimeWindowProcedure(NULL, WM_KEYDOWN, 'X', 0);
    RuntimeWindowProcedure(NULL, WM_KILLFOCUS, 0, 0);
    BeginMenuInput();
    REQUIRE(!menu_key);

    uint8_t arrow[0x48] = {0};
    SetTestPointer(arrow, 0x30, arrow_sprite);
    for (size_t i = 0; i < ARRAYSIZE(lists); ++i) {
        const PageButtons *list = &lists[i];
        memset(menu, 0, sizeof(menu));
        if (list->prev == CRAFT_FIRST_PREV || list->prev == CRAFT_SECOND_PREV) {
            REQUIRE(!ActiveList(list, menu, false));
            SetTestPointer(menu, REFINE_SECOND_LIST_OFFSET, second);
            second[UI_OBJECT_VISIBLE_OFFSET] = list->prev == CRAFT_SECOND_PREV;
            *(int32_t *)(menu + REFINE_ANIMATION_OFFSET) = 2;
            REQUIRE(!ActiveList(list, menu, false) && !ActiveList(list, menu, true));
            *(int32_t *)(menu + REFINE_ANIMATION_OFFSET) = 0;
        }
        SetTestPointer(menu, REFINE_SECOND_LIST_OFFSET, second);
        second[UI_OBJECT_VISIBLE_OFFSET] = list->prev == CRAFT_SECOND_PREV;
        g_test_screen_cursor.x = list->prev == SHOP_SELL_PREV ? 500 : 50;
        int step = list->count ? 1 : 4;
        int count = list->count ? 3 : 25;
        extended_slots = true;
        if (list->count) *(int32_t *)(menu + list->count) = count;
        int32_t *page = (int32_t *)(menu + list->page);
        for (int direction = -1; direction <= 1; direction += 2) {
            for (int start = 0; start < count; ++start) {
                for (int mouse = 0; mouse <= 1; ++mouse) {
                    *page = start * step;
                    arrow_sprite[7] = (start + direction < 0 || start + direction == count) ? 3 : 5;
                    QueueMenuKey(mouse ? 0 : direction < 0 ? 'Z' : 'X');
                    BeginMenuInput();
                    if (ApplyMenuShortcut(list->prev, arrow, menu, mouse && direction < 0 ? 2 : 0) == 2)
                        *page -= step;
                    if (ApplyMenuShortcut(list->next, arrow, menu, mouse && direction > 0 ? 2 : 0) == 2)
                        *page += step;
                    REQUIRE(*page == ((start + count + direction) % count) * step);
                    REQUIRE(!menu_key && arrow_sprite[7] == 5);
                    REQUIRE(!ApplyMenuShortcut(list->next, arrow, menu, 2));
                }
            }
        }
        for (int pages = 0; list->count && pages <= 1; ++pages) {
            *(int32_t *)(menu + list->count) = pages;
            *page = 0;
            arrow_sprite[7] = 3;
            QueueMenuKey('X');
            BeginMenuInput();
            REQUIRE(!ApplyMenuShortcut(list->next, arrow, menu, 0));
            REQUIRE(!ApplyMenuShortcut(list->prev, arrow, menu, 2));
            REQUIRE(!ApplyMenuShortcut(list->next, arrow, menu, 2));
            REQUIRE(*page == 0 && arrow_sprite[7] == 3);
            BeginMenuInput();
            REQUIRE(!menu_key);
        }
    }
    extended_slots = false;
    const int32_t slots = 4;
    uint8_t data[0x3C6] = {0};
    memcpy(data + 0x3C2, &slots, sizeof(slots));
    const int32_t *info[] = {NULL, (int32_t *)data};
    test_misc_info = info;
    REQUIRE(SavePageCount() == 4);
    BeginMenuInput();
    int32_t *save_offset = (int32_t *)(menu + 0x598);
    *save_offset = 0;
    REQUIRE(ApplyMenuShortcut(SAVE_LIST_PREV, arrow, menu, 2) == 2 && *save_offset - 4 == 12);
    BeginMenuInput();
    *save_offset = 12;
    REQUIRE(ApplyMenuShortcut(SAVE_LIST_NEXT, arrow, menu, 2) == 2 && *save_offset + 4 == 0);
    BeginMenuInput();
    *save_offset = 3;
    REQUIRE(!ApplyMenuShortcut(SAVE_LIST_PREV, arrow, menu, 2) && *save_offset == 3);
    test_misc_info = NULL;
    QueueMenuKey(0);
    original_prompt = OrdinaryPrompt;
    original_confirm_result = TestConfirmResult;
    for (size_t i = 0; i < ARRAYSIZE(use_prompts); ++i) {
        *(int32_t *)(menu + 0x590) = -1;
        menu[UI_OBJECT_VISIBLE_OFFSET] = 0;
        REQUIRE(OpenPrompt(menu, use_prompts[i].call) == 1);
        REQUIRE(*(int32_t *)(menu + 0x590) == 1 && !menu[UI_OBJECT_VISIBLE_OFFSET]);
        BeginMenuInput();
        REQUIRE(ConfirmResult(menu) == 1 && *(int32_t *)(menu + 0x590) == -1);
    }
    /* Same-tick, stale or mismatched invisible answers must be discarded. */
    *(int32_t *)(menu + 0x590) = -1;
    REQUIRE(OpenPrompt(menu, use_prompts[0].call) == 1);
    REQUIRE(ConfirmResult(menu) == -1 && *(int32_t *)(menu + 0x590) == -1);
    REQUIRE(OpenPrompt(menu, use_prompts[0].call) == 1);
    BeginMenuInput();
    BeginMenuInput();
    REQUIRE(ConfirmResult(menu) == -1 && *(int32_t *)(menu + 0x590) == -1);
    uint8_t other[0x600] = {0};
    REQUIRE(OpenPrompt(menu, use_prompts[0].call) == 1);
    REQUIRE(OpenPrompt(other, use_prompts[1].call) == 1);
    BeginMenuInput();
    REQUIRE(ConfirmResult(menu) == -1 && *(int32_t *)(menu + 0x590) == -1);
    REQUIRE(ConfirmResult(other) == 1 && *(int32_t *)(other + 0x590) == -1);
    /* Visible prompts always pass their native result through. */
    menu[UI_OBJECT_VISIBLE_OFFSET] = 1;
    *(int32_t *)(menu + 0x590) = 1;
    BeginMenuInput();
    REQUIRE(ConfirmResult(menu) == 1 && *(int32_t *)(menu + 0x590) == -1);
    menu[UI_OBJECT_VISIBLE_OFFSET] = 0;
    *(int32_t *)(menu + 0x590) = -1;
    REQUIRE(OpenPrompt(menu, 0) == 17 && *(int32_t *)(menu + 0x590) == -1);
    original_prompt = NULL;
    original_confirm_result = NULL;
    skipped_prompt = NULL;
}

static void TestBattleItemCommand(void) {
    uint8_t menu[0x600] = {0};
    int32_t items[0x630 / 4] = {0}, command[57] = {0};
    static const int expected[] = {5, 4, 2, 0, -1};
    original_read_command = ReadTestCommand;
    SetTestPointer(menu, 0x5E4, items);
    command[0] = 7;
    command[53] = items[0x5F0 / 4] = 367;
    command[56] = 42;
    REQUIRE(!ReadBattleCommand(menu, NULL, command) && command[56] == 42);
    menu[0x5A4] = 1;
    for (int i = 0; i < 5; ++i) {
        items[0x5F8 / 4] = i;
        REQUIRE(ReadBattleCommand(menu, NULL, command));
        REQUIRE(command[56] == expected[i] && command[53] == 367);
    }
    items[0x5F8 / 4] = 0;
    command[53] = 363;
    REQUIRE(ReadBattleCommand(menu, NULL, command) && command[56] == -1);
    command[0] = 3;
    command[56] = 42;
    REQUIRE(ReadBattleCommand(menu, NULL, command) && command[56] == 42);
}

static void TestRevivedTargets(void) {
    int32_t actor[0xDE4 / 4] = {0}, skill[140] = {0};
    int32_t *targets = &actor[0x88 / 4];
    original_action_check = CheckTestAction;
    SetTestPointer(actor, 0x848, skill);
    actor[0xCF0 / 4] = 1;
    actor[0x7A0 / 4] = 9;
    skill[6] = 2;
    skill[9] = 1;
    living_slots = (1u << 9) | (1u << 10);
    actor[0xC8 / 4] = CollectTestTargets(9, 0, 1, 16, targets);
    REQUIRE(actor[0xC8 / 4] == 1 && targets[0] == 9);
    living_slots |= 1u << 13;
    REQUIRE(CheckBattleAction(actor) == 2 && targets[0] == 9 && targets[1] == 13);
    REQUIRE(CheckBattleAction(actor) == 2); /* retries cannot duplicate a target */
    skill[6] = 1;
    skill[9] = 2;
    REQUIRE(CheckBattleAction(actor) == 2 && targets[0] == 9 && targets[1] == 10);
    skill[9] = 3;
    REQUIRE(CheckBattleAction(actor) == 3 && targets[2] == 13);
    living_slots = 1u << 13;
    REQUIRE(CheckBattleAction(actor) == 1 && targets[0] == 13 && actor[0x7A0 / 4] == 9);
    living_slots = 0;
    REQUIRE(CheckBattleAction(actor) == 0);

    target_queries = 0;
    actor[0xC8 / 4] = 1;
    targets[0] = 9;
    skill[9] = 0;
    REQUIRE(CheckBattleAction(actor) == 1); /* single target */
    skill[9] = 3;
    actor[0x850 / 4] = 1;
    REQUIRE(CheckBattleAction(actor) == 1); /* player */
    actor[0x850 / 4] = 0;
    skill[8] = 1;
    REQUIRE(CheckBattleAction(actor) == 1); /* friendly effect */
    skill[8] = 0;
    skill[6] = 0;
    REQUIRE(CheckBattleAction(actor) == 1); /* ordinary attack */
    skill[6] = 2;
    actor[0xCF0 / 4] = 7;
    REQUIRE(CheckBattleAction(actor) == 1); /* item */
    actor[0xCF0 / 4] = 1;
    actor[0x7A0 / 4] = -1;
    REQUIRE(CheckBattleAction(actor) == 1);
    REQUIRE(target_queries == 0 && targets[0] == 9);
}

static StorySave written_story;

static void *__cdecl PrepareStoryTest(void) {
    ++story.prepared;
    return NULL;
}

static uint8_t __fastcall WriteStoryTest(void *state, void *edx, const char *name) {
    REQUIRE((uintptr_t)state == g_test_globals.state && !edx && !strcmp(name, "Save100"));
    REQUIRE(story.prepared == story.saved + 1);
    REQUIRE(!g_test_map_block[LOAD_EVENT_OFFSET] && !g_test_map_block[LOAD_EVENT_OFFSET + 1]);
    memcpy(&written_story, g_test_map_block + STORY_OFFSET, sizeof(written_story));
    return ++story.saved == 1; /* Also exercise a failed write. */
}

static void *__fastcall RunStoryTest(void *command) {
    ++story.calls;
    return command;
}

static void __cdecl ReleaseStoryTest(void *p) {
    REQUIRE(p != NULL);
    ++story.releases;
}

static void __cdecl StartEventTest(uint32_t event) {
    if (story.block_start) return;
    g_test_globals.script_event = event;
    story.index = 0;
    if (story.change) {
        story.script = story.next_script;
        story.messages = story.next_messages;
        story.next_script = story.next_messages = NULL;
        story.change = 0;
    }
}

static void TestStorySave(void) {
    uint8_t block[MAP_BLOCK_SIZE] = "MP0610a\\MPMP0610a.SCI";
    uint8_t scene[0x284] = {0}, original[MAP_BLOCK_SIZE];
    int32_t layers[] = {4, 3};
    SetTestPointer(scene, 0x280, layers);
    g_test_globals.scene = (uintptr_t)scene;
    g_test_globals.state = (uintptr_t)g_test_state;
    g_test_globals.script_event = 0;
    g_test_map_block = block;
    original_start_event = StartEventTest;
    original_story_battle = RunStoryTest;
    StartStoryEvent(11);
    strcpy_s((char *)block, 50, "mp0601-1\\MPmp0601-1.SCI");
    block[LOAD_EVENT_OFFSET] = 20;
    block[MAP_LAYER_TAG_OFFSET] = 42;
    memcpy(original, block, sizeof(block));
    uint32_t record[] = {0x37, 116, 0, 230};
    uintptr_t command[] = {0, (uintptr_t)record, 0};
    story.count = 713;
    story.index = 229;
    REQUIRE(StoryBattle(command) == command && story.saved == 1);
    REQUIRE(!memcmp(block, original, sizeof(block)));
    REQUIRE(written_story.event == 11 && written_story.index == 229 && written_story.battle == 116);
    REQUIRE(!strcmp(written_story.map, "MP0610a") && written_story.load_event == 20);
    REQUIRE(written_story.layers == 4 && written_story.layer == 3);
    story.phase = 2;
    StoryBattle(command);
    story.phase = 0;
    record[0] = 0x35;
    StoryBattle(command);
    REQUIRE(story.saved == 1 && story.calls == 3);
    record[0] = 0x37;
    record[1] = 117;
    StoryBattle(command);
    REQUIRE(story.saved == 2 && written_story.battle == 117 && !memcmp(block, original, sizeof(block)));

    uint8_t destination[2], source[2];
    for (uint32_t advance = 0; advance <= 2; ++advance) {
        g_test_globals.script_event = 0;
        pending_story = written_story;
        pending_files = (StoryFiles){source, source + 1};
        story.change = advance != 0;
        story.script = story.next_script = destination;
        story.messages = story.next_messages = destination + 1;
        block[LOAD_EVENT_OFFSET] = 1;
        layers[1] = 0;
        ResumeStory(block, advance);
        REQUIRE(story.script == source && story.messages == source + 1);
        REQUIRE(story.change && story.next_script == destination && story.next_messages == destination + 1);
        REQUIRE(!pending_files.script && !pending_files.messages && layers[1] == 3);
        REQUIRE(story.index + advance == 229 && g_test_globals.script_event == 11);
        REQUIRE(!memcmp(block, original, sizeof(block)));
    }
    /* Rejected starts must leave the destination in its original slot. */
    story.block_start = true;
    story.index = 7;
    g_test_globals.script_event = 0;
    pending_story = written_story;
    for (uint8_t pending = 0; pending <= 1; ++pending) {
        pending_files = (StoryFiles){source, source + 1};
        story.change = pending;
        story.script = story.next_script = NULL;
        story.messages = pending ? NULL : destination + 1;
        story.next_messages = pending ? destination + 1 : NULL;
        ResumeStory(block, 1);
        REQUIRE(story.change == pending && !story.script && !story.next_script);
        REQUIRE(story.messages == (pending ? NULL : destination + 1));
        REQUIRE(story.next_messages == (pending ? destination + 1 : NULL));
        REQUIRE(story.index == 7 && !pending_files.script && !pending_files.messages);
    }
    REQUIRE(story.releases == 4);
    story.block_start = false;
    pending_files = (StoryFiles){source, source + 1};
    memcpy(block, "mp01\0\\bad", 9);
    StartStoryEvent(3);
    REQUIRE(story.releases == 6 && !event_map[0] && !pending_files.script && !pending_files.messages);
    uint32_t script[] = {1, 24, 24, 3, 0, 40, 36, 44, 60, 1, 5, 0x37, 116, 0, 2, 1};
    StorySave tag = {.event = 1, .index = 1, .battle = 116};
    REQUIRE(MatchesStory(&tag, (uint8_t *)script, sizeof(script)));
    REQUIRE(!MatchesStory(&tag, (uint8_t *)script, sizeof(script) - 1));
    script[6] = UINT32_MAX;
    REQUIRE(!MatchesStory(&tag, (uint8_t *)script, sizeof(script)));
    script[6] = 36;
    script[8] = 56;
    REQUIRE(!MatchesStory(&tag, (uint8_t *)script, sizeof(script)));
    script[8] = 60;
    script[14] = 3;
    REQUIRE(!MatchesStory(&tag, (uint8_t *)script, sizeof(script)));
    script[14] = 2;
    script[12] = 115;
    REQUIRE(!MatchesStory(&tag, (uint8_t *)script, sizeof(script)));
    script[12] = 116;
    script[7] = UINT32_MAX;
    REQUIRE(!MatchesStory(&tag, (uint8_t *)script, sizeof(script)));
    REQUIRE(!ValidMapStem("mp..\\x") && !ValidMapStem("mp0000/other") && ValidMapStem("mp0601-1"));
    g_test_map_block = NULL;
    g_test_globals.scene = g_test_globals.script_event = 0;
    memset(&story, 0, sizeof(story));
}

static SavedLayer saved_layer;

static uint8_t __fastcall CaptureLayer(void *state, void *edx, const char *name) {
    (void)edx;
    (void)name;
    uint8_t *block = *(uint8_t **)((uint8_t *)state + 0x140);
    memcpy(&saved_layer, block + MAP_LAYER_TAG_OFFSET, sizeof(saved_layer));
    return 1;
}

static int __cdecl LoadLayer(void) { return 7; }

static void TestMapLayerSave(void) {
    char name[1139] = "\xB7\x73\xB9\xCF" "004";
    REQUIRE(IsUnnamedLayer(name));
    name[716] = 'M';
    REQUIRE(!IsUnnamedLayer(name));
    name[716] = 0;
    name[4] = 'X';
    REQUIRE(!IsUnnamedLayer(name));
    uint8_t scene[0x284] = {0}, state[0x180] = {0}, block[MAP_BLOCK_SIZE] = {0};
    int32_t layers[] = {4, 3, 0, 0};
    g_test_globals.scene = (uintptr_t)scene;
    g_test_map_block = block;
    SetTestPointer(scene, 0x280, layers);
    char records[4 * MAP_SCI_SIZE] = {0};
    SetTestPointer(layers, 0x0C, records);
    char *label = records + 3 * MAP_SCI_SIZE + 1;
    memcpy(label, "1", 2);
    REQUIRE(!IsUnnamedLayer(label));
    records[MAP_SCI_EVENT] = 'M';
    REQUIRE(IsUnnamedLayer(label));
    memcpy(label, "002", 4);
    REQUIRE(IsUnnamedLayer(label));
    label[MAP_SCI_EVENT - 1] = 'M';
    REQUIRE(!IsUnnamedLayer(label));
    label[MAP_SCI_EVENT - 1] = 0;
    memcpy(label, "2F", 3);
    REQUIRE(!IsUnnamedLayer(label));
    memcpy(label, "1005", 5);
    REQUIRE(!IsUnnamedLayer(label));
    SetTestPointer(state, 0x140, block);
    *(int32_t *)(state + 0x13C) = sizeof(block);
    original_save_file = CaptureLayer;
    original_restore_map = LoadLayer;
    uint8_t *tag = block + MAP_LAYER_TAG_OFFSET;
    block[200] = 0xFF;
    block[200 + 998 * 2] = 15;
    REQUIRE(SaveMapLayer(state, NULL, "Save010") == 1);
    REQUIRE(saved_layer.index == 3 && saved_layer.count == 4 && !tag[0]);
    layers[1] = 0;
    REQUIRE(RestoreMapLayer() == 7 && layers[1] == 0); /* untagged original save */
    memcpy(tag, &saved_layer, sizeof(saved_layer));
    REQUIRE(RestoreMapLayer() == 7 && layers[1] == 3 && !tag[0]);
    REQUIRE(block[200] == 0xFF && block[200 + 998 * 2] == 15);
    layers[1] = 0;
    saved_layer.index = 4;
    memcpy(tag, &saved_layer, sizeof(saved_layer));
    REQUIRE(RestoreMapLayer() == 7 && layers[1] == 0);
    tag[0] = 42;
    REQUIRE(SaveMapLayer(state, NULL, "Save010") == 1 && tag[0] == 42 && saved_layer.magic[0] == 42);
    g_test_map_block = NULL;
    REQUIRE(RestoreMapLayer() == 7);
    g_test_globals.scene = 0;

    /* Byte-patch validator accepts original or already-patched bytes, rejects mismatch. */
    uint8_t sample[4] = {0x83, 0xFE, 0x28, 0x90};
    const uint8_t expected[3] = {0x83, 0xFE, 0x28}, patched[3] = {0x83, 0xFE, 0x30};
    PatchSite patch = {(uintptr_t)sample, expected, patched, sizeof(expected), true};
    REQUIRE(ValidateBytePatches(&patch, 1));
    REQUIRE(ApplyBytePatches(&patch, 1) && memcmp(sample, patched, sizeof(patched)) == 0);
    REQUIRE(ValidateBytePatches(&patch, 1));
    patch.accept_patched = false;
    REQUIRE(!ValidateBytePatches(&patch, 1));
    sample[2] = 0x29;
    patch.accept_patched = true;
    REQUIRE(!ValidateBytePatches(&patch, 1));
}

static unsigned effect_refreshes;

static uint8_t __fastcall RefreshTestEffects(void *object, void *edx, int hide) {
    (void)edx;
    uint8_t *actor = object;
    REQUIRE(!hide && !actor[0x70F]);
    ++effect_refreshes;
    actor[0x711] = *(int32_t *)(actor + 0xA6C) > 0;
    return 0;
}

static int __fastcall TickTestActor(void *object) {
    int32_t *actor = object;
    int32_t *timers = actor + 0xA34 / 4;
    for (int i = 0; i < 39; ++i)
        if (timers[i] > 0) timers[i] = timers[i] > 10 ? timers[i] - 10 : 0;
    if (actor[0x7A4 / 4] == 1001) RefreshTestEffects(actor, NULL, 0);
    return 42;
}

static void TestBattleEffectExpiry(void) {
    int32_t actor[0xDE4 / 4] = {0};
    uint8_t *sprite = (uint8_t *)actor + 0x711;
    int32_t *role = actor + 0x84C / 4;
    original_actor_tick = TickTestActor;
    role[12] = 100;
    role[143] = 600;
    actor[0x7A4 / 4] = 1005;
    *sprite = 1;
    role[136] = 13;
    REQUIRE(TickBattleActor(actor) == 42 && role[136] == 3 && *sprite && !effect_refreshes);
    REQUIRE(TickBattleActor(actor) == 42 && !role[136] && !*sprite && effect_refreshes == 1);
    REQUIRE(TickBattleActor(actor) == 42 && role[143] == 570 && effect_refreshes == 1);
    role[143] = 0;

    /* All tracked timers can trigger a refresh, even with another effect active. */
    for (int slot = 122; slot <= 148; ++slot) {
        int other = slot == 122 ? 148 : 122;
        role[other] = 100;
        role[slot] = 11;
        effect_refreshes = 0;
        REQUIRE(TickBattleActor(actor) == 42 && role[slot] == 1 && !effect_refreshes);
        REQUIRE(TickBattleActor(actor) == 42 && !role[slot] && effect_refreshes == 1);
        REQUIRE(role[other] == 80);
        role[other] = 0;
    }

    /* Initial idle already refreshes. Attacks and item animations own their effects. */
    for (int phase = 1001; phase <= 1007; ++phase) {
        if (phase == 1005) continue;
        actor[0x7A4 / 4] = phase;
        role[136] = 10;
        effect_refreshes = 0;
        REQUIRE(TickBattleActor(actor) == 42 && role[136] == 0);
        REQUIRE(effect_refreshes == (phase == 1001 ? 1u : 0u));
    }
    actor[0x7A4 / 4] = 1005;
    ((uint8_t *)actor)[0x70F] = 1;
    role[136] = 10;
    REQUIRE(TickBattleActor(actor) == 42 && !role[136] && !effect_refreshes);
    ((uint8_t *)actor)[0x70F] = 0;
    role[12] = 0;
    role[136] = 10;
    REQUIRE(TickBattleActor(actor) == 42 && !role[136] && !effect_refreshes);
    original_actor_tick = NULL;
}

static void TestBattleStats(void) {
    int32_t role[149] = {100, 80, 110, 20}, panel[0x5C8 / 4] = {0};
    uint8_t group[0x598] = {0};
    int32_t controls[4][0x48 / 4] = {0};
    for (int i = 0; i < 4; ++i) SetTestPointer(group, 0x588 + i * 4, controls[i]);
    SetTestPointer(panel, 0x5C4, group);
    panel[0x588 / 4] = 8;
    panel[0x5B8 / 4] = 3;
    g_test_party[3] = role;
    original_status = ReadStatusId;
    original_status_tick = TestStatusTick;
    fix_status_icons = false;
    status_draw_count = 0;
    REQUIRE(DrawBattleStatus(panel) == 8);
    for (int i = 0; i < 4; ++i) REQUIRE(controls[i][0x44 / 4] == role[i]);
    role[144] = 15;
    REQUIRE(TickBattleStatus(panel) && controls[0][0x44 / 4] == 100);
    ((uint8_t *)panel)[UI_OBJECT_VISIBLE_OFFSET] = 1;
    REQUIRE(TickBattleStatus(panel) && controls[0][0x44 / 4] == 130);
    role[144] = 0;
    REQUIRE(TickBattleStatus(panel) && controls[0][0x44 / 4] == 100);
    REQUIRE(status_draw_count == 1 && role[0] == 100);
    role[141] = 10;
    REQUIRE(TickBattleStatus(panel) && status_draw_count == 2);
    role[141] = 1;
    REQUIRE(TickBattleStatus(panel) && status_draw_count == 2);
    role[141] = 0;
    REQUIRE(TickBattleStatus(panel) && status_draw_count == 3);
    mod_status = true;
    controls[0][0x44 / 4] = 999;
    REQUIRE(DrawBattleStatus(panel) == 8 && controls[0][0x44 / 4] == 999);
    role[144] = 10;
    role[141] = 10;
    REQUIRE(TickBattleStatus(panel) && controls[0][0x44 / 4] == 131);
    REQUIRE(status_draw_count == 4);
    mod_status = false;
    fix_status_icons = true;
    REQUIRE(DrawBattleStatus(panel) == 2 && controls[0][0x44 / 4] == 130);
    g_test_party[3] = NULL;
}

static void TestPartyFixes(void) {
    int32_t panel[0x5C8 / 4] = {0}, actor[0xDE4 / 4] = {0};
    fix_status_icons = true;
    original_status = ReadStatusId;
    original_status_tick = TestStatusTick;
    g_test_party[1] = &actor[0x84C / 4];
    for (int id = 1; id <= 8; ++id) {
        panel[0x588 / 4] = id;
        panel[0x5B8 / 4] = 1;
        REQUIRE(DrawBattleStatus(panel) == (id == 8 ? 2 : id));
        REQUIRE(panel[0x588 / 4] == id && panel[0x5B8 / 4] == 1);
    }
    for (int slot = 122; slot <= 148; ++slot) {
        status_draw_count = 0;
        ((uint8_t *)panel)[0x579] = 0;
        g_test_party[1][slot] = 20;
        REQUIRE(TickBattleStatus(panel) && status_draw_count == 0); /* hidden */
        ((uint8_t *)panel)[0x579] = 1;
        REQUIRE(TickBattleStatus(panel) && status_draw_count == 1);
        g_test_party[1][slot] = 10;
        REQUIRE(TickBattleStatus(panel) && status_draw_count == 1);
        g_test_party[1][slot] = 0;
        REQUIRE(TickBattleStatus(panel) && status_draw_count == 2);
    }
    REQUIRE(panel[0x588 / 4] == 8);
    g_test_party[1] = NULL;
    int32_t *timer = &actor[0xCA8 / 4];
    timer[3] = 82000;
    timer[11] = 75;
    actor[0x894 / 4] = 150;
    UpdateBattleSpeed((uint8_t *)actor);
    REQUIRE(timer[2] == 2300 && timer[5] == 1700 && timer[8] == 1700);
    REQUIRE(timer[3] == 82000 && timer[11] == 75);
}

void TestResistanceConfirm(const void *panel, void *roles);
int TestModExperience(int award);
int TestModGrowth(int hook, int range, int roll);
int TestLootRoll(const int *slot, int random);
void TestSummonCast(void *actor);

static void TestLootFilter(void) {
    /* Four IDs followed by four thresholds, as in LayoutTeam.ENC. */
    static const struct {
        int slots[8];
        int passes[4]; /* Number of successful remainders out of 0..99. */
    } cases[] = {
        {{321, 322, 323, 324, 40, 40, 40, 20}, {41, 0, 41, 0}}, /* original teams 74 and 80 */
        {{325, 326, 320, 327, 1, 98, 1, 98}, {2, 99, 0, 0}},
        {{321, 264, 323, 324, 90, 90, 80, 40}, {91, 0, 81, 0}}, /* original teams 93 and 87 */
        {{118, 183, 69, 191, 80, 100, 80, 80}, {0, 100, 0, 0}}, /* mod team 48 */
        {{292, 321, 290, 321, 40, 20, 20, 20}, {0, 21, 0, 21}}, /* mod team 76 */
        {{322, 324, 325, 326, 99, 100, 0, 100}, {100, 100, 0, 100}},
    };
    for (size_t i = 0; i < _countof(cases); ++i) {
        for (int j = 0; j < 4; ++j) {
            const int *slot = cases[i].slots + j;
            int passes = 0;
            for (int r = 1200; r < 1300; ++r) {
                int roll = TestLootRoll(slot, r);
                if (slot[0] == 321 || slot[0] == 323 || slot[0] == 325 || slot[0] == 326)
                    REQUIRE(roll == r);
                if (slot[4] > 0 && roll % 100 <= slot[4]) ++passes;
            }
            REQUIRE(passes == cases[i].passes[j]);
        }
    }
}

static void __fastcall TestFinishSummon(void *object) {
    int32_t *actor = object;
    int group = actor[0x720 / 4];
    REQUIRE(group == 5);
    ++actor[0x984 / 4 + group];
    actor[0x720 / 4] = 0;
}

static uint8_t __fastcall FindTestStack(void *bag, void *edx, int id, int *slot, int *count, int category) {
    REQUIRE(!edx && id == 23 && category >= 0 && category < 6);
    *slot = 0;
    *count = ((int *)bag)[category];
    return *count > 0;
}

static uint8_t __fastcall DebitTestStack(void *bag, void *edx, int id, int quantity, int category) {
    REQUIRE(!edx && id == 23 && quantity == 1 && category >= 0 && category < 6);
    --((int *)bag)[category];
    return 0; /* The original always reports failure. */
}

static int __fastcall TestNativeHeal(void *object, void *edx, void *caster, const int32_t *target,
                                     const int32_t *skill, int hp) {
    (void)object; (void)edx; (void)caster; (void)target; (void)skill; (void)hp;
    return 123;
}

static void TestSkillHighlight(void) {
    static const uint8_t x[] = {0, 0, 1, 2, 2, 1}, width[] = {226, 224, 222, 222, 224, 226};
    uint8_t data[808] = "SF2";
    data[20] = data[30] = 6;
    data[22] = 64;
    *(uint32_t *)(data + 26) = 624;
    *(uint32_t *)(data + 32) = 688;
    data[36] = 120;
    for (unsigned i = 0; i < 6; ++i) {
        unsigned frame = 88 + i * 100, layer = 712 + i * 16;
        *(uint32_t *)(data + 64 + i * 4) = frame;
        *(uint32_t *)(data + 688 + i * 4) = layer;
        data[frame + 84] = 1;
        data[frame + 94] = (uint8_t)i;
        data[frame + 96] = x[i];
        data[layer + 4] = width[i];
        data[layer + 8] = 24;
    }
    data[712 + 5 * 16 + 4] = 225;
    CenterSkillHighlight(data, sizeof(data));
    for (unsigned i = 0; i < 6; ++i) REQUIRE(data[184 + 100 * i] == x[i]);
    data[712 + 5 * 16 + 4] = width[5];
    *(uint32_t *)(data + 708) = 788; /* Layer 5 overlaps the last field of layer 4. */
    memmove(data + 788, data + 792, 16);
    CenterSkillHighlight(data, sizeof(data));
    for (unsigned i = 0; i < 6; ++i) REQUIRE(data[184 + 100 * i] == x[i]);
    memmove(data + 792, data + 788, 16);
    *(uint32_t *)(data + 708) = 792;
    CenterSkillHighlight(data, sizeof(data));
    for (unsigned i = 0; i < 6; ++i) REQUIRE(2 * data[184 + 100 * i] + width[i] == 226);
}

static void TestModAndOriginalFixes(void) {
    int32_t panel[0x5E0 / 4] = {0}, roles[2 * ROLE_SIZE / 4] = {0};
    int32_t *resist = roles + (ROLE_SIZE + 0x68) / 4;
    for (int i = 0; i < 8; ++i) {
        panel[0x5A0 / 4 + i * 2] = i * 30 - 90;
        resist[i] = -panel[0x5A0 / 4 + i * 2];
    }
    resist[-1] = resist[8] = 777;
    TestResistanceConfirm(panel, roles);
    for (int i = 0; i < 8; ++i) REQUIRE(resist[i] == i * 30 - 90);
    REQUIRE(resist[-1] == 777 && resist[8] == 777 && roles[0x68 / 4] == 0);

    int stacks[] = {1, 1, 0, 0, 2, 1};
    REQUIRE(DebitEventItem(stacks, 23, FindTestStack, DebitTestStack));
    REQUIRE(stacks[5] == 0 && stacks[4] == 2 && stacks[0] == 1 && stacks[1] == 1);
    for (int i = 0; i < 3; ++i) REQUIRE(DebitEventItem(stacks, 23, FindTestStack, DebitTestStack));
    REQUIRE(!stacks[4] && !stacks[0] && stacks[1] == 1);
    REQUIRE(DebitEventItem(stacks, 23, FindTestStack, DebitTestStack));
    REQUIRE(!DebitEventItem(stacks, 23, FindTestStack, DebitTestStack));

    int32_t misc[0x160 / 4] = {0};
    misc[0x15C / 4] = 384;
    REQUIRE(IsCastSummon(5, 384, misc) && !IsCastSummon(4, 384, misc));
    REQUIRE(!IsCastSummon(0, 384, misc) && !IsCastSummon(6, 384, misc) && !IsCastSummon(5, 0, misc));
    int32_t target[ROLE_SIZE / 4] = {0}, skill[SPELL_SIZE / 4] = {0};
    int32_t actor[0xDE4 / 4] = {0};
    const int32_t *info[] = {NULL, misc};
    test_misc_info = info;
    actor[0x720 / 4] = 5;
    actor[0x848 / 4] = (int32_t)(uintptr_t)skill;
    skill[0] = 383;
    TestSummonCast(actor);
    REQUIRE(actor[0x720 / 4] == 5 && actor[0x984 / 4 + 5] == 0);
    skill[0] = 384;
    TestSummonCast(actor);
    TestSummonCast(actor);
    REQUIRE(actor[0x720 / 4] == 0 && actor[0x984 / 4 + 5] == 1);
    test_misc_info = NULL;
    target[0x2C / 4] = 201;
    target[0x34 / 4] = 79;
    target[0x214 / 4] = 100;
    skill[0] = 382;
    skill[0x40 / 4] = 100;
    skill[0x4C / 4] = 40;
    REQUIRE(HealAmount(NULL, NULL, NULL, target, skill, 1) == -241);
    REQUIRE(HealAmount(NULL, NULL, NULL, target, skill, 0) == -119);
    skill[0] = 381;
    original_heal_amount = TestNativeHeal;
    REQUIRE(HealAmount(NULL, NULL, NULL, target, skill, 1) == 123);

    mod_status = true;
    original_status = ReadStatusId;
    panel[0x588 / 4] = 8;
    REQUIRE(DrawBattleStatus(panel) == 8);
    mod_status = false;
    g_experience_multiplier = 3;
    REQUIRE(TestModExperience(0) == 0 && TestModExperience(19) == 57);
    g_experience_multiplier = 1;
    REQUIRE(TestModGrowth(0, 4, 0) == 3 && TestModGrowth(1, 3, 0) == 2);
    REQUIRE(TestModGrowth(2, 6, 0) == 5 && TestModGrowth(3, 7, 0) == 6);
    REQUIRE(TestModGrowth(2, 1, 0) == 0);
    g_min_mod_growth = 1;
    REQUIRE(TestModGrowth(0, 4, 3) == 0 && TestModGrowth(1, 3, 2) == 0);
    REQUIRE(TestModGrowth(2, 6, 5) == 0 && TestModGrowth(3, 7, 6) == 0);
    g_min_mod_growth = 0;
}

int main(void) {
    TestLootFilter();
    TestSkillHighlight();
    TestModAndOriginalFixes();
    TestShopConfirmation();
    TestBatchRefine();
    TestShopShortcuts();
    TestFieldSpell();
    TestPartyFixes();
    TestBattleEffectExpiry();
    TestRevivedTargets();
    TestThunderText();
    TestBattleSkills();
    TestBattleSwitch();
    TestBattleStats();
    TestBattleWeakPose();
    TestRealtimeBattle();
    TestRealtimeDispatch();
    TestBattleReady();
    TestMenuInput();
    TestAdjacentButtons();
    TestBattleItemCommand();
    TestMapLayerSave();
    TestStorySave();
    TestBattleBackdrop();
    TestSystemMenuReturn(true, false);
    TestSystemMenuReturn(true, true);
    TestSystemMenuReturn(false, false);
    TestSystemMenuReturn(false, true);
    TestOrdinaryMenuReturn(false);
    TestOrdinaryMenuReturn(true);
    TestOriginalDestinations();
    TestDialogSprites(false);
    TestDialogSprites(true);
    TestUiCursorBounds();
    TestSystemCursor();
    TestCameraFollow();
    TestScriptActors();
    TestJiuquanNight(false);
    TestJiuquanNight(true);
    TestCursorOutputSize();
    TestBattleCapture();
    TestLogicPacing();
    TestGameSpeed();
    TestScaledWindow();
    TestSettlementClicks();
    TestFullscreen();
    TestGdiScaling();
    TestFullscreenShader();
    TestWindowedPresentation();
    TestBorderless();
    TestWindowClassAtom();
    TestGameWindowTitle();
    TestMapMovement();
    TestEncounterRates();
    TestWindowHotkeys();
    TestFullscreenBackgroundErase();
    puts("Castle transition, cursor, pacing, window and fullscreen tests passed; no game code executed");
    return 0;
}
