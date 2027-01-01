#include <windows.h>
#include <versionhelpers.h>
#include <intrin.h>
#include <ddraw.h>
#include <dbghelp.h>
#include <MinHook.h>

#include "../castle_addresses.h"
#include "../castle_version.h"
#include "../roll_mode.h"
#include "../window_scale.h"
#include "../../display/glsl_shader.h"
#include "display_mode.h"
#include "runtime_patch.h"
#include "widescreen_actors.h"
#include "widescreen_backdrop.h"
#include "widescreen_map.h"
#include "widescreen_transition.h"
#include "windowed_cursor.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif

#define HOTKEY_FEEDBACK_TIMER_ID 0x3A1u
#define SHUTDOWN_WATCHDOG_TIMEOUT_MS 10000u
#define HOOK_ADDRESS(function) ((LPVOID)(uintptr_t)(function))

typedef BOOL (WINAPI *GetCursorPosFn)(LPPOINT);
typedef BOOL (WINAPI *SetCursorPosFn)(int, int);
typedef HWND (WINAPI *CreateWindowExAFn)(DWORD, LPCSTR, LPCSTR, DWORD, int, int,
                                         int, int, HWND, HMENU, HINSTANCE, LPVOID);
typedef int (__cdecl *EncounterInitFn)(int);
typedef HRESULT (__fastcall *PresentFn)(void *renderer);
typedef void (__fastcall *TimerSetupFn)(void *timer, void *unused_edx);
typedef void (__cdecl *GameLogicTickFn)(void);
typedef void (__fastcall *UiCursorDrawFn)(void *input_manager);
typedef int (__fastcall *UiClickFn)(void *button);
typedef uint8_t (__fastcall *UiHitTestFn)(void *button);
typedef uint8_t (__stdcall *UiSetPositionFn)(int x, int y);
typedef uint8_t (__fastcall *UiReadEventFn)(void *, void *, int32_t *, int);
typedef void (__fastcall *MapSpriteDrawFn)(void *sprite, void *unused_edx, int mode);
typedef int (__fastcall *MapUiSpriteFn)(int32_t *position, void *unused_edx, uintptr_t map,
                                      int mode, int a, int b, int c);
typedef void (__fastcall *VideoCloseFn)(void *video, void *unused_edx);
typedef void (__fastcall *MapSceneReleaseFn)(void *scene);
typedef uintptr_t (__cdecl *MapBoundsFn)(int, int, int, int, int, int);
typedef uint16_t *(__cdecl *FrameCopyFn)(int32_t, int32_t, const uint16_t *,
                                       int32_t, int32_t, int32_t, int32_t, uint16_t *,
                                       int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);

void SurfaceFormatHook(void);
void RendererWidthHook(void);
void MapRenderHook(void);
void MapBackdropCaptureHook(void);
void EncounterBattleCaptureHook(void);
void ScriptBattleCaptureHook(void);
void ScreenshotCaptureHook(void);
void DialogTextNameHook(void);
void DialogTextBodyHook(void);
void GlyphBlitHook(void);
void ColorGlyphBlitHook(void);
void FullscreenModeHook(void);
void BinkPresentCallHook(void);
void FullscreenVblankHook(void);
void ShutdownScenePopHook(void);
void ExperienceGainHook(void);
void ModExperienceGainHook(void);
void LootRollHook(void);
void *g_original_loot_roll;
void ModGrowthHpHook(void);
void ModGrowthMpHook(void);
void ModGrowthCustomHook(void);
void ModGrowthTableHook(void);
void *g_original_mod_experience;
void *g_original_mod_growth[4];
uint8_t g_min_mod_growth;
void ExperienceDisplayHook(void);
void MoneyGainHook(void);
void MoneyDisplayHook(void);
void EncounterInitialHook(void);
void EncounterRegenerationHook(void);
void FramePacingTimerSetupHook(void);
void GameLogicTickHook(void);
void BattleSwitchInputHook(void);

static HINSTANCE g_instance;
static GetCursorPosFn g_original_get_cursor_pos;
static SetCursorPosFn g_original_set_cursor_pos;
static CreateWindowExAFn g_original_create_window_ex_a;
static int (__cdecl *g_original_map_move_key)(int, int, int, int, int *);
static void (__fastcall *g_original_shop_update)(void *);
static uint8_t (__fastcall *g_original_battle_menu_update)(void *);
void *g_original_switch_input;
const uintptr_t g_battle_switch_command = BATTLE_SWITCH_COMMAND_ADDRESS;
static const uint8_t *g_switch_key_menu;
static bool g_full_realtime_battle;
static bool g_attack_pauses;
static uint32_t g_scale4 = 4;
uint32_t g_experience_multiplier = 1;
uint32_t g_money_multiplier = 1;
static bool g_cursor_lock;
static HWND volatile g_window;
void *g_original_surface_format;
void *g_original_renderer_width;
void *g_original_map_render;
void *g_original_map_backdrop_capture;
void *g_original_encounter_battle_capture;
void *g_original_script_battle_capture;
void *g_original_screenshot_capture;
static MapBoundsFn g_original_map_bounds;
static int (__cdecl *g_original_camera_update)(void);
static uint8_t (__cdecl *g_original_script_end)(void);
static CastleScriptView *g_views, *g_view;
static uintptr_t g_render_scene;
static __declspec(thread) const void *g_hidden_map_image;
static MapUiSpriteFn g_original_map_ui_sprite;
void *g_original_dialog_name;
void *g_original_dialog_body;
void *g_original_glyph_blit;
void *g_original_color_glyph_blit;
void *g_original_fullscreen_vblank;
void *g_original_shutdown_scene_pop;
void *g_original_encounter_initial;
static PresentFn g_original_present;
TimerSetupFn g_original_timer_setup;
GameLogicTickFn g_original_game_logic_tick;
static UiCursorDrawFn g_original_ui_cursor_draw;
static UiClickFn g_original_ui_click;
static UiHitTestFn g_original_ui_hit_test;
static UiSetPositionFn g_original_ui_set_position;
static UiReadEventFn g_original_ui_read_event;
typedef enum {
    BATTLE_CENTER, BATTLE_RIGHT, SETTLEMENT_CENTER, SETTLEMENT_WINDOW
} BattleHitArea;
static __declspec(thread) BattleHitArea g_battle_hit_area;
static struct {
    POINT point;
    bool sampled, valid;
} g_button_points[SETTLEMENT_WINDOW + 1];
static uintptr_t g_pending_command_menu;
static POINT g_pending_command_cursor, g_pending_command_screen;
static MapSpriteDrawFn g_original_map_sprite_draw;
static uintptr_t g_ui_cursor_target;
static int32_t g_ui_cursor_stride, g_ui_cursor_height;
static MapSceneReleaseFn g_original_map_scene_release;
static FrameCopyFn g_original_frame_copy;
typedef int (__cdecl *MapEffectFn)(void);
typedef uint8_t (__cdecl *FadeFn)(int16_t, int16_t);
typedef uintptr_t (__cdecl *CommandFactoryFn)(const void *);
typedef int (__fastcall *MapLoadFn)(void *, void *, const char *);
typedef int (__fastcall *MapResumeFn)(void *);
typedef void (__fastcall *MenuReleaseFn)(void *);
typedef uint8_t (__fastcall *UiObjectDrawFn)(void *);
typedef uint8_t (__fastcall *SaveLoadFn)(void *, void *, const char *);
static MapEffectFn g_original_map_effect;
static FadeFn g_original_fade_out;
static FadeFn g_original_fade_in;
static CommandFactoryFn g_original_command_factory;
static MapLoadFn g_original_map_load;
static MapResumeFn g_original_map_suspend;
static MapResumeFn g_original_map_resume;
static MenuReleaseFn g_original_menu_release;
static MenuReleaseFn g_original_system_menu_release;
static UiObjectDrawFn g_original_ui_object_draw;
static UiSpriteBlitFn g_original_ui_sprite_blit;
static int (__fastcall *g_original_battle_camera)(void *);
static int (__stdcall *g_original_battle_clip)(int, int, int, int, int, int);
static void (__cdecl *g_original_fragments)(int, int, const uint8_t *, const uint16_t *,
                                            int, int, uint16_t *, int, int);
static bool g_drawing_battle_ui;
static bool g_suppress_ui_sprite;
static SaveLoadFn g_original_save_load;
static CastleTransition g_transition;
static uint32_t g_factory_opcode = UINT32_MAX;
static CastleFrameLayout g_frame_layout;
static bool g_dynamic_encounter_rate;
static CastleDisplayMode g_display_mode;
static CastleFullscreen g_fullscreen;
static bool g_fullscreen_vsync;
static bool g_gdi_scaling;
static bool g_shader_enabled;
static bool g_widescreen;
static bool g_frame_pacing;
static bool g_dynamic_game_speed;
enum { MIN_SPEED_X4 = 2, NORMAL_SPEED_X4 = 4, MAX_SPEED_X4 = 12 };
static uint32_t g_game_speed_x4 = NORMAL_SPEED_X4;
static bool g_has_frame_clock;
static int64_t g_native_timer_ticks;
static int64_t g_render_timer_ticks;
static int64_t g_last_frame_tick;
static int64_t g_logic_progress;
static bool g_logic_updated;
static LPTOP_LEVEL_EXCEPTION_FILTER g_previous_exception_filter;
static wchar_t g_original_window_title[256];
static WNDPROC g_original_window_proc;
static DWORD g_title_restore_due;
static volatile LONG g_map_frame;
static bool g_jiuquan_night;
static volatile LONG g_map_frame_suppressed;
static volatile LONG g_frame_upload_prepared;
static volatile LONG g_map_active;
static volatile LONG g_cursor_map_active;
static volatile LONG g_runtime_shutting_down;
static volatile LONG g_shutdown_watchdog_armed;

static void ResizeGameWindow(HWND window);
static void UpdateCursorLock(HWND window, bool active);
static void InstallRuntimeWindowProcedure(void);

static bool GetConfigPath(wchar_t *path, size_t capacity) {
    DWORD length = GetModuleFileNameW(g_instance, path, (DWORD)capacity);
    if (length == 0 || length >= capacity) return false;
    wchar_t *slash = wcsrchr(path, L'\\');
    if (slash == NULL) return false;
    slash[1] = L'\0';
    return wcscat_s(path, capacity, L"CastlePatches.ini") == 0;
}

static uint32_t LoadMultiplier(const wchar_t *ini, const wchar_t *key) {
    if (!ini[0]) return 1;
    int value = GetPrivateProfileIntW(L"Patches", key, 1, ini);
    return value < 1 ? 1u : value > 10 ? 10u : (uint32_t)value;
}

static bool LoadIniBool(const wchar_t *ini, const wchar_t *section,
                        const wchar_t *key, bool default_value) {
    if (!ini[0]) return default_value;
    return GetPrivateProfileIntW(section, key, default_value ? 1 : 0, ini) != 0;
}

static HWND ReadRuntimeWindow(void) {
    return (HWND)InterlockedCompareExchangePointer((PVOID volatile *)&g_window, NULL, NULL);
}

static void WriteRuntimeWindow(HWND window) {
    InterlockedExchangePointer((PVOID volatile *)&g_window, window);
}

static bool IsRuntimeShuttingDown(void) {
    return InterlockedCompareExchange(&g_runtime_shutting_down, 0, 0) != 0;
}

static void CloseGameVideo(void) {
    void *video = *(void **)(uintptr_t)VIDEO_STATE_ADDRESS;
    if (video != NULL) ((VideoCloseFn)VIDEO_CLOSE_FUNCTION_ADDRESS)(video, NULL);
}

static DWORD WINAPI ShutdownWatchdog(void *parameter) {
    (void)parameter;
    Sleep(SHUTDOWN_WATCHDOG_TIMEOUT_MS);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}

static void ArmShutdownWatchdog(void) {
    if (InterlockedCompareExchange(&g_shutdown_watchdog_armed, 1, 0) != 0) return;
    HANDLE thread = CreateThread(NULL, 0, ShutdownWatchdog, NULL, 0, NULL);
    if (thread == NULL) {
        InterlockedExchange(&g_shutdown_watchdog_armed, 0);
        return;
    }
    CloseHandle(thread);
}

static LONG WINAPI RuntimeUnhandledExceptionFilter(EXCEPTION_POINTERS *exception) {
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, path, _countof(path));
    if (length != 0 && length < _countof(path)) {
        wchar_t *slash = wcsrchr(path, L'\\');
        if (slash != NULL) {
            DWORD pid = GetCurrentProcessId();
            _snwprintf_s(slash + 1,
                         (size_t)(path + _countof(path) - slash - 1),
                         _TRUNCATE,
                         L"CastleRuntime-crash-%lu.dmp",
                         (unsigned long)pid);
            HANDLE dump = CreateFileW(path,
                                       GENERIC_WRITE,
                                       0,
                                       NULL,
                                       CREATE_ALWAYS,
                                       FILE_ATTRIBUTE_NORMAL,
                                       NULL);
            if (dump != INVALID_HANDLE_VALUE) {
                MINIDUMP_EXCEPTION_INFORMATION info = {
                    GetCurrentThreadId(),
                    exception,
                    FALSE,
                };
                MiniDumpWriteDump(GetCurrentProcess(),
                                  pid,
                                  dump,
                                  MiniDumpNormal,
                                  exception != NULL ? &info : NULL,
                                  NULL,
                                  NULL);
                CloseHandle(dump);
            }
        }
    }
    if (g_previous_exception_filter != NULL) return g_previous_exception_filter(exception);
    return EXCEPTION_CONTINUE_SEARCH;
}

static bool IsMapActive(void) {
    return InterlockedCompareExchange(&g_map_active, 0, 0) != 0;
}

static bool IsCursorMapActive(void) {
    return InterlockedCompareExchange(&g_cursor_map_active, 0, 0) != 0;
}

void __cdecl ApplySurfaceFormat(void *descriptor) {
    DDSURFACEDESC2 *surface = descriptor;
    if (!surface || !(surface->ddsCaps.dwCaps & DDSCAPS_OFFSCREENPLAIN)) return;
    /* The compatibility path reads the uploaded pixels every frame. Keep
       these logical surfaces in RAM, leaving the flip chain alone. */
    if (g_gdi_scaling) surface->ddsCaps.dwCaps |= DDSCAPS_SYSTEMMEMORY;
    surface->dwFlags |= DDSD_PIXELFORMAT;
    surface->ddpfPixelFormat = (DDPIXELFORMAT){
        .dwSize = sizeof(DDPIXELFORMAT), .dwFlags = DDPF_RGB, .dwRGBBitCount = 16,
        .dwRBitMask = 0xF800, .dwGBitMask = 0x07E0, .dwBBitMask = 0x001F
    };
}

static int DrawMapUiSprite(uintptr_t caller, int32_t *position, uintptr_t map,
                           int mode, int a, int b, int c) {
    if (g_hidden_map_image && g_hidden_map_image == position &&
        (caller == MAP_SPRITE_EXTRA_CALL_ADDRESS + 5 || caller == MAP_SPRITE_BODY_CALL_ADDRESS + 5))
        return 0;
    /* Only stages 1..3 call this site. The name text is drawn from stage 4. */
    if (caller == DIALOG_EMPTY_NAME_RETURN_ADDRESS) return 0;
    if (!g_widescreen || caller < DIALOG_DRAW_ADDRESS || caller >= DIALOG_DRAW_END_ADDRESS)
        return g_original_map_ui_sprite(position, NULL, map, mode, a, b, c);

    /* Multiple draws can share a single position update. */
    int32_t x = position[0];
    int32_t offset = WIDESCREEN_SIDE_WIDTH;
    if (caller == DIALOG_PORTRAIT_RETURN_ADDRESS) {
        /* Mirror the game's name placement. Both portraits start at the camera origin. */
        offset = *(const uint8_t *)DIALOG_PORTRAIT_FRAME_ADDRESS < 0x10 ? 0 : 2 * WIDESCREEN_SIDE_WIDTH;
    }
    position[0] = x + offset;
    int result = g_original_map_ui_sprite(position, NULL, map, mode, a, b, c);
    position[0] = x;
    return result;
}

static int __fastcall RuntimeMapUiSprite(int32_t *position, void *unused_edx, uintptr_t map,
                                        int mode, int a, int b, int c) {
    (void)unused_edx;
    return DrawMapUiSprite((uintptr_t)_ReturnAddress(), position, map, mode, a, b, c);
}

HRESULT __cdecl SetFullscreenMode(LPDIRECTDRAW4 draw) {
    return CastleSetFullscreenMode(&g_fullscreen, draw, g_scale4, g_widescreen,
                                   g_shader_enabled || g_gdi_scaling);
}

static bool UsesDisplayHooks(void) {
    return g_display_mode != CASTLE_FULLSCREEN || g_widescreen || g_scale4 != 4 || g_shader_enabled;
}

/* Keep drawing and input in the same client coordinates. Only DirectDraw's
   primary surface and the system cursor need the screen-space origin. */
static bool GetFrameArea(HWND window, bool movie, RECT *bounds, RECT *viewport) {
    if (g_display_mode == CASTLE_FULLSCREEN) {
        *bounds = (RECT){0, 0, g_fullscreen.screen.cx, g_fullscreen.screen.cy};
        *viewport = g_fullscreen.viewport;
    } else {
        if (!GetClientRect(window, bounds) || IsRectEmpty(bounds)) return false;
        *viewport = *bounds;
    }
    if (g_display_mode == CASTLE_BORDERLESS || (movie && g_widescreen))
        *viewport = CastleFitViewport((SIZE){bounds->right, bounds->bottom}, g_widescreen && !movie);
    return !IsRectEmpty(viewport);
}

static bool GetCursorViewport(HWND window, bool include_bars, RECT *viewport) {
    RECT bounds;
    if (!GetFrameArea(window, false, &bounds, viewport)) return false;
    if (include_bars) *viewport = bounds;
    if (g_display_mode == CASTLE_FULLSCREEN) return true;
    POINT origin = {0};
    return ClientToScreen(window, &origin) && OffsetRect(viewport, origin.x, origin.y);
}

/* The 864-pixel upload is wider than 16:9. Scale its fixed 640-pixel
   center by height and let the two backdrop strips take up the rest. */
static RECT FixedUiViewport(RECT viewport) {
    SIZE size = {viewport.right - viewport.left, viewport.bottom - viewport.top};
    RECT center = CastleFitViewport(size, false);
    viewport.right = viewport.left + center.right;
    viewport.left += center.left;
    return viewport;
}

static bool GetFixedColumns(RECT viewport, FrameColumns *columns) {
    LONG width = viewport.right - viewport.left;
    RECT center = FixedUiViewport(viewport);
    /* Keep the native window blit when one stretch already fits (1x). */
    if ((int64_t)width * GAME_CLIENT_WIDTH ==
        (int64_t)(center.right - center.left) * WIDESCREEN_CLIENT_WIDTH) return false;
    *columns = (FrameColumns){
        {0, WIDESCREEN_SIDE_WIDTH, WIDESCREEN_SIDE_WIDTH + GAME_CLIENT_WIDTH, WIDESCREEN_CLIENT_WIDTH},
        {0, center.left - viewport.left, center.right - viewport.left, width}
    };
    return true;
}

/* Both settlement buttons cover the entire original 640x480 screen. Let the
   game track the press and release, including a release over a side panel. */
static int PollUiClick(uintptr_t caller, void *button) {
    if (caller != LOOT_CLICK_RETURN_ADDRESS && caller != LEVEL_UP_CLICK_RETURN_ADDRESS)
        return g_original_ui_click(button);

    const uint32_t previous = *(const uint32_t *)((const uint8_t *)button + UI_BUTTON_PREVIOUS_KEYS_OFFSET);
    BattleHitArea saved = g_battle_hit_area;
    bool left = (previous & UI_BUTTON_LEFT_MASK) != 0 || GetKeyState(VK_LBUTTON) < 0;
    g_battle_hit_area = left ? SETTLEMENT_WINDOW : SETTLEMENT_CENTER;
    int result = g_original_ui_click(button);
    g_battle_hit_area = saved;
    return result;
}

