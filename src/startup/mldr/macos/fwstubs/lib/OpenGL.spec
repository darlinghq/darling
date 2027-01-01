# OpenGL: link-only. The names are the CGL calls of AppKit's NSOpenGL classes (lib/OpenGL.names) and the gl functions of CoreGraphics' CGLPixelSurface. Every function ends the program with its name.
library OpenGL
install /System/Library/Frameworks/OpenGL.framework/Versions/A/OpenGL
version 1.0.0 1.0.0
rule data ^k[A-Z]
claim ^(CGL|gl[A-Z])
