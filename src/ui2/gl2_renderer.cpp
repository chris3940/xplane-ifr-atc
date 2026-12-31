// SPDX-License-Identifier: MIT
#include "gl2_renderer.hpp"

#if IBM
#include <windows.h>
#include <GL/gl.h>
#include <cstddef>
#elif APL
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#endif

#if IBM   // gl.h of Windows stops at OpenGL 1.1
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_RENDERBUFFER_BINDING 0x8CA7
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_STENCIL_ATTACHMENT 0x8D20
#define GL_DEPTH24_STENCIL8 0x88F0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#define GL_VERTEX_ARRAY_BINDING 0x85B5
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_TEXTURE0 0x84C0
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_FUNC_ADD 0x8006
#define GL_BGRA 0x80E1
#endif

namespace atc_ui2 {
namespace {
#if IBM
#define ATC_GL(ret, name, args) ret(APIENTRY* name) args = nullptr;
ATC_GL(void, glGenFramebuffers, (GLsizei, GLuint*))
ATC_GL(void, glDeleteFramebuffers, (GLsizei, const GLuint*))
ATC_GL(void, glBindFramebuffer, (GLenum, GLuint))
ATC_GL(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))
ATC_GL(GLenum, glCheckFramebufferStatus, (GLenum))
ATC_GL(void, glGenRenderbuffers, (GLsizei, GLuint*))
ATC_GL(void, glDeleteRenderbuffers, (GLsizei, const GLuint*))
ATC_GL(void, glBindRenderbuffer, (GLenum, GLuint))
ATC_GL(void, glRenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei))
ATC_GL(void, glFramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint))
ATC_GL(void, glUseProgram, (GLuint))
ATC_GL(void, glBindBuffer, (GLenum, GLuint))
ATC_GL(void, glBindVertexArray, (GLuint))
ATC_GL(void, glActiveTexture, (GLenum))
ATC_GL(void, glClientActiveTexture, (GLenum))
ATC_GL(void, glBlendEquation, (GLenum))
#undef ATC_GL
template <class F> bool get(F& f, const char* name) { return f || (f = reinterpret_cast<F>(reinterpret_cast<void*>(wglGetProcAddress(name)))); }
bool load() {
    static bool done = false, ok = false;
    if (done) return ok;
    done = true;
    ok = true;
#define ATC_GET(n) ok = get(n, #n) && ok;
    ATC_GET(glGenFramebuffers) ATC_GET(glDeleteFramebuffers) ATC_GET(glBindFramebuffer) ATC_GET(glFramebufferTexture2D) ATC_GET(glCheckFramebufferStatus)
    ATC_GET(glGenRenderbuffers) ATC_GET(glDeleteRenderbuffers) ATC_GET(glBindRenderbuffer) ATC_GET(glRenderbufferStorage) ATC_GET(glFramebufferRenderbuffer)
    ATC_GET(glUseProgram) ATC_GET(glBindBuffer) ATC_GET(glBindVertexArray) ATC_GET(glActiveTexture) ATC_GET(glClientActiveTexture) ATC_GET(glBlendEquation)
#undef ATC_GET
    return ok;
}
#else
bool load() { return true; }
#endif

struct View { Rml::Span<const Rml::Vertex> v; Rml::Span<const int> i; };   // RmlUi keeps the arrays alive until ReleaseGeometry()
}  // namespace

bool Gl2Renderer::make_target(int w, int h) {
    if (fbo_ && w == w_ && h == h_) { glBindFramebuffer(GL_FRAMEBUFFER, fbo_); return true; }
    destroy();
    GLint old_rb = 0; glGetIntegerv(GL_RENDERBUFFER_BINDING, &old_rb);
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenRenderbuffers(1, &stencil_);
    glBindRenderbuffer(GL_RENDERBUFFER, stencil_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)old_rb);
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, stencil_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, stencil_);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { error_ = "incomplete framebuffer"; return false; }
    w_ = w; h_ = h;
    return true;
}

void Gl2Renderer::destroy() {
    if (!load()) return;
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
    if (stencil_) glDeleteRenderbuffers(1, &stencil_);
    if (tex_) glDeleteTextures(1, &tex_);
    fbo_ = stencil_ = tex_ = 0; w_ = h_ = 0;
}