void ResetButtonPoints(void) {
    memset(g_button_points, 0, sizeof(g_button_points));
}

uint8_t __cdecl ButtonContainsCursor(LONG left, LONG right, LONG top, LONG bottom) {
    /* A row scan can move the cursor itself when it opens a confirmation prompt. */
    BattleHitArea area = g_battle_hit_area;
    if (!g_button_points[area].sampled) {
        g_button_points[area].sampled = true;
        g_button_points[area].valid = GetCursorPos(&g_button_points[area].point) != FALSE;
    }
    POINT p = g_button_points[area].point;
    return g_button_points[area].valid && p.x >= left && p.x < right && p.y >= top && p.y < bottom;
}

void ListButtonHook(void);
int __fastcall ReadListButton(void *button, uint8_t *menu) {
    uintptr_t caller = (uintptr_t)_ReturnAddress();
    uint32_t *keys = (uint32_t *)((uint8_t *)button + UI_BUTTON_PREVIOUS_KEYS_OFFSET);
    uint32_t previous = *keys;
    int click = (g_widescreen || g_display_mode != CASTLE_WINDOWED)
                    ? PollUiClick(caller, button) : g_original_ui_click(button);
    return ApplyMenuShortcut(caller - 5, button, menu, FilterButtonRelease(keys, previous, click));
}

/* Keep the input manager and target grid in original battlefield coordinates.
   The side strips extend this space to [-112, 752). Only the six command
   buttons and whole-screen controls use a different hit-test origin. */
static bool IsBattleScreenMask(const uint8_t *button) {
    return *(const int32_t *)(button + UI_BUTTON_WIDTH_OFFSET) == GAME_CLIENT_WIDTH &&
           *(const int32_t *)(button + UI_BUTTON_HEIGHT_OFFSET) == GAME_CLIENT_HEIGHT;
}

static bool IsBattleMenuButton(const uint8_t *button) {
    const uint8_t *menu = *(const uint8_t *const *)BATTLE_MENU_ADDRESS;
    if (!menu || *(const uintptr_t *)menu != BATTLE_DIAL_VTABLE) return false;
    /* Native buttons share their panel's X pointer, including rows, arrows and tabs. */
    uintptr_t parent_x = *(const uintptr_t *)(button + UI_BUTTON_PARENT_X_OFFSET);
    if (parent_x <= UI_OBJECT_X_OFFSET) return false;
    uintptr_t panel = parent_x - UI_OBJECT_X_OFFSET;
    if (panel == *(const uintptr_t *)(menu + BATTLE_COMMAND_MENU_OFFSET)) return true;
    const uint8_t *items = *(const uint8_t *const *)(menu + BATTLE_ITEMS_MENU_OFFSET);
    const uint8_t *skills = *(const uint8_t *const *)(menu + BATTLE_SKILLS_MENU_OFFSET);
    return (items && (panel == *(const uintptr_t *)(items + BATTLE_ITEM_LIST_OFFSET) ||
                      panel == *(const uintptr_t *)(items + BATTLE_ITEM_TABS_OFFSET))) ||
           (skills && (panel == *(const uintptr_t *)(skills + BATTLE_SKILL_LIST_OFFSET) ||
                       panel == *(const uintptr_t *)(skills + BATTLE_SKILL_TABS_OFFSET)));
}

static LONG BattleCursorX(RECT viewport, LONG x) {
    RECT center = FixedUiViewport(viewport);
    if (x < center.left)
        return (LONG)((int64_t)(x - viewport.left) * WIDESCREEN_SIDE_WIDTH /
                      (center.left - viewport.left)) - WIDESCREEN_SIDE_WIDTH;
    if (x >= center.right)
        return GAME_CLIENT_WIDTH + (LONG)((int64_t)(x - center.right) * WIDESCREEN_SIDE_WIDTH /
                                          (viewport.right - center.right));
    return (LONG)((int64_t)(x - center.left) * GAME_CLIENT_WIDTH / (center.right - center.left));
}

static BOOL WINAPI RuntimeGetCursorPos(LPPOINT point) {
    if (g_original_get_cursor_pos == NULL || point == NULL || !g_original_get_cursor_pos(point)) return FALSE;
    HWND window = ReadRuntimeWindow();
    if (window == NULL || IsRuntimeShuttingDown()) return TRUE;
    RECT viewport;
    bool whole_window = g_battle_hit_area == SETTLEMENT_WINDOW;
    if (!GetCursorViewport(window, whole_window, &viewport)) return FALSE;
    bool wide = g_widescreen && !whole_window;
    if (wide && BattleFramePresented() && g_battle_hit_area != SETTLEMENT_CENTER) {
        if (!PtInRect(&viewport, *point)) {
            *point = (POINT){-1, -1};
            return TRUE;
        }
        point->x = BattleCursorX(viewport, point->x);
        point->y = (LONG)((int64_t)(point->y - viewport.top) * GAME_CLIENT_HEIGHT /
                          (viewport.bottom - viewport.top));
        if (g_battle_hit_area == BATTLE_RIGHT) point->x -= WIDESCREEN_SIDE_WIDTH;
        return TRUE;
    }
    bool fixed_ui = wide && (uintptr_t)_ReturnAddress() != CURSOR_UPDATE_GET_CURSOR_RETURN_ADDRESS &&
                    !IsCursorMapActive();
    /* Skipped logic ticks can still show the previous full-width map. */
    if (fixed_ui && !IsMapActive()) {
        viewport = FixedUiViewport(viewport);
        wide = false;
    }
    if (!PtInRect(&viewport, *point)) {
        *point = (POINT){-1, -1};
        return TRUE;
    }
    LONG width = wide ? WIDESCREEN_CLIENT_WIDTH : GAME_CLIENT_WIDTH;
    point->x = (LONG)(((int64_t)point->x - viewport.left) * width / (viewport.right - viewport.left));
    point->y = (LONG)(((int64_t)point->y - viewport.top) * GAME_CLIENT_HEIGHT / (viewport.bottom - viewport.top));
    if (fixed_ui && wide) {
        point->x -= WIDESCREEN_SIDE_WIDTH;
        if (point->x < 0 || point->x >= GAME_CLIENT_WIDTH) *point = (POINT){-1, -1};
    }
    return TRUE;
}

static uint8_t __fastcall RuntimeUiHitTest(void *button, void *unused_edx) {
    (void)unused_edx;
    if (!button) return 0;
    if (!BattleFramePresented()) return g_original_ui_hit_test(button);
    const uint8_t *mask = button;
    if (IsBattleScreenMask(mask)) {
        /* The 640x480 cancel masks can have a non-zero parent origin, e.g.
           (10,120) in the skills list. Cover the whole game viewport. */
        POINT pt;
        return mask[UI_BUTTON_ENABLED_OFFSET] && !mask[UI_BUTTON_DISABLED_OFFSET] &&
               RuntimeGetCursorPos(&pt) &&
               pt.x >= -WIDESCREEN_SIDE_WIDTH && pt.x < GAME_CLIENT_WIDTH + WIDESCREEN_SIDE_WIDTH &&
               pt.y >= 0 && pt.y < GAME_CLIENT_HEIGHT;
    }
    if (!IsBattleMenuButton(button)) return g_original_ui_hit_test(button);
    BattleHitArea previous = g_battle_hit_area;
    g_battle_hit_area = BATTLE_RIGHT;
    uint8_t result = g_original_ui_hit_test(button);
    g_battle_hit_area = previous;
    return result;
}

static LONG FirstOutputPixel(int64_t pixel, LONG extent, LONG logical) {
    /* GetCursorPos truncates to a source pixel, so round the inverse up. */
    LONG output = (LONG)((pixel * extent + (pixel > 0 ? logical - 1 : 0)) / logical);
    /* A downscaled frame may have no separate pixel for the last source row. */
    return pixel < logical && output == extent ? extent - 1 : output;
}

static LONG BattleOutputX(RECT viewport, LONG x) {
    RECT center = FixedUiViewport(viewport);
    if (x < 0) {
        if (center.left <= viewport.left) return viewport.left;
        return viewport.left + FirstOutputPixel((int64_t)x + WIDESCREEN_SIDE_WIDTH,
                                                center.left - viewport.left, WIDESCREEN_SIDE_WIDTH);
    }
    if (x >= GAME_CLIENT_WIDTH) {
        if (viewport.right <= center.right) return viewport.right - 1;
        return center.right + FirstOutputPixel(x - GAME_CLIENT_WIDTH,
                                                viewport.right - center.right, WIDESCREEN_SIDE_WIDTH);
    }
    return center.left + FirstOutputPixel(x, center.right - center.left, GAME_CLIENT_WIDTH);
}

static BOOL WINAPI RuntimeSetCursorPos(int x, int y) {
    if (g_original_set_cursor_pos == NULL) return FALSE;
    HWND window = ReadRuntimeWindow();
    if (window == NULL || IsRuntimeShuttingDown()) return g_original_set_cursor_pos(x, y);
    RECT viewport;
    if (!GetCursorViewport(window, false, &viewport)) return FALSE;
    if (g_widescreen && BattleFramePresented())
        return g_original_set_cursor_pos(BattleOutputX(viewport, x),
            viewport.top + FirstOutputPixel(y, viewport.bottom - viewport.top, GAME_CLIENT_HEIGHT));
    bool wide = g_widescreen && IsMapActive();
    if (g_widescreen && !wide) viewport = FixedUiViewport(viewport);
    LONG width = wide ? WIDESCREEN_CLIENT_WIDTH : GAME_CLIENT_WIDTH;
    int64_t centered_x = (int64_t)x + (width - GAME_CLIENT_WIDTH) / 2;
    return g_original_set_cursor_pos(
        viewport.left + FirstOutputPixel(centered_x, viewport.right - viewport.left, width),
        viewport.top + FirstOutputPixel(y, viewport.bottom - viewport.top, GAME_CLIENT_HEIGHT));
}

static uint8_t SetBattleCommandPosition(int x, int y) {
    g_pending_command_menu = 0;
    /* Only widescreen hooks the game's thin SetCursorPos wrapper. */
    if (!g_widescreen) return SetCursorPos(x, y) != FALSE;
    if (BattleFramePresented()) return g_original_ui_set_position(x + WIDESCREEN_SIDE_WIDTH, y);

    /* A fast actor can open the first command menu during FBX. */
    uint8_t result = g_original_ui_set_position(x, y);
    if (result && g_original_get_cursor_pos &&
        g_original_get_cursor_pos(&g_pending_command_screen)) {
        g_pending_command_menu = *(const uintptr_t *)BATTLE_MENU_ADDRESS;
        g_pending_command_cursor = (POINT){x, y};
    }
    return result;
}

static uint8_t SetUiPosition(uintptr_t caller, int x, int y) {
    if (caller == BATTLE_COMMAND_POSITION_CALL + 5) return SetBattleCommandPosition(x, y);
    g_pending_command_menu = 0;
    if ((caller == BATTLE_ITEM_POSITION_CALL + 5 || caller == BATTLE_SKILL_POSITION_CALL + 5) &&
        BattleFramePresented()) x += WIDESCREEN_SIDE_WIDTH;
    return g_original_ui_set_position(x, y);
}

static uint8_t __stdcall RuntimeUiSetPosition(int x, int y) {
    return SetUiPosition((uintptr_t)_ReturnAddress(), x, y);
}

static void FinishCommandPosition(void) {
    if (!g_pending_command_menu) return;
    if (g_pending_command_menu != *(const uintptr_t *)BATTLE_MENU_ADDRESS) {
        g_pending_command_menu = 0;
        return;
    }
    if (!BattleFramePresented()) return;
    g_pending_command_menu = 0;
    POINT current;
    if (g_original_get_cursor_pos && g_original_get_cursor_pos(&current) &&
        current.x == g_pending_command_screen.x && current.y == g_pending_command_screen.y)
        RuntimeSetCursorPos(g_pending_command_cursor.x + WIDESCREEN_SIDE_WIDTH,
                            g_pending_command_cursor.y);
}

static bool InGameArea(int32_t x, int32_t y) {
    return x >= 0 && x < GAME_CLIENT_WIDTH && y >= 0 && y < GAME_CLIENT_HEIGHT;
}

static bool AllowUiEvent(uintptr_t caller, const int32_t *event) {
    /* Consume out-of-grid left clicks before the selector clamps them to a
       valid edge unit. Right-click cancellation still works across the HUD. */
    return caller != BATTLE_TARGET_EVENT_CALL + 5 || !BattleFramePresented() || event[4] != 2 ||
           (InGameArea(event[0], event[1]) && InGameArea(event[2], event[3]));
}

static uint8_t __fastcall RuntimeUiReadEvent(void *input, void *edx, int32_t *event, int owner) {
    uint8_t result = g_original_ui_read_event(input, edx, event, owner);
    return result && AllowUiEvent((uintptr_t)_ReturnAddress(), event);
}

static void FixGameWindowTitle(HWND window, LPCSTR title) {
    wchar_t decoded[_countof(g_original_window_title)];
    if (!title || !MultiByteToWideChar(950, MB_ERR_INVALID_CHARS, title, -1,
                                       decoded, (int)_countof(decoded))) return;

    /* GBK titles can also be valid Big5. Match the game name, keeping the
       original spacing and any version suffix in the displayed title. */
    const wchar_t *p = decoded;
    for (const wchar_t *name = L"幽城幻劍錄"; *name; ++name) {
        while (*p == L' ') ++p;
        if (*p++ != *name) return;
    }
    SetWindowTextW(window, decoded);
}

static HWND WINAPI RuntimeCreateWindowExA(DWORD ex_style, LPCSTR class_name, LPCSTR title,
                                          DWORD style, int x, int y, int width, int height,
                                          HWND parent, HMENU menu, HINSTANCE instance,
                                          LPVOID parameter) {
    HWND window = g_original_create_window_ex_a(
        ex_style, class_name, title, style, x, y, width, height,
        parent, menu, instance, parameter);
    if (window != NULL && !IS_INTRESOURCE(class_name) && strcmp(class_name, "MainWnd") == 0) {
        InterlockedExchange(&g_runtime_shutting_down, 0);
        WriteRuntimeWindow(window);
        InstallRuntimeWindowProcedure();
        FixGameWindowTitle(window, title);
        if (g_display_mode != CASTLE_FULLSCREEN) ResizeGameWindow(window);
        UpdateCursorLock(window, true);
    }
    return window;
}

static bool InstallCreateWindowHook(void) {
    static const uint8_t video_close_expected[] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0x85, 0xC0};
    if (memcmp((const void *)VIDEO_CLOSE_FUNCTION_ADDRESS,
               video_close_expected,
               sizeof(video_close_expected)) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    /* Fail startup if input cannot follow the display. Until MainWnd exists
       the cursor hooks pass the original screen coordinates through. */
    if (UsesDisplayHooks()) {
        if (MH_CreateHookApi(L"user32.dll", "SetCursorPos", HOOK_ADDRESS(RuntimeSetCursorPos),
                             (LPVOID *)&g_original_set_cursor_pos) != MH_OK ||
            MH_CreateHookApi(L"user32.dll", "GetCursorPos", HOOK_ADDRESS(RuntimeGetCursorPos),
                             (LPVOID *)&g_original_get_cursor_pos) != MH_OK) return false;
    }
    return MH_CreateHookApi(L"user32.dll", "CreateWindowExA", HOOK_ADDRESS(RuntimeCreateWindowExA),
                            (LPVOID *)&g_original_create_window_ex_a) == MH_OK;
}

static bool WriteCode(uintptr_t address, const void *data, size_t length) {
    DWORD old_protection = 0;
    if (!VirtualProtect((LPVOID)address, length, PAGE_EXECUTE_READWRITE, &old_protection)) return false;
    memcpy((void *)address, data, length);
    DWORD ignored = 0;
    return VirtualProtect((LPVOID)address, length, old_protection, &ignored) &&
           FlushInstructionCache(GetCurrentProcess(), (LPCVOID)address, length);
}

static bool ApplyCodePatch(uintptr_t address,
                           const uint8_t *expected,
                           const uint8_t *replacement,
                           size_t length) {
    if (memcmp((const void *)address, expected, length) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return WriteCode(address, replacement, length);
}

bool CallsFunction(uintptr_t call, uintptr_t function) {
    int32_t relative;
    memcpy(&relative, (const void *)(call + 1), sizeof(relative));
    return *(const uint8_t *)call == 0xE8 && call + 5 + (uintptr_t)relative == function;
}

bool ValidateBytePatches(const PatchSite *patches, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const void *target = (const void *)patches[i].address;
        bool matches_expected = memcmp(target, patches[i].expected, patches[i].length) == 0;
        bool matches_patched = patches[i].accept_patched &&
                               memcmp(target, patches[i].replacement, patches[i].length) == 0;
        if (!matches_expected && !matches_patched) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }
    return true;
}

bool ApplyBytePatches(const PatchSite *patches, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (patches[i].accept_patched &&
            memcmp((const void *)patches[i].address, patches[i].replacement, patches[i].length) == 0) {
            continue;
        }
        if (!WriteCode(patches[i].address, patches[i].replacement, patches[i].length)) return false;
    }
    return true;
}

static bool ValidateGameHooks(const CastleHook *hooks, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (memcmp((const void *)hooks[i].address, hooks[i].expected, hooks[i].size) != 0) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }
    return true;
}

static bool CreateValidatedHook(const CastleHook *hook) {
    if (MH_CreateHook((LPVOID)hook->address, hook->detour, hook->original) == MH_OK) return true;
    SetLastError(ERROR_FUNCTION_FAILED);
    return false;
}

bool InstallGameHooks(const CastleHook *hooks, size_t count) {
    if (!ValidateGameHooks(hooks, count)) return false;
    for (size_t i = 0; i < count; ++i) {
        if (!CreateValidatedHook(&hooks[i])) return false;
    }
    return true;
}

bool InstallGameHook(uintptr_t address, const uint8_t *expected, size_t expected_length,
                     LPVOID detour, LPVOID *original) {
    const CastleHook hook = {address, expected, expected_length, detour, original};
    return InstallGameHooks(&hook, 1);
}

static int __cdecl RuntimeMapMoveKey(int player_x, int player_y, int mouse_x, int mouse_y,
                                    int *cursor_direction) {
    int key = g_original_map_move_key(player_x, player_y, mouse_x, mouse_y, cursor_direction);
    /* Keep the game's cursor dead zone, explicit diagonals and right-button steering. */
    if (key < VK_LEFT || key > VK_DOWN || GetKeyState(VK_RBUTTON) < 0) return key;

    bool left = GetKeyState(VK_LEFT) < 0;
    bool right = GetKeyState(VK_RIGHT) < 0;
    bool up = GetKeyState(VK_UP) < 0;
    bool down = GetKeyState(VK_DOWN) < 0;
    if (left == right || up == down) return key;
    if (up) return left ? VK_HOME : VK_PRIOR;
    return left ? VK_END : VK_NEXT;
}

static bool InstallMapMoveKeyHook(void) {
    static const uint8_t expected[] = {
        0x55, 0x56, 0x57, 0x8B, 0x3D, 0xA8, 0x01, 0x46, 0x00,
        0x33, 0xED, 0xBE, 0x21, 0x00, 0x00, 0x00,
    };
    return InstallGameHook(MAP_MOVE_KEY_FUNCTION_ADDRESS, expected, sizeof(expected),
                           HOOK_ADDRESS(RuntimeMapMoveKey), (LPVOID *)&g_original_map_move_key);
}

static bool ShopListActive(const uint8_t *shop) {
    if (!shop[UI_OBJECT_VISIBLE_OFFSET] || *(const int32_t *)(shop + SHOP_ANIMATION_OFFSET))
        return false;
    const uint8_t *quantity = *(const uint8_t *const *)(shop + SHOP_QUANTITY_OFFSET);
    return !quantity[UI_OBJECT_VISIBLE_OFFSET] &&
           !*(const int32_t *)(quantity + SHOP_QUANTITY_ANIMATION_OFFSET);
}

