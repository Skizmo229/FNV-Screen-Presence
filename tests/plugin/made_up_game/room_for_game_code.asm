; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Screen Presence contributors
;
; Room for the game's code from 0x401000 to 0x499000: see game_memory.cpp. The linker sorts the parts of the code by the
; names of their segments, so this one comes first, and the code of the test program begins behind it. The compiler has
; no way to say that in C++.
.386
.model flat, c

room SEGMENT PARA FLAT PUBLIC ALIAS(".text$00") 'CODE'
PUBLIC g_roomForGameCode
g_roomForGameCode LABEL BYTE
	db 98000h dup(0CCh)
room ENDS

END
