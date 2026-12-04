#include "core/GlRenderer.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QThread>

Q_DECLARE_LOGGING_CATEGORY(lcCore)

#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif
#ifndef GL_DEPTH_STENCIL_ATTACHMENT
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#endif

namespace gt {

GlRenderer::GlRenderer() = default;

GlRenderer::~GlRenderer()
{
    // The context must already be gone (destroy() on the emulation thread).
    // The surface is a GUI object: only free it here if we're on the GUI thread.
    if (m_surface && qGuiApp && QThread::currentThread() == qGuiApp->thread())
        m_surface.reset();
    else
        (void)m_surface.release(); // leaked on purpose rather than touched off-thread
}

void GlRenderer::prepareSurface()
{
    if (!qGuiApp || QThread::currentThread() != qGuiApp->thread() || !QGuiApplication::primaryScreen())
        return; // no GUI (unit tests, headless runs): GPU cores will report OpenGL as unavailable
    if (!m_surface) {
        m_surface = std::make_unique<QOffscreenSurface>();
        QSurfaceFormat format;
        format.setDepthBufferSize(24);
        format.setStencilBufferSize(8);
        m_surface->setFormat(format);
        m_surface->create();
    }
}

void GlRenderer::releaseSurface()
{
    if (qGuiApp && QThread::currentThread() == qGuiApp->thread())
        m_surface.reset();
}

bool GlRenderer::isCreated() const
{
    return m_context && m_context->isValid();
}

bool GlRenderer::create(const retro_hw_render_callback &request, unsigned width, unsigned height, QString *error)
{
    const auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return false;
    };
    if (!m_surface || !m_surface->isValid())
        return fail(QStringLiteral("OpenGL isn't available here"));

    m_request = request;
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setDepthBufferSize(request.depth ? 24 : 0);
    format.setStencilBufferSize(request.stencil ? 8 : 0);
    if (request.context_type == RETRO_HW_CONTEXT_OPENGL_CORE) {
        format.setProfile(QSurfaceFormat::CoreProfile);
        format.setVersion(int(std::max(3u, request.version_major)), int(request.version_minor));
    } else {
        format.setProfile(QSurfaceFormat::CompatibilityProfile);
        format.setVersion(2, 1);
    }
    if (request.debug_context)
        format.setOption(QSurfaceFormat::DebugContext);

    m_context = std::make_unique<QOpenGLContext>();
    m_context->setFormat(format);
    if (!m_context->create()) {
        m_context.reset();
        return fail(QStringLiteral("Couldn't create an OpenGL %1.%2 context")
                        .arg(format.majorVersion()).arg(format.minorVersion()));
    }
    if (!m_context->makeCurrent(m_surface.get())) {
        m_context.reset();
        return fail(QStringLiteral("Couldn't activate the OpenGL context"));
    }
    const QSurfaceFormat got = m_context->format();
    qCInfo(lcCore, "OpenGL %d.%d %s context for the core (%s)", got.majorVersion(), got.minorVersion(),
           got.profile() == QSurfaceFormat::CoreProfile ? "core" : "compatibility",
           reinterpret_cast<const char *>(m_context->functions()->glGetString(GL_RENDERER)));
    if (!createFramebuffer(width, height)) {
        destroy();
        return fail(QStringLiteral("Couldn't create the OpenGL framebuffer"));
    }
    return true;
}

void GlRenderer::destroy()
{
    if (m_context) {
        if (m_surface)
            m_context->makeCurrent(m_surface.get());
        deleteFramebuffer();
        m_context->doneCurrent();
        m_context.reset();
    }
}

void GlRenderer::makeCurrent()
{
    if (m_context && QOpenGLContext::currentContext() != m_context.get())
        m_context->makeCurrent(m_surface.get());
}

void GlRenderer::resize(unsigned width, unsigned height)
{
    if (!m_context || (width <= m_width && height <= m_height))
        return;
    makeCurrent();
    deleteFramebuffer();
    createFramebuffer(std::max(width, m_width), std::max(height, m_height));
}

retro_proc_address_t GlRenderer::procAddress(const char *symbol) const
{
    return m_context ? reinterpret_cast<retro_proc_address_t>(m_context->getProcAddress(symbol)) : nullptr;
}

bool GlRenderer::createFramebuffer(unsigned width, unsigned height)
{
    auto *gl = m_context->extraFunctions();
    width = std::max(width, 1u);
    height = std::max(height, 1u);

    gl->glGenTextures(1, &m_color);
    gl->glBindTexture(GL_TEXTURE_2D, m_color);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(width), GLsizei(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl->glBindTexture(GL_TEXTURE_2D, 0);

    gl->glGenFramebuffers(1, &m_fbo);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_color, 0);
    if (m_request.depth || m_request.stencil) {
        gl->glGenRenderbuffers(1, &m_depth);
        gl->glBindRenderbuffer(GL_RENDERBUFFER, m_depth);
        if (m_request.stencil) {
            gl->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, GLsizei(width), GLsizei(height));
            gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depth);
        } else {
            gl->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, GLsizei(width), GLsizei(height));
            gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
        }
        gl->glBindRenderbuffer(GL_RENDERBUFFER, 0);
    }
    const GLenum status = gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
    gl->glClearColor(0, 0, 0, 1);
    gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);
    m_width = width;
    m_height = height;
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        qCWarning(lcCore, "OpenGL framebuffer incomplete: 0x%x", status);
        return false;
    }
    return true;
}

void GlRenderer::deleteFramebuffer()
{
    if (!m_context)
        return;
    auto *gl = m_context->extraFunctions();
    if (m_fbo)
        gl->glDeleteFramebuffers(1, &m_fbo);
    if (m_depth)
        gl->glDeleteRenderbuffers(1, &m_depth);
    if (m_color)
        gl->glDeleteTextures(1, &m_color);
    m_fbo = m_depth = m_color = 0;
    m_width = m_height = 0;
}

QImage GlRenderer::readFrame(unsigned width, unsigned height)
{
    if (!m_context || width == 0 || height == 0)
        return {};
    width = std::min(width, m_width);
    height = std::min(height, m_height);
    makeCurrent();
    auto *gl = m_context->extraFunctions();
    QImage image(int(width), int(height), QImage::Format_RGB32);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    gl->glPixelStorei(GL_PACK_ALIGNMENT, 4);
    gl->glPixelStorei(GL_PACK_ROW_LENGTH, image.bytesPerLine() / 4);
    // BGRA bytes are 0xAARRGGBB words on little-endian: exactly Format_RGB32.
    gl->glReadPixels(0, 0, GLsizei(width), GLsizei(height), GL_BGRA, GL_UNSIGNED_BYTE, image.bits());
    gl->glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);
    // Opaque alpha (Qt expects it for RGB32).
    for (int y = 0; y < image.height(); ++y) {
        auto *px = reinterpret_cast<uint32_t *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            px[x] |= 0xff000000u;
    }
    // GL rows start at the bottom.
    return m_request.bottom_left_origin ? image.mirrored(false, true) : image;
}

} // namespace gt
