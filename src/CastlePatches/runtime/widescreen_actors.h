#ifndef CASTLE_WIDESCREEN_ACTORS_H
#define CASTLE_WIDESCREEN_ACTORS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const void *sprite;
    bool visible;
} CastleActor;

typedef struct {
    char name[20];
    CastleActor actor;
} CastleScriptActor;

typedef struct CastleScriptView {
    struct CastleScriptView *next;
    uintptr_t scene;
    int32_t x, wide_x, left, right;
    bool ready;
    CastleActor player;
    /* At most 44 distinct names in one event in the original scripts. */
    CastleScriptActor actors[64];
    unsigned count;
    unsigned removing; /* One-based index during a scripted fade-out. */
} CastleScriptView;

void FollowScriptView(CastleScriptView *view, int32_t target, int32_t wide_x);
void TrackScriptActor(CastleScriptView *view, const void *command);
bool HideScriptActor(CastleScriptView *view, const void *sprite, bool player,
                     const int32_t camera[2]);

#endif
