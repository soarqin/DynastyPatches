BITS 32

%include "runtime_hook_addresses.inc"

extern _ApplySurfaceFormat
extern _SetFullscreenMode
extern _ApplyWidescreenRendererWidth
extern _MarkMapFrame
extern _CaptureCurrentMapBackdrop
extern _AdjustBattleCapture
extern _HoldBattleEntry
extern _PresentFrame
extern _ApplyEncounterInitialRate
extern _ApplyEncounterThresholdRate

extern _g_original_surface_format
extern _g_original_renderer_width
extern _g_original_map_render
extern _g_original_map_backdrop_capture
extern _g_original_encounter_battle_capture
extern _g_original_script_battle_capture
extern _g_original_screenshot_capture
extern _g_original_dialog_name
extern _g_original_dialog_body
extern _g_original_glyph_blit
extern _g_original_color_glyph_blit
extern _g_original_fullscreen_vblank
extern _g_original_shutdown_scene_pop
extern _g_original_encounter_initial
extern _g_experience_multiplier
extern _g_money_multiplier
extern _PrepareFrameTimer
extern _ShouldRunGameLogic
extern _g_original_timer_setup
extern _g_original_game_logic_tick
extern _g_original_inn_recovery
extern _g_original_spear_result
extern _g_original_item_result
extern _g_original_item_search
extern _g_original_switch_input
extern _g_battle_switch_command
extern _ShouldSwitchActor
extern _g_original_skill_list
extern _OrderBattleSkills
extern _g_original_spell_roll
extern _g_original_damage_text
extern _g_original_mod_experience
extern _g_original_loot_roll
extern _g_original_mod_growth
extern _g_min_mod_growth
extern _g_original_resistance_confirm
extern _g_original_summon_cast
extern _FinishCastSummon

global _SurfaceFormatHook
global _RendererWidthHook
global _MapRenderHook
global _MapBackdropCaptureHook
global _EncounterBattleCaptureHook
global _ScriptBattleCaptureHook
global _ScreenshotCaptureHook
global _DialogTextNameHook
global _DialogTextBodyHook
global _GlyphBlitHook
global _ColorGlyphBlitHook
global _FullscreenModeHook
global _BinkPresentCallHook
global _FullscreenVblankHook
global _ShutdownScenePopHook
global _ExperienceGainHook
global _ExperienceDisplayHook
global _MoneyGainHook
global _MoneyDisplayHook
global _EncounterInitialHook
global _EncounterRegenerationHook
global _FramePacingTimerSetupHook
global _GameLogicTickHook
global _InnRecoveryHook
global _SpearResultHook
global _BattleItemResultHook
global _BattleItemSearchHook
global _BattleSwitchInputHook
global _BattleSkillListHook
global _BattleSpellRollHook
global _BattleDamageTextHook

section .text

; The native button reader takes ECX. Pass its caller's list in EDX
; while keeping the original return address for dispatch.
global _ListButtonHook
extern @ReadListButton@8
_ListButtonHook:
    mov edx, esi
    jmp @ReadListButton@8

; At 40FC68 ESI is the refinement menu and ECX is its visible prompt.
; A completed batch rejoins at the single movie and list refresh.
global _RefineAnswerHook
extern _HandleRefineAnswer
extern _g_original_refine_answer
extern _g_refine_animation
_RefineAnswerHook:
    push ecx
    push esi
    call _HandleRefineAnswer
    add esp, 4
    pop ecx
    test eax, eax
    jnz .done
    jmp [_g_original_refine_answer]
.done:
    jmp [_g_refine_animation]

; ESI owns the filtered IDs. Reorder before the game reads any row for
; pagination, rendering, hit testing or target selection.
_BattleSkillListHook:
    pushad
    push esi
    call _OrderBattleSkills
    add esp, 4
    popad
    jmp [_g_original_skill_list]

; The main menu has already processed pending commands and submenu cancellation.
; ESI is the menu, EAX is the native full-screen button result. Rejoin the
; native command-8 path only for a new Q press or an early right release.
_BattleSwitchInputHook:
    pushad
    push eax
    push esi
    call _ShouldSwitchActor
    add esp, 8
    test eax, eax
    popad
    jz .native
    jmp [_g_battle_switch_command]
.native:
    jmp [_g_original_switch_input]

