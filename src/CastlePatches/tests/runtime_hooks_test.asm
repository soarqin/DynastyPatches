%include "runtime_hooks.asm"

section .text
global _TestSpellRoll
global _TestDamageText
global _TestResistanceConfirm
global _TestModExperience
global _TestModGrowth
global _TestLootRoll
global _TestSummonCast
global _TestSwitchInput
global _TestSwitchCommand
global _TestSkillList

_TestSkillList:
    push esi
    mov esi, [esp+8]
    mov dword [_g_original_skill_list], .native
    jmp _BattleSkillListHook
.native:
    mov eax, esi
    pop esi
    ret

_TestSwitchInput:
    push esi
    mov esi, [esp+8]
    mov eax, [esp+12]
    mov dword [_g_original_switch_input], .native
    jmp _BattleSwitchInputHook
.native:
    add eax, 10                     ; also check EAX survives the detour
    pop esi
    ret
_TestSwitchCommand:
    mov eax, 8
    pop esi
    ret

_TestSummonCast:
    push esi
    mov esi, [esp+8]
    mov dword [_g_original_summon_cast], .resume
    jmp _SummonCastHook
.resume:
    pop esi
    ret

_TestResistanceConfirm:
    push esi
    push edi
    mov esi, [esp+12]
    mov edi, [esp+16]
    mov ecx, 350h
    mov dword [_g_original_resistance_confirm], .resume
    jmp _ResistanceConfirmHook
.resume:
    pop edi
    pop esi
    ret

_TestModExperience:
    mov eax, [esp+4]
    mov dword [_g_original_mod_experience], .resume
    jmp _ModExperienceGainHook
.resume:
    ret

_TestLootRoll:
    push esi
    mov esi, [esp+8]
    mov eax, [esp+12]
    mov dword [_g_original_loot_roll], .resume
    jmp _LootRollHook
.resume:
    pop esi
    ret

_TestModGrowth:
    mov eax, [esp+4]
    mov ecx, [esp+8]
    mov edx, [esp+12]
    mov dword [_g_original_mod_growth+eax*4], .resume
    jmp [.entry+eax*4]
.resume:
    mov eax, edx
    ret
.entry:
    dd _ModGrowthHpHook, _ModGrowthMpHook, _ModGrowthCustomHook, _ModGrowthTableHook

_TestSpellRoll:
    push esi
    push edi
    mov esi, [esp+12]
    mov edi, [esp+16]
    mov ecx, [esp+20]
    mov dword [_g_original_spell_roll], .resume
    jmp _BattleSpellRollHook
.resume:
    pop edi
    pop esi
    ret

_TestDamageText:
    push ebx
    mov ebx, [esp+8]
    add ebx, 4
    mov eax, [esp+12]
    mov edx, [esp+16]
    sub esp, 2Ch
    mov [esp+28h], eax              ; actor
    mov [esp+0Ch], edx              ; Miss argument
    mov dword [_g_original_damage_text], .resume
    jmp _BattleDamageTextHook
.resume:
    mov eax, [esp+0Ch]
    add esp, 2Ch
    pop ebx
    ret
