#include "runtime_patch.h"

#include <intrin.h>
#include <stdio.h>
#include <string.h>

extern const uint8_t SavePageInput[6], SavePageButton[6], SaveSlotX[5], SaveSlotDigits[7];

/* The map block has a 50-byte SCI path, four player fields, padding up to
   byte 200, then 5000 short variables. OriginalFixes owns bytes 192..199. */
enum { STORY_OFFSET = 128, LOAD_EVENT_OFFSET = 200 + 2 * 998, MAP_STEM_SIZE = 16 };
typedef struct {
    char magic[8];
    char map[MAP_STEM_SIZE];
    uint32_t event, index, battle;
    int16_t load_event;
    uint8_t layers, layer;
} StorySave;
_Static_assert(sizeof(StorySave) == 40 && STORY_OFFSET + sizeof(StorySave) <= MAP_LAYER_TAG_OFFSET,
               "Keep the layer tag intact");
static const char story_magic[8] = {'C', 'P', 'B', 'A', 'T', 'T', 'L', 1};

static const struct {
    uintptr_t call;
    uint32_t advance;
} load_calls[] = {
    {LOAD_TITLE_EVENT_CALL_ADDRESS, 0},
    {LOAD_MENU_EVENT_CALL_ADDRESS, 1},
    {LOAD_SYSTEM_EVENT_CALL_ADDRESS, 1},
    {LOAD_INN_EVENT_CALL_ADDRESS, 2},
};

typedef struct {
    uint8_t *script, *messages;
} StoryFiles;

static void (__cdecl *original_start_event)(uint32_t);
static void *(__fastcall *original_story_battle)(void *);
static uint8_t (__fastcall *original_load_slot)(void *, void *, int);
static char event_map[MAP_STEM_SIZE];
static StorySave pending_story;
static StoryFiles pending_files;

static bool ValidMapStem(const char *map) {
    if (_strnicmp(map, "mp", 2)) return false;
    for (size_t i = 2; i < MAP_STEM_SIZE; ++i) {
        char c = map[i];
        if (!c) return i > 2;
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') &&
            !(c >= 'A' && c <= 'Z') && c != '-' && c != '_' && c != '&') return false;
    }
    return false;
}

static void SaveStoryBattle(const uint32_t *record) {
    uint8_t *block = *(uint8_t **)MAP_SAVE_BUFFER_ADDRESS;
    void *state = *(void **)GAME_STATE_OBJECT_ADDRESS;
    StorySave tag = {0};
    if (!state || !block || !record || record[0] != 0x37 || !ValidMapStem(event_map) ||
        memcmp(block + STORY_OFFSET, &tag, sizeof(tag))) return;
    tag.event = *(uint32_t *)SCRIPT_EVENT_ADDRESS;
    tag.index = *(uint32_t *)SCRIPT_COMMAND_INDEX_ADDRESS;
    if (!tag.event || tag.index >= *(uint32_t *)SCRIPT_COMMAND_COUNT_ADDRESS) return;
    tag.battle = record[1];
    memcpy(tag.magic, story_magic, sizeof(tag.magic));
    memcpy(tag.map, event_map, sizeof(tag.map));
    ReadMapLayer(&tag.layers, &tag.layer);

    /* Use the same snapshot and serializer as the menu, including the mod's
       extra records. Never persist a foreign map's event in variable 998. */
    ((void *(__cdecl *)(void))MAP_PREPARE_SAVE_ADDRESS)();
    memcpy(&tag.load_event, block + LOAD_EVENT_OFFSET, sizeof(tag.load_event));
    memset(block + LOAD_EVENT_OFFSET, 0, sizeof(tag.load_event));
    memcpy(block + STORY_OFFSET, &tag, sizeof(tag));
    uint8_t saved = ((uint8_t (__fastcall *)(void *, void *, const char *))MAP_SAVE_FILE_ADDRESS)(
        state, NULL, "Save100");
    memset(block + STORY_OFFSET, 0, sizeof(tag));
    memcpy(block + LOAD_EVENT_OFFSET, &tag.load_event, sizeof(tag.load_event));
    if (!saved) OutputDebugStringA("CastleRuntime: could not write Save100.TSF\n");
}

