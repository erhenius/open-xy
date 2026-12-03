.include "sdk/platform/opxy-1.2.1/hook.inc"
.section .text
.align 2
/* Stock emitter, immediately before its twelve-argument note-on. Pass P5,
 * the exact tone's pitch-byte pointer, as a thirteenth argument. FP+8 is
 * the original caller SP. All nine original stack arguments are replayed. */
.global sdk_hprobe_emit_hook
.type sdk_hprobe_emit_hook, STT_FUNC
sdk_hprobe_emit_hook:
    LINK 52;
    R3 = [FP + 20];
    [SP + 12] = R3;
    R3 = [FP + 24];
    [SP + 16] = R3;
    R3 = [FP + 28];
    [SP + 20] = R3;
    R3 = [FP + 32];
    [SP + 24] = R3;
    R3 = [FP + 36];
    [SP + 28] = R3;
    R3 = [FP + 40];
    [SP + 32] = R3;
    R3 = [FP + 44];
    [SP + 36] = R3;
    R3 = [FP + 48];
    [SP + 40] = R3;
    R3 = [FP + 52];
    [SP + 44] = R3;
    [SP + 48] = P5;
    CALL sdk_hprobe_emit;
    UNLINK;
    RTS;
.size sdk_hprobe_emit_hook, .-sdk_hprobe_emit_hook

/* This write commits the pending velocity on both stock reuse branches. */
.global sdk_hprobe_pending_hook
.type sdk_hprobe_pending_hook, STT_FUNC
sdk_hprobe_pending_hook:
    HOOK_SAVE
    R0 = P5;
    R1 = R5;
    CALL sdk_hprobe_pending;
    HOOK_RESTORE
    B[P5 + 0x64] = R6;
    RTS;
.size sdk_hprobe_pending_hook, .-sdk_hprobe_pending_hook
