| CODE 0: A5 world sizes and a jump table of one entry
	.text
	.long 40, 256, 8, 32
	.word 0
	move.w #1,-(sp)
	.word 0xA9F0
