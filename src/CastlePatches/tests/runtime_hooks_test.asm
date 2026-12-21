%include "runtime_hooks.asm"

section .text
global _TestSpellRoll
global _TestDamageText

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