static void *__fastcall StoryBattle(void *command) {
    /* The same command is called again for the result after battle. */
    if (*(uint32_t *)SCRIPT_COMMAND_PHASE_ADDRESS == 0)
        SaveStoryBattle(*(const uint32_t **)((uint8_t *)command + SCRIPT_COMMAND_RECORD_OFFSET));
    return original_story_battle(command);
}

static uint32_t ReadStoryWord(const uint8_t *p) {
    uint32_t value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static bool HasStoryEvent(const uint8_t *data, size_t size, uint32_t event) {
    if (!data || size < 8 || !event) return false;
    uint32_t events = ReadStoryWord(data);
    return event <= events && events <= (size - 8) / 16 && ReadStoryWord(data + 4) == 8 + events * 16;
}

static bool MatchesStory(const StorySave *tag, const uint8_t *script, size_t size) {
    if (!HasStoryEvent(script, size, tag->event)) return false;
    const uint8_t *event = script + 8 + (tag->event - 1) * 16;
    uint32_t table = ReadStoryWord(event), count = ReadStoryWord(event + 4);
    if (table < ReadStoryWord(script + 4) || table > size || count > (size - table) / 4 ||
        count < 2 || tag->index >= count - 1) return false;
    /* The engine may inspect command zero before resuming. Some MOD events have stale byte lengths. */
    const uint8_t *commands = script + table;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t pos = ReadStoryWord(commands + i * 4);
        if (pos < table + count * 4 || pos > size - 4) return false;
    }
    uint32_t offset = ReadStoryWord(commands + tag->index * 4);
    if (offset > size - 16 || ReadStoryWord(commands + (tag->index + 1) * 4) != offset + 16) return false;
    const uint8_t *battle = script + offset;
    return ReadStoryWord(battle) == 0x37 && ReadStoryWord(battle + 4) == tag->battle &&
           (ReadStoryWord(battle + 8) || ReadStoryWord(battle + 12) < count);
}

static void ReleaseStoryFiles(void) {
    void (__cdecl *release)(void *) = (void (__cdecl *)(void *))GAME_DELETE_ADDRESS;
    if (pending_files.script) release(pending_files.script);
    if (pending_files.messages) release(pending_files.messages);
    pending_files = (StoryFiles){0};
}

/* Events can move the party across several maps before a fight. Read the
   original map's EVE/MSG through the game so loose files and DAT archives
   have the same precedence and ownership as in a normal map change. The
   subsequent native restore opens the map where the party actually stands. */
static bool LoadStoryFiles(const StorySave *tag) {
    char path[64];
    if (!ValidMapStem(tag->map)) return false;
    sprintf_s(path, sizeof(path), "..\\MultiMedia\\Map\\%s", tag->map);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        strcat_s(path, sizeof(path), ".dat");
        if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) return false;
    }
    ((int (__cdecl *)(const char *))MAP_OPEN_ARCHIVE_ADDRESS)(tag->map);
    typedef int (__cdecl *ReadResource)(const char *, uint8_t **, int);
    ReadResource read_resource = (ReadResource)MAP_READ_RESOURCE_ADDRESS;
    sprintf_s(path, sizeof(path), "%s\\%s.eve", tag->map, tag->map);
    int size = read_resource(path, &pending_files.script, 1);
    if (size <= 0 || !MatchesStory(tag, pending_files.script, (size_t)size)) return false;
    sprintf_s(path, sizeof(path), "%s\\%s.msg", tag->map, tag->map);
    size = read_resource(path, &pending_files.messages, 1);
    return size > 0 && HasStoryEvent(pending_files.messages, (size_t)size, tag->event);
}

