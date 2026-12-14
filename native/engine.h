#pragma once

#include <QImage>
#include <QSize>
#include <memory>

struct RainSettings {
    int blur = 3;
    double density = 1;
    double speed = 1;
    bool mist = true;
    double angle = 135;
    double diffuse = 0.2;
    double highlights = 0;
    bool lightning = false;
    double flashStrength = 0.2;
};

// All calls, including destruction, use the same current OpenGL context.
class RainEngine {
public:
    explicit RainEngine(QSize size, int seed = 0);
    ~RainEngine();
    bool ready() const;
    void setImage(const QImage &image);
    void render(unsigned int destination, const RainSettings &settings, bool step);

private:
    struct State;
    std::unique_ptr<State> state;
};