; ESI points to the current item ID. Preserve rand() in EAX for story materials.
; For other slots, 99 % 100 passes only guaranteed drops (threshold >= 99).
global _LootRollHook
_LootRollHook:
    cmp dword [esi], 321         ; 鬼煌幽实
    je .roll
    cmp dword [esi], 323         ; 兽魔骨片
    je .roll
    cmp dword [esi], 325         ; 死秽魔腑
    je .roll
    cmp dword [esi], 326         ; 渊兽畸胎
    je .roll
    mov eax, 99
.roll:
    jmp [_g_original_loot_roll]

; The mod returns an individual award in EAX, including zero for capped roles.
global _ModExperienceGainHook
_ModExperienceGainHook:
    imul eax, [_g_experience_multiplier]
    jmp [_g_original_mod_experience]

; After IDIV, ECX is the mod's range and EDX is the roll.
%macro mod_growth 2
global %1
%1:
    xor edx, edx
    cmp byte [_g_min_mod_growth], 0
    jne %%resume
    lea edx, [ecx-1]
%%resume:
    jmp [_g_original_mod_growth + 4 * %2]
%endmacro
mod_growth _ModGrowthHpHook, 0
mod_growth _ModGrowthMpHook, 1
mod_growth _ModGrowthCustomHook, 2
mod_growth _ModGrowthTableHook, 3

global _ResistanceConfirmHook
_ResistanceConfirmHook:
    ; EDI + ECX is the role just written. The confirmation cache contains
    ; signed values, unlike the preview controls used to draw the deltas.
    pushad
    lea edi, [edi+ecx+68h]
    lea esi, [esi+5A0h]
    mov ecx, 8
.copy:
    mov eax, [esi]
    mov [edi], eax
    add esi, 8
    add edi, 4
    dec ecx
    jnz .copy
    popad
    jmp [_g_original_resistance_confirm]

; Both versions have the caster in EDI and the target timer in ECX.
; Preserve the original setter's three stack arguments (field, phase, value).
global _LuanshenGaugeHook
extern _CancelLuanshenReady
extern _g_original_luanshen_gauge
_LuanshenGaugeHook:
    pushad
    push dword [esp+32+8]
    push ecx
    push edi
    call _CancelLuanshenReady
    add esp, 12
    popad
    jmp [_g_original_luanshen_gauge]

global _SummonCastHook
_SummonCastHook:
    pushfd
    pushad
    push esi
    call _FinishCastSummon
    add esp, 4
    popad
    popfd
    jmp [_g_original_summon_cast]

_BattleItemResultHook:
    ; The menu moved the selected stack to the front. Its former slot now
    ; contains the preceding item. Use the ID captured before the move.
    mov eax, [ebp+5F0h]
    jmp [_g_original_item_result]

_BattleItemSearchHook:
    ; Skip only the all-bag debit for a player item command. The animation
    ; at 42036C consumes one from the category carried in the command.
    cmp dword [esi+850h], 1
    jne .native
    cmp dword [esi+0CF0h], 7
    jne .native
    cmp dword [esi+0DDCh], 5
    ja .native
    add esp, 4                      ; discard the pending item ID argument
    mov eax, CASTLE_BATTLE_ITEM_SEARCH_CONTINUE
    jmp eax
.native:
    jmp [_g_original_item_search]

_InnRecoveryHook:
    ; Only the inn's own exit button sets 2. Loading a save sets 1.
    ; Detour before the register restores, outside the loop back edge at 413A6C.
    cmp byte [esp+13h], 1
    jne .native
    pop edi
    pop ebp
    mov eax, CASTLE_INN_CLOSE_ADDRESS
    jmp eax
.native:
    jmp [_g_original_inn_recovery]

%define THUNDER_SPELL_ID 418

_BattleSpellRollHook:
    ; Remember the actual roll, including evasion, in the padding after the
    ; hit byte of this target's 80-byte result. Zero damage later clears [esi].
    cmp dword [edi], THUNDER_SPELL_ID
    jne .native
    mov [esi+1], cl
.native:
    jmp [_g_original_spell_roll]

