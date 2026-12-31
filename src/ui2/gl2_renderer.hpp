// SPDX-License-Identifier: MIT
//
// From OpenTBM (same author, MIT) -- RmlUi drawn with OpenGL 2.1 calls into a texture of our own. X-Plane gives plugins a 2.1-class context on macOS, so RmlUi's
// GL3 backend cannot be used everywhere. The texture is redrawn only when the window changes; it is larger than the window (supersampled),
// which smooths the rounded corners. Not supported, so not used in the style sheet: box-shadow, filters, linear-gradient() (the
// vertical- / horizontal-gradient decorators are vertex colours and work).
#pragma once

#include <functional>
#include <vector>

#include <RmlUi/Core/RenderInterface.h>

namespace atc_ui2 {

class Gl2Renderer : public Rml::RenderInterface {
public:
    // Pictures made in memory: fills premultiplied RGBA pixels for a source name, false = unknown name.
    std::function<bool(const Rml::String& source, std::vector<unsigned char>& rgba, int& w, int& h)> picture;

    bool begin(int w, int h);        // saves the OpenGL state, binds our texture (made again when the size changes), clears it
    void end();                      // restores everything
    unsigned texture() const { return tex_; }
    int width() const { return w_; }
    int height() const { return h_; }
    void destroy();
    const char* error() const { return error_; }

    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) override;
    void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle texture) override;
    void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override;
    Rml::TextureHandle LoadTexture(Rml::Vector2i& size, const Rml::String& source) override;
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i size) override;
    void ReleaseTexture(Rml::TextureHandle texture) override;
    void EnableScissorRegion(bool enable) override;
    void SetScissorRegion(Rml::Rectanglei region) override;
    void EnableClipMask(bool enable) override;
    void RenderToClipMask(Rml::ClipMaskOperation op, Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation) override;

private:
    bool make_target(int w, int h);
    unsigned tex_ = 0, fbo_ = 0, stencil_ = 0;
    int w_ = 0, h_ = 0;
    int old_fbo_ = 0, old_program_ = 0, old_buffer_ = 0, old_index_ = 0, old_vao_ = 0, old_active_ = 0;
    const char* error_ = "";
};

}  // namespace atc_ui2
