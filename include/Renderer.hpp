
#pragma once

#include <glad.h>

namespace particlelife {

class Simulation;

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool initialize();

    void draw(
        const Simulation& simulation,
        int framebufferWidth,
        int framebufferHeight
    );

    void shutdown();

private:
    GLuint program_ = 0;
    GLuint vertexArray_ = 0;
};

}
