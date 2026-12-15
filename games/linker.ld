/* Games collection: six caves in UserImg, unreferenced by stock firmware.
 *   G0 0x88ED8000..0x88EDC000  hooks (must stay at +0x00 / +0x20), hub core, action, sokoban
 *   G1 0x88ED6200..0x88ED8000  tail of the EPUB cave
 *   G2 0x88EE2500..0x88EE3900  tail of the PDF cave (0x88EE3900..0x88EE4000 reserved)
 *   G3 0x88EDD100..0x88EE0000  additional cave
 *   G4 0x88F5A000..0x88F5D200  zero cave (stop before stray byte at 0x88F5D271)
 *   G5 0x88F62600..0x88F63F00  zero cave (before data table at 0x88F64000) */
ENTRY(GamesMenuHook)
MEMORY {
    G0 (rx) : ORIGIN = 0x88ED8000, LENGTH = 0x4000
    G1 (rx) : ORIGIN = 0x88ED6200, LENGTH = 0x1E00
    G2 (rx) : ORIGIN = 0x88EE2500, LENGTH = 0x1400
    G3 (rx) : ORIGIN = 0x88EDD100, LENGTH = 0x2F00
    G4 (rx) : ORIGIN = 0x88F5A000, LENGTH = 0x3200
    G5 (rx) : ORIGIN = 0x88F62600, LENGTH = 0x1900
}
SECTIONS {
    .text : {
        KEEP(*(.text.entry))
        *hub.o(.text* .rodata*)
        *g_action.o(.text* .rodata*)
        *g_soko.o(.text* .rodata*)
        *g_chess.o(.text* .rodata*)
    } > G0
    .text1 : {
        *g_puzzle.o(.text* .rodata*)
    } > G1
    .text2 : {
        *g_board.o(.text* .rodata*)
        *libgcc.a:*(.text* .rodata*)
    } > G2
    .text3 : {
        *ui.o(.text* .rodata*)
        *mcumax_port.o(.text* .rodata*)
    } > G3
    .text4 : {
        *g_sudoku.o(.text* .rodata*)
        *g_snake.o(.text* .rodata*)
        *hub_x.o(.text* .rodata*)
    } > G4
    .text5 : {
        *g_memory.o(.text* .rodata*)
        *g_race.o(.text* .rodata*)
        *(.text* .rodata*)
    } > G5
    .data : { *(.data*) } > G0
    .bss  : { *(.bss*) *(COMMON) } > G0
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.ARM.attributes) }
}
ASSERT(GamesMenuHook == 0x88ED8000, "menu hook must be at cave +0x00")
ASSERT(GamesLabelHook == 0x88ED8020, "label hook must be at cave +0x20")
ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "no writable sections allowed")
