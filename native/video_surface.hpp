#pragma once
#include "acceleration.hpp"
#include <mpv/render_gl.h>
#include <QOpenGLWidget>
#include <QtGui/qguiapplication_platform.h>

// Render directly into Qt's framebuffer. The video widget stays in the
// same top-level window, including during fullscreen and split-pane changes.
struct VideoSurface : QOpenGLWidget {
    mpv_render_context *renderer = nullptr;

    explicit VideoSurface(QWidget *parent) : QOpenGLWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);
    }
    static void *resolve(void *opaque, const char *name) {
        return reinterpret_cast<void *>(static_cast<QOpenGLContext *>(opaque)->getProcAddress(name));
    }
    bool initialize(mpv_handle *player) {
        if (!isValid())
            return false;
        makeCurrent();
        mpv_render_param display{MPV_RENDER_PARAM_INVALID, nullptr};
#if QT_CONFIG(xcb)
        if (auto x11 = qApp->nativeInterface<QNativeInterface::QX11Application>())
            display = {MPV_RENDER_PARAM_X11_DISPLAY, x11->display()};
#endif
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0) && defined(QT_FEATURE_wayland) && QT_FEATURE_wayland == 1
        if (auto wl = qApp->nativeInterface<QNativeInterface::QWaylandApplication>())
            display = {MPV_RENDER_PARAM_WL_DISPLAY, wl->display()};
#endif
        char api[] = MPV_RENDER_API_TYPE_OPENGL;
        mpv_opengl_init_params init{resolve, context()};
        mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, api},
                                     {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &init},
                                     display,
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        const auto &mpv = Mpv::api();
        const int status = mpv.render_context_create(&renderer, player, params);
        doneCurrent();
        if (status < 0)
            return false;
        // paintGL cannot wait for a future presentation time on the GUI
        // thread. Ask mpv to signal at the target time instead of rendering
        // early and tying up Qt in the previous frame's buffer swap.
        mpv.set_option_string(player, "video-timing-offset", "0");
        mpv.set_option_string(player, "hwdec", display.data ? "auto" : "auto-copy");
        return true;
    }
    void release() {
        if (!renderer)
            return;
        makeCurrent();
        Mpv::api().render_context_set_update_callback(renderer, nullptr, nullptr);
        Mpv::api().render_context_free(renderer);
        renderer = nullptr;
        doneCurrent();
    }
    ~VideoSurface() override { release(); }
    void paintGL() override {
        if (!renderer)
            return;
        auto pixels = size() * devicePixelRatioF();
        mpv_opengl_fbo fbo{int(defaultFramebufferObject()), pixels.width(), pixels.height(), 0};
        int flip = 1, block = 0;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
                                     {MPV_RENDER_PARAM_FLIP_Y, &flip},
                                     {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        Mpv::api().render_context_update(renderer);
        Mpv::api().render_context_render(renderer, params);
    }
};