_BattleDamageTextHook:
    ; Five arguments are already pushed. Only change the Miss argument of
    ; the floating text call. The native hit byte also controls status effects.
    cmp byte [esp+0Ch], 1
    jne .native
    cmp byte [ebx-3], 1              ; EBX = result + 4
    jne .native
    mov ecx, [esp+28h]              ; actor at original ESP + 14h
    cmp dword [ecx+0DD0h], 0        ; items bypass the spell roll (422AD3)
    jge .native
    mov ecx, [ecx+848h]
    test ecx, ecx
    jz .native
    cmp dword [ecx], THUNDER_SPELL_ID
    jne .native
    mov byte [esp+0Ch], 0
.native:
    jmp [_g_original_damage_text]

_SpearResultHook:
    ; The game already calculated drain using damage capped at current HP.
    ; Restore raw HP damage for spears before cover reduction and the final cap.
    cmp byte [esi+48h], 1
    jne .done
    cmp dword [esi+4], 0
    jle .done
    cmp dword [edi+44h], 2
    je .done
    cmp dword [edi+44h], 3
    je .done
    mov ecx, [esp+20h]
    cmp ecx, [esi+4]
    jle .done
    mov [esi+4], ecx
.done:
    jmp [_g_original_spear_result]

_SurfaceFormatHook:
    pushad
    mov eax, [esp+18h]
    push eax
    call _ApplySurfaceFormat
    add esp, 4
    popad
    jmp [_g_original_surface_format]

_RendererWidthHook:
    pushad
    call _ApplyWidescreenRendererWidth
    popad
    jmp [_g_original_renderer_width]

_MapRenderHook:
    pushad
    push ecx
    call _MarkMapFrame
    add esp, 4
    popad
    jmp [_g_original_map_render]

_MapBackdropCaptureHook:
    pushfd
    pushad
    push esi
    call _CaptureCurrentMapBackdrop
    add esp, 4
    popad
    popfd
    jmp [_g_original_map_backdrop_capture]

_EncounterBattleCaptureHook:
    call _HoldBattleEntry
    call AdjustBattleCaptureArguments
    jmp [_g_original_encounter_battle_capture]

_ScriptBattleCaptureHook:
    call _HoldBattleEntry
    call AdjustBattleCaptureArguments
    jmp [_g_original_script_battle_capture]

_ScreenshotCaptureHook:
    call AdjustBattleCaptureArguments
    jmp [_g_original_screenshot_capture]

AdjustBattleCaptureArguments:
    ; The detour replaces the CALL, so the native arguments are directly
    ; below the return address from this helper's CALL.
    lea eax, [esp+4]    ; source stride in pixels
    lea edx, [esp+10h]  ; source x
    push edx
    push eax
    call _AdjustBattleCapture
    add esp, 8
    ret

_DialogTextNameHook:
    add dword [esp+0Ch], 70h
    jmp [_g_original_dialog_name]

_DialogTextBodyHook:
    add dword [esp+0Ch], 70h
    jmp [_g_original_dialog_body]

; Both glyph loops decrement a clipped count before checking for zero.
%macro guarded_glyph 1
    cmp dword [esp+4], 0
    jle .glyph_invalid
    cmp dword [esp+8], 0
    jle .glyph_invalid
    mov eax, [esp+1Ch]
    cmp eax, [esp+10h]
    jae .glyph_invalid
    mov eax, [esp+20h]
    cmp eax, [esp+14h]
    jae .glyph_invalid
    jmp [%1]
.glyph_invalid:
    xor eax, eax
    ret
%endmacro

_GlyphBlitHook:
    guarded_glyph _g_original_glyph_blit

_ColorGlyphBlitHook:
    guarded_glyph _g_original_color_glyph_blit

_FullscreenModeHook:
    ; Replace only the SetDisplayMode call. The renderer descriptor stays
    ; at the logical resolution and the game checks the HRESULT in eax.
    push dword [esi]
    call _SetFullscreenMode
    add esp, 4
    mov edx, CASTLE_FULLSCREEN_MODE_CONTINUE_ADDRESS
    jmp edx

_BinkPresentCallHook:
    ; MH_CreateHook replaces this call site with JMP, so [esp] is the
    ; original argument and there is no synthetic return address.
    push esi
    mov esi, ecx
    push dword [esp+4]
    mov eax, CASTLE_BINK_UNLOCK_FUNCTION_ADDRESS
    call eax
    push 1                  ; Bink frame
    push esi
    call _PresentFrame
    add esp, 8
    pop esi
    add esp, 4
    mov eax, CASTLE_BINK_PRESENT_CONTINUE_ADDRESS
    jmp eax

