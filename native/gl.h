// OpenGL ES 3.0, loaded at runtime through SDL so that the program links to no GL library and
// uses whatever driver the device has. Call gl.DrawArrays(...) instead of glDrawArrays(...).
#pragma once
#include <GLES3/gl3.h>

#define GL_FUNCTIONS(X) \
  X(ActiveTexture) X(AttachShader) X(BindBuffer) X(BindBufferBase) X(BindFramebuffer) X(BindRenderbuffer) \
  X(BindTexture) X(BindVertexArray) X(BlendFunc) X(BlendFuncSeparate) X(BlitFramebuffer) X(BufferData) \
  X(BufferSubData) X(CheckFramebufferStatus) X(Clear) X(ClearColor) X(CompileShader) X(CreateProgram) \
  X(CreateShader) X(DeleteBuffers) X(DeleteFramebuffers) X(DeleteRenderbuffers) X(DeleteShader) X(DeleteTextures) \
  X(DeleteVertexArrays) X(DepthFunc) X(DepthMask) X(Disable) X(DrawArrays) X(DrawArraysInstanced) X(Enable) \
  X(EnableVertexAttribArray) X(Finish) X(FramebufferRenderbuffer) X(FramebufferTexture2D) X(FrontFace) \
  X(GenBuffers) X(GenFramebuffers) X(GenRenderbuffers) X(GenTextures) X(GenVertexArrays) X(GenerateMipmap) \
  X(GetError) X(GetIntegerv) X(GetInternalformativ) X(GetProgramInfoLog) X(GetProgramiv) X(GetShaderInfoLog) \
  X(GetShaderiv) X(GetString) X(GetUniformBlockIndex) X(GetUniformLocation) X(InvalidateFramebuffer) \
  X(LinkProgram) X(PixelStorei) X(PolygonOffset) X(ReadPixels) X(RenderbufferStorageMultisample) X(ShaderSource) \
  X(TexParameteri) X(TexStorage2D) X(TexSubImage2D) X(Uniform1i) X(Uniform3f) X(Uniform4f) X(Uniform4fv) \
  X(UniformBlockBinding) X(UniformMatrix4fv) X(UseProgram) X(VertexAttribDivisor) X(VertexAttribPointer) X(Viewport)

typedef struct {
#define X(n) __typeof__(gl##n) *n;
  GL_FUNCTIONS(X)
#undef X
} GL;
extern GL gl;

int gl_load(void);                       // 0 if the driver lacks something; needs a current context
int gl_has(const char *extension);
void fail(const char *format, ...) __attribute__((format(printf, 1, 2), noreturn));   // main.c
