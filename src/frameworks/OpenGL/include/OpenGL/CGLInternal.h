#ifndef _CGL_INTERNAL_H_
#define _CGL_INTERNAL_H_

#include <stdint.h>
#include <OpenGL/OpenGL.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFNotificationCenter.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *CGLWindowRef;

CGL_EXPORT CGLError CGLRegisterNativeDisplay(void *native_display);
// platform is an EGL platform enum; native_display must match that platform.
CGL_EXPORT CGLError CGLRegisterNativeDisplayForPlatform(void *native_display, unsigned int platform);

CGL_EXPORT CGLWindowRef CGLGetWindow(void *native_window);
CGL_EXPORT CGLWindowRef CGLGetWindowForContext(CGLContextObj context, void *native_window);
// A window surface with an alpha channel on the registered display, for a
// native window created with the given visual (an X11 visual ID). A visual_id
// of 0 accepts any alpha-capable configuration.
CGL_EXPORT CGLWindowRef CGLGetWindowWithAlpha(void *native_window, unsigned long visual_id);
CGL_EXPORT void CGLDestroyWindow(CGLWindowRef window);

// Posted to CoreFoundation's local notification center, on the swapping
// thread, after CGLFlushDrawable has swapped a surface made by CGLGetWindow*.
// The object is the native_window the surface was made for. A window-system
// backend that has to do work after a swap (a Wayland subsurface commit)
// observes it, so that a client that swaps through CGL directly, not through
// AppKit, is presented too.
#define kCGLWindowDidSwapNotification CFSTR("CGLWindowDidSwapNotification")
// Posted once, before the first swap of the CGL window of the native window.
#define kCGLWindowWillFirstSwapNotification CFSTR("CGLWindowWillFirstSwapNotification")

// Gives the window of a surface a new size with resize (wl_egl_window_resize): at once, or, while another thread than the
// caller draws the surface, after that thread's next swap.
CGL_EXPORT void _CGLResizeWindowSurface(void *native_window, int width, int height,
    void (*resize)(void *native_window, int width, int height, int dx, int dy));

// A swap changes the state of the native window's surface in several requests to the window system (a Wayland surface gets
// its buffer attached and is then committed). A backend that changes the same surface does that between these two calls, so
// that its requests do not come between those of a swap on another thread. The first call waits until the swap that is under
// way is over, but no longer than the given time, and returns 0 when it is not; the second call is then not made. A swap
// that comes meanwhile waits for the second call, so nothing is waited for between the two.
CGL_EXPORT int _CGLBeginWindowSurfaceChange(void *native_window, unsigned milliseconds);
CGL_EXPORT void _CGLEndWindowSurfaceChange(void *native_window);
// The size of the buffer that the last swap attached to a Wayland window's surface; 0 when CGL knows of none.
CGL_EXPORT int _CGLGetWindowBufferSize(void *native_window, int *width, int *height);

// Refresh rate of the output the context presents on, in millihertz (the unit
// wl_output reports). A Wayland context keeps its swap interval in software
// and paces swaps to this rate; 0 selects the 60 Hz default. No effect on
// contexts of other platforms.
CGL_EXPORT CGLError CGLSetDrawableRefreshRate(CGLContextObj context, uint32_t millihertz);

// How many frames ago the back buffer of the context, which is current, held what is on the screen: 1 is the last frame.
// 0 when its pixels are undefined or nothing is known about them; then all of it has to be drawn. The size is that of
// the drawable now (0 when it is not a window's). A driver may report an age for a buffer that lost its pixels because
// the window changed size, so an age only counts while the size stays the same.
CGL_EXPORT GLint _CGLGetBackBufferAge(CGLContextObj context, GLint *width, GLint *height);
// CGLFlushDrawable for a frame that differs from the last one only inside damage: x, y from the bottom, width and
// height in pixels of the drawable, or NULL for all of it. The rest of the back buffer has to be drawn too. It is a
// hint, which the window system may use to update less.
CGL_EXPORT CGLError _CGLFlushDrawableWithDamage(CGLContextObj context, const GLint *damage);

// A context that can be made current on the window: one created with the
// display and configuration of the window's surface.
CGL_EXPORT CGLError CGLCreateContextForWindow(CGLWindowRef window, CGLContextObj *result);
CGL_EXPORT CGLError CGLContextMakeCurrentAndAttachToWindow(CGLContextObj context, CGLWindowRef window);
CGLError CGLSetSurface(CGLContextObj gl, CGSConnectionID cid, CGSWindowID wid, CGSSurfaceID sid);
// The window server connection, window and surface ids of the context's drawable; zeros when
// it has none. NULL output pointers are skipped. Private in macOS, but real applications use it
// together with CGSGetSurfaceBounds() and CGSGetWindowBounds().
CGLError CGLGetSurface(CGLContextObj gl, CGSConnectionID *cid, CGSWindowID *wid, CGSSurfaceID *sid);
// Whether the contexts share objects (textures, buffers, shaders, ...): 1 or 0, and 0 when either is NULL. Private in macOS.
CGL_EXPORT int CGLAreContextsShared(CGLContextObj a, CGLContextObj b);

// Copies level 0 of the texture last specified from ioSurface with
// CGLTexImageIOSurface2D back into the surface plane, in that call's format
// and type. The surface's seed changes, as after any write.
CGL_EXPORT CGLError CGLReadbackIOSurface(IOSurfaceRef ioSurface);
// The texture bound to target in context becomes an image of the color buffer of the window or view that source draws
// to, as glTexImage2D with the target, the internal format (GL_RGB or GL_RGBA, or their sized forms) and the size of
// the drawable. What glTexImage2D rejects is its GL error and nothing is textured. aglSurfaceTexture is built on it.
// kCGLBadDrawable when source does not draw to a window or view (a pixel buffer, an off-screen buffer, full screen).
CGL_EXPORT CGLError _CGLSetViewport(CGLContextObj context, GLsizei width, GLsizei height);
// CGLSetFullScreenOnDisplay, also in the ppc slice, where that function is not API (it is Mac OS X 10.6's): AGL
// attaches a context to the display it captured.
CGL_EXPORT CGLError _CGLSetFullScreenOnDisplay(CGLContextObj context, GLuint displayMask);
CGL_EXPORT CGLError _CGLTexImageDrawable(CGLContextObj context, GLenum target, GLenum internalFormat, CGLContextObj source);
CGLContextObj CGWindowContextCreate(CGSConnectionID cid, CGSWindowID wid, CFDictionaryRef options);

#ifdef __cplusplus
}
#endif

#endif /* _CGL_INTERNAL_H_ */
