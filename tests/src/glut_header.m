// CFLAGS: -framework Foundation -framework GLUT
// Copyright (C) 2026 Lubos Dolezel
//
// Applications import <GLUT/glut.h>, the header of the C API of the GLUT framework.
#import <Foundation/Foundation.h>
#import <GLUT/glut.h>
#include <stdio.h>

int main(void) {
	// The declarations of the framework are available through it.
	printf("PASS GLUT/glut.h can be imported\n");
	return 0;
}
