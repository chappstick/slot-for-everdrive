.arm
.global _start
_start: b go
.space 156
.ascii "TESTGAME    "
.ascii CODE
.ascii "01"
.byte 0x96
.space 13
.space 64
go: ldr sp,=0x03007f00
 ldr r0,=game_main
 bx r0
.ltorg