static uint8_t __fastcall LoadStorySlot(void *state, void *edx, int slot) {
    ReleaseStoryFiles();
    uint8_t result = original_load_slot(state, edx, slot);
    uint8_t *block = *(uint8_t **)MAP_SAVE_BUFFER_ADDRESS;
    if (!result || !block || memcmp(block + STORY_OFFSET, story_magic, sizeof(story_magic))) return result;
    memcpy(&pending_story, block + STORY_OFFSET, sizeof(pending_story));
    memset(block + STORY_OFFSET, 0, sizeof(pending_story));
    if (LoadStoryFiles(&pending_story)) {
        /* Ask the native load path to start an event after reloading the map. */
        int16_t trigger = 1;
        memcpy(block + LOAD_EVENT_OFFSET, &trigger, sizeof(trigger));
    } else {
        ReleaseStoryFiles();
        OutputDebugStringA("CastleRuntime: saved story battle no longer matches the map script\n");
    }
    return result;
}

/* sub_40B340 promotes the queued pair on event start, or keeps the current one. */
static StoryFiles SwapStoryFiles(StoryFiles files) {
    bool queued = *(const uint8_t *)SCRIPT_CHANGE_PENDING_ADDRESS != 0;
    uint8_t **script = (uint8_t **)(queued ? SCRIPT_NEXT_BUFFER_ADDRESS : SCRIPT_BUFFER_ADDRESS);
    uint8_t **messages = (uint8_t **)(queued ? SCRIPT_NEXT_MESSAGES_ADDRESS : SCRIPT_MESSAGES_ADDRESS);
    StoryFiles previous = {*script, *messages};
    *script = files.script;
    *messages = files.messages;
    return previous;
}

static void ResumeStory(uint8_t *block, uint32_t advance) {
    memcpy(block + LOAD_EVENT_OFFSET, &pending_story.load_event, sizeof(pending_story.load_event));
    if (*(uint32_t *)SCRIPT_EVENT_ADDRESS) {
        ReleaseStoryFiles();
        return;
    }
    StoryFiles destination = SwapStoryFiles(pending_files);
    original_start_event(pending_story.event);
    uint8_t *change = (uint8_t *)SCRIPT_CHANGE_PENDING_ADDRESS;
    if (*change || *(uint32_t *)SCRIPT_EVENT_ADDRESS != pending_story.event) {
        pending_files = SwapStoryFiles(destination);
        ReleaseStoryFiles();
        return;
    }
    pending_files = (StoryFiles){0};
    *(uint8_t **)SCRIPT_NEXT_BUFFER_ADDRESS = destination.script;
    *(uint8_t **)SCRIPT_NEXT_MESSAGES_ADDRESS = destination.messages;
    *change = destination.script != NULL || destination.messages != NULL;
    memcpy(event_map, pending_story.map, sizeof(event_map));
    /* The inn and menu commands advance the new event before dispatching. */
    *(uint32_t *)SCRIPT_COMMAND_INDEX_ADDRESS = pending_story.index - advance;
    ApplyMapLayer(pending_story.layers, pending_story.layer);
}

static void __cdecl StartStoryEvent(uint32_t event) {
    uint8_t *block = *(uint8_t **)MAP_SAVE_BUFFER_ADDRESS;
    uintptr_t caller = (uintptr_t)_ReturnAddress();
    if (block && pending_files.script && event == 1) {
        for (size_t i = 0; i < ARRAYSIZE(load_calls); ++i) {
            if (caller == load_calls[i].call + 5) {
                ResumeStory(block, load_calls[i].advance);
                return;
            }
        }
    }
    bool idle = !*(uint32_t *)SCRIPT_EVENT_ADDRESS;
    original_start_event(event);
    if (idle && event && event == *(uint32_t *)SCRIPT_EVENT_ADDRESS) {
        ReleaseStoryFiles();
        memset(event_map, 0, sizeof(event_map));
        const uint8_t *end = block ? memchr(block, '\\', sizeof(event_map)) : NULL;
        if (end && !memchr(block, 0, (size_t)(end - block)))
            memcpy(event_map, block, (size_t)(end - block));
    }
}

