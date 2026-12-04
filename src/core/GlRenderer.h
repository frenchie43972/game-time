#pragma once

#include <QImage>
#include <QString>

#include <libretro.h>

#include <memory>

class QOffscreenSurface;
class QOpenGLContext;

namespace gt {

// An OpenGL context and framebuffer for cores that render with the GPU
// (RETRO_ENVIRONMENT_SET_HW_RENDER, e.g. Mupen64Plus-Next).
//
// The core draws into our framebuffer on the emulation thread; readFrame()
// copies the result back into a QImage so it goes through the same picture
// path as software cores (filters, scaling, rewind, screenshots).
//
// Threading: prepareSurface() and releaseSurface() must run on the GUI thread
// (Qt creates a hidden window for the offscreen surface). Everything else runs
// on the emulation thread.
class GlRenderer {
public:
    GlRenderer();
    ~GlRenderer();

    // GUI thread. Safe to call when no GUI exists (tests): create() then fails.
    void prepareSurface();
    void releaseSurface();

    // Emulation thread. Creates the context the core asked for and a
    // framebuffer of at least width x height.
    bool create(const retro_hw_render_callback &request, unsigned width, unsigned height, QString *error);
    void destroy();
    bool isCreated() const;

    void makeCurrent();
    void resize(unsigned width, unsigned height);
    uintptr_t framebuffer() const { return m_fbo; }
    retro_proc_address_t procAddress(const char *symbol) const;

    // The last frame the core drew (width x height from the framebuffer's
    // corner), flipped upright if needed, as XRGB8888.
    QImage readFrame(unsigned width, unsigned height);

private:
    void deleteFramebuffer();
    bool createFramebuffer(unsigned width, unsigned height);

    std::unique_ptr<QOffscreenSurface> m_surface;
    std::unique_ptr<QOpenGLContext> m_context;
    retro_hw_render_callback m_request{};
    unsigned m_fbo = 0;
    unsigned m_color = 0;
    unsigned m_depth = 0;
    unsigned m_width = 0;
    unsigned m_height = 0;
};

} // namespace gt
