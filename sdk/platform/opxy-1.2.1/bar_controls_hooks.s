/* Original BAR controller entries. Each gateway replays eight overwritten
 * bytes. P0 is caller-saved and is not read by either continuation. */
.section .text
.align 2
.global sdk_bar_stock_press
.type sdk_bar_stock_press, STT_FUNC
sdk_bar_stock_press:
    LINK 0;
    [--SP] = (R7:6, P5:4);
    P4 = R1;
    P0.H = 0x8c08; P0.L = 0x4264;
    JUMP (P0);
.size sdk_bar_stock_press, .-sdk_bar_stock_press

.global sdk_bar_stock_shift_press
.type sdk_bar_stock_shift_press, STT_FUNC
sdk_bar_stock_shift_press:
    P1 = R1;
    LINK 0;
    [--SP] = (R7:7, P5:5);
    P0.H = 0x8c08; P0.L = 0x44b4;
    JUMP (P0);
.size sdk_bar_stock_shift_press, .-sdk_bar_stock_shift_press

/* Replay the 1.2.1 deserializer's eight entry bytes before forwarding. */
.global sdk_bar_dense_stock_load
.type sdk_bar_dense_stock_load, STT_FUNC
sdk_bar_dense_stock_load:
    LINK 32;
    [--SP] = (R7:4, P5:3);
    R2 = FP;
    P0.H = 0x8d59; P0.L = 0x9b18;
    JUMP (P0);
.size sdk_bar_dense_stock_load, .-sdk_bar_dense_stock_load
