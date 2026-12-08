#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_x11_thunks.h"
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct emu_dlsym32_sig g_gl_sigs[] = {
	{ "glAccum", "v:uf" }, { "glActiveTexture", "v:u" }, { "glActiveTextureARB", "v:u" },
	{ "glAlphaFunc", "v:uf" }, { "glAreTexturesResident", "b:ipp" }, { "glArrayElement", "v:i" },
	{ "glAttachObjectARB", "v:uu" }, { "glAttachShader", "v:uu" }, { "glBegin", "v:u" },
	{ "glBeginConditionalRender", "v:uu" },
	{ "glBeginQuery", "v:uu" },
	{ "glBeginQueryARB", "v:uu" },
	{ "glBeginTransformFeedback", "v:u" },
	{ "glBeginTransformFeedbackEXT", "v:u" },
	{ "glBindAttribLocation", "v:uup" },
	{ "glBindAttribLocationARB", "v:uup" }, { "glBindBuffer", "v:uu" }, { "glBindBufferARB", "v:uu" },
	{ "glBindBufferBase", "v:uuu" },
	{ "glBindBufferBaseEXT", "v:uuu" },
	{ "glBindBufferRange", "v:uuuLL" },
	{ "glBindBufferRangeEXT", "v:uuuLL" },
	{ "glBindFragDataLocation", "v:uup" },
	{ "glBindFragDataLocationEXT", "v:uup" },
	{ "glBindFragDataLocationIndexed", "v:uuup" },
	{ "glBindFramebuffer", "v:uu" }, { "glBindFramebufferEXT", "v:uu" },
	{ "glBindProgramARB", "v:uu" },
	{ "glBindRenderbuffer", "v:uu" },
	{ "glBindRenderbufferEXT", "v:uu" }, { "glBindSampler", "v:uu" }, { "glBindTexture", "v:uu" },
	{ "glBindVertexArray", "v:u" }, { "glBitmap", "v:iiffffp" }, { "glBlendColor", "v:ffff" },
	{ "glBlendColorEXT", "v:ffff" },
	{ "glBlendEquation", "v:u" },
	{ "glBlendEquationEXT", "v:u" },
	{ "glBlendEquationSeparate", "v:uu" }, { "glBlendEquationSeparateEXT", "v:uu" },
	{ "glBlendFunc", "v:uu" }, { "glBlendFuncSeparate", "v:uuuu" }, { "glBlendFuncSeparateEXT", "v:uuuu" },
	{ "glBlitFramebuffer", "v:iiiiiiiiuu" },
	{ "glBlitFramebufferEXT", "v:iiiiiiiiuu" },
	{ "glBufferData", "v:uLpu" }, { "glBufferDataARB", "v:uLpu" },
	{ "glBufferSubData", "v:uLLp" }, { "glBufferSubDataARB", "v:uLLp" }, { "glCallList", "v:u" },
	{ "glCallLists", "v:iup" }, { "glCheckFramebufferStatus", "u:u" }, { "glCheckFramebufferStatusEXT", "u:u" },
	{ "glClampColor", "v:uu" },
	{ "glClampColorARB", "v:uu" },
	{ "glClear", "v:u" }, { "glClearAccum", "v:ffff" },
	{ "glClearBufferfi", "v:uifi" }, { "glClearBufferfv", "v:uip" }, { "glClearBufferiv", "v:uip" },
	{ "glClearBufferuiv", "v:uip" }, { "glClearColor", "v:ffff" }, { "glClearDepth", "v:d" },
	{ "glClearIndex", "v:f" }, { "glClearStencil", "v:i" }, { "glClientActiveTexture", "v:u" },
	{ "glClientActiveTextureARB", "v:u" }, { "glClipPlane", "v:up" }, { "glColor3bv", "v:p" },
	{ "glColor3d", "v:ddd" }, { "glColor3dv", "v:p" }, { "glColor3f", "v:fff" },
	{ "glColor3fv", "v:p" }, { "glColor3i", "v:iii" }, { "glColor3iv", "v:p" },
	{ "glColor3sv", "v:p" }, { "glColor3ub", "v:bbb" }, { "glColor3ubv", "v:p" },
	{ "glColor3ui", "v:uuu" }, { "glColor3uiv", "v:p" }, { "glColor3usv", "v:p" },
	{ "glColor4bv", "v:p" }, { "glColor4d", "v:dddd" }, { "glColor4dv", "v:p" },
	{ "glColor4f", "v:ffff" }, { "glColor4fv", "v:p" }, { "glColor4i", "v:iiii" },
	{ "glColor4iv", "v:p" }, { "glColor4sv", "v:p" }, { "glColor4ub", "v:bbbb" },
	{ "glColor4ubv", "v:p" }, { "glColor4ui", "v:uuuu" }, { "glColor4uiv", "v:p" },
	{ "glColor4usv", "v:p" }, { "glColorMask", "v:bbbb" }, { "glColorMaski", "v:ubbbb" },
	{ "glColorMaterial", "v:uu" }, { "glColorP3ui", "v:uu" }, { "glColorP3uiv", "v:up" },
	{ "glColorP4ui", "v:uu" }, { "glColorP4uiv", "v:up" }, { "glColorPointer", "v:iuip" },
	{ "glColorSubTable", "v:uiiuup" },
	{ "glColorSubTableEXT", "v:uiiuup" },
	{ "glColorTable", "v:uuiuup" },
	{ "glColorTableEXT", "v:uuiuup" },
	{ "glColorTableParameterfv", "v:uup" },
	{ "glColorTableParameteriv", "v:uup" }, { "glCompileShader", "v:u" }, { "glCompileShaderARB", "v:u" },
	{ "glCompressedTexImage1D", "v:uiuiiip" },
	{ "glCompressedTexImage1DARB", "v:uiuiiip" },
	{ "glCompressedTexImage2D", "v:uiuiiiip" },
	{ "glCompressedTexImage2DARB", "v:uiuiiiip" },
	{ "glCompressedTexImage3D", "v:uiuiiiiip" },
	{ "glCompressedTexImage3DARB", "v:uiuiiiiip" },
	{ "glCompressedTexSubImage1D", "v:uiiiuip" },
	{ "glCompressedTexSubImage1DARB", "v:uiiiuip" },
	{ "glCompressedTexSubImage2D", "v:uiiiiiuip" },
	{ "glCompressedTexSubImage2DARB", "v:uiiiiiuip" },
	{ "glCompressedTexSubImage3D", "v:uiiiiiiiuip" },
	{ "glCompressedTexSubImage3DARB", "v:uiiiiiiiuip" },
	{ "glConvolutionFilter1D", "v:uuiuup" },
	{ "glConvolutionFilter1DEXT", "v:uuiuup" },
	{ "glConvolutionFilter2D", "v:uuiiuup" },
	{ "glConvolutionFilter2DEXT", "v:uuiiuup" },
	{ "glConvolutionParameterf", "v:uuf" },
	{ "glConvolutionParameterfEXT", "v:uuf" },
	{ "glConvolutionParameterfv", "v:uup" },
	{ "glConvolutionParameterfvEXT", "v:uup" },
	{ "glConvolutionParameteri", "v:uui" },
	{ "glConvolutionParameteriEXT", "v:uui" },
	{ "glConvolutionParameteriv", "v:uup" },
	{ "glConvolutionParameterivEXT", "v:uup" },
	{ "glCopyBufferSubData", "v:uuLLL" },
	{ "glCopyColorSubTable", "v:uiiii" },
	{ "glCopyColorSubTableEXT", "v:uiiii" },
	{ "glCopyColorTable", "v:uuiii" }, { "glCopyConvolutionFilter1D", "v:uuiii" },
	{ "glCopyConvolutionFilter1DEXT", "v:uuiii" },
	{ "glCopyConvolutionFilter2D", "v:uuiiii" },
	{ "glCopyConvolutionFilter2DEXT", "v:uuiiii" },
	{ "glCopyPixels", "v:iiiiu" }, { "glCopyTexImage1D", "v:uiuiiii" },
	{ "glCopyTexImage2D", "v:uiuiiiii" }, { "glCopyTexSubImage1D", "v:uiiiii" }, { "glCopyTexSubImage2D", "v:uiiiiiii" },
	{ "glCopyTexSubImage3D", "v:uiiiiiiii" },
	{ "glCopyTexSubImage3DEXT", "v:uiiiiiiii" },
	{ "glCreateProgram", "u:" }, { "glCreateProgramObjectARB", "u:" },
	{ "glCreateShader", "u:u" },
	{ "glCreateShaderObjectARB", "u:u" }, { "glCullFace", "v:u" }, { "glDeleteBuffers", "v:ip" },
	{ "glDeleteBuffersARB", "v:ip" },
	{ "glDeleteFramebuffers", "v:ip" }, { "glDeleteFramebuffersEXT", "v:ip" }, { "glDeleteLists", "v:ui" },
	{ "glDeleteObjectARB", "v:u" }, { "glDeleteProgram", "v:u" },
	{ "glDeleteProgramsARB", "v:ip" },
	{ "glDeleteQueries", "v:ip" },
	{ "glDeleteQueriesARB", "v:ip" },
	{ "glDeleteRenderbuffers", "v:ip" },
	{ "glDeleteRenderbuffersEXT", "v:ip" }, { "glDeleteSamplers", "v:ip" }, { "glDeleteShader", "v:u" },
	{ "glDeleteTextures", "v:ip" }, { "glDeleteVertexArrays", "v:ip" }, { "glDepthFunc", "v:u" },
	{ "glDepthMask", "v:b" }, { "glDepthRange", "v:dd" }, { "glDetachObjectARB", "v:uu" },
	{ "glDetachShader", "v:uu" },
	{ "glDisable", "v:u" }, { "glDisableClientState", "v:u" }, { "glDisableVertexAttribArray", "v:u" },
	{ "glDisableVertexAttribArrayARB", "v:u" },
	{ "glDisablei", "v:uu" }, { "glDrawArrays", "v:uii" }, { "glDrawArraysInstanced", "v:uiii" },
	{ "glDrawArraysInstancedARB", "v:uiii" },
	{ "glDrawArraysInstancedEXT", "v:uiii" },
	{ "glDrawBuffer", "v:u" }, { "glDrawBuffers", "v:ip" },
	{ "glDrawBuffersARB", "v:ip" },
	{ "glDrawElements", "v:uiup" },
	{ "glDrawElementsBaseVertex", "v:uiupi" }, { "glDrawElementsInstanced", "v:uiupi" },
	{ "glDrawElementsInstancedARB", "v:uiupi" },
	{ "glDrawElementsInstancedBaseVertex", "v:uiupii" },
	{ "glDrawElementsInstancedEXT", "v:uiupi" },
	{ "glDrawPixels", "v:iiuup" }, { "glDrawRangeElements", "v:uuuiup" }, { "glDrawRangeElementsBaseVertex", "v:uuuiupi" },
	{ "glDrawRangeElementsEXT", "v:uuuiup" },
	{ "glEdgeFlag", "v:b" }, { "glEdgeFlagPointer", "v:ip" }, { "glEdgeFlagv", "v:p" },
	{ "glEnable", "v:u" }, { "glEnableClientState", "v:u" }, { "glEnableVertexAttribArray", "v:u" },
	{ "glEnableVertexAttribArrayARB", "v:u" },
	{ "glEnablei", "v:uu" }, { "glEnd", "v:" }, { "glEndConditionalRender", "v:" },
	{ "glEndList", "v:" }, { "glEndQuery", "v:u" },
	{ "glEndQueryARB", "v:u" },
	{ "glEndTransformFeedback", "v:" },
	{ "glEndTransformFeedbackEXT", "v:" },
	{ "glEvalCoord1d", "v:d" }, { "glEvalCoord1dv", "v:p" }, { "glEvalCoord1f", "v:f" },
	{ "glEvalCoord1fv", "v:p" }, { "glEvalCoord2d", "v:dd" }, { "glEvalCoord2dv", "v:p" },
	{ "glEvalCoord2f", "v:ff" }, { "glEvalCoord2fv", "v:p" }, { "glEvalMesh1", "v:uii" },
	{ "glEvalMesh2", "v:uiiii" }, { "glEvalPoint1", "v:i" }, { "glEvalPoint2", "v:ii" },
	{ "glFeedbackBuffer", "v:iup" }, { "glFinish", "v:" }, { "glFlush", "v:" },
	{ "glFlushMappedBufferRange", "v:uLL" }, { "glFogCoordPointer", "v:uip" },
	{ "glFogCoordPointerEXT", "v:uip" },
	{ "glFogCoordd", "v:d" },
	{ "glFogCoorddEXT", "v:d" },
	{ "glFogCoorddv", "v:p" },
	{ "glFogCoorddvEXT", "v:p" },
	{ "glFogCoordf", "v:f" },
	{ "glFogCoordfEXT", "v:f" },
	{ "glFogCoordfv", "v:p" },
	{ "glFogCoordfvEXT", "v:p" },
	{ "glFogf", "v:uf" }, { "glFogfv", "v:up" }, { "glFogi", "v:ui" },
	{ "glFogiv", "v:up" }, { "glFramebufferRenderbuffer", "v:uuuu" }, { "glFramebufferRenderbufferEXT", "v:uuuu" },
	{ "glFramebufferTexture", "v:uuui" }, { "glFramebufferTexture1D", "v:uuuui" },
	{ "glFramebufferTexture1DEXT", "v:uuuui" },
	{ "glFramebufferTexture2D", "v:uuuui" },
	{ "glFramebufferTexture2DEXT", "v:uuuui" }, { "glFramebufferTexture3D", "v:uuuuii" },
	{ "glFramebufferTexture3DEXT", "v:uuuuii" },
	{ "glFramebufferTextureARB", "v:uuui" },
	{ "glFramebufferTextureEXT", "v:uuui" },
	{ "glFramebufferTextureLayer", "v:uuuii" },
	{ "glFramebufferTextureLayerARB", "v:uuuii" },
	{ "glFramebufferTextureLayerEXT", "v:uuuii" },
	{ "glFrontFace", "v:u" }, { "glFrustum", "v:dddddd" }, { "glGenBuffers", "v:ip" },
	{ "glGenBuffersARB", "v:ip" }, { "glGenFramebuffers", "v:ip" }, { "glGenFramebuffersEXT", "v:ip" },
	{ "glGenLists", "u:i" },
	{ "glGenProgramsARB", "v:ip" },
	{ "glGenQueries", "v:ip" },
	{ "glGenQueriesARB", "v:ip" },
	{ "glGenRenderbuffers", "v:ip" },
	{ "glGenRenderbuffersEXT", "v:ip" }, { "glGenSamplers", "v:ip" }, { "glGenTextures", "v:ip" },
	{ "glGenVertexArrays", "v:ip" }, { "glGenerateMipmap", "v:u" }, { "glGenerateMipmapEXT", "v:u" },
	{ "glGetActiveAttrib", "v:uuipppp" }, { "glGetActiveAttribARB", "v:uuipppp" }, { "glGetActiveUniform", "v:uuipppp" },
	{ "glGetActiveUniformARB", "v:uuipppp" }, { "glGetActiveUniformBlockName", "v:uuipp" },
	{ "glGetActiveUniformBlockiv", "v:uuup" }, { "glGetActiveUniformName", "v:uuipp" }, { "glGetActiveUniformsiv", "v:uipup" },
	{ "glGetAttachedObjectsARB", "v:uipp" }, { "glGetAttachedShaders", "v:uipp" }, { "glGetAttribLocation", "i:up" },
	{ "glGetAttribLocationARB", "i:up" }, { "glGetBooleani_v", "v:uup" },
	{ "glGetBooleanv", "v:up" }, { "glGetBufferParameteri64v", "v:uup" }, { "glGetBufferParameteriv", "v:uup" },
	{ "glGetBufferParameterivARB", "v:uup" }, { "glGetBufferSubData", "v:uLLp" }, { "glGetBufferSubDataARB", "v:uLLp" },
	{ "glGetClipPlane", "v:up" }, { "glGetColorTable", "v:uuup" },
	{ "glGetColorTableEXT", "v:uuup" },
	{ "glGetColorTableParameterfv", "v:uup" },
	{ "glGetColorTableParameterfvEXT", "v:uup" },
	{ "glGetColorTableParameteriv", "v:uup" },
	{ "glGetColorTableParameterivEXT", "v:uup" },
	{ "glGetCompressedTexImage", "v:uip" },
	{ "glGetCompressedTexImageARB", "v:uip" },
	{ "glGetConvolutionFilter", "v:uuup" },
	{ "glGetConvolutionFilterEXT", "v:uuup" },
	{ "glGetConvolutionParameterfv", "v:uup" },
	{ "glGetConvolutionParameterfvEXT", "v:uup" },
	{ "glGetConvolutionParameteriv", "v:uup" },
	{ "glGetConvolutionParameterivEXT", "v:uup" },
	{ "glGetDoublev", "v:up" },
	{ "glGetError", "u:" }, { "glGetFloatv", "v:up" }, { "glGetFragDataIndex", "i:up" },
	{ "glGetFragDataLocation", "i:up" },
	{ "glGetFragDataLocationEXT", "i:up" },
	{ "glGetFramebufferAttachmentParameteriv", "v:uuup" }, { "glGetFramebufferAttachmentParameterivEXT", "v:uuup" },
	{ "glGetHandleARB", "u:u" }, { "glGetHistogram", "v:ubuup" },
	{ "glGetHistogramEXT", "v:ubuup" },
	{ "glGetHistogramParameterfv", "v:uup" },
	{ "glGetHistogramParameterfvEXT", "v:uup" },
	{ "glGetHistogramParameteriv", "v:uup" },
	{ "glGetHistogramParameterivEXT", "v:uup" },
	{ "glGetInfoLogARB", "v:uipp" }, { "glGetInteger64i_v", "v:uup" }, { "glGetInteger64v", "v:up" },
	{ "glGetIntegeri_v", "v:uup" },
	{ "glGetIntegerv", "v:up" }, { "glGetLightfv", "v:uup" }, { "glGetLightiv", "v:uup" },
	{ "glGetMapdv", "v:uup" }, { "glGetMapfv", "v:uup" }, { "glGetMapiv", "v:uup" },
	{ "glGetMaterialfv", "v:uup" }, { "glGetMaterialiv", "v:uup" }, { "glGetMinmax", "v:ubuup" },
	{ "glGetMinmaxEXT", "v:ubuup" },
	{ "glGetMinmaxParameterfv", "v:uup" },
	{ "glGetMinmaxParameterfvEXT", "v:uup" },
	{ "glGetMinmaxParameteriv", "v:uup" },
	{ "glGetMinmaxParameterivEXT", "v:uup" },
	{ "glGetMultisamplefv", "v:uup" },
	{ "glGetObjectParameterfvARB", "v:uup" }, { "glGetObjectParameterivARB", "v:uup" }, { "glGetPixelMapfv", "v:up" },
	{ "glGetPixelMapuiv", "v:up" }, { "glGetPixelMapusv", "v:up" },
	{ "glGetPolygonStipple", "v:p" },
	{ "glGetProgramEnvParameterdvARB", "v:uup" },
	{ "glGetProgramEnvParameterfvARB", "v:uup" },
	{ "glGetProgramInfoLog", "v:uipp" },
	{ "glGetProgramLocalParameterdvARB", "v:uup" },
	{ "glGetProgramLocalParameterfvARB", "v:uup" },
	{ "glGetProgramStringARB", "v:uup" },
	{ "glGetProgramiv", "v:uup" },
	{ "glGetProgramivARB", "v:uup" },
	{ "glGetQueryObjecti64v", "v:uup" },
	{ "glGetQueryObjecti64vEXT", "v:uup" },
	{ "glGetQueryObjectiv", "v:uup" },
	{ "glGetQueryObjectivARB", "v:uup" },
	{ "glGetQueryObjectui64v", "v:uup" },
	{ "glGetQueryObjectui64vEXT", "v:uup" },
	{ "glGetQueryObjectuiv", "v:uup" },
	{ "glGetQueryObjectuivARB", "v:uup" },
	{ "glGetQueryiv", "v:uup" },
	{ "glGetQueryivARB", "v:uup" },
	{ "glGetRenderbufferParameteriv", "v:uup" },
	{ "glGetRenderbufferParameterivEXT", "v:uup" }, { "glGetSamplerParameterIiv", "v:uup" }, { "glGetSamplerParameterIuiv", "v:uup" },
	{ "glGetSamplerParameterfv", "v:uup" }, { "glGetSamplerParameteriv", "v:uup" }, { "glGetSeparableFilter", "v:uuuppp" },
	{ "glGetSeparableFilterEXT", "v:uuuppp" },
	{ "glGetShaderInfoLog", "v:uipp" }, { "glGetShaderSource", "v:uipp" }, { "glGetShaderSourceARB", "v:uipp" },
	{ "glGetShaderiv", "v:uup" },
	{ "glGetString", "S:u" }, { "glGetStringi", "S:uu" }, { "glGetTexEnvfv", "v:uup" },
	{ "glGetTexEnviv", "v:uup" }, { "glGetTexGendv", "v:uup" }, { "glGetTexGenfv", "v:uup" },
	{ "glGetTexGeniv", "v:uup" }, { "glGetTexImage", "v:uiuup" }, { "glGetTexLevelParameterfv", "v:uiup" },
	{ "glGetTexLevelParameteriv", "v:uiup" }, { "glGetTexParameterIiv", "v:uup" },
	{ "glGetTexParameterIivEXT", "v:uup" },
	{ "glGetTexParameterIuiv", "v:uup" },
	{ "glGetTexParameterIuivEXT", "v:uup" },
	{ "glGetTexParameterfv", "v:uup" }, { "glGetTexParameteriv", "v:uup" }, { "glGetTransformFeedbackVarying", "v:uuipppp" },
	{ "glGetTransformFeedbackVaryingEXT", "v:uuipppp" },
	{ "glGetUniformBlockIndex", "u:up" }, { "glGetUniformLocation", "i:up" }, { "glGetUniformLocationARB", "i:up" },
	{ "glGetUniformfv", "v:uip" },
	{ "glGetUniformfvARB", "v:uip" }, { "glGetUniformiv", "v:uip" }, { "glGetUniformivARB", "v:uip" },
	{ "glGetUniformuiv", "v:uip" },
	{ "glGetUniformuivEXT", "v:uip" },
	{ "glGetVertexAttribIiv", "v:uup" },
	{ "glGetVertexAttribIivEXT", "v:uup" },
	{ "glGetVertexAttribIuiv", "v:uup" },
	{ "glGetVertexAttribIuivEXT", "v:uup" },
	{ "glGetVertexAttribdv", "v:uup" },
	{ "glGetVertexAttribdvARB", "v:uup" },
	{ "glGetVertexAttribfv", "v:uup" },
	{ "glGetVertexAttribfvARB", "v:uup" },
	{ "glGetVertexAttribiv", "v:uup" },
	{ "glGetVertexAttribivARB", "v:uup" },
	{ "glHint", "v:uu" }, { "glHistogram", "v:uiub" },
	{ "glHistogramEXT", "v:uiub" },
	{ "glIndexMask", "v:u" }, { "glIndexPointer", "v:uip" }, { "glIndexd", "v:d" },
	{ "glIndexdv", "v:p" }, { "glIndexf", "v:f" }, { "glIndexfv", "v:p" },
	{ "glIndexi", "v:i" }, { "glIndexiv", "v:p" }, { "glIndexsv", "v:p" },
	{ "glIndexub", "v:b" }, { "glIndexubv", "v:p" }, { "glInitNames", "v:" },
	{ "glInterleavedArrays", "v:uip" }, { "glIsBuffer", "b:u" }, { "glIsBufferARB", "b:u" },
	{ "glIsEnabled", "b:u" }, { "glIsEnabledi", "b:uu" }, { "glIsFramebuffer", "b:u" },
	{ "glIsFramebufferEXT", "b:u" }, { "glIsList", "b:u" }, { "glIsProgram", "b:u" },
	{ "glIsProgramARB", "b:u" },
	{ "glIsQuery", "b:u" },
	{ "glIsQueryARB", "b:u" },
	{ "glIsRenderbuffer", "b:u" }, { "glIsRenderbufferEXT", "b:u" },
	{ "glIsSampler", "b:u" }, { "glIsShader", "b:u" }, { "glIsTexture", "b:u" },
	{ "glIsVertexArray", "b:u" }, { "glLightModelf", "v:uf" }, { "glLightModelfv", "v:up" },
	{ "glLightModeli", "v:ui" }, { "glLightModeliv", "v:up" }, { "glLightf", "v:uuf" },
	{ "glLightfv", "v:uup" }, { "glLighti", "v:uui" }, { "glLightiv", "v:uup" },
	{ "glLineWidth", "v:f" }, { "glLinkProgram", "v:u" }, { "glLinkProgramARB", "v:u" },
	{ "glListBase", "v:u" },
	{ "glLoadIdentity", "v:" }, { "glLoadMatrixd", "v:p" }, { "glLoadMatrixf", "v:p" },
	{ "glLoadName", "v:u" }, { "glLoadTransposeMatrixd", "v:p" },
	{ "glLoadTransposeMatrixdARB", "v:p" },
	{ "glLoadTransposeMatrixf", "v:p" },
	{ "glLoadTransposeMatrixfARB", "v:p" },
	{ "glLogicOp", "v:u" }, { "glMap1d", "v:uddiip" }, { "glMap1f", "v:uffiip" },
	{ "glMap2d", "v:uddiiddiip" }, { "glMap2f", "v:uffiiffiip" }, { "glMapBuffer", "p:uu" },
	{ "glMapBufferARB", "p:uu" }, { "glMapBufferRange", "p:uLLu" }, { "glMapGrid1d", "v:idd" },
	{ "glMapGrid1f", "v:iff" }, { "glMapGrid2d", "v:iddidd" }, { "glMapGrid2f", "v:iffiff" },
	{ "glMaterialf", "v:uuf" }, { "glMaterialfv", "v:uup" }, { "glMateriali", "v:uui" },
	{ "glMaterialiv", "v:uup" }, { "glMatrixMode", "v:u" }, { "glMinmax", "v:uub" },
	{ "glMinmaxEXT", "v:uub" },
	{ "glMultMatrixd", "v:p" }, { "glMultMatrixf", "v:p" }, { "glMultTransposeMatrixd", "v:p" },
	{ "glMultTransposeMatrixdARB", "v:p" },
	{ "glMultTransposeMatrixf", "v:p" },
	{ "glMultTransposeMatrixfARB", "v:p" },
	{ "glMultiDrawArrays", "v:uppi" },
	{ "glMultiDrawArraysEXT", "v:uppi" },
	{ "glMultiTexCoord1d", "v:ud" },
	{ "glMultiTexCoord1dARB", "v:ud" },
	{ "glMultiTexCoord1dv", "v:up" },
	{ "glMultiTexCoord1dvARB", "v:up" },
	{ "glMultiTexCoord1f", "v:uf" },
	{ "glMultiTexCoord1fARB", "v:uf" },
	{ "glMultiTexCoord1fv", "v:up" },
	{ "glMultiTexCoord1fvARB", "v:up" },
	{ "glMultiTexCoord1i", "v:ui" },
	{ "glMultiTexCoord1iARB", "v:ui" },
	{ "glMultiTexCoord1iv", "v:up" },
	{ "glMultiTexCoord1ivARB", "v:up" },
	{ "glMultiTexCoord1sv", "v:up" },
	{ "glMultiTexCoord1svARB", "v:up" },
	{ "glMultiTexCoord2d", "v:udd" },
	{ "glMultiTexCoord2dARB", "v:udd" },
	{ "glMultiTexCoord2dv", "v:up" },
	{ "glMultiTexCoord2dvARB", "v:up" },
	{ "glMultiTexCoord2f", "v:uff" },
	{ "glMultiTexCoord2fARB", "v:uff" },
	{ "glMultiTexCoord2fv", "v:up" },
	{ "glMultiTexCoord2fvARB", "v:up" },
	{ "glMultiTexCoord2i", "v:uii" },
	{ "glMultiTexCoord2iARB", "v:uii" },
	{ "glMultiTexCoord2iv", "v:up" },
	{ "glMultiTexCoord2ivARB", "v:up" },
	{ "glMultiTexCoord2sv", "v:up" },
	{ "glMultiTexCoord2svARB", "v:up" },
	{ "glMultiTexCoord3d", "v:uddd" },
	{ "glMultiTexCoord3dARB", "v:uddd" },
	{ "glMultiTexCoord3dv", "v:up" },
	{ "glMultiTexCoord3dvARB", "v:up" },
	{ "glMultiTexCoord3f", "v:ufff" },
	{ "glMultiTexCoord3fARB", "v:ufff" },
	{ "glMultiTexCoord3fv", "v:up" },
	{ "glMultiTexCoord3fvARB", "v:up" },
	{ "glMultiTexCoord3i", "v:uiii" },
	{ "glMultiTexCoord3iARB", "v:uiii" },
	{ "glMultiTexCoord3iv", "v:up" },
	{ "glMultiTexCoord3ivARB", "v:up" },
	{ "glMultiTexCoord3sv", "v:up" },
	{ "glMultiTexCoord3svARB", "v:up" },
	{ "glMultiTexCoord4d", "v:udddd" },
	{ "glMultiTexCoord4dARB", "v:udddd" },
	{ "glMultiTexCoord4dv", "v:up" },
	{ "glMultiTexCoord4dvARB", "v:up" },
	{ "glMultiTexCoord4f", "v:uffff" },
	{ "glMultiTexCoord4fARB", "v:uffff" },
	{ "glMultiTexCoord4fv", "v:up" },
	{ "glMultiTexCoord4fvARB", "v:up" },
	{ "glMultiTexCoord4i", "v:uiiii" },
	{ "glMultiTexCoord4iARB", "v:uiiii" },
	{ "glMultiTexCoord4iv", "v:up" },
	{ "glMultiTexCoord4ivARB", "v:up" },
	{ "glMultiTexCoord4sv", "v:up" },
	{ "glMultiTexCoord4svARB", "v:up" },
	{ "glMultiTexCoordP1ui", "v:uuu" }, { "glMultiTexCoordP1uiv", "v:uup" }, { "glMultiTexCoordP2ui", "v:uuu" },
	{ "glMultiTexCoordP2uiv", "v:uup" }, { "glMultiTexCoordP3ui", "v:uuu" }, { "glMultiTexCoordP3uiv", "v:uup" },
	{ "glMultiTexCoordP4ui", "v:uuu" }, { "glMultiTexCoordP4uiv", "v:uup" }, { "glNewList", "v:uu" },
	{ "glNormal3bv", "v:p" }, { "glNormal3d", "v:ddd" }, { "glNormal3dv", "v:p" },
	{ "glNormal3f", "v:fff" }, { "glNormal3fv", "v:p" }, { "glNormal3i", "v:iii" },
	{ "glNormal3iv", "v:p" }, { "glNormal3sv", "v:p" }, { "glNormalP3ui", "v:uu" },
	{ "glNormalP3uiv", "v:up" }, { "glNormalPointer", "v:uip" }, { "glOrtho", "v:dddddd" },
	{ "glPassThrough", "v:f" }, { "glPixelMapfv", "v:uip" }, { "glPixelMapuiv", "v:uip" },
	{ "glPixelMapusv", "v:uip" }, { "glPixelStoref", "v:uf" }, { "glPixelStorei", "v:ui" },
	{ "glPixelTransferf", "v:uf" }, { "glPixelTransferi", "v:ui" }, { "glPixelZoom", "v:ff" },
	{ "glPointParameterf", "v:uf" },
	{ "glPointParameterfARB", "v:uf" },
	{ "glPointParameterfEXT", "v:uf" },
	{ "glPointParameterfv", "v:up" },
	{ "glPointParameterfvARB", "v:up" },
	{ "glPointParameterfvEXT", "v:up" },
	{ "glPointParameteri", "v:ui" },
	{ "glPointParameteriv", "v:up" }, { "glPointSize", "v:f" }, { "glPolygonMode", "v:uu" },
	{ "glPolygonOffset", "v:ff" }, { "glPolygonStipple", "v:p" }, { "glPopAttrib", "v:" },
	{ "glPopClientAttrib", "v:" }, { "glPopMatrix", "v:" }, { "glPopName", "v:" },
	{ "glPrimitiveRestartIndex", "v:u" }, { "glPrioritizeTextures", "v:ipp" },
	{ "glProgramEnvParameter4dARB", "v:uudddd" },
	{ "glProgramEnvParameter4dvARB", "v:uup" },
	{ "glProgramEnvParameter4fARB", "v:uuffff" },
	{ "glProgramEnvParameter4fvARB", "v:uup" },
	{ "glProgramLocalParameter4dARB", "v:uudddd" },
	{ "glProgramLocalParameter4dvARB", "v:uup" },
	{ "glProgramLocalParameter4fARB", "v:uuffff" },
	{ "glProgramLocalParameter4fvARB", "v:uup" },
	{ "glProgramStringARB", "v:uuip" },
	{ "glProvokingVertex", "v:u" },
	{ "glProvokingVertexEXT", "v:u" },
	{ "glPushAttrib", "v:u" }, { "glPushClientAttrib", "v:u" }, { "glPushMatrix", "v:" },
	{ "glPushName", "v:u" }, { "glQueryCounter", "v:uu" }, { "glRasterPos2d", "v:dd" },
	{ "glRasterPos2dv", "v:p" }, { "glRasterPos2f", "v:ff" }, { "glRasterPos2fv", "v:p" },
	{ "glRasterPos2i", "v:ii" }, { "glRasterPos2iv", "v:p" }, { "glRasterPos2sv", "v:p" },
	{ "glRasterPos3d", "v:ddd" }, { "glRasterPos3dv", "v:p" }, { "glRasterPos3f", "v:fff" },
	{ "glRasterPos3fv", "v:p" }, { "glRasterPos3i", "v:iii" }, { "glRasterPos3iv", "v:p" },
	{ "glRasterPos3sv", "v:p" }, { "glRasterPos4d", "v:dddd" }, { "glRasterPos4dv", "v:p" },
	{ "glRasterPos4f", "v:ffff" }, { "glRasterPos4fv", "v:p" }, { "glRasterPos4i", "v:iiii" },
	{ "glRasterPos4iv", "v:p" }, { "glRasterPos4sv", "v:p" }, { "glReadBuffer", "v:u" },
	{ "glReadPixels", "v:iiiiuup" }, { "glRectd", "v:dddd" }, { "glRectdv", "v:pp" },
	{ "glRectf", "v:ffff" }, { "glRectfv", "v:pp" }, { "glRecti", "v:iiii" },
	{ "glRectiv", "v:pp" }, { "glRectsv", "v:pp" }, { "glRenderMode", "i:u" },
	{ "glRenderbufferStorage", "v:uuii" }, { "glRenderbufferStorageEXT", "v:uuii" }, { "glRenderbufferStorageMultisample", "v:uiuii" },
	{ "glRenderbufferStorageMultisampleEXT", "v:uiuii" },
	{ "glResetHistogram", "v:u" },
	{ "glResetHistogramEXT", "v:u" },
	{ "glResetMinmax", "v:u" },
	{ "glResetMinmaxEXT", "v:u" },
	{ "glRotated", "v:dddd" },
	{ "glRotatef", "v:ffff" }, { "glSampleCoverage", "v:fb" },
	{ "glSampleCoverageARB", "v:fb" },
	{ "glSampleMaski", "v:uu" },
	{ "glSamplerParameterIiv", "v:uup" }, { "glSamplerParameterIuiv", "v:uup" }, { "glSamplerParameterf", "v:uuf" },
	{ "glSamplerParameterfv", "v:uup" }, { "glSamplerParameteri", "v:uui" }, { "glSamplerParameteriv", "v:uup" },
	{ "glScaled", "v:ddd" }, { "glScalef", "v:fff" }, { "glScissor", "v:iiii" },
	{ "glSecondaryColor3bv", "v:p" },
	{ "glSecondaryColor3bvEXT", "v:p" },
	{ "glSecondaryColor3d", "v:ddd" },
	{ "glSecondaryColor3dEXT", "v:ddd" },
	{ "glSecondaryColor3dv", "v:p" },
	{ "glSecondaryColor3dvEXT", "v:p" },
	{ "glSecondaryColor3f", "v:fff" },
	{ "glSecondaryColor3fEXT", "v:fff" },
	{ "glSecondaryColor3fv", "v:p" },
	{ "glSecondaryColor3fvEXT", "v:p" },
	{ "glSecondaryColor3i", "v:iii" },
	{ "glSecondaryColor3iEXT", "v:iii" },
	{ "glSecondaryColor3iv", "v:p" },
	{ "glSecondaryColor3ivEXT", "v:p" },
	{ "glSecondaryColor3sv", "v:p" },
	{ "glSecondaryColor3svEXT", "v:p" },
	{ "glSecondaryColor3ub", "v:bbb" },
	{ "glSecondaryColor3ubEXT", "v:bbb" },
	{ "glSecondaryColor3ubv", "v:p" },
	{ "glSecondaryColor3ubvEXT", "v:p" },
	{ "glSecondaryColor3ui", "v:uuu" },
	{ "glSecondaryColor3uiEXT", "v:uuu" },
	{ "glSecondaryColor3uiv", "v:p" },
	{ "glSecondaryColor3uivEXT", "v:p" },
	{ "glSecondaryColor3usv", "v:p" },
	{ "glSecondaryColor3usvEXT", "v:p" },
	{ "glSecondaryColorP3ui", "v:uu" }, { "glSecondaryColorP3uiv", "v:up" },
	{ "glSecondaryColorPointer", "v:iuip" },
	{ "glSecondaryColorPointerEXT", "v:iuip" },
	{ "glSelectBuffer", "v:ip" }, { "glSeparableFilter2D", "v:uuiiuupp" },
	{ "glSeparableFilter2DEXT", "v:uuiiuupp" },
	{ "glShadeModel", "v:u" }, { "glStencilFunc", "v:uiu" }, { "glStencilFuncSeparate", "v:uuiu" },
	{ "glStencilMask", "v:u" }, { "glStencilMaskSeparate", "v:uu" }, { "glStencilOp", "v:uuu" },
	{ "glStencilOpSeparate", "v:uuuu" }, { "glTexBuffer", "v:uuu" },
	{ "glTexBufferARB", "v:uuu" },
	{ "glTexBufferEXT", "v:uuu" },
	{ "glTexCoord1d", "v:d" },
	{ "glTexCoord1dv", "v:p" }, { "glTexCoord1f", "v:f" }, { "glTexCoord1fv", "v:p" },
	{ "glTexCoord1i", "v:i" }, { "glTexCoord1iv", "v:p" }, { "glTexCoord1sv", "v:p" },
	{ "glTexCoord2d", "v:dd" }, { "glTexCoord2dv", "v:p" }, { "glTexCoord2f", "v:ff" },
	{ "glTexCoord2fv", "v:p" }, { "glTexCoord2i", "v:ii" }, { "glTexCoord2iv", "v:p" },
	{ "glTexCoord2sv", "v:p" }, { "glTexCoord3d", "v:ddd" }, { "glTexCoord3dv", "v:p" },
	{ "glTexCoord3f", "v:fff" }, { "glTexCoord3fv", "v:p" }, { "glTexCoord3i", "v:iii" },
	{ "glTexCoord3iv", "v:p" }, { "glTexCoord3sv", "v:p" }, { "glTexCoord4d", "v:dddd" },
	{ "glTexCoord4dv", "v:p" }, { "glTexCoord4f", "v:ffff" }, { "glTexCoord4fv", "v:p" },
	{ "glTexCoord4i", "v:iiii" }, { "glTexCoord4iv", "v:p" }, { "glTexCoord4sv", "v:p" },
	{ "glTexCoordP1ui", "v:uu" }, { "glTexCoordP1uiv", "v:up" }, { "glTexCoordP2ui", "v:uu" },
	{ "glTexCoordP2uiv", "v:up" }, { "glTexCoordP3ui", "v:uu" }, { "glTexCoordP3uiv", "v:up" },
	{ "glTexCoordP4ui", "v:uu" }, { "glTexCoordP4uiv", "v:up" }, { "glTexCoordPointer", "v:iuip" },
	{ "glTexEnvf", "v:uuf" }, { "glTexEnvfv", "v:uup" }, { "glTexEnvi", "v:uui" },
	{ "glTexEnviv", "v:uup" }, { "glTexGend", "v:uud" }, { "glTexGendv", "v:uup" },
	{ "glTexGenf", "v:uuf" }, { "glTexGenfv", "v:uup" }, { "glTexGeni", "v:uui" },
	{ "glTexGeniv", "v:uup" }, { "glTexImage1D", "v:uiiiiuup" }, { "glTexImage2D", "v:uiiiiiuup" },
	{ "glTexImage2DMultisample", "v:uiuiib" }, { "glTexImage3D", "v:uiiiiiiuup" }, { "glTexImage3DMultisample", "v:uiuiiib" },
	{ "glTexParameterIiv", "v:uup" },
	{ "glTexParameterIivEXT", "v:uup" },
	{ "glTexParameterIuiv", "v:uup" },
	{ "glTexParameterIuivEXT", "v:uup" },
	{ "glTexParameterf", "v:uuf" },
	{ "glTexParameterfv", "v:uup" }, { "glTexParameteri", "v:uui" }, { "glTexParameteriv", "v:uup" },
	{ "glTexSubImage1D", "v:uiiiuup" }, { "glTexSubImage2D", "v:uiiiiiuup" }, { "glTexSubImage3D", "v:uiiiiiiiuup" },
	{ "glTexSubImage3DEXT", "v:uiiiiiiiuup" },
	{ "glTranslated", "v:ddd" }, { "glTranslatef", "v:fff" }, { "glUniform1f", "v:if" },
	{ "glUniform1fARB", "v:if" }, { "glUniform1fv", "v:iip" }, { "glUniform1fvARB", "v:iip" },
	{ "glUniform1i", "v:ii" }, { "glUniform1iARB", "v:ii" }, { "glUniform1iv", "v:iip" },
	{ "glUniform1ivARB", "v:iip" }, { "glUniform1ui", "v:iu" },
	{ "glUniform1uiEXT", "v:iu" },
	{ "glUniform1uiv", "v:iip" },
	{ "glUniform1uivEXT", "v:iip" },
	{ "glUniform2f", "v:iff" },
	{ "glUniform2fARB", "v:iff" }, { "glUniform2fv", "v:iip" }, { "glUniform2fvARB", "v:iip" },
	{ "glUniform2i", "v:iii" }, { "glUniform2iARB", "v:iii" }, { "glUniform2iv", "v:iip" },
	{ "glUniform2ivARB", "v:iip" }, { "glUniform2ui", "v:iuu" },
	{ "glUniform2uiEXT", "v:iuu" },
	{ "glUniform2uiv", "v:iip" },
	{ "glUniform2uivEXT", "v:iip" },
	{ "glUniform3f", "v:ifff" },
	{ "glUniform3fARB", "v:ifff" }, { "glUniform3fv", "v:iip" }, { "glUniform3fvARB", "v:iip" },
	{ "glUniform3i", "v:iiii" }, { "glUniform3iARB", "v:iiii" }, { "glUniform3iv", "v:iip" },
	{ "glUniform3ivARB", "v:iip" }, { "glUniform3ui", "v:iuuu" },
	{ "glUniform3uiEXT", "v:iuuu" },
	{ "glUniform3uiv", "v:iip" },
	{ "glUniform3uivEXT", "v:iip" },
	{ "glUniform4f", "v:iffff" },
	{ "glUniform4fARB", "v:iffff" }, { "glUniform4fv", "v:iip" }, { "glUniform4fvARB", "v:iip" },
	{ "glUniform4i", "v:iiiii" }, { "glUniform4iARB", "v:iiiii" }, { "glUniform4iv", "v:iip" },
	{ "glUniform4ivARB", "v:iip" }, { "glUniform4ui", "v:iuuuu" },
	{ "glUniform4uiEXT", "v:iuuuu" },
	{ "glUniform4uiv", "v:iip" },
	{ "glUniform4uivEXT", "v:iip" },
	{ "glUniformBlockBinding", "v:uuu" },
	{ "glUniformMatrix2fv", "v:iibp" }, { "glUniformMatrix2fvARB", "v:iibp" }, { "glUniformMatrix2x3fv", "v:iibp" },
	{ "glUniformMatrix2x4fv", "v:iibp" },
	{ "glUniformMatrix3fv", "v:iibp" }, { "glUniformMatrix3fvARB", "v:iibp" }, { "glUniformMatrix3x2fv", "v:iibp" },
	{ "glUniformMatrix3x4fv", "v:iibp" },
	{ "glUniformMatrix4fv", "v:iibp" }, { "glUniformMatrix4fvARB", "v:iibp" }, { "glUniformMatrix4x2fv", "v:iibp" },
	{ "glUniformMatrix4x3fv", "v:iibp" },
	{ "glUnmapBuffer", "b:u" }, { "glUnmapBufferARB", "b:u" }, { "glUseProgram", "v:u" },
	{ "glUseProgramObjectARB", "v:u" }, { "glValidateProgram", "v:u" }, { "glValidateProgramARB", "v:u" },
	{ "glVertex2d", "v:dd" }, { "glVertex2dv", "v:p" },
	{ "glVertex2f", "v:ff" }, { "glVertex2fv", "v:p" }, { "glVertex2i", "v:ii" },
	{ "glVertex2iv", "v:p" }, { "glVertex2sv", "v:p" }, { "glVertex3d", "v:ddd" },
	{ "glVertex3dv", "v:p" }, { "glVertex3f", "v:fff" }, { "glVertex3fv", "v:p" },
	{ "glVertex3i", "v:iii" }, { "glVertex3iv", "v:p" }, { "glVertex3sv", "v:p" },
	{ "glVertex4d", "v:dddd" }, { "glVertex4dv", "v:p" }, { "glVertex4f", "v:ffff" },
	{ "glVertex4fv", "v:p" }, { "glVertex4i", "v:iiii" }, { "glVertex4iv", "v:p" },
	{ "glVertex4sv", "v:p" }, { "glVertexAttrib1d", "v:ud" },
	{ "glVertexAttrib1dARB", "v:ud" },
	{ "glVertexAttrib1dv", "v:up" },
	{ "glVertexAttrib1dvARB", "v:up" },
	{ "glVertexAttrib1f", "v:uf" },
	{ "glVertexAttrib1fARB", "v:uf" },
	{ "glVertexAttrib1fv", "v:up" },
	{ "glVertexAttrib1fvARB", "v:up" },
	{ "glVertexAttrib1sv", "v:up" },
	{ "glVertexAttrib1svARB", "v:up" },
	{ "glVertexAttrib2d", "v:udd" },
	{ "glVertexAttrib2dARB", "v:udd" },
	{ "glVertexAttrib2dv", "v:up" },
	{ "glVertexAttrib2dvARB", "v:up" },
	{ "glVertexAttrib2f", "v:uff" },
	{ "glVertexAttrib2fARB", "v:uff" },
	{ "glVertexAttrib2fv", "v:up" },
	{ "glVertexAttrib2fvARB", "v:up" },
	{ "glVertexAttrib2sv", "v:up" },
	{ "glVertexAttrib2svARB", "v:up" },
	{ "glVertexAttrib3d", "v:uddd" },
	{ "glVertexAttrib3dARB", "v:uddd" },
	{ "glVertexAttrib3dv", "v:up" },
	{ "glVertexAttrib3dvARB", "v:up" },
	{ "glVertexAttrib3f", "v:ufff" },
	{ "glVertexAttrib3fARB", "v:ufff" },
	{ "glVertexAttrib3fv", "v:up" },
	{ "glVertexAttrib3fvARB", "v:up" },
	{ "glVertexAttrib3sv", "v:up" },
	{ "glVertexAttrib3svARB", "v:up" },
	{ "glVertexAttrib4Nbv", "v:up" },
	{ "glVertexAttrib4NbvARB", "v:up" },
	{ "glVertexAttrib4Niv", "v:up" },
	{ "glVertexAttrib4NivARB", "v:up" },
	{ "glVertexAttrib4Nsv", "v:up" },
	{ "glVertexAttrib4NsvARB", "v:up" },
	{ "glVertexAttrib4Nub", "v:ubbbb" },
	{ "glVertexAttrib4NubARB", "v:ubbbb" },
	{ "glVertexAttrib4Nubv", "v:up" },
	{ "glVertexAttrib4NubvARB", "v:up" },
	{ "glVertexAttrib4Nuiv", "v:up" },
	{ "glVertexAttrib4NuivARB", "v:up" },
	{ "glVertexAttrib4Nusv", "v:up" },
	{ "glVertexAttrib4NusvARB", "v:up" },
	{ "glVertexAttrib4bv", "v:up" },
	{ "glVertexAttrib4bvARB", "v:up" },
	{ "glVertexAttrib4d", "v:udddd" },
	{ "glVertexAttrib4dARB", "v:udddd" },
	{ "glVertexAttrib4dv", "v:up" },
	{ "glVertexAttrib4dvARB", "v:up" },
	{ "glVertexAttrib4f", "v:uffff" },
	{ "glVertexAttrib4fARB", "v:uffff" },
	{ "glVertexAttrib4fv", "v:up" },
	{ "glVertexAttrib4fvARB", "v:up" },
	{ "glVertexAttrib4iv", "v:up" },
	{ "glVertexAttrib4ivARB", "v:up" },
	{ "glVertexAttrib4sv", "v:up" },
	{ "glVertexAttrib4svARB", "v:up" },
	{ "glVertexAttrib4ubv", "v:up" },
	{ "glVertexAttrib4ubvARB", "v:up" },
	{ "glVertexAttrib4uiv", "v:up" },
	{ "glVertexAttrib4uivARB", "v:up" },
	{ "glVertexAttrib4usv", "v:up" },
	{ "glVertexAttrib4usvARB", "v:up" },
	{ "glVertexAttribDivisor", "v:uu" },
	{ "glVertexAttribDivisorARB", "v:uu" },
	{ "glVertexAttribI1i", "v:ui" },
	{ "glVertexAttribI1iEXT", "v:ui" },
	{ "glVertexAttribI1iv", "v:up" },
	{ "glVertexAttribI1ivEXT", "v:up" },
	{ "glVertexAttribI1ui", "v:uu" },
	{ "glVertexAttribI1uiEXT", "v:uu" },
	{ "glVertexAttribI1uiv", "v:up" },
	{ "glVertexAttribI1uivEXT", "v:up" },
	{ "glVertexAttribI2i", "v:uii" },
	{ "glVertexAttribI2iEXT", "v:uii" },
	{ "glVertexAttribI2iv", "v:up" },
	{ "glVertexAttribI2ivEXT", "v:up" },
	{ "glVertexAttribI2ui", "v:uuu" },
	{ "glVertexAttribI2uiEXT", "v:uuu" },
	{ "glVertexAttribI2uiv", "v:up" },
	{ "glVertexAttribI2uivEXT", "v:up" },
	{ "glVertexAttribI3i", "v:uiii" },
	{ "glVertexAttribI3iEXT", "v:uiii" },
	{ "glVertexAttribI3iv", "v:up" },
	{ "glVertexAttribI3ivEXT", "v:up" },
	{ "glVertexAttribI3ui", "v:uuuu" },
	{ "glVertexAttribI3uiEXT", "v:uuuu" },
	{ "glVertexAttribI3uiv", "v:up" },
	{ "glVertexAttribI3uivEXT", "v:up" },
	{ "glVertexAttribI4bv", "v:up" },
	{ "glVertexAttribI4bvEXT", "v:up" },
	{ "glVertexAttribI4i", "v:uiiii" },
	{ "glVertexAttribI4iEXT", "v:uiiii" },
	{ "glVertexAttribI4iv", "v:up" },
	{ "glVertexAttribI4ivEXT", "v:up" },
	{ "glVertexAttribI4sv", "v:up" },
	{ "glVertexAttribI4svEXT", "v:up" },
	{ "glVertexAttribI4ubv", "v:up" },
	{ "glVertexAttribI4ubvEXT", "v:up" },
	{ "glVertexAttribI4ui", "v:uuuuu" },
	{ "glVertexAttribI4uiEXT", "v:uuuuu" },
	{ "glVertexAttribI4uiv", "v:up" },
	{ "glVertexAttribI4uivEXT", "v:up" },
	{ "glVertexAttribI4usv", "v:up" },
	{ "glVertexAttribI4usvEXT", "v:up" },
	{ "glVertexAttribIPointer", "v:uiuip" },
	{ "glVertexAttribIPointerEXT", "v:uiuip" },
	{ "glVertexAttribP1ui", "v:uubu" }, { "glVertexAttribP1uiv", "v:uubp" },
	{ "glVertexAttribP2ui", "v:uubu" }, { "glVertexAttribP2uiv", "v:uubp" }, { "glVertexAttribP3ui", "v:uubu" },
	{ "glVertexAttribP3uiv", "v:uubp" }, { "glVertexAttribP4ui", "v:uubu" }, { "glVertexAttribP4uiv", "v:uubp" },
	{ "glVertexAttribPointer", "v:uiubip" },
	{ "glVertexAttribPointerARB", "v:uiubip" },
	{ "glVertexP2ui", "v:uu" }, { "glVertexP2uiv", "v:up" },
	{ "glVertexP3ui", "v:uu" }, { "glVertexP3uiv", "v:up" }, { "glVertexP4ui", "v:uu" },
	{ "glVertexP4uiv", "v:up" }, { "glVertexPointer", "v:iuip" }, { "glViewport", "v:iiii" },
	{ "glWindowPos2d", "v:dd" },
	{ "glWindowPos2dARB", "v:dd" },
	{ "glWindowPos2dv", "v:p" },
	{ "glWindowPos2dvARB", "v:p" },
	{ "glWindowPos2f", "v:ff" },
	{ "glWindowPos2fARB", "v:ff" },
	{ "glWindowPos2fv", "v:p" },
	{ "glWindowPos2fvARB", "v:p" },
	{ "glWindowPos2i", "v:ii" },
	{ "glWindowPos2iARB", "v:ii" },
	{ "glWindowPos2iv", "v:p" },
	{ "glWindowPos2ivARB", "v:p" },
	{ "glWindowPos2sv", "v:p" },
	{ "glWindowPos2svARB", "v:p" },
	{ "glWindowPos3d", "v:ddd" },
	{ "glWindowPos3dARB", "v:ddd" },
	{ "glWindowPos3dv", "v:p" },
	{ "glWindowPos3dvARB", "v:p" },
	{ "glWindowPos3f", "v:fff" },
	{ "glWindowPos3fARB", "v:fff" },
	{ "glWindowPos3fv", "v:p" },
	{ "glWindowPos3fvARB", "v:p" },
	{ "glWindowPos3i", "v:iii" },
	{ "glWindowPos3iARB", "v:iii" },
	{ "glWindowPos3iv", "v:p" },
	{ "glWindowPos3ivARB", "v:p" },
	{ "glWindowPos3sv", "v:p" },
	{ "glWindowPos3svARB", "v:p" },
	{ "gluBuild1DMipmapLevels", "i:uiiuuiiip" },
	{ "gluBuild1DMipmaps", "i:uiiuup" }, { "gluBuild2DMipmapLevels", "i:uiiiuuiiip" }, { "gluBuild2DMipmaps", "i:uiiiuup" },
	{ "gluBuild3DMipmapLevels", "i:uiiiiuuiiip" }, { "gluBuild3DMipmaps", "i:uiiiiuup" }, { "gluCheckExtension", "b:pp" },
	{ "gluErrorString", "S:u" }, { "gluGetString", "S:u" }, { "gluLookAt", "v:ddddddddd" },
	{ "gluOrtho2D", "v:dddd" }, { "gluPerspective", "v:dddd" }, { "gluPickMatrix", "v:ddddp" },
	{ "gluProject", "i:dddpppppp" }, { "gluScaleImage", "i:uiiupiiup" }, { "gluUnProject", "i:dddpppppp" },
	{ "gluUnProject4", "i:ddddpppddpppp" },
};

