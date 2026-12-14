#include "engine.h"

#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>

#include <QFile>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QMatrix4x4>
#include <QRandomGenerator>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

static void initResources()
{
    Q_INIT_RESOURCE(upstream);
    Q_INIT_RESOURCE(simulation);
}

namespace {
QByteArray contents(const QString &path)
{
    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
        return file.readAll();
    qWarning() << "Raindrop FX could not open" << path;
    return {};
}

GLuint shader(GLenum type, const QString &name)
{
    QByteArray source = contents(QStringLiteral(":/rain/src/shader/") + name + ".glsl");
    const auto version = QByteArrayView(reinterpret_cast<const char *>(glGetString(GL_VERSION)));
    if (!version.startsWith("OpenGL ES")) {
        source.replace("#version 300 es", "#version 330 core");
        source.replace("precision mediump float;", "");
    }
    const char *code = source.constData();
    GLuint id = glCreateShader(type);
    glShaderSource(id, 1, &code, nullptr);
    glCompileShader(id);
    GLint ok = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (ok)
        return id;
    std::array<char, 2048> log{};
    glGetShaderInfoLog(id, log.size(), nullptr, log.data());
    qWarning() << "Raindrop FX shader" << name << log.data();
    glDeleteShader(id);
    return 0;
}

struct Program {
    GLuint id = 0;

    ~Program() { glDeleteProgram(id); }

    bool load(const QString &vert, const QString &frag)
    {
        const GLuint vs = shader(GL_VERTEX_SHADER, vert);
        const GLuint fs = shader(GL_FRAGMENT_SHADER, frag);
        if (vs && fs) {
            id = glCreateProgram();
            glAttachShader(id, vs);
            glAttachShader(id, fs);
            glBindAttribLocation(id, 0, "aPos");
            glBindAttribLocation(id, 1, "aUV");
            glBindAttribLocation(id, 2, "aSize");
            glBindAttribLocation(id, 3, "aModelMatrix");
            glBindAttribLocation(id, 7, "aColor");
            glLinkProgram(id);
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        if (!id)
            return false;
        GLint ok = 0;
        glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok) {
            std::array<char, 2048> log{};
            glGetProgramInfoLog(id, log.size(), nullptr, log.data());
            qWarning() << "Raindrop FX program" << frag << log.data();
        }
        return ok;
    }

    void use() const { glUseProgram(id); }
    GLint location(const char *name) const { return glGetUniformLocation(id, name); }
    void sampler(const char *name, GLuint texture, int unit = 0) const
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(location(name), unit);
    }
    void matrix(const char *name, const QMatrix4x4 &value) const
    {
        glUniformMatrix4fv(location(name), 1, GL_FALSE, value.constData());
    }
};

struct Texture {
    GLuint id = 0;
    QSize size;

    ~Texture() { glDeleteTextures(1, &id); }

    void allocate(QSize dimensions, GLenum format, GLenum channels, GLenum type, const void *data = nullptr)
    {
        size = dimensions;
        if (!id)
            glGenTextures(1, &id);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, format, size.width(), size.height(), 0, channels, type, data);
    }

    void upload(const QImage &source)
    {
        const QImage rgba = source.convertToFormat(QImage::Format_RGBA8888);
        // Convert top-left QImage rows to the bottom-left texture convention.
        const QImage pixels = rgba.flipped(Qt::Vertical);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        allocate(pixels.size(), GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, pixels.constBits());
    }
};

struct Target {
    GLuint fbo = 0;
    Texture texture;

    ~Target() { glDeleteFramebuffers(1, &fbo); }

    bool allocate(QSize size, bool mist = false)
    {
        if (texture.size == size)
            return true;
        texture.allocate(size, mist ? GL_R16F : GL_RGBA8, mist ? GL_RED : GL_RGBA,
                         mist ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE);
        if (!fbo)
            glGenFramebuffers(1, &fbo);
        bind();
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture.id, 0);
        return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }

    void bind() const
    {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, texture.size.width(), texture.size.height());
    }

    void clear() const
    {
        bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    }
};