static bool ShopDescriptionHidden(const uint8_t *shop) {
    const uint8_t *description = *(const uint8_t *const *)(shop + SHOP_DESCRIPTION_OFFSET);
    return !*(const int32_t *)(description + SHOP_DESCRIPTION_ANIMATION_OFFSET) &&
           *(const int32_t *)(description + UI_OBJECT_Y_OFFSET) ==
           *(const int32_t *)(description + SHOP_DESCRIPTION_HIDDEN_Y_OFFSET);
}

static bool ShopClickInside(const uint8_t *shop) {
    POINT pt;
    /* The cursor hook maps the fixed UI to 640x480 and bars to (-1,-1). */
    return GetCursorPos(&pt) && InGameArea(pt.x, pt.y) && ShopDescriptionHidden(shop);
}

static void __fastcall RuntimeShopUpdate(void *object) {
    static bool escape_held, right_held, right_started_inside;
    bool escape = GetKeyState(VK_ESCAPE) < 0;
    bool pressed = escape && !escape_held;
    escape_held = escape;
    bool right = GetKeyState(VK_RBUTTON) < 0;
    bool changed = right != right_held;
    right_held = right;

    /* Let the shop handle item clicks first. Its final animation frame frees the shop. */
    g_original_shop_update(object);
    if (*(void *const *)ORDINARY_MENU_OBJECT_ADDRESS != object || !ShopListActive(object)) {
        right_started_inside = false;
        return;
    }

    if (changed && right) right_started_inside = ShopClickInside(object);
    if (pressed || (changed && !right && right_started_inside && ShopClickInside(object))) {
        typedef int (__fastcall *ShopExitFn)(void *);
        ((ShopExitFn)SHOP_EXIT_FUNCTION_ADDRESS)(object);
    }
}

