.section .text
.align 2
.extern sdk_aux_lfo_evaluate
.global sdk_aux_lfo_resolve
.type sdk_aux_lfo_resolve, STT_FUNC
sdk_aux_lfo_resolve:
    /* A tagged live word is published only for a selected, owned source. */
    R3 = [P2 + 228];
    R3 >>= 20;
    R0 = 0x4af (Z);
    CC = R3 == R0;
    IF CC JUMP 1f;
    P1.L = 0xf348;
    P1.H = 0x8d50;
    JUMP (P1);
1:
    LINK 20;
    [SP] = R7;
    [SP + 4] = R1;
    [SP + 8] = R5;
    [SP + 12] = R6;
    SP += -12;
    P1.L = 0xf348;
    P1.H = 0x8d50;
    CALL (P1);
    SP += 12;
    [SP + 16] = R0;
    R0 = SP;
    SP += -12;
    CALL sdk_aux_lfo_evaluate;
    SP += 12;
    R5 = [SP + 8];
    R6 = [SP + 12];
    R0 = [SP + 16];
    UNLINK;
    RTS;
.size sdk_aux_lfo_resolve, .-sdk_aux_lfo_resolve

/* Stock's shifted AUX controller dispatches M4 (key 9) to its own handled
 * return. Like the adjacent SDK Shift+M1 case, the stock method has LINK 12
 * and no saved registers. Return handled even on unrelated tracks. */
.extern sdk_aux_lfo_shift_m4
.global sdk_aux_lfo_shift_m4_hook
.type sdk_aux_lfo_shift_m4_hook, STT_FUNC
sdk_aux_lfo_shift_m4_hook:
    LINK 0;
    SP += -12;
    CALL sdk_aux_lfo_shift_m4;
    SP += 12;
    UNLINK;
    UNLINK;
    R0 = 1;
    RTS;
.size sdk_aux_lfo_shift_m4_hook, .-sdk_aux_lfo_shift_m4_hook