struct Instance {
    float widthRatio;
    std::array<float, 16> matrix;
};

void blend(GLenum src, GLenum dst, GLenum srcAlpha = GL_ONE, GLenum dstAlpha = GL_ONE_MINUS_SRC_ALPHA)
{
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(src, dst, srcAlpha, dstAlpha);
}
}

struct RainEngine::State {
    const QSize size;
    bool initialized = false;
    bool backgroundDirty = true;
    int lastBlur = -1;
    bool lastMist = true;
    double nextFlash = 11;
    double clock = 0;
    GLuint vao = 0;
    GLuint quad = 0;
    GLuint instancesBuffer = 0;
    const Texture *blurred = nullptr;
    const Texture *fogged = nullptr;
    QImage image;
    QJSEngine js;
    QJSValue simulate;
    QRandomGenerator random;
    QMatrix4x4 projection;
    Program copy, blur, drop, droplets, erase, mistCompose, compose;
    Texture dropMap, white, source;
    Target background, blurry, mistBackground, rain, beads, mist;
    std::array<Target, 6> down;
    std::array<Target, 6> up;
    std::vector<Instance> instances;

    State(QSize dimensions, int seed)
        : size(dimensions)
        , random(seed ? quint32(seed) : QRandomGenerator::global()->generate())
    {
        static const bool resources = [] { initResources(); return true; }();
        Q_UNUSED(resources);

        if (seed)
            js.evaluate(QStringLiteral("let state = %1; Math.random = () => ((state = (Math.imul(1664525, state) + 1013904223) >>> 0) / 4294967296);").arg(seed));
        const auto script = js.evaluate(QString::fromUtf8(contents(":/rain/simulation.js")), "simulation.js");
        simulate = js.globalObject().property("createSimulation").call({size.width(), size.height()});
        if (!simulate.isCallable()) {
            qWarning() << "Raindrop FX simulation could not initialize:" << script.toString() << script.property("lineNumber").toInt() << simulate.toString();
            return;
        }

        projection.ortho(0, size.width(), 0, size.height(), 1, -1);
        if (!copy.load("2d-vert", "2d-frag") || !blur.load("2d-vert", "blur")
            || !drop.load("raindrop-vert", "raindrop-frag")
            || !droplets.load("droplet-vert", "droplet") || !erase.load("2d-vert", "erase")
            || !mistCompose.load("2d-vert", "bg-mist") || !compose.load("2d-vert", "compose"))
            return;

        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &quad);
        glBindBuffer(GL_ARRAY_BUFFER, quad);
        constexpr float vertices[] = {
            -0.5f, -0.5f, 0, 0,   0.5f, -0.5f, 1, 0,
            -0.5f,  0.5f, 0, 1,   0.5f,  0.5f, 1, 1,
        };
        glBufferData(GL_ARRAY_BUFFER, sizeof vertices, vertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                             reinterpret_cast<void *>(2 * sizeof(float)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glGenBuffers(1, &instancesBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, instancesBuffer);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Instance), nullptr);
        glVertexAttribDivisor(2, 1);
        for (int column = 0; column < 4; ++column) {
            glEnableVertexAttribArray(3 + column);
            glVertexAttribPointer(3 + column, 4, GL_FLOAT, GL_FALSE, sizeof(Instance),
                                  reinterpret_cast<void *>((1 + column * 4) * sizeof(float)));
            glVertexAttribDivisor(3 + column, 1);
        }

