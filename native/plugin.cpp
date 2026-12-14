#include "engine.h"

#include <QImageReader>
#include <QQmlExtensionPlugin>
#include <QQuickFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QUrl>
#include <QPointer>
#include <cmath>
#include <utility>
#include <algorithm>

class RainItem : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(QUrl background READ background WRITE setBackground NOTIFY backgroundChanged)
    Q_PROPERTY(QVariantMap options READ options WRITE setOptions NOTIFY optionsChanged)
    Q_PROPERTY(bool rendering READ rendering NOTIFY renderingChanged)
public:
    RainItem()
    {
        setMirrorVertically(true);
        setTextureFollowsItemSize(false);
    }

    Renderer *createRenderer() const override;
    QUrl background() const { return path; }
    QVariantMap options() const { return values; }
    bool rendering() const { return displayed; }

    void setBackground(const QUrl &url)
    {
        if (url == path)
            return;
        path = url;
        emit backgroundChanged();
        update();
    }

    void setOptions(const QVariantMap &options)
    {
        if (options == values)
            return;
        values = options;
        emit optionsChanged();
        update();
    }

    Q_INVOKABLE void advance()
    {
        tick = true;
        update();
    }

    void setRendering(bool success)
    {
        if (displayed == success)
            return;
        displayed = success;
        emit renderingChanged();
    }

signals:
    void backgroundChanged();
    void optionsChanged();
    void renderingChanged();

private:
    friend class Renderer;
    friend class RainRenderer;
    QUrl path;
    QVariantMap values;
    bool tick = true;
    bool displayed = false;
};

class RainRenderer final : public QQuickFramebufferObject::Renderer {
public:
    void synchronize(QQuickFramebufferObject *object) override
    {
        auto *item = static_cast<RainItem *>(object);
        target = item;
        const auto &values = item->values;
        const int maxWidth = std::clamp(values.value("renderWidth", 1920).toInt(), 640, 2560);
        const QSize requested = (item->size() * item->window()->effectiveDevicePixelRatio()).toSize();
        const QSize scaled = requested.boundedTo({maxWidth, 1440}) == requested
            ? requested : requested.scaled({maxWidth, 1440}, Qt::KeepAspectRatio);
        const QSize newSize = scaled.expandedTo({64, 64});
        if (newSize != size) {
            size = newSize;
            invalidateFramebufferObject();
        }

        settings.blur = std::clamp(values.value("blur", 3).toInt(), 0, 6);
        settings.density = bounded(values, "density", 1, 0.2, 2);
        settings.speed = bounded(values, "speed", 1, 0.25, 2);
        settings.mist = values.value("mist", true).toBool();
        settings.angle = bounded(values, "angle", 135, 0, 360);
        settings.diffuse = bounded(values, "diffuse", 0.2, 0, 1);
        settings.highlights = bounded(values, "highlights", 0, 0, 1);
        settings.lightning = values.value("lightning", false).toBool();
        settings.flashStrength = bounded(values, "flashStrength", 0.2, 0, 0.5);
        step = std::exchange(item->tick, false);

        if (source != item->path) {
            source = item->path;
            imageChanged = true;
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &) override
    {
        engine.reset();
        attempted = false;
        return new QOpenGLFramebufferObject(size);
    }

    void render() override
    {
        auto *fbo = framebufferObject();
        if (!attempted) {
            attempted = true;
            const auto *context = QOpenGLContext::currentContext();
            const auto version = context->format().version();
            const std::pair minimum = context->isOpenGLES() ? std::pair{3, 0} : std::pair{3, 3};
            if (fbo->isValid() && version >= minimum)
                engine = std::make_unique<RainEngine>(size);
            imageChanged = true;
        }
        if (engine && engine->ready() && imageChanged) {
            if (source.isLocalFile()) {
                QImageReader reader(source.toLocalFile());
                reader.setAutoTransform(true);
                const QSize dimensions = reader.size();
                if (dimensions.isValid() && (dimensions.width() > 4096 || dimensions.height() > 4096))
                    reader.setScaledSize(dimensions.scaled({4096, 4096}, Qt::KeepAspectRatio));
                image = reader.read();
            } else {
                image = {};
            }
            engine->setImage(image);
            imageChanged = false;
        }
        const bool canRender = engine && engine->ready() && !image.isNull();
        if (canRender)
            engine->render(fbo->handle(), settings, step);
        const bool success = canRender && engine->ready();

        QQuickOpenGLUtils::resetOpenGLState();
        fbo->bind();

        if (success != lastResult) {
            lastResult = success;
            const auto item = target;
            if (item)
                QMetaObject::invokeMethod(item, [item, success] {
                    if (item)
                        item->setRendering(success);
                }, Qt::QueuedConnection);
        }
    }

private:
    static double bounded(const QVariantMap &values, const char *key, double fallback, double min, double max)
    {
        const double number = values.value(QLatin1String(key), fallback).toDouble();
        return std::isfinite(number) ? std::clamp(number, min, max) : fallback;
    }

    QSize size;
    QPointer<RainItem> target;
    std::unique_ptr<RainEngine> engine;
    QUrl source;
    QImage image;
    RainSettings settings;
    bool attempted = false;
    bool imageChanged = false;
    bool lastResult = false;
    bool step = true;
};

QQuickFramebufferObject::Renderer *RainItem::createRenderer() const { return new RainRenderer; }

class RainPlugin : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override
    {
        qmlRegisterType<RainItem>(uri, 1, 0, "RainItem");
    }
};

#include "plugin.moc"