static int cmp_gl_sig(const void* key, const void* elem)
{
	const struct emu_dlsym32_sig* s = elem;
	return strcmp((const char*)key, s->name);
}

const struct emu_dlsym32_sig* emu_dlsym32_gl_sigs(size_t* count)
{
	if (count)
		*count = sizeof(g_gl_sigs) / sizeof(g_gl_sigs[0]);
	return g_gl_sigs;
}

const char* emu_dlsym32_gl_lookup_sig(const char* name)
{
	if (!name || !name[0])
		return NULL;
	const struct emu_dlsym32_sig* hit = bsearch(
		name, g_gl_sigs, sizeof(g_gl_sigs) / sizeof(g_gl_sigs[0]), sizeof(g_gl_sigs[0]), cmp_gl_sig);
	return hit ? hit->sig : NULL;
}

// Thunks for GL entry points whose arguments hold arrays of pointers, or pointers to a pointer the library writes.
// A signature cannot describe them: the guest's elements are 4 bytes and the host's 8. The arrays are widened into a
// host copy before the call, and pointers the library returns are narrowed into the guest's slot after it.

static int gl_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

// A host copy of the guest's array of `n` 32-bit pointers at `addr` (NULL when addr is 0 or n is not positive, which
// the host function then reports as the GL error the specification gives). `small` serves short arrays; a longer one
// is malloc'd and the caller frees it when it is not `small`.
static int gl_widen_ptrs(uint32_t addr, int32_t n, void** small, size_t cap, void*** out)
{
	*out = NULL;
	if (addr == 0 || n <= 0)
		return 0;
	if ((uint64_t)addr + 4u * (uint64_t)n > EMU_GUEST32_TOP)
		return -EFAULT;
	void** host = (size_t)n <= cap ? small : malloc((size_t)n * sizeof(void*));
	if (host == NULL)
		return -ENOMEM;
	for (int32_t i = 0; i < n; i++) {
		uint32_t w;
		if (emu_copy_from_guest(&w, (const void*)(uintptr_t)(addr + 4u * (uint32_t)i), 4u) != 0) {
			if (host != small)
				free(host);
			return -EFAULT;
		}
		host[i] = (void*)(uintptr_t)w;
	}
	*out = host;
	return 0;
}