static bool CallsStartEvent(uintptr_t call) {
    int32_t relative;
    memcpy(&relative, (const void *)(call + 1), sizeof(relative));
    return *(const uint8_t *)call == 0xE8 && call + 5 + (uintptr_t)relative == SCRIPT_START_FUNCTION_ADDRESS;
}

bool InstallExtendedSave(bool autosave) {
    static const uint8_t input[] = {0x8B, 0x8A, 0xC2, 3, 0, 0};
    static const uint8_t button[] = {0x8B, 0x91, 0xC2, 3, 0, 0};
    static const uint8_t x[] = {0x68, 0x1C, 2, 0, 0};
    static const uint8_t digits[] = {0xC7, 0x40, 0x38, 2, 0, 0, 0};
    static const PatchSite sites[] = {
        PATCH_SITE(SAVE_PAGE_INPUT_ADDRESS, input, SavePageInput),
        PATCH_SITE(SAVE_PAGE_BUTTON_ADDRESS, button, SavePageButton),
        PATCH_SITE(SAVE_SLOT_X_ADDRESS, x, SaveSlotX),
        PATCH_SITE(SAVE_SLOT_DIGITS_ADDRESS, digits, SaveSlotDigits),
    };
    static const uint8_t start[] = {0x56, 0x8B, 0x74, 0x24, 8, 0x85, 0xF6};
    static const uint8_t load[] = {0x8B, 0x44, 0x24, 4, 0x81, 0xEC, 0x2C, 1, 0, 0};
    static const uint8_t battle[] = {0x64, 0xA1, 0, 0, 0, 0, 0x6A, 0xFF, 0x68, 0x96, 0xD1, 0x45, 0};
    const CastleHook hooks[] = {
        CASTLE_HOOK(SCRIPT_START_FUNCTION_ADDRESS, start, StartStoryEvent, &original_start_event),
        CASTLE_HOOK(SAVE_LOAD_SLOT_ADDRESS, load, LoadStorySlot, &original_load_slot),
        CASTLE_HOOK(SCRIPT_BATTLE_FUNCTION_ADDRESS, battle, StoryBattle, &original_story_battle),
    };
    static const uint8_t prepare[] = {0x56, 0x57, 0xE8, 0xB9, 0xDA, 0xFB, 0xFF};
    static const uint8_t archive[] = {0xA0, 0xFA, 0xF5, 0x46, 0, 0x83, 0xEC, 0x0C};
    static const uint8_t resource[] = {0x8B, 0x44, 0x24, 0x0C, 0x81, 0xEC, 0x84, 1, 0, 0};
    static const uint8_t release[] = {0xFF, 0x74, 0x24, 4, 0xE8, 0x18, 0x0C, 0, 0};
    if (memcmp((void *)MAP_OPEN_ARCHIVE_ADDRESS, archive, sizeof(archive)) ||
        memcmp((void *)MAP_READ_RESOURCE_ADDRESS, resource, sizeof(resource)) ||
        memcmp((void *)GAME_DELETE_ADDRESS, release, sizeof(release)) ||
        (autosave && (memcmp((void *)MAP_PREPARE_SAVE_ADDRESS, prepare, sizeof(prepare)) ||
                      memcmp((void *)MAP_SAVE_FILE_ADDRESS, kMapSaveFileEntry, sizeof(kMapSaveFileEntry))))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    for (size_t i = 0; i < ARRAYSIZE(load_calls); ++i) {
        if (!CallsStartEvent(load_calls[i].call)) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }
    if (!ValidateBytePatches(sites, ARRAYSIZE(sites)) ||
        !InstallGameHooks(hooks, autosave ? ARRAYSIZE(hooks) : 2)) return false;
    return ApplyBytePatches(sites, ARRAYSIZE(sites));
}