        dropMap.upload(QImage(":/rain/assets/img/raindrop.png"));
        constexpr GLuint opaque = 0xffffffff;
        white.allocate({1, 1}, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, &opaque);
        initialized = background.allocate(size) && blurry.allocate(size) && mistBackground.allocate(size)
            && rain.allocate(size) && beads.allocate(size) && mist.allocate(size, true);
        if (initialized) {
            rain.clear();
            beads.clear();
            mist.clear();
        } else {
            qWarning() << "Raindrop FX could not allocate render targets.";
        }
    }

    ~State()
    {
        glDeleteBuffers(1, &instancesBuffer);
        glDeleteBuffers(1, &quad);
        glDeleteVertexArrays(1, &vao);
    }

    void fullscreen(const Program &program, const Texture *texture = nullptr)
    {
        QMatrix4x4 matrix;
        matrix.scale(2, 2);
        program.use();
        program.matrix("uTransformMVP", matrix);
        if (texture)
            program.sampler("uMainTex", texture->id);
    }

    void drawQuad() { glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); }

    void blit(const Texture &texture, float gray = 1, float alpha = 1)
    {
        fullscreen(copy, &texture);
        glUniform4f(copy.location("uColor"), gray, gray, gray, alpha);
        drawQuad();
    }

    void blurTo(const Texture &input, const Target &output)
    {
        output.bind();
        fullscreen(blur, &input);
        glUniform4f(blur.location("uTexSize"), input.size.width(), input.size.height(),
                    1.f / input.size.width(), 1.f / input.size.height());
        glUniform1f(blur.location("uSampleOffset"), 1);
        drawQuad();
    }

    const Texture *blurPasses(int steps, Target &result)
    {
        const Texture *input = &background.texture;
        if (steps == 0)
            return input;
        for (int i = 0; i < steps; ++i) {
            const QSize dimensions(std::max(1, input->size.width() / 2), std::max(1, input->size.height() / 2));
            down[i].allocate(dimensions);
            blurTo(*input, down[i]);
            input = &down[i].texture;
        }
        for (int i = steps - 2; i >= 0; --i) {
            up[i].allocate(down[i].texture.size);
            blurTo(*input, up[i]);
            input = &up[i].texture;
        }
        blurTo(*input, result);
        return &result.texture;
    }

    void updateBackground(const RainSettings &settings)
    {
        glDisable(GL_BLEND);
        if (backgroundDirty) {
            background.clear();
            if (!image.isNull()) {
                const double widthRatio = double(image.width()) / size.width();
                const double heightRatio = double(image.height()) / size.height();
                const double scale = std::min(widthRatio, heightRatio);
                const int cropWidth = std::clamp(qRound(size.width() * scale), 1, image.width());
                const int cropHeight = std::clamp(qRound(size.height() * scale), 1, image.height());
                const QImage crop = image.copy((image.width() - cropWidth) / 2,
                                               (image.height() - cropHeight) / 2, cropWidth, cropHeight);
                source.upload(crop.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
                blit(source);
            }
        }
        blurred = blurPasses(settings.blur, blurry);
        if (settings.mist)
            fogged = blurPasses(std::min(6, settings.blur + 1), mistBackground);
        backgroundDirty = false;
        lastBlur = settings.blur;
        lastMist = settings.mist;
    }

    void advance(const RainSettings &settings)
    {
        const double dt = 0.03 * settings.speed;
        const QJSValue result = simulate.call({settings.density, settings.speed});
        if (result.isError()) {
            qWarning() << "Raindrop FX simulation failed:" << result.toString();
            initialized = false;
            return;
        }
        clock += dt;
        if (clock > nextFlash + 0.8)
            nextFlash = clock + 13 + random.generateDouble() * 17;

        beads.bind();
        blend(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
        droplets.use();
        droplets.matrix("uTransformVP", projection);
        droplets.sampler("uMainTex", dropMap.id);
        glUniform4f(droplets.location("uSpawnRect"), 0, 0, size.width(), size.height());
        glUniform2f(droplets.location("uSizeRange"), 10, 30);
        glUniform1f(droplets.location("uSeed"), random.generateDouble() * 133);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, int(500 * dt * settings.density));

        if (settings.mist) {
            mist.bind();
            blend(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
            blit(white, dt / 10);
        }

        const auto count = std::min(8192u, result.property("length").toUInt() / 4);
        instances.clear();
        instances.reserve(count);
        for (unsigned int i = 0; i < count; ++i) {
            const float x = result.property(i * 4).toNumber();
            const float y = result.property(i * 4 + 1).toNumber();
            const float w = result.property(i * 4 + 2).toNumber();
            const float h = result.property(i * 4 + 3).toNumber();
            instances.push_back({w / 100, {w,0,0,0, 0,h,0,0, 0,0,1,0, x,y,0,1}});
        }

        rain.clear();
        blend(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
        drop.use();
        drop.matrix("uTransformVP", projection);
        drop.sampler("uMainTex", dropMap.id);
        glBindBuffer(GL_ARRAY_BUFFER, instancesBuffer);
        glBufferData(GL_ARRAY_BUFFER, instances.size() * sizeof(Instance), instances.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, instances.size());

        blend(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
        fullscreen(erase, &rain.texture);
        glUniform2f(erase.location("uEraserSmooth"), 0.93f, 1);
        beads.bind();
        drawQuad();
        if (settings.mist) {
            mist.bind();
            drawQuad();
        }
    }

    void render(GLuint destination, const RainSettings &settings, bool step)
    {
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_STENCIL_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBindVertexArray(vao);
        if (backgroundDirty || lastBlur != settings.blur || lastMist != settings.mist)
            updateBackground(settings);
        if (step)
            advance(settings);

        glBindFramebuffer(GL_FRAMEBUFFER, destination);
        glViewport(0, 0, size.width(), size.height());
        glDisable(GL_BLEND);
        blit(*blurred, 1, 1);

        if (settings.mist) {
            blend(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            fullscreen(mistCompose, fogged);
            mistCompose.sampler("uMistTex", mist.texture.id, 1);
            glUniform4f(mistCompose.location("uMistColor"), 0.01f, 0.01f, 0.01f, 1);
            drawQuad();
        }

        blend(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        fullscreen(compose, blurred);
        compose.sampler("uRaindropTex", rain.texture.id, 1);
        compose.sampler("uDropletTex", beads.texture.id, 2);
        compose.sampler("uMistTex", mist.texture.id, 3);
        glUniform2f(compose.location("uSmoothRaindrop"), 0.96f, 0.99f);
        glUniform2f(compose.location("uRefractParams"), 0.4f, 0.6f);
        const double angle = settings.angle * std::acos(-1.) / 180;
        glUniform4f(compose.location("uLightPos"), std::sqrt(2.) * std::cos(angle),
                    std::sqrt(2.) * std::sin(angle), 2, 0);
        glUniform4f(compose.location("uDiffuseColor"), settings.diffuse, settings.diffuse, settings.diffuse, 0.8f);
        glUniform4f(compose.location("uSpecularParams"), settings.highlights, settings.highlights, settings.highlights, 256);
        drawQuad();

        const double age = clock - nextFlash;
        if (settings.lightning && age >= 0 && age < 0.8) {
            const double second = age > 0.19 ? 0.6 * std::exp(-16 * (age - 0.19)) : 0;
            blit(white, 1, settings.flashStrength * std::max(std::exp(-17 * age), second));
        }
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(0);
        glUseProgram(0);
    }
};

RainEngine::RainEngine(QSize size, int seed)
    : state(std::make_unique<State>(size, seed))
{
}

RainEngine::~RainEngine() = default;

bool RainEngine::ready() const { return state->initialized; }

void RainEngine::setImage(const QImage &image)
{
    state->image = image;
    state->backgroundDirty = true;
}

void RainEngine::render(unsigned int destination, const RainSettings &settings, bool step)
{
    if (ready())
        state->render(destination, settings, step);
}