static void gl_free_ptrs(void** host, void** small)
{
	if (host != small)
		free(host);
}

// glShaderSource(shader, count, strings, lengths) and glShaderSourceARB.
// glTransformFeedbackVaryings(program, count, varyings, bufferMode) and the EXT form.
// glGetUniformIndices(program, count, names, indices).
// All take the array as their third argument, with its length in the second, and two plain 32-bit words around it.
static int thunk_gl_count_array(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[4];
	if (gl_args(st, a, 4) != 0)
		return -EFAULT;
	void* small[16];
	void** arr;
	const int rc = gl_widen_ptrs(a[2], (int32_t)a[1], small, 16, &arr);
	if (rc != 0)
		return rc;
	// The last argument is a pointer (lengths, indices) or an enum (bufferMode); both are 32-bit values the host takes
	// zero-extended.
	((void (*)(uint32_t, int32_t, void**, uintptr_t))host_fn)(a[0], (int32_t)a[1], arr, (uintptr_t)a[3]);
	gl_free_ptrs(arr, small);
	st->eax = 0;
	return 0;
}

// glMultiDrawElements(mode, count, type, indices, drawcount), its EXT form, and glMultiDrawElementsBaseVertex(mode,
// count, type, indices, drawcount, basevertex). The elements of `indices` are pointers to index data or offsets into
// the bound element array buffer; both widen by zero extension.
static int gl_multi_draw_elements(struct emu_i386_state* st, void* host_fn, bool base_vertex)
{
	uint32_t a[6];
	if (gl_args(st, a, base_vertex ? 6 : 5) != 0)
		return -EFAULT;
	void* small[16];
	void** arr;
	const int rc = gl_widen_ptrs(a[3], (int32_t)a[4], small, 16, &arr);
	if (rc != 0)
		return rc;
	const void* count = (const void*)(uintptr_t)a[1];
	if (base_vertex)
		((void (*)(uint32_t, const void*, uint32_t, void**, int32_t, const void*))host_fn)(
			a[0], count, a[2], arr, (int32_t)a[4], (const void*)(uintptr_t)a[5]);
	else
		((void (*)(uint32_t, const void*, uint32_t, void**, int32_t))host_fn)(a[0], count, a[2], arr, (int32_t)a[4]);
	gl_free_ptrs(arr, small);
	st->eax = 0;
	return 0;
}

