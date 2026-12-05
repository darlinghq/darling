#ifndef _OPENGL_H_
#define _OPENGL_H_

#ifdef __APPLE__ // __DARLING__
// As on macOS, the OpenGL types without the OpenGL API, which is in gl.h.
#include <OpenGL/gltypes.h>
#else
#include <GL/gl.h>
#endif

#include <OpenGL/CGLTypes.h>
#include <OpenGL/CGLIOSurface.h>
#include <OpenGL/CGLDevice.h>

#ifdef __cplusplus
extern "C" {
#endif

CGL_EXPORT CGLError CGLCreateContext(CGLPixelFormatObj pixelFormat, CGLContextObj share, CGLContextObj *result);

CGL_EXPORT CGLContextObj CGLRetainContext(CGLContextObj context);
CGL_EXPORT void CGLReleaseContext(CGLContextObj context);
CGL_EXPORT GLuint CGLGetContextRetainCount(CGLContextObj context);

CGL_EXPORT CGLError CGLDestroyContext(CGLContextObj context);

CGL_EXPORT CGLError CGLLockContext(CGLContextObj context);
CGL_EXPORT CGLError CGLUnlockContext(CGLContextObj context);

CGL_EXPORT CGLError CGLSetCurrentContext(CGLContextObj ctx);
CGL_EXPORT CGLError CGLSetFullScreen(CGLContextObj ctx);
CGL_EXPORT CGLError CGLSetFullScreenOnDisplay(CGLContextObj ctx, GLuint display_mask);
CGL_EXPORT CGLContextObj CGLGetCurrentContext(void);
CGL_EXPORT CGLError CGLGetVirtualScreen(CGLContextObj ctx, GLint *screen);
CGL_EXPORT CGLError CGLSetVirtualScreen(CGLContextObj ctx, GLint screen);
CGL_EXPORT CGLPixelFormatObj CGLGetPixelFormat(CGLContextObj context);
CGL_EXPORT void CGLGetVersion(GLint *majorvers, GLint *minorvers);
CGL_EXPORT CGLError CGLSetOption(CGLGlobalOption pname, GLint param);
CGL_EXPORT CGLError CGLGetOption(CGLGlobalOption pname, GLint *param);

CGL_EXPORT CGLError CGLEnable(CGLContextObj ctx, CGLContextEnable pname);
CGL_EXPORT CGLError CGLDisable(CGLContextObj ctx, CGLContextEnable pname);
CGL_EXPORT CGLError CGLIsEnabled(CGLContextObj ctx, CGLContextEnable pname, GLint *enable);
CGL_EXPORT const char *CGLErrorString(CGLError error);

CGL_EXPORT CGLError CGLSetParameter(CGLContextObj context, CGLContextParameter parameter, const GLint *value);
CGL_EXPORT CGLError CGLGetParameter(CGLContextObj context, CGLContextParameter parameter, GLint *value);
CGL_EXPORT void CGLEnable(CGLContextObj ctx, CGLContextParameter param);
CGL_EXPORT void CGLDisable(CGLContextObj ctx, CGLContextParameter param);
CGL_EXPORT CGLError CGLFlushDrawable(CGLContextObj context);

CGL_EXPORT CGLError CGLChoosePixelFormat(const CGLPixelFormatAttribute *attributes, CGLPixelFormatObj *pixelFormatp, GLint *numberOfScreensp);
CGL_EXPORT CGLError CGLClearDrawable(CGLContextObj ctx);
CGL_EXPORT CGLError CGLUpdateContext(CGLContextObj ctx);
CGL_EXPORT CGLPixelFormatObj CGLRetainPixelFormat(CGLPixelFormatObj pixelFormat);
CGL_EXPORT void CGLReleasePixelFormat(CGLPixelFormatObj pixelFormat);
CGL_EXPORT CGLError CGLDestroyPixelFormat(CGLPixelFormatObj pixelFormat);
CGL_EXPORT GLuint CGLGetPixelFormatRetainCount(CGLPixelFormatObj pixelFormat);
CGL_EXPORT CGLError CGLDescribePixelFormat(CGLPixelFormatObj pixelFormat, GLint screenNumber, CGLPixelFormatAttribute attribute, GLint *valuep);

CGL_EXPORT CGLError CGLQueryRendererInfo(GLuint display_mask, CGLRendererInfoObj *rend, GLint *nrend);
CGL_EXPORT CGLError CGLDestroyRendererInfo(CGLRendererInfoObj rend);
CGL_EXPORT CGLError CGLDescribeRenderer(CGLRendererInfoObj rend, GLint rend_num, CGLRendererProperty prop, GLint *value);

CGL_EXPORT CGLError CGLCreatePBuffer(GLsizei width, GLsizei height, GLenum target, GLenum internalFormat, GLint maxDetail, CGLPBufferObj *pbuffer);
CGL_EXPORT CGLError CGLDescribePBuffer(CGLPBufferObj pbuffer, GLsizei *width, GLsizei *height, GLenum *target, GLenum *internalFormat, GLint *mipmap);
CGL_EXPORT CGLPBufferObj CGLRetainPBuffer(CGLPBufferObj pbuffer);
CGL_EXPORT void CGLReleasePBuffer(CGLPBufferObj pbuffer);
CGL_EXPORT GLuint CGLGetPBufferRetainCount(CGLPBufferObj pbuffer);
CGL_EXPORT CGLError CGLDestroyPBuffer(CGLPBufferObj pbuffer);
CGL_EXPORT CGLError CGLGetPBuffer(CGLContextObj context, CGLPBufferObj *pbuffer, GLenum *face, GLint *level, GLint *screen);
CGL_EXPORT CGLError CGLSetPBuffer(CGLContextObj context, CGLPBufferObj pbuffer, GLenum face, GLint level, GLint screen);
CGL_EXPORT CGLError CGLTexImagePBuffer(CGLContextObj context, CGLPBufferObj pbuffer, GLenum sourceBuffer);

CGL_EXPORT CGLError CGLSetOffScreen(CGLContextObj ctx, GLsizei width, GLsizei height, GLint rowbytes, void *baseaddr);
CGL_EXPORT CGLError CGLGetOffScreen(CGLContextObj ctx, GLsizei *width, GLsizei *height, GLint *rowbytes, void **baseaddr);
CGL_EXPORT CGLError CGLCopyContext(CGLContextObj src, CGLContextObj dst, GLbitfield mask);

#ifdef __cplusplus
}
#endif

#endif /* _OPENGL_H_ */
