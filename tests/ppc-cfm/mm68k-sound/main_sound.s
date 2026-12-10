# PowerPC main of the Sound Manager trap test (tests/ppc-cfm/mm68k-sound/make_sound_fixture.c): makes a routine descriptor for the 68K
# routine (NewRoutineDescriptor, the 68K ISA), calls it with 1 (start the sound), waits two seconds with Delay(120) while the Sound Manager calls the
# 68K double-back routine from its own thread, calls it with 2 (check the sound and stop it) and returns what the checks found: 0 when
# the routine returned 1018, else its result (0 from the first call is not an error).
	mflr 0
	stw 0, 8(1)
	stwu 1, -64(1)
	stw 31, 60(1)
	stw 30, 56(1)
	mr 31, 2
	lwz 3, 28(2)
	li 4, 1009
	li 5, 0
	lwz 12, 16(2)
	stw 2, 20(1)
	lwz 0, 0(12)
	lwz 2, 4(12)
	mtctr 0
	bctrl
	lwz 2, 20(1)
	mr 30, 3
	mr 3, 30
	li 4, 1009
	li 5, 1
	li 6, 0
	lwz 12, 20(2)
	stw 2, 20(1)
	lwz 0, 0(12)
	lwz 2, 4(12)
	mtctr 0
	bctrl
	lwz 2, 20(1)
	cmpwi 3, 0
	bne out
	li 3, 120
	addi 4, 1, 24
	lwz 12, 24(2)
	stw 2, 20(1)
	lwz 0, 0(12)
	lwz 2, 4(12)
	mtctr 0
	bctrl
	lwz 2, 20(1)
	mr 3, 30
	li 4, 1009
	li 5, 2
	li 6, 0
	lwz 12, 20(2)
	stw 2, 20(1)
	lwz 0, 0(12)
	lwz 2, 4(12)
	mtctr 0
	bctrl
	lwz 2, 20(1)
	cmpwi 3, 1018
	bne out
	li 3, 0
out:
	lwz 30, 56(1)
	lwz 31, 60(1)
	addi 1, 1, 64
	lwz 0, 8(1)
	mtlr 0
	blr