static int thunk_gl_multi_draw_elements(struct emu_i386_state* st, void* host_fn)
{
	return gl_multi_draw_elements(st, host_fn, false);
}

static int thunk_gl_multi_draw_elements_base_vertex(struct emu_i386_state* st, void* host_fn)
{
	return gl_multi_draw_elements(st, host_fn, true);
}

// The pointer the library writes is one the guest gave it (an array pointer) or a buffer mapping. A value the guest
// cannot address is reported as NULL.
static int gl_store_ptr(uint32_t addr, const char* name, void* value)
{
	uint32_t w = (uint32_t)(uintptr_t)value;
	if ((uintptr_t)value >= EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] %s: the pointer %p is above 4 GiB; the guest gets NULL\n", name, value);
		w = 0;
	}
	return emu_copy_to_guest((void*)(uintptr_t)addr, &w, 4u) != 0 ? -EFAULT : 0;
}

// glGetPointerv(pname, params) and glGetPointervEXT.
static int thunk_gl_get_pointerv(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[2];
	if (gl_args(st, a, 2) != 0)
		return -EFAULT;
	void* value = NULL;
	((void (*)(uint32_t, void**))host_fn)(a[0], a[1] ? &value : NULL);
	st->eax = 0;
	return a[1] ? gl_store_ptr(a[1], "glGetPointerv", value) : 0;
}