_ShutdownScenePopHook:
    ; The teardown loop needs one request per pending scene. The normal
    ; game tick is already stopped and cannot issue the next request.
    mov eax, CASTLE_REQUEST_SCENE_POP_ADDRESS
    call eax
    jmp [_g_original_shutdown_scene_pop]

_FullscreenVblankHook:
    pushad
    mov eax, [esp+4]    ; saved esi (renderer)
    mov eax, [eax]      ; IDirectDraw interface
    test eax, eax
    jz .vblank_done
    mov ecx, [eax]      ; vtable
    push 0              ; hEvent = NULL
    push 1              ; dwFlags = DDWAITVB_BLOCKBEGIN
    push eax            ; this
    call [ecx+58h]      ; WaitForVerticalBlank
.vblank_done:
    popad
    jmp [_g_original_fullscreen_vblank]

_ExperienceGainHook:
    push ecx
    mov ecx, ebx
    imul ecx, [_g_experience_multiplier]
    add eax, ecx
    pop ecx
    mov [edi+24h], eax
    mov eax, CASTLE_EXPERIENCE_GAIN_CONTINUE_ADDRESS
    jmp eax

_ExperienceDisplayHook:
    mov ecx, [CASTLE_EXPERIENCE_DISPLAY_COLOR_ADDRESS]
    mov eax, ebx
    imul eax, [_g_experience_multiplier]
    push eax
    mov eax, CASTLE_EXPERIENCE_DISPLAY_CONTINUE_ADDRESS
    jmp eax

_MoneyGainHook:
    mov edx, [ecx+5DD8h]
    push eax
    imul eax, [_g_money_multiplier]
    add edx, eax
    pop eax
    mov eax, CASTLE_MONEY_GAIN_CONTINUE_ADDRESS
    jmp eax

_MoneyDisplayHook:
    mov ecx, [eax]
    mov edx, [eax+8]
    push ecx
    mov eax, ebp
    imul eax, [_g_money_multiplier]
    push eax
    push edx
    lea eax, [esp+1BCh]
    mov edx, CASTLE_MONEY_DISPLAY_CONTINUE_ADDRESS
    jmp edx

_EncounterInitialHook:
    pushad
    push ebx
    call _ApplyEncounterInitialRate
    add esp, 4
    popad
    jmp [_g_original_encounter_initial]

_EncounterRegenerationHook:
    pushad
    call _ApplyEncounterThresholdRate
    popad
    cmp byte [CASTLE_ENCOUNTER_MAP_SPECIAL_FLAG_ADDRESS], 0
    jne .encounter_regeneration_return
    push CASTLE_ENCOUNTER_REGENERATION_SKIP_ADDRESS
    ret
.encounter_regeneration_return:
    push CASTLE_ENCOUNTER_REGENERATION_RETURN_ADDRESS
    ret

_FramePacingTimerSetupHook:
    pushad
    push ecx
    call _PrepareFrameTimer
    add esp, 4
    popad
    jmp [_g_original_timer_setup]

extern _BeginMenuInput
_GameLogicTickHook:
    pushad
    call _ShouldRunGameLogic
    test eax, eax
    jz .game_logic_tick_skip
    call _BeginMenuInput
    popad
    jmp [_g_original_game_logic_tick]
.game_logic_tick_skip:
    popad
    ret

section .rdata
; Let the list read both arrows before the shared button hook checks the page.
global _PollPageArrow
_PollPageArrow:
    times 2 nop

; Only these two writes stop the clock when a spell or item starts.
global _KeepBattleClock
_KeepBattleClock:
    times 7 nop

; A skipped prompt stays invisible. Poll its one-shot answer instead.
global _UseAnswerReady
_UseAnswerReady:
    cmp dword [ecx+0x590], byte -1
    nop

; Static replacements for the save/load menu. Four rows per page.
global _SavePageInput, _SavePageButton, _SaveSlotX, _SaveSlotDigits
_SavePageInput:
    mov ecx, 25
    nop
_SavePageButton:
    mov edx, 25
    nop
_SaveSlotX:
    push dword 540 - 17         ; room for one more numeral inside the frame
_SaveSlotDigits:
    mov dword [eax+0x38], 3
