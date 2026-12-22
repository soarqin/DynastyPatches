; Read-only x86 patch templates for both launcher architectures.
BITS 32
%ifidn __OUTPUT_FORMAT__, win32
    %pragma output gprefix _
%endif
section .rdata

; Keep the original rand() call. Maximum rolls match the five-in-one patch.
%macro fixed_roll 2-3
global %1
%1:
    cdq
    mov edx, %2
%if %0 == 3
    push byte 0                  ; first attribute index after MP growth
%endif
    nop
    nop
%endmacro

fixed_roll MaxLoot, 1
fixed_roll MaxHpGrowth, 2
fixed_roll MinHpGrowth, 0
fixed_roll MaxMpGrowth, 2, push_index
fixed_roll MinMpGrowth, 0, push_index

global MaxStatGrowth, MinStatGrowth
MaxStatGrowth:
    lea eax, [esi + edi - 1]
    times 2 nop
MinStatGrowth:
    mov eax, edi
    times 4 nop