// glGetVertexAttribPointerv(index, pname, pointer) with its ARB and NV forms, and glGetBufferPointerv(target, pname,
// params) with its ARB form.
static int thunk_gl_get_pointer3(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[3];
	if (gl_args(st, a, 3) != 0)
		return -EFAULT;
	void* value = NULL;
	((void (*)(uint32_t, uint32_t, void**))host_fn)(a[0], a[1], a[2] ? &value : NULL);
	st->eax = 0;
	return a[2] ? gl_store_ptr(a[2], "glGet*Pointerv", value) : 0;
}

// Sorted by name.
static const struct emu_dlsym32_thunk g_gl_thunks[] = {
	{ "glGetBufferPointerv", thunk_gl_get_pointer3, true },
	{ "glGetBufferPointervARB", thunk_gl_get_pointer3, true },
	{ "glGetPointerv", thunk_gl_get_pointerv, true },
	{ "glGetPointervEXT", thunk_gl_get_pointerv, true },
	{ "glGetUniformIndices", thunk_gl_count_array, true },
	{ "glGetVertexAttribPointerv", thunk_gl_get_pointer3, true },
	{ "glGetVertexAttribPointervARB", thunk_gl_get_pointer3, true },
	{ "glGetVertexAttribPointervNV", thunk_gl_get_pointer3, true },
	{ "glMultiDrawElements", thunk_gl_multi_draw_elements, true },
	{ "glMultiDrawElementsBaseVertex", thunk_gl_multi_draw_elements_base_vertex, true },
	{ "glMultiDrawElementsEXT", thunk_gl_multi_draw_elements, true },
	{ "glShaderSource", thunk_gl_count_array, true },
	{ "glShaderSourceARB", thunk_gl_count_array, true },
	{ "glTransformFeedbackVaryings", thunk_gl_count_array, true },
	{ "glTransformFeedbackVaryingsEXT", thunk_gl_count_array, true },
};

static int cmp_gl_thunk(const void* key, const void* elem)
{
	return strcmp((const char*)key, ((const struct emu_dlsym32_thunk*)elem)->name);
}

const struct emu_dlsym32_thunk* emu_dlsym32_gl_thunk_find(const char* name)
{
	// buffer mappings, for every guest (emu_dlsym32_gl_map.c)
	const struct emu_dlsym32_thunk* map = emu_dlsym32_gl_map_thunk_find(name);
	if (map)
		return map;
	// a big-endian guest's own (emu_dlsym32_gl_be.c), which convert what the pointer arguments point to
	const struct emu_dlsym32_thunk* be = emu_dlsym32_gl_be_thunk_find(name);
	if (be)
		return be;
	if (!name || !name[0])
		return NULL;
	return bsearch(name, g_gl_thunks, sizeof(g_gl_thunks) / sizeof(g_gl_thunks[0]), sizeof(g_gl_thunks[0]),
		cmp_gl_thunk);
}