bool Gl2Renderer::begin(int w, int h) {
    if (!load()) { error_ = "OpenGL functions missing"; return false; }
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old_fbo_);
    glGetIntegerv(GL_CURRENT_PROGRAM, &old_program_);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &old_buffer_);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &old_active_);
#if !APL
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old_vao_);
    glBindVertexArray(0);
#endif
    glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &old_index_);
    glUseProgram(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE0); glClientActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glMatrixMode(GL_TEXTURE); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    if (!make_target(w, h)) { end(); return false; }
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_FALSE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glStencilMask(~0u); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);   // premultiplied colours
    glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_INDEX_ARRAY); glDisableClientState(GL_EDGE_FLAG_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glClearColor(0, 0, 0, 0); glClearStencil(0); glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    return true;
}

void Gl2Renderer::end() {
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_TEXTURE); glPopMatrix();
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)old_fbo_);
#if !APL
    glBindVertexArray((GLuint)old_vao_);
#endif
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)old_buffer_); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint)old_index_);
    glUseProgram((GLuint)old_program_);
    glPopClientAttrib();
    glPopAttrib();
    glActiveTexture((GLenum)old_active_);
}

Rml::CompiledGeometryHandle Gl2Renderer::CompileGeometry(Rml::Span<const Rml::Vertex> v, Rml::Span<const int> i) {
    return reinterpret_cast<Rml::CompiledGeometryHandle>(new View{v, i});
}
void Gl2Renderer::ReleaseGeometry(Rml::CompiledGeometryHandle g) { delete reinterpret_cast<View*>(g); }

void Gl2Renderer::RenderGeometry(Rml::CompiledGeometryHandle g, Rml::Vector2f t, Rml::TextureHandle texture) {
    const View& d = *reinterpret_cast<const View*>(g);
    glPushMatrix(); glTranslatef(t.x, t.y, 0);
    glVertexPointer(2, GL_FLOAT, sizeof(Rml::Vertex), &d.v[0].position);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Rml::Vertex), &d.v[0].colour);
    if (texture) {
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, (GLuint)texture);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY); glTexCoordPointer(2, GL_FLOAT, sizeof(Rml::Vertex), &d.v[0].tex_coord);
    } else {
        glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    }
    glDrawElements(GL_TRIANGLES, (GLsizei)d.i.size(), GL_UNSIGNED_INT, d.i.data());
    glPopMatrix();
}

Rml::TextureHandle Gl2Renderer::LoadTexture(Rml::Vector2i& size, const Rml::String& source) {
    std::vector<unsigned char> px;
    if (!picture || !picture(source, px, size.x, size.y) || px.size() != size_t(size.x) * size.y * 4) return {};
    return GenerateTexture({px.data(), px.size()}, size);
}
Rml::TextureHandle Gl2Renderer::GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i size) {
    GLint bound = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);   // may be called outside begin() / end()
    GLuint t = 0; glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, source.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
    return (Rml::TextureHandle)t;
}
void Gl2Renderer::ReleaseTexture(Rml::TextureHandle texture) { const GLuint t = (GLuint)texture; glDeleteTextures(1, &t); }

void Gl2Renderer::EnableScissorRegion(bool on) { if (on) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST); }
void Gl2Renderer::SetScissorRegion(Rml::Rectanglei r) { glScissor(r.Left(), h_ - r.Bottom(), r.Width(), r.Height()); }
void Gl2Renderer::EnableClipMask(bool on) { if (on) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST); }
void Gl2Renderer::RenderToClipMask(Rml::ClipMaskOperation op, Rml::CompiledGeometryHandle g, Rml::Vector2f t) {
    using Op = Rml::ClipMaskOperation;
    GLint ref = 0; glGetIntegerv(GL_STENCIL_REF, &ref);
    if (op != Op::Intersect) { glClear(GL_STENCIL_BUFFER_BIT); ref = op == Op::Set ? 1 : 0; } else ++ref;
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glStencilFunc(GL_ALWAYS, 1, ~0u); glStencilOp(GL_KEEP, GL_KEEP, op == Op::Intersect ? GL_INCR : GL_REPLACE);
    RenderGeometry(g, t, {});
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP); glStencilFunc(GL_EQUAL, ref, ~0u);
}

}  // namespace atc_ui2
