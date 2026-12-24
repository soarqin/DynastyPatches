#ifndef CASTLE_VERSION_H
#define CASTLE_VERSION_H

#include <windows.h>
#include <stdbool.h>
#include <string.h>
#include "castle_addresses.h"

typedef enum { CASTLE_STANDARD, CASTLE_300, CASTLE_300_2 } CastleVersion;

/* All supported builds have four common sections. The fifth slot is
   zero-filled on the original and the three bundled patch builds. */
typedef struct {
    IMAGE_NT_HEADERS32 nt;
    IMAGE_SECTION_HEADER sections[5];
} CastleHeaders;

static inline bool ReadCastleBytes(HANDLE process, uintptr_t address, void *bytes, SIZE_T length) {
    SIZE_T read;
    if (!ReadProcessMemory(process, (const void *)address, bytes, length, &read)) return false;
    if (read == length) return true;
    SetLastError(ERROR_PARTIAL_COPY);
    return false;
}

/* Check the mapped image, independent of the name chosen for the game.
   A different $300 build must never fall through to restoring vanilla bytes. */
static inline bool DetectCastleVersion(HANDLE process, CastleVersion *version) {
    static const IMAGE_SECTION_HEADER section = {
        .Name = "$300", .Misc = {.VirtualSize = 0x31000}, .VirtualAddress = MOD300_SECTION_RVA,
        .SizeOfRawData = 0x31000, .PointerToRawData = 0x71000, .Characteristics = 0xE0000020,
    };
    struct Rules { uint8_t load_stats[5], money_range[6]; };
    static const struct Rules regular = {{0xE8, 0xA7, 0xC1, 0x54, 0}, {0x8B, 0x8E, 0xA9, 0xE3, 0, 0}};
    static const struct Rules harder = {{0x90, 0x90, 0x90, 0x90, 0x90}, {0xE8, 0x82, 0x46, 0x54, 0, 0x90}};
    CastleHeaders image;
    if (!ReadCastleBytes(process, CASTLE_NT_HEADERS_ADDRESS, &image, sizeof(image))) return false;
    const IMAGE_FILE_HEADER *file = &image.nt.FileHeader;
    const IMAGE_OPTIONAL_HEADER32 *pe = &image.nt.OptionalHeader;
    if (image.nt.Signature != IMAGE_NT_SIGNATURE || file->Machine != IMAGE_FILE_MACHINE_I386 ||
        file->SizeOfOptionalHeader != sizeof(*pe) || pe->Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
        pe->ImageBase != CASTLE_IMAGE_BASE) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    static const IMAGE_SECTION_HEADER empty = {0};
    const IMAGE_SECTION_HEADER *extra = &image.sections[4];
    if (file->NumberOfSections == 4 && pe->SizeOfImage == MOD300_SECTION_RVA &&
        !memcmp(extra, &empty, sizeof(empty))) {
        *version = CASTLE_STANDARD;
        return true;
    }
    if (file->NumberOfSections != 5 || pe->SizeOfImage != MOD300_SECTION_RVA + section.Misc.VirtualSize ||
        memcmp(extra, &section, sizeof(section))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    struct Rules rules;
    if (!ReadCastleBytes(process, MOD300_LOAD_STATS_ADDRESS, rules.load_stats, sizeof(rules.load_stats)) ||
        !ReadCastleBytes(process, MOD300_MONEY_RANGE_ADDRESS, rules.money_range, sizeof(rules.money_range))) return false;
    bool is_regular = memcmp(&rules, &regular, sizeof(rules)) == 0;
    if (!is_regular && memcmp(&rules, &harder, sizeof(rules))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    *version = is_regular ? CASTLE_300 : CASTLE_300_2;
    return true;
}

#endif
