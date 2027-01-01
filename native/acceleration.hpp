#pragma once
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>

// Do not initialize EGL/GLX, enumerate devices or load a decoder at startup.
// An environment override also lets a user recover from a broken graphics stack.
namespace Acceleration {
inline QString mode() {
    auto value = qEnvironmentVariable("PORTIKO_GPU");
    if (value.isEmpty())
        value = QSettings().value("acceleration", "auto").toString();
    if (qEnvironmentVariableIntValue("LIBGL_ALWAYS_SOFTWARE") ||
        qEnvironmentVariable("LIBGL_ALWAYS_SOFTWARE").compare("true", Qt::CaseInsensitive) == 0)
        return "off";
    if (value != "auto" && value != "on" && value != "video")
        return "off";
    auto platform = QGuiApplication::platformName();
    if (platform != "xcb" && !platform.startsWith("wayland"))
        return "off";
    return value;
}

// Hardware decoding with frame copies can stall when the system is
// thrashing. Sample Linux PSI once per video, never during playback.
inline bool memoryStalled(const QByteArray &pressure) {
    for (const auto &line : pressure.split('\n')) {
        if (line.startsWith("full avg10="))
            return line.mid(11).split(' ').first().toDouble() >= 10.0;
    }
    return false;
}
inline bool useDecoder(const QString &mode) {
    if (mode == "off")
        return false;
    if (mode != "auto")
        return true;
    QFile pressure("/proc/pressure/memory");
    return !pressure.open(QIODevice::ReadOnly) || !memoryStalled(pressure.read(512));
}

inline bool hardware(QOpenGLContext &context, QOffscreenSurface &surface) {
    if (!context.create())
        return false;
    surface.setFormat(context.format());
    surface.create();
    if (!surface.isValid() || !context.makeCurrent(&surface))
        return false;
    const auto name = reinterpret_cast<const char *>(context.functions()->glGetString(GL_RENDERER));
    const auto renderer = QByteArray(name).toLower();
    context.doneCurrent();
    return !renderer.isEmpty() && !renderer.contains("llvmpipe") && !renderer.contains("softpipe") &&
           !renderer.contains("swrast") && !renderer.contains("software") &&
           !renderer.contains("swiftshader");
}

inline bool supported() {
    static const bool available = [] {
        QOpenGLContext context;
        QOffscreenSurface surface;
        return hardware(context, surface);
    }();
    return available;
}
inline bool graphics() {
    return mode() == "on" && supported();
}
} // namespace Acceleration
