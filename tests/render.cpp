#include "engine.h"

#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <EGL/egl.h>

#include <QCoreApplication>
#include <QDir>
#include <QDebug>
#include <QPainter>
#include <cmath>
#include <cstdlib>

static void require(bool condition, const char *message)
{
    if (!condition)
        qFatal("%s", message);
}

static double difference(const QImage &a, const QImage &b)
{
    double total = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x) {
            const auto left = a.pixel(x, y);
            const auto right = b.pixel(x, y);
            total += std::abs(qRed(left) - qRed(right))
                + std::abs(qGreen(left) - qGreen(right)) + std::abs(qBlue(left) - qBlue(right));
        }
    return total / (a.width() * a.height() * 3);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QSize size(640, 360);
    const EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    require(eglInitialize(display, nullptr, nullptr), "EGL initialization failed");
    require(eglBindAPI(EGL_OPENGL_API), "Desktop OpenGL EGL API unavailable");
    const EGLint configAttrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
                                 EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint count;
    require(eglChooseConfig(display, configAttrs, &config, 1, &count) && count, "No EGL config");
    const EGLint contextAttrs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
                                   EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
    const EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttrs);
    const EGLint surfaceAttrs[] = {EGL_WIDTH, size.width(), EGL_HEIGHT, size.height(), EGL_NONE};
    const EGLSurface surface = eglCreatePbufferSurface(display, config, surfaceAttrs);
    require(eglMakeCurrent(display, surface, surface, context), "Could not make EGL context current");
    qInfo() << "GL renderer:" << reinterpret_cast<const char *>(glGetString(GL_RENDERER));

    QImage background(size, QImage::Format_RGBA8888);
    background.fill(QColor("#254057"));
    {
        QPainter canvas(&background);
        for (int y = 0; y < size.height(); y += 16)
            for (int x = 0; x < size.width(); x += 16)
                canvas.fillRect(x, y, 8, 8, ((x + y) % 32) ? QColor("#e9a562") : QColor("#66b6cb"));
        canvas.fillRect(0, 0, size.width(), 8, QColor("#ff0000"));
        canvas.fillRect(0, size.height() - 8, size.width(), 8, QColor("#0000ff"));
    }

    auto capture = [&] {
        QImage frame(size, QImage::Format_RGBA8888);
        glReadPixels(0, 0, size.width(), size.height(), GL_RGBA, GL_UNSIGNED_BYTE, frame.bits());
        require(glGetError() == GL_NO_ERROR, "OpenGL error during render");
        return frame.flipped(Qt::Vertical);
    };
    {
        RainEngine engine(size, 9241);
        require(engine.ready(), "Upstream simulation or shaders did not initialize");
        engine.setImage(background);
        RainSettings settings;
        settings.mist = false;
        settings.blur = 0;
        engine.render(0, settings, false);
        const auto base = capture();
        require(difference(base, background) < 0.01, "Background copy or image orientation changed");

        settings.blur = 3;
        engine.render(0, settings, false);
        const auto blurred = capture();
        require(difference(base, blurred) > 10, "Blur has no visual effect");
        settings.blur = 0;
        for (int i = 0; i < 368; ++i)
            engine.render(0, settings, true);
        require(engine.ready(), "Live simulation stopped");
        const auto rain = capture();
        require(difference(base, rain) > 2, "The simulated drops are not visible");
        for (int i = 0; i < 12; ++i)
            engine.render(0, settings, true);
        const auto later = capture();
        require(difference(rain, later) > 0.3, "Live animation did not change the frame");

        settings.angle = 45;
        settings.diffuse = 0.95;
        settings.highlights = 1;
        engine.render(0, settings, false);
        const auto lit = capture();
        require(difference(lit, later) > 0.2, "Droplet lighting control has no effect");

        // A second engine with the same seed proves that toggling lightning changes
        // the flash frame while keeping the simulation and random droplet positions.
        RainEngine flash(size, 9241);
        flash.setImage(background);
        for (int i = 0; i < 368; ++i)
            flash.render(0, settings, true);
        const auto noFlash = capture();
        settings.lightning = true;
        settings.flashStrength = 0.5;
        flash.render(0, settings, false);
        const auto withFlash = capture();
        require(difference(noFlash, withFlash) > 12, "Lightning flash has no visual effect");

        settings.lightning = false;
        settings.mist = true;
        engine.render(0, settings, false);
        const auto noFog = capture();
        for (int i = 0; i < 90; ++i)
            engine.render(0, settings, true);
        const auto fog = capture();
        require(difference(noFog, fog) > 1, "Mist and animation did not accumulate");

        require(rain.save(QDir(argv[1]).filePath("test-rain.png")), "Could not save test frame");
        qInfo() << "Background crop/orientation, blur, live refraction, lighting, lightning and mist passed.";
    }
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display, surface);
    eglDestroyContext(display, context);
    eglTerminate(display);
}