static bool InstallShopExitHook(void) {
    static const uint8_t update[] = {0x83, 0xEC, 0x1C, 0x53, 0x55, 0x56, 0x8B, 0xF1};
    static const uint8_t exit_call[] = {0xE8, 0xEC, 0x0F, 0x00, 0x00};
    static const uint8_t exit_entry[] = {0x8B, 0x81, 0xEC, 0x05, 0x00, 0x00, 0x85, 0xC0, 0x74, 0x05};
    if (memcmp((const void *)SHOP_EXIT_CALL_ADDRESS, exit_call, sizeof(exit_call)) ||
        memcmp((const void *)SHOP_EXIT_FUNCTION_ADDRESS, exit_entry, sizeof(exit_entry))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(SHOP_UPDATE_FUNCTION_ADDRESS, update, sizeof(update),
                           HOOK_ADDRESS(RuntimeShopUpdate), (LPVOID *)&g_original_shop_update);
}

static bool BattleSubmenuPauses(const uint8_t *menu) {
    if (!menu[BATTLE_SUBMENU_ACTIVE_OFFSET]) return false;
    uint32_t index = *(const uint32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET);
    /* Attack (0) pauses only in the mod. Items, skills and status (1..3) pause in both. */
    return index <= 3 && (index != 0 || g_attack_pauses);
}

static uint8_t UpdateRealtimeBattleMenu(void *object) {
    uint8_t *menu = object;
    uint8_t *running = (uint8_t *)BATTLE_RUNNING_ADDRESS;
    uint8_t before = *running;
    bool open = BattleSubmenuPauses(menu);
    /* Input needs a paused clock to keep the lists open. Hide the playing
       flag as well so the menu won't stop the dial for this temporary pause. */
    if (open && before) {
        if (!menu[BATTLE_DIAL_PLAYING_OFFSET]) {
            /* A real action pause ended inside the submenu. Mirror the native
               resume once, never restart the animation on every menu tick. */
            const uint8_t *dial = *(const uint8_t **)(menu + BATTLE_DIAL_CONTROL_OFFSET);
            void *sprite = *(void *const *)(dial + UI_CONTROL_SPRITE_OFFSET);
            PlayUiSprite(sprite);
        }
        menu[BATTLE_DIAL_PLAYING_OFFSET] = 0;
        *running = 0;
    }
    uint8_t result = g_original_battle_menu_update(object);
    if (open && before) menu[BATTLE_DIAL_PLAYING_OFFSET] = 1;
    if (open || BattleSubmenuPauses(menu)) *running = before;
    return result;
}

static bool CanSwitchActor(const uint8_t *menu) {
    if (!*(const uint8_t *)BATTLE_RUNNING_ADDRESS || !menu[UI_OBJECT_VISIBLE_OFFSET] ||
        menu[BATTLE_MENU_READY_OFFSET] || menu[BATTLE_SUBMENU_ACTIVE_OFFSET] ||
        *(const int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET) != -1 ||
        *(const int32_t *)(menu + BATTLE_MENU_ACTOR_OFFSET) <= 0) return false;
    const uint8_t *result = *(const uint8_t *const *)(menu + BATTLE_MENU_RESULT_OFFSET);
    const uint8_t *panel = *(const uint8_t *const *)(menu + BATTLE_COMMAND_MENU_OFFSET);
    return result && !result[0] && panel && panel[UI_OBJECT_VISIBLE_OFFSET] &&
           *(const uint32_t *)(panel + BATTLE_COMMAND_ANIMATION_OFFSET) <= 1;
}

int __cdecl ShouldSwitchActor(const uint8_t *menu, int click) {
    if (menu == g_switch_key_menu) return CanSwitchActor(menu);
    if (click != 1 || !CanSwitchActor(menu)) return 0;
    const uint8_t *panel = *(const uint8_t *const *)(menu + BATTLE_COMMAND_MENU_OFFSET);
    /* Leave settled clicks to the original branch and never unlock slide-out. */
    return *(const uint32_t *)(panel + BATTLE_COMMAND_ANIMATION_OFFSET) == 1;
}

static int __cdecl ModSwitchKey(void) {
    return g_switch_key_menu && CanSwitchActor(g_switch_key_menu);
}

static uint8_t __fastcall RuntimeBattleMenuUpdate(void *object) {
    /* Sample even on ticks that never reach the switch branch. Holding Q through
       a pause, a submenu or a simultaneous mouse click must not queue a switch. */
    static bool held;
    bool down = GetKeyState('Q') < 0;
    bool pressed = down && !held;
    held = down;
    const uint8_t *menu = object;
    bool was_ready = menu[BATTLE_MENU_READY_OFFSET] != 0;
    g_switch_key_menu = pressed && CanSwitchActor(object) ? object : NULL;
    uint8_t result = g_full_realtime_battle ? UpdateRealtimeBattleMenu(object)
                                            : g_original_battle_menu_update(object);
    g_switch_key_menu = NULL;
    /* Target selection restores the previous list position. Return to the
       bar once on commit, excluding actor switches (8). Cancels and status
       already reopen the bar through the game's own positioning call. */
    if (!was_ready && menu[BATTLE_MENU_READY_OFFSET]) {
        const int32_t *command = *(const int32_t *const *)(menu + BATTLE_MENU_RESULT_OFFSET);
        if (command && *(const uint8_t *)command && command[23] != 8)
            SetBattleCommandPosition(620, 140);
    }
    return result;
}

static uint8_t (__fastcall *original_dispatch)(uint8_t *);

/* The normal actor loop is suspended during a spell/item. Only advance
   waiting gauges here. The caster, cooldowns and the effect stay native. */
static void AdvanceWaitingGauges(uint8_t *battle, int32_t playing) {
    typedef int (__fastcall *TickFn)(void *);
    typedef int (__fastcall *ReadyFn)(void *, void *, int);
    typedef int (__fastcall *PushFn)(void *, void *, int);
    uint8_t *const *actors = (uint8_t *const *)BATTLE_ACTOR_TABLE_ADDRESS;
    int32_t *queue = (int32_t *)(battle + BATTLE_READY_QUEUE_OFFSET);
    for (int i = 0; i < (int)BATTLE_ACTOR_COUNT; ++i) {
        uint8_t *actor = actors[i];
        if (i == playing || !actor || *(int32_t *)(actor + BATTLE_ACTOR_ID_OFFSET) < 0 ||
            *(int32_t *)(actor + BATTLE_ACTOR_HP_OFFSET) <= 0) continue;
        int32_t *phase = (int32_t *)(actor + BATTLE_GAUGE_PHASE_OFFSET);
        if (*phase != 2001 || ((TickFn)BATTLE_GAUGE_TICK_ADDRESS)(actor + BATTLE_GAUGE_OFFSET) != 2)
            continue;
        /* sub_424170 silently ignores a full queue. Retry next tick before applying turn effects. */
        if (queue[7] >= queue[0]) continue;
        ((ReadyFn)BATTLE_READY_EFFECT_ADDRESS)(actor, NULL, 0);
        ((PushFn)BATTLE_QUEUE_PUSH_ADDRESS)(queue, NULL, i);
        *phase = 2002;
    }
}

static uint8_t __fastcall RealtimeDispatch(uint8_t *battle) {
    int32_t *slot = (int32_t *)(battle + BATTLE_EFFECT_SLOT_OFFSET);
    int32_t playing = *slot;
    if ((uint32_t)playing >= BATTLE_ACTOR_COUNT || battle[BATTLE_END_OFFSET] ||
        !*(const uint8_t *)BATTLE_RUNNING_ADDRESS) return original_dispatch(battle);

    AdvanceWaitingGauges(battle, playing);
    /* Let the original queue open and consume commands. Restore the effect
       before the caller decides whether it can start the next animation. */
    uint8_t saved = battle[BATTLE_SAVED_INPUT_OFFSET];
    battle[BATTLE_SAVED_INPUT_OFFSET] = 0;
    *slot = -1;
    uint8_t result = original_dispatch(battle);
    *slot = playing;
    if (saved) {
        *(int32_t *)(battle + BATTLE_SAVED_SLOT_OFFSET) = *(int32_t *)(battle + BATTLE_INPUT_SLOT_OFFSET);
        battle[BATTLE_SAVED_INPUT_OFFSET] = saved;
    }
    return result;
}

static bool InstallRealtimeDispatch(void) {
    extern const uint8_t KeepBattleClock[7];
    static const uint8_t spell[] = {0xA2, 0xDC, 0x96, 0x46, 0};
    static const uint8_t item[] = {0xC6, 5, 0xDC, 0x96, 0x46, 0, 0};
    static const PatchSite pauses[] = {
        {BATTLE_SPELL_PAUSE_ADDRESS, spell, KeepBattleClock, sizeof(spell)},
        {BATTLE_ITEM_PAUSE_ADDRESS, item, KeepBattleClock, sizeof(item)},
    };
    static const uint8_t dispatch[] = {0x81, 0xEC, 0xE4, 0, 0, 0, 0x53, 0x55, 0x56, 0x83, 0xCB, 0xFF};
    static const uint8_t gate[] = {0x83, 0xBD, 0x24, 0xE2, 0, 0, 0xFF, 0x0F, 0x85, 0x1C, 1, 0, 0};
    static const uint8_t call[] = {0xE8, 0x1B, 0, 0, 0, 0x83, 0xBD, 0x24, 0xE2, 0, 0, 0xFF, 0x75, 7};
    static const uint8_t tick[] = {0x80, 0x39, 0, 0x75, 3, 0x33, 0xC0, 0xC3, 0x8A, 0x41, 1};
    static const uint8_t ready[] = {0x53, 0x55, 0x56, 0x8B, 0xF1, 0x57};
    static const uint8_t push[] = {0x8B, 0x41, 0x1C, 0x8B, 0x11, 0x3B, 0xC2, 0x7D, 0x2C};
    if (memcmp((void *)BATTLE_TICK_GATE_ADDRESS, gate, sizeof(gate)) ||
        memcmp((void *)BATTLE_DISPATCH_CALL_ADDRESS, call, sizeof(call)) ||
        memcmp((void *)BATTLE_GAUGE_TICK_ADDRESS, tick, sizeof(tick)) ||
        memcmp((void *)BATTLE_READY_EFFECT_ADDRESS, ready, sizeof(ready)) ||
        memcmp((void *)BATTLE_QUEUE_PUSH_ADDRESS, push, sizeof(push))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return ValidateBytePatches(pauses, ARRAYSIZE(pauses)) &&
           InstallGameHook(BATTLE_DISPATCH_ADDRESS, dispatch, sizeof(dispatch),
                           HOOK_ADDRESS(RealtimeDispatch), (LPVOID *)&original_dispatch) &&
           ApplyBytePatches(pauses, ARRAYSIZE(pauses));
}

static bool PatchSubstituteIcon(uintptr_t address) {
    /* Vanilla slot 11: change only the timer displacement and frame operand. */
    static const uint8_t expected[] = {
        0x8B, 0x86, 0x1C, 2, 0, 0, 0x85, 0xC0, 0x7E, 0x13, 0x8B, 0x87, 0xC0, 5, 0, 0,
        0x6A, 21, 0x8B, 0x88, 0xC0, 5, 0, 0, 0x8B, 0x49, 0x1C
    };
    if (memcmp((const void *)address, expected, sizeof(expected))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    const uint32_t offset = BATTLE_SUBSTITUTE_TIMER * sizeof(int32_t);
    const uint8_t frame = BATTLE_SUBSTITUTE_FRAME;
    return WriteCode(address + 2, &offset, sizeof(offset)) && WriteCode(address + 17, &frame, sizeof(frame));
}

static bool InstallBattleMenuHooks(bool mod300) {
    static const uint8_t update[] = {
        0x83, 0xEC, 0x18, 0x53, 0x55, 0x56, 0x57, 0x83, 0xCF, 0xFF, 0x8B, 0xF1,
    };
    static const uint8_t commit[] = {
        0x38, 0x9E, 0xA4, 5, 0, 0, 0x74, 0x79, 0x8B, 0x8E, 0xA0, 5, 0, 0, 0x38, 0x19, 0x74, 0x4A,
    };
    static const uint8_t position[] = {
        0x68, 0x8C, 0, 0, 0, 0x68, 0x6C, 2, 0, 0, 0xE8, 0xEE, 0x1A, 2, 0,
    };
    static const uint8_t pause[] = {0x3B, 0xFB, 0x74, 0x06, 0x88, 0x1D, 0xDC, 0x96, 0x46, 0x00};
    static const uint8_t mod_pause[] = {0x90, 0x90, 0x90, 0x90, 0x88, 0x1D, 0xDC, 0x96, 0x46, 0x00};
    static const uint8_t resume[] = {
        0x38, 0x9E, 0xB1, 0x05, 0, 0, 0x75, 0x35, 0x8B, 0x86, 0xF8, 0x05, 0, 0,
        0x53, 0x8B, 0x48, 0x1C, 0xE8, 0xD8, 0x2E, 0x02, 0, 0xC6, 0x86, 0xB1, 0x05, 0, 0, 1,
    };
    static const uint8_t input[] = {
        0x83, 0xF8, 1, 0x75, 0x46, 0x8B, 0x8E, 0xE8, 5, 0, 0, 0xE8, 0x34, 7, 0, 0, 0x84, 0xC0, 0x75, 0x37,
    };
    static const uint8_t command[] = {
        0x8B, 0x8E, 0xE8, 5, 0, 0, 0xE8, 0x65, 6, 0, 0, 0x8B, 0x86, 0xA0, 5, 0, 0,
        0x8B, 0x8E, 0x9C, 5, 0, 0, 0x89, 0x48, 4, 0x8B, 0x96, 0xA0, 5, 0, 0, 0xC7, 0x42, 0x5C, 8, 0, 0, 0,
    };
    static const uint8_t mod_input[] = {0x83, 0xF8, 1, 0x74, 9, 0xE8, 0x39, 0xB9, 0x56, 0, 0x84, 0xC0, 0x74, 0x3E};
    static const uint8_t mod_key[] = {0x6A, 0x51, 0xFF, 0x15, 0xA8, 1, 0x46, 0, 0xC1, 0xF8, 0x0F, 0x24, 1, 0xC3};
    const CastleHook vanilla = CASTLE_HOOK(BATTLE_SWITCH_INPUT_ADDRESS, input, BattleSwitchInputHook, &g_original_switch_input);
    const CastleHook mod = CASTLE_HOOK(MOD300_SWITCH_KEY_ADDRESS, mod_key, ModSwitchKey, NULL);
    const CastleHook hooks[] = {
        CASTLE_HOOK(BATTLE_MENU_UPDATE_ADDRESS, update, RuntimeBattleMenuUpdate, &g_original_battle_menu_update),
        mod300 ? mod : vanilla,
    };
    if (memcmp((const void *)BATTLE_MENU_COMMIT_ADDRESS, commit, sizeof(commit)) ||
        memcmp((const void *)BATTLE_COMMAND_POSITION_ARGS, position, sizeof(position)) ||
        (mod300 ? memcmp((const void *)BATTLE_SWITCH_INPUT_ADDRESS, mod_input, sizeof(mod_input))
                : memcmp((const void *)BATTLE_SWITCH_COMMAND_ADDRESS, command, sizeof(command))) ||
        (g_full_realtime_battle &&
         (memcmp((const void *)BATTLE_MENU_PAUSE_ADDRESS, mod300 ? mod_pause : pause, sizeof(pause)) ||
          memcmp((const void *)BATTLE_DIAL_RESUME_ADDRESS, resume, sizeof(resume))))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    g_attack_pauses = mod300;
    if (g_full_realtime_battle && !InstallRealtimeDispatch()) return false;
    return InstallGameHooks(hooks, ARRAYSIZE(hooks));
}

/* The scene destructor can also run with the original 640x480 renderer. */
static bool InstallShutdownHook(void) {
    static const uint8_t request[] = {0xC6, 0x05, 0x08, 0xED, 0x8D, 0x00, 0x01, 0xC3};
    static const uint8_t pop[] = {0xE8, 0x48, 0xFF, 0xFF, 0xFF, 0xEB, 0xC0};
    if (memcmp((const void *)REQUEST_SCENE_POP_ADDRESS, request, sizeof(request)) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(SHUTDOWN_SCENE_POP_CALL_ADDRESS, pop, sizeof(pop),
                           HOOK_ADDRESS(ShutdownScenePopHook), &g_original_shutdown_scene_pop);
}

static bool InstallGameTickHooks(void) {
    static const uint8_t timer_expected[] = {
        0x83, 0xEC, 0x08, 0x53, 0x56, 0x8B, 0xF1, 0x33,
    };
    static const uint8_t logic_expected[] = {
        0x8B, 0x15, 0xD4, 0x40, 0x8C, 0x00, 0x56, 0x33,
    };
    const CastleHook hooks[] = {
        CASTLE_HOOK(LOGIC_OBJECT_RESET_HOOK_ADDRESS, logic_expected, GameLogicTickHook, &g_original_game_logic_tick),
        CASTLE_HOOK(TIMER_SETUP_HOOK_ADDRESS, timer_expected, FramePacingTimerSetupHook, &g_original_timer_setup),
    };
    return InstallGameHooks(hooks, g_frame_pacing ? ARRAYSIZE(hooks) : 1);
}

void PrepareFrameTimer(const uint32_t *timer) {
    if (*timer != 0) return;

    uint32_t *interval = (uint32_t *)TIMER_INTERVAL_ADDRESS;
    uint32_t native_ms = *interval;
    /* At 3x we need at least 60 opportunities/sec. With five callbacks per
       frame, rounding 10/3 up to 4 ms would cap the game at 50 updates/sec. */
    uint32_t render_ms = g_dynamic_game_speed ? native_ms / 3u : (native_ms + 2u) / 3u;
    if (!render_ms) render_ms = 1;
    *interval = render_ms;

    LARGE_INTEGER frequency, now;
    g_logic_progress = 0;
    g_logic_updated = false;
    if (QueryPerformanceFrequency(&frequency) && QueryPerformanceCounter(&now)) {
        /* The game posts one frame per divisor multimedia timer callbacks. */
        g_has_frame_clock = true;
        g_native_timer_ticks = frequency.QuadPart * native_ms / 1000;
        g_render_timer_ticks = frequency.QuadPart * render_ms / 1000;
        g_last_frame_tick = now.QuadPart;
    } else {
        /* Estimate elapsed time from the timer, keeping the old 1-in-3 fallback. */
        g_has_frame_clock = false;
        g_native_timer_ticks = g_dynamic_game_speed ? native_ms : 3;
        g_render_timer_ticks = g_dynamic_game_speed ? render_ms : 1;
    }
}

int ShouldRunGameLogic(void) {
    if (!g_frame_pacing) return 1;
    LARGE_INTEGER now;
    uint32_t divisor = *(const uint32_t *)TIMER_PRESENT_DIVISOR_ADDRESS;
    int64_t elapsed = g_render_timer_ticks * divisor;
    if (g_has_frame_clock && QueryPerformanceCounter(&now)) {
        elapsed = now.QuadPart - g_last_frame_tick;
        g_last_frame_tick = now.QuadPart;
    } else {
        g_has_frame_clock = false;
    }
    /* Accumulate quarter-ticks so fractional speeds and mid-frame changes keep
       their remainder even when a logic period is not an integer tick count. */
    uint32_t speed = g_game_speed_x4;
    int64_t period = g_native_timer_ticks * divisor * NORMAL_SPEED_X4;
    int64_t slack = g_render_timer_ticks * divisor / 4;
    g_logic_progress += elapsed * speed;
    g_logic_updated = g_logic_progress + slack * speed >= period;
    if (g_logic_updated) {
        g_logic_progress -= period;
        /* A stall must not enqueue a burst of object updates on resume. */
        if (g_logic_progress >= period) g_logic_progress = 0;
    }
    return g_logic_updated;
}

void __cdecl ApplyWidescreenRendererWidth(void) {
    uintptr_t renderer = *(volatile uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    if (renderer == 0) return;
    uintptr_t descriptor = *(volatile uintptr_t *)(renderer + RENDERER_MODE_OFFSET);
    if (descriptor != 0) *(volatile uint32_t *)(descriptor + 0x04u) = WIDESCREEN_CLIENT_WIDTH;
}

void __cdecl MarkMapFrame(uintptr_t scene) {
    g_jiuquan_night = false;
    g_render_scene = 0;
    if (*(const uint8_t *)(scene + MAP_SCENE_RENDER_SUPPRESSED_OFFSET) == 0) {
        g_render_scene = scene;
        InterlockedExchange(&g_map_frame, 1);
    } else {
        InterlockedExchange(&g_map_frame_suppressed, 1);
    }
}

void __cdecl CaptureCurrentMapBackdrop(uintptr_t scene) {
    g_render_scene = 0;
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    CaptureMapBackdrop(renderer, scene);
}

void __cdecl AdjustBattleCapture(int32_t *source_stride, int32_t *source_x) {
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    if (renderer == 0) return;

    int32_t width = *(const int32_t *)(renderer + RENDERER_BUFFER_WIDTH_OFFSET);
    int32_t x = *source_x;
    /* The map is full-width. Fixed scenes already draw their center at source x. */
    if (IsMapActive() || BattleFramePresented()) x += WIDESCREEN_SIDE_WIDTH;
    if (x < 0 || width < GAME_CLIENT_WIDTH || x > width - GAME_CLIENT_WIDTH) return;
    *source_stride = width;
    *source_x = x;
}

static uintptr_t __cdecl RuntimeMapBounds(int left, int top, int right, int bottom,
                                          int width, int height) {
    if (g_view) {
        g_view->left = left;
        g_view->right = right;
    }
    /* The native camera applies the right clamp last. Give a narrow map a
       single centered camera position, including when resuming from a menu. */
    int span = right - left;
    if (span > 0 && span < width) {
        left -= (width - span) / 2;
        right = left + width;
    }
    return g_original_map_bounds(left, top, right, bottom, width, height);
}

static int __cdecl RuntimeCameraUpdate(void) {
    int result = g_original_camera_update();
    const uintptr_t target = *(const uintptr_t *)MAP_CAMERA_TARGET_ADDRESS;
    if (g_view && target)
        FollowScriptView(g_view, *(const int32_t *)(target + MAP_SPRITE_X_OFFSET),
                         *(const int32_t *)MAP_CAMERA_POSITION_ADDRESS);
    return result;
}

static uint8_t __cdecl RuntimeScriptEnd(void) {
    for (CastleScriptView *view = g_views; view; view = view->next) {
        view->count = 0;
        view->removing = 0;
        view->player = (CastleActor){0};
    }
    return g_original_script_end();
}

static bool CurrentMapTarget(CastleMapTarget *target) {
    return GetMapTarget(*(const uintptr_t *)RENDERER_GLOBAL_ADDRESS,
                        (const int32_t *)MAP_CAMERA_POSITION_ADDRESS, target);
}

static void __fastcall RuntimeMapLayer(const CastleMapLayer *layer) {
    CastleMapTarget target;
    if (CurrentMapTarget(&target)) DrawMapLayer(&target, layer);
}

static void __fastcall RuntimeMapMask(const CastleMapTiles *tiles, void *unused_edx,
                                      const CastleMapLayer *layer) {
    (void)unused_edx;
    CastleMapTarget target;
    if (CurrentMapTarget(&target))
        DrawMapMask(&target, tiles, layer, g_jiuquan_night, (CastleMaskBlit)MAP_MASK_BLIT_FUNCTION_ADDRESS);
}

static void __fastcall RuntimeMapTiles(const CastleMapTiles *tiles) {
    CastleMapTarget target;
    if (CurrentMapTarget(&target))
        DrawMapTiles(&target, tiles, *(const int *)MAP_CAMERA_DELTA_X_ADDRESS,
                     (CastleTileBlit)MAP_TILE_BLIT_FUNCTION_ADDRESS);
}

static void __fastcall RuntimeMapSceneRelease(void *scene, void *unused_edx) {
    (void)unused_edx;
    CastleScriptView **slot = &g_views;
    while (*slot && (*slot)->scene != (uintptr_t)scene) slot = &(*slot)->next;
    if (*slot) {
        CastleScriptView *old = *slot;
        *slot = old->next;
        if (g_view == old) g_view = NULL;
        free(old);
    }
    InvalidateMapBackdrop((uintptr_t)scene);
    if (g_transition.scene == (uintptr_t)scene) {
        CancelFixedTransition(&g_transition);
        SetBackdropTransitionColor(0);
    }
    if (g_original_map_scene_release != NULL) g_original_map_scene_release(scene);
}

static void CancelMapTransition(void) {
    CancelFixedTransition(&g_transition);
    ResetMapBackdrop();
}

static uint32_t CurrentScriptOpcode(void) {
    if (g_factory_opcode != UINT32_MAX) return g_factory_opcode;
    uintptr_t command = *(const uintptr_t *)CURRENT_SCRIPT_COMMAND_ADDRESS;
    if (command == 0) return UINT32_MAX;
    uintptr_t record = *(const uintptr_t *)(command + SCRIPT_COMMAND_RECORD_OFFSET);
    return record != 0 ? *(const uint32_t *)record : UINT32_MAX;
}

static size_t ReadableRegionSize(const void *address) {
    MEMORY_BASIC_INFORMATION region;
    if (!address || !VirtualQuery(address, &region, sizeof(region)) ||
        region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
    size_t offset = (uintptr_t)address - (uintptr_t)region.BaseAddress;
    return offset < region.RegionSize ? region.RegionSize - offset : 0;
}

static uint32_t FixedUiAfterCurrentFade(void) {
    const uint8_t *script = *(const uint8_t *const *)SCRIPT_BUFFER_ADDRESS;
    size_t size = ReadableRegionSize(script);
    if (!size) return 0;
    return FindFixedUiAfterFade(script, size,
                               *(const uint32_t *)SCRIPT_COMMAND_TABLE_ADDRESS,
                               *(const uint32_t *)SCRIPT_COMMAND_COUNT_ADDRESS,
                               *(const uint32_t *)SCRIPT_COMMAND_INDEX_ADDRESS);
}

static uintptr_t __cdecl RuntimeCommandFactory(const void *record) {
    uint32_t opcode = *(const uint32_t *)record;
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    if (g_view && g_view->scene == scene) TrackScriptActor(g_view, record);
    if (IsFixedUiCommand(opcode)) {
        BeginFixedTransition(&g_transition, scene, opcode);
        SetBackdropTransitionColor(0);
    }
    if (opcode == 0x37u) {
        CancelFixedTransition(&g_transition);
        SetBackdropTransitionColor(0);
    }
    /* A map load/new game or video is a different destination even if an earlier
       UI return is still fading. Cancel before its first draw or script wait. */
    if (opcode == 0x3Au || opcode == 0x3Bu || opcode == 0x3Cu ||
        opcode == 0x8Du || opcode == 0x98u) {
        CancelMapTransition();
    }
    uint32_t previous = g_factory_opcode;
    g_factory_opcode = opcode;
    uintptr_t command = g_original_command_factory(record);
    g_factory_opcode = previous;
    return command;
}

static uint8_t __cdecl RuntimeFadeOut(int16_t step, int16_t delay) {
    uint32_t opcode = CurrentScriptOpcode();
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    uint32_t target = IsFixedUiCommand(opcode) ? opcode :
        (opcode == 0x53u || opcode == 0x5Au) ? FixedUiAfterCurrentFade() : 0;
    if (target != 0) {
        BeginFixedTransition(&g_transition, scene, target);
    } else {
        CancelFixedTransition(&g_transition);
        SetBackdropTransitionColor(0);
    }
    return g_original_fade_out(step, delay);
}

static uint8_t __cdecl RuntimeFadeIn(int16_t step, int16_t delay) {
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    if (scene != 0 && g_transition.scene == scene &&
        HasTransitionBackdrop(*(const uintptr_t *)RENDERER_GLOBAL_ADDRESS, scene) &&
        *(const uint8_t *)(scene + MAP_SCENE_RENDER_SUPPRESSED_OFFSET) == 0) {
        ReturnFromFixedTransition(&g_transition, scene);
    }
    return g_original_fade_in(step, delay);
}

static int __cdecl RuntimeMapEffect(void) {
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    if (g_transition.phase == CASTLE_TRANSITION_NONE || g_transition.scene != scene) {
        return g_original_map_effect();
    }
    g_transition.awaiting_map_frame = false;
    int state = *(const int32_t *)MAP_EFFECT_STATE_ADDRESS;
    if (state != 1 && (*(const uint16_t *)MAP_EFFECT_COLOR_ADDRESS != 1u ||
        *(const int16_t *)MAP_EFFECT_FADE_OUT_TARGET_ADDRESS != 0 ||
        *(const int16_t *)MAP_EFFECT_FADE_IN_TARGET_ADDRESS != CASTLE_TRANSITION_COLOR)) {
        return g_original_map_effect();
    }
    int color = MapTransitionColor(&g_transition, scene, state,
                                   *(const int16_t *)MAP_EFFECT_BRIGHTNESS_ADDRESS, GetTickCount());
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    if (color >= 0) {
        /* This menu leaves the map in the draw queue. Its transparent center
           must use the same crop that meets the two unshifted side strips. */
        if (*(const uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS != 0 &&
            DrawTransitionBackdrop(renderer, scene, color)) return 0;
        if (ApplyMapTransition(renderer, color)) return 0;
    }
    return g_original_map_effect();
}

static int __fastcall RuntimeMapLoad(void *scene, void *unused_edx, const char *path) {
    (void)unused_edx;
    CancelMapTransition();
    /* Command 59 can stack a second map. Keep the suspended map's actors and
       camera until its own resume or destructor. A failed allocation draws normally. */
    int32_t origin = g_view ? g_view->x : 0;
    CastleScriptView *view = g_views;
    while (view && view->scene != (uintptr_t)scene) view = view->next;
    if (view) {
        CastleScriptView *next = view->next;
        memset(view, 0, sizeof(*view));
        view->next = next;
    } else {
        view = calloc(1, sizeof(*view));
        if (view) {
            view->next = g_views;
            g_views = view;
        }
    }
    g_view = view;
    if (g_view) {
        g_view->scene = (uintptr_t)scene;
        g_view->x = origin;
    }
    return g_original_map_load(scene, NULL, path);
}

static int __fastcall RuntimeMapResume(void *scene, void *unused_edx) {
    (void)unused_edx;
    g_view = g_views;
    while (g_view && g_view->scene != (uintptr_t)scene) g_view = g_view->next;
    int result = g_original_map_resume(scene);
    ReturnFromFixedTransition(&g_transition, (uintptr_t)scene);
    return result;
}

static int __fastcall RuntimeMapSuspend(void *scene, void *unused_edx) {
    (void)unused_edx;
    int result = g_original_map_suspend(scene);
    /* Native menu/shop fades finish on a wide map. Crop the held gray frame
       before the fixed UI first draws, so its center meets the cached sides. */
    if (!IsFixedUiCommand(CurrentScriptOpcode())) {
        /* Random encounters suspend the map without creating a script command. */
        CancelFixedTransition(&g_transition);
        SetBackdropTransitionColor(0);
    } else if (g_transition.scene == (uintptr_t)scene && g_transition.phase == CASTLE_TRANSITION_FIXED) {
        (void)DrawTransitionBackdrop(*(const uintptr_t *)RENDERER_GLOBAL_ADDRESS, (uintptr_t)scene, 0);
    } else {
        if (g_transition.phase == CASTLE_TRANSITION_RETURNING) {
            /* Random encounters can suspend a map midway through a menu return. */
            CancelFixedTransition(&g_transition);
        }
        SetBackdropTransitionColor(0);
    }
    return result;
}

static void __fastcall RuntimeMenuRelease(void *menu, void *unused_edx) {
    (void)unused_edx;
    g_original_menu_release(menu);
    if (g_transition.target == 0x36u) {
        uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
        ReturnFromFixedTransition(&g_transition, scene);
        if (g_transition.awaiting_map_frame && g_transition.scene == scene) {
            (void)DrawTransitionBackdrop(*(const uintptr_t *)RENDERER_GLOBAL_ADDRESS, scene, g_transition.color);
        }
    }
}

static bool IsGraySystemMenuReturn(uintptr_t menu, uintptr_t renderer, uintptr_t scene) {
    if (menu == 0 || scene == 0 || g_transition.scene != scene || g_transition.target != 0x35u ||
        g_transition.phase == CASTLE_TRANSITION_NONE || !HasTransitionBackdrop(renderer, scene)) return false;
    int32_t phase = *(const int32_t *)(menu + SYSTEM_MENU_EXIT_PHASE_OFFSET);
    uintptr_t state = *(const uintptr_t *)GAME_STATE_OBJECT_ADDRESS;
    return phase >= 1 && phase <= 3 && state != 0 &&
        *(const int32_t *)(state + GAME_STATE_MENU_EVENT_OFFSET) == 0 &&
        *(const int32_t *)(state + GAME_STATE_MENU_LOAD_OFFSET) == 0 &&
        *(const int32_t *)(state + GAME_STATE_MENU_TITLE_OFFSET) == 0;
}

static void __fastcall RuntimeSystemMenuRelease(void *menu, void *unused_edx) {
    (void)unused_edx;
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    bool gray_return = IsGraySystemMenuReturn((uintptr_t)menu, renderer, scene);
    g_original_system_menu_release(menu);
    if (gray_return && g_transition.scene == scene && g_transition.phase != CASTLE_TRANSITION_NONE) {
        /* Queue resume runs on the next tick. Keep the final gray background
           while the native map is still suspended, then honor its fade-in. */
        g_transition.awaiting_map_frame = true;
        (void)DrawTransitionBackdrop(renderer, scene, g_transition.color);
    }
}

static int BattleUiOffset(uintptr_t vtable, int x) {
    int offset = WIDESCREEN_SIDE_WIDTH;
    switch (vtable) {
    case BATTLE_INSPECT_VTABLE:
        return 0;
    case BATTLE_DIAL_VTABLE:
    case BATTLE_COMMAND_VTABLE:
        return 2 * WIDESCREEN_SIDE_WIDTH;
    case BATTLE_ITEM_LIST_VTABLE:
    case BATTLE_ITEM_TABS_VTABLE:
    case BATTLE_ITEM_DESCRIPTION_VTABLE:
    case BATTLE_ITEM_IMAGE_VTABLE:
    case BATTLE_SKILL_LIST_VTABLE:
    case BATTLE_SKILL_TABS_VTABLE:
    case BATTLE_SKILL_DESCRIPTION_VTABLE:
    case BATTLE_STATUS_LEFT_VTABLE:
    case BATTLE_STATUS_RIGHT_VTABLE:
        offset = 2 * WIDESCREEN_SIDE_WIDTH;
        break;
    }
    /* Keep parked panels outside the viewport throughout the slide. */
    if (x <= -300) return 0;
    if (x < 0) return (x + 300) * offset / 300;
    if (x >= 700) return 2 * WIDESCREEN_SIDE_WIDTH;
    if (x > GAME_CLIENT_WIDTH)
        return offset + (x - GAME_CLIENT_WIDTH) * (2 * WIDESCREEN_SIDE_WIDTH - offset) / 60;
    return offset;
}

static bool BattleSkillOrItemPlaying(void) {
    /* Normal attacks share the skill phases. An item can be queued in
       action 3009 before its animation starts. Check both fields. */
    const uint8_t *const *actors = (const uint8_t *const *)BATTLE_ACTOR_TABLE_ADDRESS;
    for (unsigned i = 0; i < BATTLE_ACTOR_COUNT; ++i) {
        const uint8_t *actor = actors[i];
        if (!actor || *(const int32_t *)(actor + BATTLE_ACTOR_ID_OFFSET) < 0) continue;
        int32_t action = *(const int32_t *)(actor + BATTLE_ACTOR_ACTION_OFFSET);
        int32_t phase = *(const int32_t *)(actor + BATTLE_ACTOR_PHASE_OFFSET);
        if (action == 3004 && phase >= 1002 && phase <= 1004) return true;
        if (action == 3009 && (phase == 1006 || phase == 1007)) return true;
    }
    return false;
}

static uint8_t DrawUiWithOverlays(void *object, uintptr_t vtable, bool wide_battle) {
    uint8_t result = g_original_ui_object_draw(object);
    if (vtable == REFINE_PROMPT_VTABLE) DrawRefineQuantity(object);
    if (vtable == BATTLE_PARTY_PANEL_VTABLE || vtable == BATTLE_INSPECT_VTABLE)
        DrawBattleIcons(object, wide_battle);
    return result;
}

static uint8_t __fastcall RuntimeUiObjectDraw(void *object, void *unused_edx) {
    (void)unused_edx;
    uintptr_t ui = (uintptr_t)object;
    uintptr_t vtable = *(const uintptr_t *)ui;
    /* Skip only this draw. The native panel tick still updates HP/MP and
       dismisses a defeated target, even while the animation is playing. */
    if (vtable == BATTLE_INSPECT_VTABLE && *(const uint8_t *)(ui + UI_OBJECT_VISIBLE_OFFSET) &&
        BattleSkillOrItemPlaying()) return 0;
    if (!g_widescreen) return DrawUiWithOverlays(object, vtable, false);

    uintptr_t menu = *(const uintptr_t *)SYSTEM_MENU_OBJECT_ADDRESS;
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    if (DrawingBattleFrame(renderer)) {
        /* Text, number sprites and controls read the same parent X. Keep
           the game's own slide positions and selector math unmodified. */
        int32_t *x = (int32_t *)(ui + UI_OBJECT_X_OFFSET);
        int32_t original = *x;
        *x += BattleUiOffset(vtable, original);
        bool previous = g_drawing_battle_ui;
        g_drawing_battle_ui = true;
        uint8_t result = DrawUiWithOverlays(object, vtable, true);
        g_drawing_battle_ui = previous;
        *x = original;
        return result;
    }
    bool visible = *(const uint8_t *)(ui + UI_OBJECT_ENABLED_OFFSET) != 0 &&
                   *(const uint8_t *)(ui + UI_OBJECT_VISIBLE_OFFSET) != 0;
    bool previous = g_suppress_ui_sprite;
    g_suppress_ui_sprite = visible && menu != 0 &&
        ui == *(const uintptr_t *)(menu + SYSTEM_MENU_RETURN_MASK_OFFSET) &&
        IsGraySystemMenuReturn(menu, renderer, scene);
    if (visible && !g_suppress_ui_sprite) MarkNativeDraw();
    /* Keep the menu background while its elements slide outward. Suppress
       only FANIN pixels; switch to the gray map after menu destruction. */
    uint8_t result = DrawUiWithOverlays(object, vtable, false);
    g_suppress_ui_sprite = previous;
    return result;
}

static bool InstallUiObjectDrawHook(void) {
    static const uint8_t draw[] = {0x56, 0x8B, 0xF1, 0x8A, 0x86, 0x78, 0x05, 0x00, 0x00};
    static const uint8_t actor_store[] = {
        0x89, 0x34, 0x85, 0x94, 0xFD, 0x89, 0x00, 0x8B, 0x86, 0x2C, 0x07, 0, 0,
    };
    if (((const uintptr_t *)BATTLE_INSPECT_VTABLE)[1] != UI_OBJECT_DRAW_FUNCTION_ADDRESS ||
        memcmp((const void *)BATTLE_ACTOR_REGISTER_ADDRESS, actor_store, sizeof(actor_store))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(UI_OBJECT_DRAW_FUNCTION_ADDRESS, draw, sizeof(draw),
                           HOOK_ADDRESS(RuntimeUiObjectDraw), (LPVOID *)&g_original_ui_object_draw);
}

/* Rewards and level-ups overlay the same FLR draw as the battle. Keep
   expanding it while the active slot is actually drawing its resource. */
static bool IsBattleBackground(const void *resource, int *zoom) {
    const uint8_t *manager = *(const uint8_t *const *)BATTLE_BACKGROUND_ADDRESS;
    if (!manager || *(const uintptr_t *)manager != BATTLE_BACKGROUND_VTABLE) return false;
    int slot = *(const int32_t *)(manager + BATTLE_BACKGROUND_ACTIVE_OFFSET);
    if ((unsigned)slot >= 4) return false;
    const uint8_t *const *slots = *(const uint8_t *const *const *)(manager + BATTLE_BACKGROUND_SLOTS_OFFSET);
    if (!slots || !slots[slot]) return false;
    const uint8_t *sprite = *(const uint8_t *const *)(slots[slot] + BATTLE_SLOT_SPRITE_OFFSET);
    if (!sprite || *(const void *const *)(sprite + BATTLE_SPRITE_RESOURCE_OFFSET) != resource) return false;

    const uint8_t *camera = *(const uint8_t *const *)BATTLE_CAMERA_ADDRESS;
    if (!camera) return false;
    *zoom = *(const int32_t *)(camera + BATTLE_CAMERA_ZOOM_OFFSET);
    return true;
}

/* 0x426BA0 sets a 640-wide culling rectangle even when returning to 1x.
   Keep the entire padded surface available; the camera crops the result. */
static int __stdcall RuntimeBattleClip(int left, int top, int right, int bottom, int pitch, int height) {
    if (pitch == WIDESCREEN_CLIENT_WIDTH + 128 && height == GAME_CLIENT_HEIGHT + 96 &&
        *(const uintptr_t *)BATTLE_CAMERA_ADDRESS)
        return g_original_battle_clip(0, 0, pitch, height, pitch, height);
    return g_original_battle_clip(left, top, right, bottom, pitch, height);
}

static int __fastcall RuntimeBattleCamera(void *camera, void *edx) {
    (void)edx;
    if (camera && camera == *(void *const *)BATTLE_CAMERA_ADDRESS &&
        ZoomBattleWorld(*(const uintptr_t *)RENDERER_GLOBAL_ADDRESS,
                        *(const int32_t *)((const uint8_t *)camera + BATTLE_CAMERA_ZOOM_OFFSET))) return 1;
    return g_original_battle_camera(camera);
}

/* Leave 0x42CF70 in charge of FBX playback, including repeated frames.
   Only replace its draw, never enlarge the original 640x480 snapshot. */
static void __cdecl RuntimeFragments(int width, int height, const uint8_t *data, const uint16_t *snapshot,
                                     int pitch, int rows, uint16_t *target, int x, int y) {
    const uint8_t *fbx = *(const uint8_t *const *)BATTLE_FBX_ADDRESS;
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    if (!fbx || !fbx[BATTLE_FBX_ENABLED_OFFSET] || !fbx[BATTLE_FBX_PLAYING_OFFSET] ||
        !DrawingBattleFrame(renderer)) {
        MarkNativeDraw();
        g_original_fragments(width, height, data, snapshot, pitch, rows, target, x, y);
        return;
    }

    /* 0x42D0E0 reads the directory and pixel runs into one allocation.
       Check the directory before dereferencing the current frame. */
    const uint32_t *table = *(const uint32_t *const *)(fbx + BATTLE_FBX_TABLE_OFFSET);
    uint32_t count = *(const uint32_t *)(fbx + BATTLE_FBX_COUNT_OFFSET);
    uint32_t index = *(const uint32_t *)(fbx + BATTLE_FBX_INDEX_OFFSET);
    if (width != GAME_CLIENT_WIDTH || height != GAME_CLIENT_HEIGHT || count > 4096 || index >= count) return;
    size_t bytes = ReadableRegionSize(table);
    size_t directory = (1 + 4 * count) * sizeof(*table);
    if (directory > bytes || table[0] != count) return;
    const uint32_t *frame = table + 1 + 4 * index;
    if (frame != *(const uint32_t *const *)(fbx + BATTLE_FBX_FRAME_OFFSET) ||
        frame[0] != GAME_CLIENT_WIDTH || frame[1] != GAME_CLIENT_HEIGHT ||
        frame[3] < directory || frame[3] > bytes || frame[2] > bytes - frame[3] ||
        frame[2] > 5 * GAME_CLIENT_WIDTH * GAME_CLIENT_HEIGHT ||
        data != (const uint8_t *)table + frame[3]) return;
    DrawBattleFragments(renderer, *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS,
                        data, frame[2], snapshot, target, pitch, rows, x, y);
}

static uint8_t BlitUiCursor(void *resource, uintptr_t destination, int x, int y, int mode, int a, int b, int c) {
    /* X/Y origin, stride, height, pixel pointer and format from sub_43EE90. */
    if (!destination) return 0;
    uintptr_t target[6];
    memcpy(target, (const void *)destination, sizeof(target));
    if (target[2] != (uintptr_t)g_ui_cursor_stride || target[3] != (uintptr_t)g_ui_cursor_height ||
        target[4] != g_ui_cursor_target) return 0;
    /* During startup the cursor's SF2 target can still have origin (0,0).
       Its hotspot may be inside the viewport while a tile starts at y=-3.
       Use the renderer's guard pixels, without changing the shared target. */
    if (target[0] < 64 || target[1] < 48) {
        uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
        if (!renderer) return 0;
        target[0] = *(const uint32_t *)(renderer + RENDERER_BORDER_X_OFFSET);
        target[1] = *(const uint32_t *)(renderer + RENDERER_BORDER_Y_OFFSET);
    }
    if (target[2] < 128 || target[3] < 96 || target[0] < 64 || target[1] < 48 ||
        target[0] > target[2] - 64 || target[1] > target[3] - 48) return 0;
    if (g_display_mode == CASTLE_FULLSCREEN || g_cursor_lock)
        return g_original_ui_sprite_blit(resource, NULL, (uintptr_t)target, x, y, mode, a, b, c);
    target[4] = (uintptr_t)WindowedCursorPixels(false);
    g_original_ui_sprite_blit(resource, NULL, (uintptr_t)target, x, y, mode, a, b, c);
    target[4] = (uintptr_t)WindowedCursorPixels(true);
    return g_original_ui_sprite_blit(resource, NULL, (uintptr_t)target, x, y, mode, a, b, c);
}

static uint8_t __fastcall RuntimeUiSpriteBlit(void *resource, void *edx, uintptr_t destination,
                                             int x, int y, int mode, int a, int b, int c) {
    if (g_suppress_ui_sprite) return 0;
    if (g_ui_cursor_target) return BlitUiCursor(resource, destination, x, y, mode, a, b, c);
    if (g_widescreen && resource && destination == BATTLE_SPRITE_TARGET_ADDRESS) {
        uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
        int zoom;
        if (!g_drawing_battle_ui && IsBattleBackground(resource, &zoom)) {
            if (DrawBattleLayer(renderer, resource, destination, x, y, mode, a, b, c, zoom,
                                g_original_ui_sprite_blit)) return 1;
        } else if (DrawingBattleFrame(renderer)) {
            /* The fade covers the whole frame even when its parent is centered. */
            const char *path = (const char *)resource + BATTLE_SF2_PATH_OFFSET;
            static const char fan_in[] = "fight\\other\\fanin.sf2", fan_out[] = "fight\\other\\fanout.sf2";
            if (!_strnicmp(path, fan_in, sizeof(fan_in)) || !_strnicmp(path, fan_out, sizeof(fan_out)))
                return BlitBattleSolid(resource, destination, mode, a, b, c, g_original_ui_sprite_blit);
            if (!g_drawing_battle_ui) x += WIDESCREEN_SIDE_WIDTH;
        } else {
            MarkNativeDraw();
        }
    }
    return g_original_ui_sprite_blit(resource, edx, destination, x, y, mode, a, b, c);
}

static uint8_t __fastcall RuntimeSaveLoad(void *state, void *unused_edx, const char *path) {
    (void)unused_edx;
    uint8_t result = g_original_save_load(state, NULL, path);
    if (result != 0) CancelMapTransition();
    return result;
}

static void PrepareWidescreenFrame(void) {
    bool map_frame = InterlockedExchange(&g_map_frame, 0) != 0;
    bool map_suppressed = InterlockedExchange(&g_map_frame_suppressed, 0) != 0;
    uintptr_t scene = *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS;
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    /* A suspended map can leave the draw queue entirely, so there may be no
       MapRenderHook call to mark the first battle/menu frame as suppressed. */
    if (!map_frame && !map_suppressed && scene != 0 &&
        HasTransitionBackdrop(renderer, scene) &&
        *(const uint8_t *)(scene + MAP_SCENE_RENDER_SUPPRESSED_OFFSET) != 0) {
        map_suppressed = true;
    }
    bool ordinary_menu = *(const uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS != 0;
    if (!map_frame && g_transition.awaiting_map_frame && g_transition.scene == scene &&
        DrawTransitionBackdrop(renderer, scene, g_transition.color)) {
        /* A menu can die after drawing has been scheduled. Hold its gray map
           through that upload; reverse the fade when a fresh map actually draws. */
        g_frame_layout.ordinary_menu_frame = true;
    }
    bool updated = !g_frame_pacing || g_logic_updated;
    UpdateCastleFrameLayout(&g_frame_layout, map_frame, map_suppressed, ordinary_menu, updated);
    PrepareBattleBackdrop(renderer, !updated && !g_frame_layout.map_active && !g_frame_layout.ordinary_menu_frame);
    FinishCommandPosition();
    g_logic_updated = false;
    if (!g_frame_layout.map_active && g_transition.phase == CASTLE_TRANSITION_NONE) {
        SetBackdropTransitionColor(0);
    }
    InterlockedExchange(&g_map_active, g_frame_layout.map_active ? 1 : 0);
    InterlockedExchange(&g_cursor_map_active, g_frame_layout.cursor_map_active ? 1 : 0);
}

static uint16_t *__cdecl RuntimeFrameCopy(int32_t source_width, int32_t source_height,
                                        const uint16_t *source, int32_t source_x, int32_t source_y,
                                        int32_t destination_width, int32_t destination_height,
                                        uint16_t *destination, int32_t destination_x, int32_t destination_y,
                                        int32_t right, int32_t bottom, int32_t pitch, int32_t conversion) {
    /* sub_406330 calls this once with its back surface already locked. Prepare
       the scene state here; Present must not consume the same frame twice. */
    if (InterlockedCompareExchange(&g_frame_upload_prepared, 1, 0) == 0) {
        PrepareWidescreenFrame();
    }
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    if (!IsMapActive() && !BattleFramePresented() &&
        renderer != 0 && conversion == 15 && destination_x == 0 && destination_y == 0 &&
        right == WIDESCREEN_CLIENT_WIDTH - 1 && bottom == GAME_CLIENT_HEIGHT - 1 &&
        (uintptr_t)source == *(const uintptr_t *)(renderer + RENDERER_PIXELS_OFFSET) &&
        source_width == *(const int32_t *)(renderer + RENDERER_BUFFER_WIDTH_OFFSET) &&
        source_height == *(const int32_t *)(renderer + RENDERER_BUFFER_HEIGHT_OFFSET) &&
        source_x == *(const int32_t *)(renderer + RENDERER_BORDER_X_OFFSET) &&
        source_y == *(const int32_t *)(renderer + RENDERER_BORDER_Y_OFFSET) &&
        ComposeFixedFrame(renderer, *(const uintptr_t *)CURRENT_MAP_SCENE_ADDRESS, destination, pitch)) {
        return destination;
    }
    return g_original_frame_copy(source_width, source_height, source, source_x, source_y,
                                 destination_width, destination_height, destination,
                                 destination_x, destination_y, right, bottom, pitch, conversion);
}

HRESULT __cdecl PresentFrame(void *renderer, BOOL movie) {
    if (IsRuntimeShuttingDown()) return DD_OK;
    HWND window = ReadRuntimeWindow();

    /* Bink can present without the normal upload in sub_406330. */
    if (g_widescreen && InterlockedExchange(&g_frame_upload_prepared, 0) == 0)
        PrepareWidescreenFrame();

    bool windowed = g_display_mode != CASTLE_FULLSCREEN;
    RECT bounds, viewport;
    if (windowed && IsIconic(window)) return DD_OK;
    if (!GetFrameArea(window, movie != FALSE, &bounds, &viewport)) return E_FAIL;
    if (windowed && !g_cursor_lock) PresentWindowedCursor(window, viewport.bottom - viewport.top);
    FrameColumns fixed;
    const FrameColumns *columns = g_widescreen && !movie && !IsMapActive() &&
                                  GetFixedColumns(viewport, &fixed) ? &fixed : NULL;
    bool original_blt = g_display_mode == CASTLE_WINDOWED && !columns && !(movie && g_widescreen);
    if (original_blt && !g_shader_enabled) return g_original_present(renderer);

    const uint8_t *base = (const uint8_t *)renderer;
    LPDIRECTDRAWSURFACE4 back = *(LPDIRECTDRAWSURFACE4 const *)(base + RENDERER_BACK_SURFACE_OFFSET);
    LPDIRECTDRAWSURFACE4 frame = windowed ? back :
        *(LPDIRECTDRAWSURFACE4 const *)(base + RENDERER_OFFSCREEN_SURFACE_OFFSET);
    RECT source = {0, 0, g_widescreen && !movie ? WIDESCREEN_CLIENT_WIDTH : GAME_CLIENT_WIDTH,
                   GAME_CLIENT_HEIGHT};
    const void *shader_bgra = NULL;
    bool timing = g_gdi_scaling && !movie;
    if (timing) CastleTimeFrame(FRAME_START);
    if (g_shader_enabled) {
        const RECT *dest = original_blt ? NULL : &viewport;
        if (ShaderPresentSurface(window, frame, &source, dest, columns, g_fullscreen_vsync && !g_gdi_scaling,
                                 g_gdi_scaling ? &shader_bgra : NULL)) {
            if (!g_gdi_scaling) return DD_OK;
        } else {
            ShaderHide();
        }
    }
    if (original_blt) return g_original_present(renderer);
    if (timing) CastleTimeFrame(FRAME_SHADER);
    LPDIRECTDRAWSURFACE4 target = windowed ?
        *(LPDIRECTDRAWSURFACE4 const *)(base + RENDERER_PRIMARY_SURFACE_OFFSET) : back;
    HRESULT result = CastleBlitFrame(windowed ? window : NULL, target, frame, source,
                                     viewport, bounds, columns, g_gdi_scaling, shader_bgra);
    if (!windowed && SUCCEEDED(result)) result = g_original_present(renderer);
    if (timing && SUCCEEDED(result)) CastleTimeFrame(FRAME_FLIP);
    return result;
}

static HRESULT __fastcall RuntimePresent(void *renderer, void *unused_edx) {
    (void)unused_edx;
    return PresentFrame(renderer, FALSE);
}

/* When the map scene draws in a frame, that frame is presented without the
   centered 4:3 compose.  If the fixed-UI cursor was already sampled in centered
   640-space (IsCursorMapActive() == false), shift it back by the centering
   offset so it does not appear one frame to the left of the map cursor while
   the switch to a fullscreen UI is in progress. */
static void __fastcall RuntimeUiCursorDraw(void *input_manager, void *unused_edx) {
    (void)unused_edx;
    POINT *cursor = (POINT *)((uint8_t *)input_manager + UI_CURSOR_POSITION_OFFSET);
    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    LONG x = cursor->x;
    bool battle = g_widescreen && DrawingBattleFrame(renderer);
    bool map_coordinates = g_widescreen && IsCursorMapActive();
    bool battle_shift = battle && !map_coordinates;
    LONG width = map_coordinates || battle ? WIDESCREEN_CLIENT_WIDTH : GAME_CLIENT_WIDTH;
    LONG draw_x = battle_shift ? x + WIDESCREEN_SIDE_WIDTH : x;
    /* The fixed viewport's (-1, -1) sentinel can send the RLE blitter above its buffer. */
    if (draw_x < 0 || draw_x >= width || cursor->y < 0 || cursor->y >= GAME_CLIENT_HEIGHT) return;

    bool shift = battle_shift || (g_widescreen && !map_coordinates &&
        InterlockedCompareExchange(&g_map_frame, 0, 0) != 0 &&
        *(const uintptr_t *)ORDINARY_MENU_OBJECT_ADDRESS == 0);
    if (shift) cursor->x = x + WIDESCREEN_SIDE_WIDTH;
    bool capture = g_display_mode != CASTLE_FULLSCREEN && !g_cursor_lock;
    if (g_original_ui_cursor_draw && (!capture || BeginWindowedCursorFrame(renderer, cursor->x, cursor->y))) {
        if (renderer && (capture || g_widescreen)) {
            g_ui_cursor_target = *(const uintptr_t *)(renderer + RENDERER_PIXELS_OFFSET);
            g_ui_cursor_stride = *(const int32_t *)(renderer + RENDERER_BUFFER_WIDTH_OFFSET);
            g_ui_cursor_height = *(const int32_t *)(renderer + RENDERER_BUFFER_HEIGHT_OFFSET);
        }
        if (!capture || g_ui_cursor_target) {
            g_original_ui_cursor_draw(input_manager);
            if (capture) EndWindowedCursorFrame();
        }
        g_ui_cursor_target = 0;
    }
    if (shift) cursor->x = x;
}

static bool PrepareJiuquanSprite(const void *sprite) {
    static const char night[] = "Mp0801a\\pool1a.SF2";
    static const char trees[][sizeof("Mp0801a\\nn0801a-01.SF2")] = {
        "Mp0801a\\nn0801a-01.SF2", "Mp0801a\\nn0801a-02.SF2",
        "Mp0801a\\nn0801a-06.SF2", "Mp0801a\\nn0801a-08.SF2", "Mp0801a\\nn0801a-09.SF2",
    };
    uintptr_t record = *(const uintptr_t *)((uintptr_t)sprite + MAP_SPRITE_RECORD_OFFSET);
    if (!record) return true;
    const char *path = (const char *)(record + MAP_RECORD_SPRITE_PATH_OFFSET);
    if (g_jiuquan_night) {
        /* Both margins already contain these trees in the darkened background. */
        for (size_t i = 0; i < _countof(trees); ++i)
            if (_strnicmp(path, trees[i], sizeof(trees[i])) == 0) return false;
        return true;
    }
    if (_strnicmp(path, night, sizeof(night)) == 0) {
        CastleMapTarget target;
        if (CurrentMapTarget(&target)) {
            DarkenJiuquanMap(&target);
            g_jiuquan_night = true;
        }
    }
    return true;
}

static void __fastcall RuntimeMapSpriteDraw(void *sprite, void *unused_edx, int mode) {
    const uintptr_t cursor_sprite = *(const uintptr_t *)MAP_CURSOR_SPRITE_POINTER_ADDRESS;
    bool cursor = cursor_sprite != 0 && (uintptr_t)sprite == cursor_sprite;
    if (!cursor && g_widescreen && !PrepareJiuquanSprite(sprite)) return;
    if (!cursor && g_widescreen && g_view && g_view->scene == g_render_scene &&
        *(const int32_t *)SCRIPT_EVENT_ADDRESS != 0) {
        typedef const void *(__cdecl *PlayerLookup)(void);
        bool player = sprite == ((PlayerLookup)MAP_PLAYER_LOOKUP_ADDRESS)();
        if (HideScriptActor(g_view, sprite, player, (const int32_t *)MAP_CAMERA_POSITION_ADDRESS)) {
            /* Keep the native frame selection and sound dispatch. Suppress
               only this image's two blits, including the shadow and mask. */
            const void *previous = g_hidden_map_image;
            g_hidden_map_image = *(const void *const *)((uintptr_t)sprite + MAP_SPRITE_IMAGE_OFFSET);
            g_original_map_sprite_draw(sprite, unused_edx, mode);
            g_hidden_map_image = previous;
            return;
        }
    }
    if (!cursor || g_display_mode == CASTLE_FULLSCREEN || g_cursor_lock) {
        g_original_map_sprite_draw(sprite, unused_edx, mode);
        return;
    }

    uintptr_t renderer = *(const uintptr_t *)RENDERER_GLOBAL_ADDRESS;
    if (renderer == 0) return;
    const POINT *position = (const POINT *)(cursor_sprite + MAP_CURSOR_WORLD_POSITION_OFFSET);
    const POINT *camera = (const POINT *)MAP_CAMERA_POSITION_ADDRESS;
    LONG x = position->x - camera->x;
    LONG y = position->y - camera->y;
    LONG width = g_widescreen ? WIDESCREEN_CLIENT_WIDTH : GAME_CLIENT_WIDTH;
    if (x < 0 || x >= width || y < 0 || y >= GAME_CLIENT_HEIGHT ||
        !BeginWindowedCursorFrame(renderer, x, y)) return;
    uintptr_t *pixels = (uintptr_t *)(renderer + RENDERER_PIXELS_OFFSET);
    uintptr_t original = *pixels;
    if (original == 0) return;
    *pixels = (uintptr_t)WindowedCursorPixels(false);
    g_original_map_sprite_draw(sprite, unused_edx, mode);
    *pixels = (uintptr_t)WindowedCursorPixels(true);
    g_original_map_sprite_draw(sprite, unused_edx, mode);
    *pixels = original;
    EndWindowedCursorFrame();
}

static const uint8_t ui_blit_expected[] = {0x8B, 0x44, 0x24, 0x10, 0x83, 0xF8, 0x1F, 0x75, 0x28};
static const uint8_t present_expected[] = {
    0x83, 0xEC, 0x14, 0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x30,
};

static bool InstallTransitionHooks(void) {
    static const uint8_t camera[] = {0x83, 0xEC, 0x20, 0x53, 0x55, 0x56, 0x8B, 0xF1};
    static const uint8_t clip[] = {0x8B, 0x44, 0x24, 0x08, 0x8B, 0x4C, 0x24, 0x10};
    static const uint8_t fragments[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x53, 0x56, 0x57};
    static const uint8_t hit_test[] = {0x8A, 0x41, 0x45, 0x84, 0xC0, 0x75, 0x03};
    static const uint8_t set_position[] = {0x8B, 0x44, 0x24, 0x08, 0x8B, 0x4C, 0x24, 0x04, 0x50, 0x51};
    static const uint8_t read_event[] = {0x8B, 0x81, 0x44, 0x02, 0x00, 0x00, 0x33, 0xD2};
    static const uint8_t target_call[] = {0xE8, 0xB6, 0x7D, 0xFF, 0xFF};
    static const uint8_t item_position[] = {0xE8, 0x5C, 0x56, 0x02, 0x00};
    static const uint8_t skill_position[] = {0xE8, 0xD0, 0x38, 0x02, 0x00};
    if (memcmp((const void *)BATTLE_TARGET_EVENT_CALL, target_call, sizeof(target_call)) ||
        memcmp((const void *)BATTLE_ITEM_POSITION_CALL, item_position, sizeof(item_position)) ||
        memcmp((const void *)BATTLE_SKILL_POSITION_CALL, skill_position, sizeof(skill_position))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    static const uint8_t effect_expected[] = {0xA1, 0xE8, 0x8A, 0x46, 0x00, 0x56};
    static const uint8_t fade_out_expected[] = {0xA1, 0xE8, 0x8A, 0x46, 0x00, 0x48, 0x74, 0x08};
    static const uint8_t fade_in_expected[] = {0xA1, 0xE8, 0x8A, 0x46, 0x00, 0x48, 0x74, 0x32};
    static const uint8_t factory_expected[] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0x06};
    static const uint8_t load_expected[] = {0x6A, 0xFF, 0x68, 0x2E, 0xD1, 0x45, 0x00};
    static const uint8_t resume_expected[] = {0x83, 0xEC, 0x10, 0x56, 0x8B, 0xF1};
    static const uint8_t suspend_expected[] = {0x51, 0xC6, 0x81, 0x19, 0x02, 0x00, 0x00, 0x01};
    static const uint8_t menu_release_expected[] = {0x6A, 0xFF, 0x68, 0xC8, 0xD7, 0x45, 0x00};
    static const uint8_t system_menu_release_expected[] = {0x6A, 0xFF, 0x68, 0xA6, 0xEF, 0x45, 0x00};
    static const uint8_t save_load_expected[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    const CastleHook hooks[] = {
        CASTLE_HOOK(MAP_EFFECT_FUNCTION_ADDRESS, effect_expected, RuntimeMapEffect, &g_original_map_effect),
        CASTLE_HOOK(FADE_OUT_FUNCTION_ADDRESS, fade_out_expected, RuntimeFadeOut, &g_original_fade_out),
        CASTLE_HOOK(FADE_IN_FUNCTION_ADDRESS, fade_in_expected, RuntimeFadeIn, &g_original_fade_in),
        CASTLE_HOOK(SCRIPT_COMMAND_FACTORY_ADDRESS, factory_expected, RuntimeCommandFactory, &g_original_command_factory),
        CASTLE_HOOK(MAP_SCENE_LOAD_FUNCTION_ADDRESS, load_expected, RuntimeMapLoad, &g_original_map_load),
        CASTLE_HOOK(MAP_SCENE_RESUME_FUNCTION_ADDRESS, resume_expected, RuntimeMapResume, &g_original_map_resume),
        CASTLE_HOOK(MAP_SCENE_SUSPEND_FUNCTION_ADDRESS, suspend_expected, RuntimeMapSuspend, &g_original_map_suspend),
        CASTLE_HOOK(ORDINARY_MENU_RELEASE_FUNCTION_ADDRESS, menu_release_expected, RuntimeMenuRelease, &g_original_menu_release),
        CASTLE_HOOK(SYSTEM_MENU_RELEASE_FUNCTION_ADDRESS, system_menu_release_expected, RuntimeSystemMenuRelease, &g_original_system_menu_release),
        CASTLE_HOOK(UI_HIT_TEST_ADDRESS, hit_test, RuntimeUiHitTest, &g_original_ui_hit_test),
        CASTLE_HOOK(UI_SET_POSITION_ADDRESS, set_position, RuntimeUiSetPosition, &g_original_ui_set_position),
        CASTLE_HOOK(UI_READ_EVENT_ADDRESS, read_event, RuntimeUiReadEvent, &g_original_ui_read_event),
        CASTLE_HOOK(BATTLE_CAMERA_DRAW_ADDRESS, camera, RuntimeBattleCamera, &g_original_battle_camera),
        CASTLE_HOOK(BATTLE_CLIP_ADDRESS, clip, RuntimeBattleClip, &g_original_battle_clip),
        CASTLE_HOOK(BATTLE_FRAGMENT_BLIT_ADDRESS, fragments, RuntimeFragments, &g_original_fragments),
        CASTLE_HOOK(UI_SPRITE_BLIT_FUNCTION_ADDRESS, ui_blit_expected, RuntimeUiSpriteBlit, &g_original_ui_sprite_blit),
        CASTLE_HOOK(SAVE_LOAD_FUNCTION_ADDRESS, save_load_expected, RuntimeSaveLoad, &g_original_save_load),
    };
    return InstallGameHooks(hooks, _countof(hooks));
}

/* Preserve the native follow range and shift its initial origin as well.
   The game clamps the resulting camera position to the current map. */
enum {
    CAMERA_LEFT = 256 + WIDESCREEN_SIDE_WIDTH,
    CAMERA_RIGHT = 384 + WIDESCREEN_SIDE_WIDTH,
    /* Do not expose a negative origin before the first map update. */
    CAMERA_START = WIDESCREEN_SIDE_WIDTH < 64 ? 64 - WIDESCREEN_SIDE_WIDTH : 0,
};
static const uint8_t camera_compare[] = {0x8D, 0x90};
static const uint8_t camera_reposition[] = {0x8D, 0x81};
static const struct {
    uintptr_t address;
    const uint8_t *prefix;
    size_t prefix_size;
    int32_t original;
    int32_t wide;
} camera_offsets[] = {
    {MAP_CAMERA_LEFT_ADDRESS, camera_compare, sizeof(camera_compare), 256, CAMERA_LEFT},
    {MAP_CAMERA_LEFT_REPOSITION_ADDRESS, camera_reposition, sizeof(camera_reposition), -256, -CAMERA_LEFT},
    {MAP_CAMERA_RIGHT_ADDRESS, camera_compare, sizeof(camera_compare), 384, CAMERA_RIGHT},
    {MAP_CAMERA_RIGHT_REPOSITION_ADDRESS, camera_reposition, sizeof(camera_reposition), -384, -CAMERA_RIGHT},
};

/* Each reset function consists solely of assigning camera X and returning. */
static void __cdecl RuntimeCameraResetLeft(void) {
    if (g_view) {
        g_view->x = 64;
        g_view->wide_x = CAMERA_START;
    }
    *(int32_t *)MAP_CAMERA_POSITION_ADDRESS = CAMERA_START;
}

static void __cdecl RuntimeCameraResetRight(void) {
    if (g_view) {
        g_view->x = 800;
        g_view->wide_x = 800 - WIDESCREEN_SIDE_WIDTH;
    }
    *(int32_t *)MAP_CAMERA_POSITION_ADDRESS = 800 - WIDESCREEN_SIDE_WIDTH;
}

static bool InstallWidescreenHooks(void) {
    static const uint8_t camera_update[] = {
        0xA1, 0x50, 0x85, 0x97, 0, 0x53, 0x56, 0x57, 0x8B, 0x48, 0x10, 0x8B, 0x78, 0x14,
    };
    static const uint8_t reset_left[] = {0xC7, 5, 0x14, 0x85, 0x97, 0, 0x40, 0, 0, 0, 0xC3};
    static const uint8_t reset_right[] = {0xC7, 5, 0x14, 0x85, 0x97, 0, 0x20, 3, 0, 0, 0xC3};
    static const uint8_t script_end[] = {
        0xA0, 0x77, 0xF6, 0x46, 0, 0x53, 0x33, 0xDB, 0x3A, 0xC3, 0x89, 0x1D, 8, 0xF8, 0x89, 0,
    };
    static const uint8_t player_lookup[] = {
        0xA1, 0xF0, 0x8B, 0x46, 0, 0x8D, 0x0C, 0xC5, 0, 0, 0, 0, 0x2B, 0xC8,
        0x8D, 0x14, 0x88, 0xA1, 0xF0, 0xF7, 0x89, 0, 0x8D, 4, 0x90, 0xC3,
    };
    static const uint8_t extra_call[] = {0xE8, 0x36, 0, 0, 0};
    static const uint8_t body_call[] = {0xE8, 0x17, 0, 0, 0};
    static const uint8_t renderer_width_expected[] = {0xE8, 0xDC, 0x43, 0x00, 0x00};
    static const uint8_t map_render_expected[] = {
        0x56, 0x8B, 0xF1, 0x8A, 0x86, 0x19, 0x02, 0x00, 0x00, 0x84, 0xC0,
    };
    static const uint8_t map_backdrop_capture_expected[] = {0xE8, 0x1E, 0xBD, 0xFF, 0xFF};
    static const uint8_t encounter_battle_capture_expected[] = {0xE8, 0x2A, 0xAE, 0x04, 0x00};
    static const uint8_t script_battle_capture_expected[] = {0xE8, 0xD2, 0x11, 0x04, 0x00};
    static const uint8_t screenshot_expected[] = {0xE8, 0x1E, 0x3C, 0x00, 0x00};
    /* sub_44AE30 emits "MB" for the F7 bitmap on little-endian x86. */
    static const uint8_t signature_expected[] = {0x66, 0xC7, 0x44, 0x24, 0x2C, 'M', 'B'};
    static const uint8_t signature[] = {'B', 'M'};
    static const uint8_t bounds_expected[] = {
        0x8B, 0x44, 0x24, 0x04, 0x8B, 0x4C, 0x24, 0x08, 0x8B, 0x54, 0x24, 0x0C,
        0xA3, 0x24, 0x85, 0x97, 0x00,
    };
    static const uint8_t layer_expected[] = {0x53, 0x55, 0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x46, 0x10};
    static const uint8_t clear_expected[] = {
        0x57, 0xB9, 0x2A, 0, 0, 0, 0x33, 0xC0, 0xBF, 0xE8, 0xF6, 0x89, 0,
    };
    static const uint8_t mark_expected[] = {0x53, 0x8B, 0x5C, 0x24, 0x10, 0x83, 0xFB, 0x0C};
    static const uint8_t mask_expected[] = {0x83, 0xEC, 0x20, 0xA1, 0xC0, 0xF6, 0x89, 0};
    static const uint8_t tiles_expected[] = {0x83, 0xEC, 0x1C, 0xA1, 0xC0, 0xF6, 0x89, 0};
    static const uint8_t mask_blit_expected[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04, 0x53, 0x56, 0x57, 0x8B, 0x45, 0x28, 0xF7, 0x65, 0x18,
    };
    static const uint8_t tile_blit_expected[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x53, 0x56, 0x57, 0x8B, 0x45, 0x24, 0xF7, 0x65, 0x14,
    };
    static const uint8_t map_scene_release_expected[] = {
        0x56, 0x57, 0x8B, 0xF9, 0x8B, 0xB7, 0x80, 0x02, 0x00, 0x00,
    };
    static const uint8_t frame_copy_expected[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56, 0x57,
    };
    static const uint8_t portrait_call[] = {0xE8, 0xB2, 0x2C, 0x00, 0x00};
    static const uint8_t frame_load[] = {0xA0, 0x74, 0xF6, 0x46, 0x00};
    static const uint8_t dialog_text_name_call_expected[] = {0xE8, 0xF5, 0xE5, 0xFF, 0xFF};
    static const uint8_t dialog_text_body_call_expected[] = {0xE8, 0xDC, 0xE4, 0xFF, 0xFF};
    static const uint8_t glyph_blit_expected[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56,
        0x57, 0x8B, 0x45, 0x14, 0x2B, 0x45, 0x20,
    };
    static const uint8_t color_glyph_expected[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14, 0x53, 0x56,
        0x57, 0x8B, 0x45, 0x14, 0x2B, 0x45, 0x20,
    };
    static const uint8_t choice_left[] = {0xC7, 0x05, 0x30, 0xF6, 0x46, 0, 0x6E, 0, 0, 0};
    static const uint8_t choice_right[] = {0xC7, 0x05, 0x38, 0xF6, 0x46, 0, 0x80, 0x02, 0, 0};
    static const uint8_t effect_stride_expected[] = {0x68, 0x00, 0x03, 0x00, 0x00};
    static const uint8_t effect_stride_replacement[] = {0x68, 0xE0, 0x03, 0x00, 0x00};
    static const uint8_t effect_right_expected[] = {0x68, 0xC0, 0x02, 0x00, 0x00};
    static const uint8_t effect_right_replacement[] = {0x68, 0xA0, 0x03, 0x00, 0x00};
    static const uintptr_t effect_strides[] = {
        EFFECT_STRIDE_1_ADDRESS, EFFECT_STRIDE_2_ADDRESS, EFFECT_STRIDE_3_ADDRESS,
        EFFECT_STRIDE_4_ADDRESS, MAP_FLASH_565_STRIDE_ADDRESS, MAP_FLASH_555_STRIDE_ADDRESS,
    };
    static const uintptr_t effect_rights[] = {
        EFFECT_RIGHT_1_ADDRESS, EFFECT_RIGHT_2_ADDRESS, EFFECT_RIGHT_3_ADDRESS,
        MAP_FLASH_565_RIGHT_ADDRESS, MAP_FLASH_555_RIGHT_ADDRESS,
    };
    const int32_t choice_x1 = 110 + WIDESCREEN_SIDE_WIDTH, choice_x2 = 640 + WIDESCREEN_SIDE_WIDTH;

    const CastleHook hooks[] = {
        CASTLE_HOOK(RENDERER_WIDTH_HOOK_ADDRESS, renderer_width_expected, RendererWidthHook, &g_original_renderer_width),
        CASTLE_HOOK(MAP_RENDER_HOOK_ADDRESS, map_render_expected, MapRenderHook, &g_original_map_render),
        CASTLE_HOOK(MAP_BACKDROP_CAPTURE_HOOK_ADDRESS, map_backdrop_capture_expected, MapBackdropCaptureHook, &g_original_map_backdrop_capture),
        CASTLE_HOOK(ENCOUNTER_BATTLE_CAPTURE_CALL_ADDRESS, encounter_battle_capture_expected, EncounterBattleCaptureHook, &g_original_encounter_battle_capture),
        CASTLE_HOOK(SCRIPT_BATTLE_CAPTURE_CALL_ADDRESS, script_battle_capture_expected, ScriptBattleCaptureHook, &g_original_script_battle_capture),
        CASTLE_HOOK(SCREENSHOT_CAPTURE_CALL_ADDRESS, screenshot_expected, ScreenshotCaptureHook, &g_original_screenshot_capture),
        CASTLE_HOOK(MAP_BOUNDS_FUNCTION_ADDRESS, bounds_expected, RuntimeMapBounds, &g_original_map_bounds),
        CASTLE_HOOK(MAP_CAMERA_UPDATE_ADDRESS, camera_update, RuntimeCameraUpdate, &g_original_camera_update),
        CASTLE_HOOK(MAP_CAMERA_RESET_LEFT_ADDRESS, reset_left, RuntimeCameraResetLeft, NULL),
        CASTLE_HOOK(MAP_CAMERA_RESET_RIGHT_ADDRESS, reset_right, RuntimeCameraResetRight, NULL),
        CASTLE_HOOK(SCRIPT_END_FUNCTION_ADDRESS, script_end, RuntimeScriptEnd, &g_original_script_end),
        CASTLE_HOOK(MAP_LAYER_DRAW_FUNCTION_ADDRESS, layer_expected, RuntimeMapLayer, NULL),
        CASTLE_HOOK(MAP_MASK_CLEAR_FUNCTION_ADDRESS, clear_expected, ClearMapMask, NULL),
        CASTLE_HOOK(MAP_MASK_MARK_FUNCTION_ADDRESS, mark_expected, MarkMapMask, NULL),
        CASTLE_HOOK(MAP_MASK_DRAW_FUNCTION_ADDRESS, mask_expected, RuntimeMapMask, NULL),
        CASTLE_HOOK(MAP_TILE_LAYER_DRAW_FUNCTION_ADDRESS, tiles_expected, RuntimeMapTiles, NULL),
        CASTLE_HOOK(MAP_SCENE_RELEASE_FUNCTION_ADDRESS, map_scene_release_expected, RuntimeMapSceneRelease, &g_original_map_scene_release),
        CASTLE_HOOK(FRAME_COPY_FUNCTION_ADDRESS, frame_copy_expected, RuntimeFrameCopy, &g_original_frame_copy),
        CASTLE_HOOK(DIALOG_TEXT_NAME_CALL_ADDRESS, dialog_text_name_call_expected, DialogTextNameHook, &g_original_dialog_name),
        CASTLE_HOOK(DIALOG_TEXT_BODY_CALL_ADDRESS, dialog_text_body_call_expected, DialogTextBodyHook, &g_original_dialog_body),
        CASTLE_HOOK(GLYPH_BLIT_HOOK_ADDRESS, glyph_blit_expected, GlyphBlitHook, &g_original_glyph_blit),
        CASTLE_HOOK(COLOR_GLYPH_BLIT_HOOK_ADDRESS, color_glyph_expected, ColorGlyphBlitHook, &g_original_color_glyph_blit),
    };

    if (memcmp((const void *)MAP_PLAYER_LOOKUP_ADDRESS, player_lookup, sizeof(player_lookup)) != 0 ||
        memcmp((const void *)MAP_SPRITE_EXTRA_CALL_ADDRESS, extra_call, sizeof(extra_call)) != 0 ||
        memcmp((const void *)MAP_SPRITE_BODY_CALL_ADDRESS, body_call, sizeof(body_call)) != 0 ||
        memcmp((const void *)SCREENSHOT_SIGNATURE_ADDRESS, signature_expected,
               sizeof(signature_expected)) != 0 ||
        memcmp((const void *)MAP_MASK_BLIT_FUNCTION_ADDRESS, mask_blit_expected,
               sizeof(mask_blit_expected)) != 0 ||
        memcmp((const void *)MAP_TILE_BLIT_FUNCTION_ADDRESS, tile_blit_expected,
               sizeof(tile_blit_expected)) != 0 ||
        memcmp((const void *)DIALOG_PORTRAIT_CALL_ADDRESS, portrait_call, sizeof(portrait_call)) != 0 ||
        memcmp((const void *)DIALOG_FRAME_LOAD_ADDRESS, frame_load, sizeof(frame_load)) != 0 ||
        memcmp((const void *)DIALOG_CHOICE_LEFT_ADDRESS, choice_left, sizeof(choice_left)) != 0 ||
        memcmp((const void *)DIALOG_CHOICE_RIGHT_ADDRESS, choice_right, sizeof(choice_right)) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    for (size_t i = 0; i < _countof(camera_offsets); ++i) {
        const uint8_t *operand = (const uint8_t *)camera_offsets[i].address;
        size_t size = camera_offsets[i].prefix_size;
        if (memcmp(operand - size, camera_offsets[i].prefix, size) != 0 ||
            memcmp(operand, &camera_offsets[i].original, sizeof(camera_offsets[i].original)) != 0) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }
    for (size_t i = 0; i < _countof(effect_strides); ++i) {
        if (memcmp((const void *)effect_strides[i], effect_stride_expected, sizeof(effect_stride_expected)) != 0) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }
    for (size_t i = 0; i < _countof(effect_rights); ++i) {
        if (memcmp((const void *)effect_rights[i], effect_right_expected, sizeof(effect_right_expected)) != 0) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }

    if (!InstallGameHooks(hooks, _countof(hooks)) || !InstallTransitionHooks()) return false;
    if (!WriteCode(SCREENSHOT_SIGNATURE_ADDRESS + 5, signature, sizeof(signature)) ||
        !WriteCode(DIALOG_CHOICE_LEFT_ADDRESS + 6, &choice_x1, sizeof(choice_x1)) ||
        !WriteCode(DIALOG_CHOICE_RIGHT_ADDRESS + 6, &choice_x2, sizeof(choice_x2))) {
        return false;
    }
    for (size_t i = 0; i < _countof(camera_offsets); ++i) {
        if (!WriteCode(camera_offsets[i].address, &camera_offsets[i].wide,
                       sizeof(camera_offsets[i].wide))) return false;
    }
    for (size_t i = 0; i < _countof(effect_strides); ++i) {
        if (!WriteCode(effect_strides[i], effect_stride_replacement, sizeof(effect_stride_replacement)))
            return false;
    }
    for (size_t i = 0; i < _countof(effect_rights); ++i) {
        if (!WriteCode(effect_rights[i], effect_right_replacement, sizeof(effect_right_replacement)))
            return false;
    }
    return true;
}

static bool PatchSurfaceOperand(uintptr_t address, const uint8_t expected[3], uint8_t offset) {
    if (memcmp((const void *)address, expected, 3) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return WriteCode(address + 2, &offset, sizeof(offset));
}

static bool InstallFullscreenHooks(void) {
    static const uint8_t mode_expected[] = {
        0x8B, 0x46, 0x28, 0x8B, 0x0E, 0x6A, 0x00, 0x6A, 0x00, 0x8B, 0x78, 0x0C,
        0x8B, 0x11, 0x57, 0x8B, 0x78, 0x08, 0x8B, 0x40, 0x04, 0x57, 0x50, 0x51,
        0xFF, 0x52, 0x54,
    };
    _Static_assert(sizeof(mode_expected) == FULLSCREEN_MODE_CONTINUE_ADDRESS - FULLSCREEN_MODE_HOOK_ADDRESS,
                   "SetDisplayMode hook must end at the HRESULT check");
    /* The flip chain follows the display size. Query the pitch and lock/unlock
       the original logical offscreen surface, including after surface recovery. */
    static const uint8_t back[] = {0x8B, 0x46, RENDERER_BACK_SURFACE_OFFSET};
    return InstallGameHook(FULLSCREEN_MODE_HOOK_ADDRESS, mode_expected, sizeof(mode_expected),
                           HOOK_ADDRESS(FullscreenModeHook), NULL) &&
           PatchSurfaceOperand(FULLSCREEN_UPLOAD_DESC_ADDRESS, back, RENDERER_OFFSCREEN_SURFACE_OFFSET) &&
           PatchSurfaceOperand(FULLSCREEN_UPLOAD_LOCK_ADDRESS, back, RENDERER_OFFSCREEN_SURFACE_OFFSET) &&
           PatchSurfaceOperand(FULLSCREEN_UPLOAD_UNLOCK_ADDRESS, back, RENDERER_OFFSCREEN_SURFACE_OFFSET);
}

static bool InstallWindowedHooks(void) {
    static const uint8_t windowed_style_expected[] = {0x68, 0x00, 0x00, 0x00, 0x80};
    static const uint8_t windowed_style_replacement[] = {0x68, 0x00, 0x00, 0xCA, 0x00};
    static const uint8_t cursor_hide_expected[] = {0x6A, 0x00, 0xFF, 0x15, 0xCC, 0x01, 0x46, 0x00};
    static const uint8_t cursor_show_replacement[] = {0x6A, 0x01, 0xFF, 0x15, 0xCC, 0x01, 0x46, 0x00};
    static const uint8_t windowed_renderer_expected[] = {0x8A, 0x46, 0x30, 0x84, 0xC0};
    static const uint8_t windowed_renderer_replacement[] = {0x30, 0xC0, 0x88, 0x46, 0x30};
    static const uint8_t upload_clear_expected[] = {
        0x8B, 0x46, 0x08, 0x8B, 0x56, 0x14, 0x6A, 0x00, 0x68, 0x00, 0x00, 0x00,
        0x01, 0x8B, 0x08, 0x6A, 0x00, 0x52, 0x6A, 0x00, 0x50, 0xFF, 0x51, 0x14,
        0x8B, 0x46, 0x08, 0x8B, 0xCE,
    };

    /* Borderless uses the game's original WS_POPUP with the windowed renderer. */
    if ((g_display_mode == CASTLE_WINDOWED &&
         !ApplyCodePatch(WINDOWED_STYLE_ADDRESS, windowed_style_expected,
                         windowed_style_replacement, sizeof(windowed_style_expected))) ||
        !ApplyCodePatch(WINDOWED_RENDERER_MODE_ADDRESS, windowed_renderer_expected,
                        windowed_renderer_replacement, sizeof(windowed_renderer_expected)) ||
        /* The following upload overwrites every pixel of this windowed back surface. */
        !InstallGameHook(WINDOWED_UPLOAD_CLEAR_ADDRESS, upload_clear_expected,
                         sizeof(upload_clear_expected), (LPVOID)WINDOWED_UPLOAD_LOCK_ADDRESS, NULL))
        return false;

    /* Build a native cursor from the original sprites in unlocked window mode. */
    return g_cursor_lock ||
           (ApplyCodePatch(GAME_CURSOR_HIDE_ADDRESS, cursor_hide_expected,
                           cursor_show_replacement, sizeof(cursor_hide_expected)) &&
            (g_widescreen ||
             InstallGameHook(UI_SPRITE_BLIT_FUNCTION_ADDRESS, ui_blit_expected,
                             sizeof(ui_blit_expected), HOOK_ADDRESS(RuntimeUiSpriteBlit),
                             (LPVOID *)&g_original_ui_sprite_blit)));
}

static bool InstallUiClickHook(void) {
    static const uint8_t loot[] = {0xE8, 0xE2, 0xEF, 0x01, 0x00};
    static const uint8_t level_up[] = {0xE8, 0xFC, 0xE3, 0x01, 0x00};
    static const uint8_t click[] = {0x56, 0x8B, 0xF1, 0x57, 0x33, 0xFF, 0x8A, 0x46, 0x45};
    static const uint8_t previous_keys[] = {0x8B, 0x4E, UI_BUTTON_PREVIOUS_KEYS_OFFSET};
    if (memcmp((const void *)LOOT_CLICK_CALL_ADDRESS, loot, sizeof(loot)) != 0 ||
        memcmp((const void *)LEVEL_UP_CLICK_CALL_ADDRESS, level_up, sizeof(level_up)) != 0 ||
        memcmp((const void *)UI_CLICK_PREVIOUS_KEYS_ADDRESS, previous_keys, sizeof(previous_keys)) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(UI_CLICK_FUNCTION_ADDRESS, click, sizeof(click),
                           HOOK_ADDRESS(ListButtonHook), (LPVOID *)&g_original_ui_click);
}

static bool InstallDisplayHooks(void) {
    static const uint8_t map_sprite_draw_expected[] = {0x8B, 0xC1, 0x8B, 0x48, 0x6C, 0x85, 0xC9};
    static const uint8_t map_ui_sprite_expected[] = {
        0x51, 0x56, 0x8B, 0xF1, 0xC7, 0x44, 0x24, 0x04, 0x00, 0x00, 0x00, 0x00,
    };
    static const uint8_t empty_name_expected[] = {0xE8, 0x06, 0x2C, 0x00, 0x00};
    static const uint8_t entry_mask_expected[] = {
        0xE8, 0x3A, 0x15, 0xFF, 0xFF, 0x68, 0x88, 0x05, 0x00, 0x00,
    };
    static const uint8_t surface_format_expected[] = {0x8B, 0x10, 0x51, 0x50, 0xFF, 0x52, 0x18};
    static const uint8_t bink_lock_expected[] = {0x8B, 0x69, 0x04};
    static const uint8_t bink_unlock_expected[] = {0x8B, 0x41, 0x04};
    static const uint8_t bink_format_expected[] = {0xBF, 0x09, 0x00, 0x00, 0x00};
    static const uint8_t bink_format_replacement[] = {0xBF, 0x0A, 0x00, 0x00, 0x00};
    static const uint8_t bink_pitch_expected[] = {0x8B, 0x49, 0x40};
    static const uint8_t bink_pitch_replacement[] = {0x8B, 0x49, 0x20};
    static const uint8_t bink_call_expected[] = {0xE8, 0x9C, 0x46, 0x00, 0x00};
    static const uint8_t ui_cursor_draw_expected[] = {
        0x8A, 0x81, 0x48, 0x02, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x30,
    };

    if (memcmp((const void *)DIALOG_EMPTY_NAME_CALL_ADDRESS, empty_name_expected,
               sizeof(empty_name_expected)) != 0) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    if ((g_widescreen || (g_display_mode != CASTLE_FULLSCREEN && !g_cursor_lock)) &&
        !InstallGameHook(MAP_SPRITE_DRAW_FUNCTION_ADDRESS, map_sprite_draw_expected,
                         sizeof(map_sprite_draw_expected), HOOK_ADDRESS(RuntimeMapSpriteDraw),
                         (LPVOID *)&g_original_map_sprite_draw)) return false;
    uint8_t upload = g_display_mode == CASTLE_FULLSCREEN ? RENDERER_OFFSCREEN_SURFACE_OFFSET
                                                         : RENDERER_BACK_SURFACE_OFFSET;
    if (!InstallGameHook(MAP_UI_SPRITE_HOOK_ADDRESS, map_ui_sprite_expected,
                         sizeof(map_ui_sprite_expected), HOOK_ADDRESS(RuntimeMapUiSprite),
                         (LPVOID *)&g_original_map_ui_sprite) ||
        /* The map already faded out. Leave FANOUT idle so the menu hides it
           on its first update. FANIN and other callers still run normally. */
        !InstallGameHook(SYSTEM_MENU_ENTRY_MASK_CALL_ADDRESS, entry_mask_expected,
                         sizeof(entry_mask_expected), (LPVOID)SYSTEM_MENU_ENTRY_MASK_CONTINUE_ADDRESS, NULL) ||
        !PatchSurfaceOperand(BINK_LOCK_DEFAULT_SURFACE_ADDRESS, bink_lock_expected, upload) ||
        !PatchSurfaceOperand(BINK_UNLOCK_DEFAULT_SURFACE_ADDRESS, bink_unlock_expected, upload) ||
        !ApplyCodePatch(BINK_SURFACE_FORMAT_ADDRESS, bink_format_expected,
                        bink_format_replacement, sizeof(bink_format_expected)) ||
        !ApplyCodePatch(BINK_PITCH_ADDRESS, bink_pitch_expected,
                        bink_pitch_replacement, sizeof(bink_pitch_expected)) ||
        !InstallGameHook(SURFACE_FORMAT_HOOK_ADDRESS, surface_format_expected,
                         sizeof(surface_format_expected), HOOK_ADDRESS(SurfaceFormatHook),
                         &g_original_surface_format) ||
        !InstallGameHook(BINK_UNLOCK_CALL_ADDRESS, bink_call_expected,
                         sizeof(bink_call_expected), HOOK_ADDRESS(BinkPresentCallHook), NULL) ||
        !InstallGameHook(UI_CURSOR_DRAW_HOOK_ADDRESS, ui_cursor_draw_expected,
                         sizeof(ui_cursor_draw_expected), HOOK_ADDRESS(RuntimeUiCursorDraw),
                         (LPVOID *)&g_original_ui_cursor_draw) ||
        !InstallGameHook(PRESENT_FUNCTION_ADDRESS, present_expected, sizeof(present_expected),
                         HOOK_ADDRESS(RuntimePresent), (LPVOID *)&g_original_present)) {
        return false;
    }

    return g_display_mode == CASTLE_FULLSCREEN ? InstallFullscreenHooks() : InstallWindowedHooks();
}

static bool InstallFullscreenVblankHook(void) {
    static const uint8_t expected[] = {0x8B, 0x76, 0x04, 0x6A, 0x01};
    return InstallGameHook(FULLSCREEN_VBLANK_HOOK_ADDRESS, expected, sizeof(expected),
                           HOOK_ADDRESS(FullscreenVblankHook), &g_original_fullscreen_vblank);
}

/* Map updates and hotkeys run on the game window thread. */
enum { DEFAULT_ENCOUNTER_INDEX = 3 };
static const uint32_t kEncounterRates[] = {0, 50, 75, 100, 150, 200, 300};
static size_t g_encounter_index = DEFAULT_ENCOUNTER_INDEX;
static bool g_encounter_map_enabled;
static uint32_t g_threshold_padding, g_progress_remainder;

static uint32_t GetEncounterRate(void) {
    return kEncounterRates[g_encounter_index];
}

static bool IsEncounterStateInvalid(uint32_t threshold, uint32_t progress) {
    if (threshold > 0x100000u || progress > 0x100000u) return true;
    if (threshold == 0) return progress != 0;
    return progress > threshold + 2u;
}

static void RescaleEncounter(uint32_t old_rate) {
    uint32_t rate = GetEncounterRate();
    volatile uint32_t *threshold = (volatile uint32_t *)ENCOUNTER_THRESHOLD_ADDRESS;
    volatile uint32_t *progress = (volatile uint32_t *)ENCOUNTER_PROGRESS_ADDRESS;
    if (!g_encounter_map_enabled || !rate) {
        *threshold = *progress = 0;
        g_threshold_padding = g_progress_remainder = 0;
        return;
    }
    if (!old_rate || IsEncounterStateInvalid(*threshold, *progress)) {
        ((EncounterInitFn)ENCOUNTER_INIT_FUNCTION_ADDRESS)(1);
        old_rate = 100;
        *progress = 0;
        g_threshold_padding = g_progress_remainder = 0;
    }
    if (!*threshold || old_rate == rate) return;

    /* Keep the parts lost by rounding up the threshold and rounding down
       progress. Without them, cycling rates repeatedly delays an encounter. */
    uint64_t distance = (uint64_t)*threshold * old_rate - g_threshold_padding;
    uint64_t walked = (uint64_t)*progress * old_rate + g_progress_remainder;
    uint32_t next = (uint32_t)((distance + rate - 1u) / rate);
    g_threshold_padding = (uint32_t)(next * (uint64_t)rate - distance);
    if (walked >= distance) walked = distance - 1u;
    *threshold = next;
    *progress = (uint32_t)(walked / rate);
    g_progress_remainder = (uint32_t)(walked % rate);
}

void ApplyEncounterThresholdRate(void) {
    /* The game just rolled a fresh threshold, including its own modifiers. */
    g_threshold_padding = g_progress_remainder = 0;
    RescaleEncounter(100);
}

void ApplyEncounterInitialRate(uint32_t map_record) {
    g_encounter_map_enabled = *(const uint32_t *)(uintptr_t)(map_record + ENCOUNTER_MAP_ENABLED_OFFSET) != 0;
    ApplyEncounterThresholdRate();
}

static DWORD InstallEncounterHooks(void) {
    static const uint8_t init_expected[] = {
        0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0, 0x75, 0x0B,
    };
    static const uint8_t initial_expected[] = {
        0x8B, 0x8B, 0x7C, 0x03, 0x00, 0x00,
        0x51,
        0xE8, 0xFD, 0x1C, 0x04, 0x00,
    };
    static const uint8_t regeneration_expected[] = {
        0x38, 0x1D, 0x24, 0xF6, 0x46, 0x00,
        0x74, 0x6E,
    };

    const CastleHook hooks[] = {
        CASTLE_HOOK(ENCOUNTER_INITIAL_HOOK_ADDRESS, initial_expected, EncounterInitialHook, &g_original_encounter_initial),
        CASTLE_HOOK(ENCOUNTER_REGENERATION_HOOK_ADDRESS, regeneration_expected, EncounterRegenerationHook, NULL),
    };
    if (memcmp((const void *)ENCOUNTER_INIT_FUNCTION_ADDRESS, init_expected, sizeof(init_expected)) ||
        !ValidateGameHooks(hooks, ARRAYSIZE(hooks))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return 231;
    }

    if (!CreateValidatedHook(&hooks[0])) return 232;
    if (!CreateValidatedHook(&hooks[1])) return 233;
    return 1;
}

static bool InstallModGrowth(void) {
    /* Each verified sequence starts with rand() and ends at the consumer
       of its remainder. Preserve the RNG call, divisor and all mod formulas. */
    static const uint8_t hp[] = {0xE8, 0xAC, 0xD9, 0, 0, 0x99, 0xB9, 4, 0, 0, 0, 0xF7, 0xF9};
    static const uint8_t mp[] = {0xE8, 0x73, 0xD9, 0, 0, 0x99, 0xB9, 3, 0, 0, 0, 0x90, 0x90, 0xF7, 0xF9};
    static const uint8_t custom[] = {0xE8, 0x34, 0xA7, 0xAC, 0xFF, 0x99, 0xF7, 0xF9};
    static const uint8_t table[] = {0xE8, 0xFB, 0xA6, 0xAC, 0xFF, 0x99, 0xF7, 0xF9};
    static const uint8_t hp_result[] = {0x8B, 0x4E, 0x40, 0x8B, 0xDA};
    static const uint8_t mp_result[] = {0x8B, 0x4E, 0x44, 0xB8, 0x89, 0x88, 0x88, 0x88};
    static const uint8_t custom_result[] = {0x33, 0xC0, 0x66, 0x8B, 3, 3, 0xC2};
    static const uint8_t table_result[] = {3, 0xDA, 0x8B, 0xC3, 0x5E, 0x5B, 0xC2, 0x0C, 0};
    const CastleHook hooks[] = {
        CASTLE_HOOK(MOD300_HP_ROLL_ADDRESS + sizeof(hp), hp_result, ModGrowthHpHook, &g_original_mod_growth[0]),
        CASTLE_HOOK(MOD300_MP_ROLL_ADDRESS + sizeof(mp), mp_result, ModGrowthMpHook, &g_original_mod_growth[1]),
        CASTLE_HOOK(MOD300_CUSTOM_ROLL_ADDRESS + sizeof(custom), custom_result, ModGrowthCustomHook, &g_original_mod_growth[2]),
        CASTLE_HOOK(MOD300_TABLE_ROLL_ADDRESS + sizeof(table), table_result, ModGrowthTableHook, &g_original_mod_growth[3]),
    };
    if (memcmp((void *)MOD300_HP_ROLL_ADDRESS, hp, sizeof(hp)) ||
        memcmp((void *)MOD300_MP_ROLL_ADDRESS, mp, sizeof(mp)) ||
        memcmp((void *)MOD300_CUSTOM_ROLL_ADDRESS, custom, sizeof(custom)) ||
        memcmp((void *)MOD300_TABLE_ROLL_ADDRESS, table, sizeof(table))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHooks(hooks, _countof(hooks));
}

static bool InstallLootFilter(void) {
    /* Leave unsupported sites alone, as reported by the launcher's group check. */
    const CastleHook hook = CASTLE_HOOK(LOOT_ROLL_ADDRESS, kLootExpected, LootRollHook, &g_original_loot_roll);
    if (!ValidateGameHooks(&hook, 1) ||
        memcmp((const void *)(hook.address + hook.size), kLootComparison, sizeof(kLootComparison))) return true;
    return CreateValidatedHook(&hook);
}

static DWORD InstallSettlementHooks(bool mod300) {
    static const uint8_t experience_gain_expected[] = {0x03, 0xC3, 0x89, 0x47, 0x24};
    static const uint8_t mod_limit[] = {0xE8, 0x27, 0x19, 0x54, 0};
    static const uint8_t mod_gain[] = {0x01, 0x47, 0x24, 0x8B, 0x15, 0xB4, 1, 0x8A, 0};
    static const uint8_t experience_display_expected[] = {0x8B, 0x0D, 0xB0, 0xB2, 0x46, 0x00, 0x53};
    static const uint8_t money_gain_expected[] = {0x8B, 0x91, 0xD8, 0x5D, 0x00, 0x00, 0x03, 0xD0};
    static const uint8_t money_display_expected[] = {0x8B, 0x08, 0x8B, 0x50, 0x08, 0x51, 0x55, 0x52, 0x8D, 0x84, 0x24, 0xB4, 0x00, 0x00, 0x00};

    if (g_experience_multiplier != 1) {
        const CastleHook original = CASTLE_HOOK(EXPERIENCE_GAIN_HOOK_ADDRESS, experience_gain_expected, ExperienceGainHook, NULL);
        const CastleHook mod = CASTLE_HOOK(MOD300_EXPERIENCE_GAIN_ADDRESS, mod_gain, ModExperienceGainHook, &g_original_mod_experience);
        const CastleHook experience[] = {
            mod300 ? mod : original,
            CASTLE_HOOK(EXPERIENCE_DISPLAY_HOOK_ADDRESS, experience_display_expected, ExperienceDisplayHook, NULL),
        };
        if ((mod300 && memcmp((void *)MOD300_EXPERIENCE_CALL_ADDRESS, mod_limit, sizeof(mod_limit))) ||
            !ValidateGameHooks(experience, ARRAYSIZE(experience))) return 211;
        if (!CreateValidatedHook(&experience[0])) return 212;
        if (!CreateValidatedHook(&experience[1])) return 213;
    }
    if (g_money_multiplier != 1) {
        const CastleHook money[] = {
            CASTLE_HOOK(MONEY_GAIN_HOOK_ADDRESS, money_gain_expected, MoneyGainHook, NULL),
            CASTLE_HOOK(MONEY_DISPLAY_HOOK_ADDRESS, money_display_expected, MoneyDisplayHook, NULL),
        };
        if (!ValidateGameHooks(money, ARRAYSIZE(money))) return 221;
        if (!CreateValidatedHook(&money[0])) return 222;
        if (!CreateValidatedHook(&money[1])) return 223;
    }
    return 1;
}

static void ResizeGameWindow(HWND window) {
    if (g_display_mode == CASTLE_BORDERLESS) {
        MONITORINFO monitor = {.cbSize = sizeof(monitor)};
        RECT current;
        if (IsIconic(window) ||
            !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return;
        const RECT *screen = &monitor.rcMonitor;
        if (GetWindowRect(window, &current) && EqualRect(&current, screen)) return;
        SetWindowPos(window, NULL, screen->left, screen->top, screen->right - screen->left,
                     screen->bottom - screen->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    SIZE size = CastleOutputSize(g_scale4, g_widescreen);
    RECT rect = {0, 0, size.cx, size.cy};
    if (!AdjustWindowRectEx(&rect, (DWORD)GetWindowLongW(window, GWL_STYLE), GetMenu(window) != NULL,
                            (DWORD)GetWindowLongW(window, GWL_EXSTYLE))) return;
    LONG width = rect.right - rect.left;
    LONG height = rect.bottom - rect.top;
    RECT work_area = {0};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0);
    LONG x = work_area.left + ((work_area.right - work_area.left) - width) / 2;
    LONG y = work_area.top + ((work_area.bottom - work_area.top) - height) / 2;
    if (y < work_area.top) y = work_area.top;
    MoveWindow(window, x, y, width, height, TRUE);
}

static void UpdateCursorLock(HWND window, bool active) {
    if (!g_cursor_lock) return;
    if (!active || window == NULL || IsIconic(window)) {
        ClipCursor(NULL);
        return;
    }
    RECT current, viewport;
    if (GetForegroundWindow() != window || !GetCursorViewport(window, false, &viewport)) return;
    if (!GetClipCursor(&current) || !EqualRect(&current, &viewport)) ClipCursor(&viewport);
}

static void ShowHotkeyFeedback(const wchar_t *title) {
    if (g_display_mode != CASTLE_WINDOWED) {
        MessageBeep(MB_OK);
        return;
    }
    HWND window = ReadRuntimeWindow();
    if (!window) return;
    if (!g_title_restore_due)
        GetWindowTextW(window, g_original_window_title, (int)_countof(g_original_window_title));
    if (!SetTimer(window, HOTKEY_FEEDBACK_TIMER_ID, 1500, NULL)) return;
    DWORD due = GetTickCount() + 1500u;
    g_title_restore_due = due ? due : 1;
    SetWindowTextW(window, title);
}

static void CycleGameSpeed(void) {
    if (++g_game_speed_x4 > MAX_SPEED_X4) g_game_speed_x4 = MIN_SPEED_X4;
    wchar_t title[32];
    swprintf_s(title, _countof(title), L"游戏速度：%g×", (double)g_game_speed_x4 / NORMAL_SPEED_X4);
    ShowHotkeyFeedback(title);
}

static void ShowEncounterRateFeedback(uint32_t rate) {
    wchar_t title[32];
    swprintf_s(title, _countof(title), L"遇敌率：%u%%", rate);
    ShowHotkeyFeedback(title);
}

static void SetEncounterIndex(size_t index) {
    uint32_t old_rate = GetEncounterRate();
    g_encounter_index = index;
    RescaleEncounter(old_rate);
    ShowEncounterRateFeedback(GetEncounterRate());
}

static LRESULT CALLBACK RuntimeWindowProcedure(HWND window,
                                               UINT message,
                                               WPARAM w_param,
                                               LPARAM l_param) {
    /* Forwarding these to the game's ANSI procedure would round-trip the
       caption and hotkey feedback through the system code page. */
    if (message == WM_SETTEXT || message == WM_GETTEXT || message == WM_GETTEXTLENGTH)
        return DefWindowProcW(window, message, w_param, l_param);

    /* MainWnd's COLOR_WINDOW brush would overwrite the last frame between
       presents. Both fullscreen paths already paint the entire client,
       including the bars. Leave WM_PAINT to the game for validation. */
    if ((message == WM_ERASEBKGND || message == WM_DISPLAYCHANGE || message == WM_ACTIVATEAPP) &&
        g_display_mode != CASTLE_WINDOWED && UsesDisplayHooks()) {
        CastleLogDisplayEvent(message, w_param, l_param);
        if (message == WM_ERASEBKGND) return 1;
    }
    /* The game's toggle would rebuild surfaces for a different presentation path. */
    if (message == WM_SYSKEYUP && w_param == VK_RETURN &&
        g_display_mode != CASTLE_WINDOWED && UsesDisplayHooks()) return 0;
    if (message == WM_SETCURSOR && (HWND)w_param == window &&
        LOWORD(l_param) == HTCLIENT && GetForegroundWindow() == window) {
        HCURSOR cursor = GetWindowedCursor();
        if (cursor != NULL) {
            SetCursor(cursor);
            return TRUE;
        }
    }

    if (message == WM_TIMER && w_param == HOTKEY_FEEDBACK_TIMER_ID && g_title_restore_due) {
        /* An earlier WM_TIMER can still be queued after another key press. */
        LONG remaining = (LONG)(g_title_restore_due - GetTickCount());
        if (remaining <= 0 || !SetTimer(window, HOTKEY_FEEDBACK_TIMER_ID, (UINT)remaining, NULL)) {
            KillTimer(window, HOTKEY_FEEDBACK_TIMER_ID);
            g_title_restore_due = 0;
            SetWindowTextW(window, g_original_window_title);
        }
        return 0;
    }

    if (message == WM_KILLFOCUS || (message == WM_ACTIVATEAPP && !w_param)) QueueMenuKey(0);
    if (message == WM_KEYDOWN && !(l_param & (1u << 30)) &&
        (w_param == VK_TAB || w_param == 'Z' || w_param == 'X') &&
        GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0)
        QueueMenuKey((UINT)w_param);
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && GetKeyState(VK_CONTROL) < 0) {
        bool repeat = (l_param & (1u << 30)) != 0;
        if (g_dynamic_game_speed && w_param == VK_F9) {
            if (!repeat) CycleGameSpeed();
            return 0;
        }
        if (g_dynamic_encounter_rate && !repeat) {
            const size_t count = _countof(kEncounterRates);
            switch (w_param) {
            case VK_F10: SetEncounterIndex(DEFAULT_ENCOUNTER_INDEX); return 0;
            case VK_F11: SetEncounterIndex((g_encounter_index + count - 1) % count); return 0;
            case VK_F12: SetEncounterIndex((g_encounter_index + 1) % count); return 0;
            }
        }
    }

    bool active_message = message == WM_ACTIVATEAPP || message == WM_ACTIVATE ||
                          message == WM_SETFOCUS || message == WM_KILLFOCUS ||
                          message == WM_DISPLAYCHANGE || message == WM_SIZE ||
                          message == WM_WINDOWPOSCHANGED || message == WM_SHOWWINDOW;
    bool active = message == WM_ACTIVATEAPP ? w_param != FALSE :
                  message == WM_ACTIVATE ? LOWORD(w_param) != WA_INACTIVE :
                  message == WM_KILLFOCUS ? false : true;
    if (message == WM_CLOSE || message == WM_DESTROY) {
        CloseGameVideo();
        ArmShutdownWatchdog();
    }
    if (message == WM_CLOSE || message == WM_DESTROY || message == WM_NCDESTROY) {
        InterlockedExchange(&g_runtime_shutting_down, 1);
    }
    if (message == WM_NCDESTROY) {
        CastleReleaseScaleBuffer();
        ReleaseWindowedCursor();
        UpdateCursorLock(window, false);
        if (g_title_restore_due) {
            KillTimer(window, HOTKEY_FEEDBACK_TIMER_ID);
            g_title_restore_due = 0;
        }
        WriteRuntimeWindow(NULL);
    }
    if (active_message && !active) UpdateCursorLock(window, false);
    if (g_original_window_proc == NULL) return DefWindowProcW(window, message, w_param, l_param);
    LRESULT result = CallWindowProcW(g_original_window_proc, window, message, w_param, l_param);
    if (g_display_mode == CASTLE_BORDERLESS &&
        (message == WM_DISPLAYCHANGE || message == WM_DPICHANGED ||
         (message == WM_SIZE && w_param == SIZE_RESTORED))) ResizeGameWindow(window);
    if (active_message && active) UpdateCursorLock(window, true);
    return result;
}

static void InstallRuntimeWindowProcedure(void) {
    HWND window = ReadRuntimeWindow();
    if (window == NULL || !IsWindow(window)) return;
    SetLastError(ERROR_SUCCESS);
    WNDPROC original = (WNDPROC)SetWindowLongPtrW(window,
                                                  GWLP_WNDPROC,
                                                  (LONG_PTR)RuntimeWindowProcedure);
    if (original != NULL || GetLastError() == ERROR_SUCCESS) {
        g_original_window_proc = original;
    }
}

__declspec(dllexport) DWORD WINAPI CastleRuntimeStart(void) {
    CastleVersion version;
    if (!DetectCastleVersion(GetCurrentProcess(), &version)) return 250;
    bool mod300 = version != CASTLE_STANDARD;
    wchar_t ini[MAX_PATH] = L"";
    if (!GetConfigPath(ini, _countof(ini))) ini[0] = L'\0';
    UINT mode = *ini ? GetPrivateProfileIntW(L"Display", L"Windowed", CASTLE_FULLSCREEN, ini) : CASTLE_FULLSCREEN;
    g_display_mode = mode <= CASTLE_BORDERLESS ? (CastleDisplayMode)mode : CASTLE_FULLSCREEN;
    if (g_display_mode != CASTLE_BORDERLESS && *ini)
        g_scale4 = CastleScale4(GetPrivateProfileIntW(L"Display", L"Scale2", 2, ini));
    g_widescreen = LoadIniBool(ini, L"Display", L"Widescreen", false);
    g_shader_enabled = ShaderLoadConfig(g_instance, L"CastlePatches.ini");
    g_gdi_scaling = g_display_mode != CASTLE_WINDOWED && UsesDisplayHooks() &&
                    LoadIniBool(ini, L"Display", L"GdiScaling", !IsWindows8OrGreater());
    if (LoadIniBool(ini, L"Display", L"DisplayLog", false)) CastleEnableDisplayLog(g_instance);
    g_fullscreen_vsync = g_display_mode == CASTLE_FULLSCREEN &&
                         LoadIniBool(ini, L"Display", L"FullscreenVSync", false);
    g_cursor_lock = g_display_mode != CASTLE_FULLSCREEN &&
                    LoadIniBool(ini, L"Display", L"CursorLock", false);
    g_previous_exception_filter = SetUnhandledExceptionFilter(RuntimeUnhandledExceptionFilter);
    g_experience_multiplier = LoadMultiplier(ini, L"ExperienceMultiplier");
    g_money_multiplier = LoadMultiplier(ini, L"MoneyMultiplier");
    g_dynamic_encounter_rate = LoadIniBool(ini, L"Patches", L"DynamicEncounterRate", false);
    g_dynamic_game_speed = LoadIniBool(ini, L"Patches", L"DynamicGameSpeed", false);
    g_frame_pacing = g_dynamic_game_speed || LoadIniBool(ini, L"Patches", L"FramePacing60", true);
    if (MH_Initialize() != MH_OK) return 243;
    if (!InstallMapMoveKeyHook()) return 240;
    if (!InstallShopExitHook()) return 239;
    g_full_realtime_battle = LoadIniBool(ini, L"Patches", L"FullRealtimeBattle", false);
    if (LoadIniBool(ini, L"Patches", L"BattleStatusIcons", false) && !InitBattleIcons(mod300)) return 229;
    if (!InstallBattleMenuHooks(mod300) || !InstallUiObjectDrawHook()) return 238;
    if (LoadIniBool(ini, L"Patches", L"BattleCommandMemory", true) && !InstallBattleSkills(mod300)) return 236;
    if (LoadIniBool(ini, L"Patches", L"BatchRefine", false) && !InstallBatchRefine()) return 230;
    UINT save_mode = *ini ? GetPrivateProfileIntW(L"Patches", L"ExtendedSave", 0, ini) : 0;
    bool extended_save = save_mode == 1 || save_mode == 2;
    if (extended_save && !InstallExtendedSave(save_mode == 2)) return 235;
    /* Both mod versions already have 25 pages with ExtendedSave off. */
    bool original_fixes = LoadIniBool(ini, L"Patches", L"OriginalFixes", true);
    if (!InstallUiClickHook() ||
        !InstallMenuInput(mod300 || extended_save, LoadIniBool(ini, L"Patches", L"SkipUseConfirm", false),
                          original_fixes)) return 234;
    if ((!mod300 && !PatchSubstituteIcon(BATTLE_STATUS_SLOT11_ADDRESS)) ||
        !InstallBattleStatus(mod300, original_fixes)) return 237;
    if (original_fixes && !InstallOriginalFixes(mod300)) return 248;
    if (*ini && GetPrivateProfileIntW(L"Patches", L"MaxLoot", ROLL_DEFAULT, ini) == ROLL_MINIMUM &&
        !InstallLootFilter()) return 254;
    if (mod300) {
        UINT growth = *ini ? GetPrivateProfileIntW(L"Patches", L"MaxGrowth", ROLL_DEFAULT, ini) : ROLL_DEFAULT;
        g_min_mod_growth = growth == ROLL_MINIMUM;
        if ((growth == ROLL_MAXIMUM || g_min_mod_growth) && !InstallModGrowth()) return 251;
    } else {
        if (LoadIniBool(ini, L"Patches", L"BattleWeakPose", false) && !InstallBattleWeakPose()) return 228;
        if (LoadIniBool(ini, L"Patches", L"BattleSpeedFix", false) && !InstallBattleSpeedFix()) return 249;
        if (LoadIniBool(ini, L"Patches", L"SummonProficiency", false) && !InstallSummonProficiency()) return 252;
        if (LoadIniBool(ini, L"Patches", L"SummonHeal", false) && !InstallSummonHeal()) return 253;
    }
    if (!InstallShutdownHook()) return 247;
    if (!InstallGameTickHooks()) return 246;
    DWORD settlement_result = InstallSettlementHooks(mod300);
    if (settlement_result != 1) return settlement_result;
    if (g_dynamic_encounter_rate) {
        DWORD encounter_result = InstallEncounterHooks();
        if (encounter_result != 1) return encounter_result;
    }
    if (g_widescreen && !InstallWidescreenHooks()) return 241;
    if (UsesDisplayHooks()) {
        if (g_display_mode != CASTLE_WINDOWED) SetProcessDPIAware();
        if (!InstallDisplayHooks()) return 244;
    }
    if (g_fullscreen_vsync && !InstallFullscreenVblankHook()) return 245;
    if (!InstallCreateWindowHook()) return 242;
    /* The launcher keeps the game suspended throughout initialization. Enable
       all verified detours in one pass, after every trampoline is ready. */
    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) return 255;
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) g_instance = instance;
    return TRUE;
}
