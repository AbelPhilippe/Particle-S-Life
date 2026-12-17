
#include "Renderer.hpp"
#include "Simulation.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>

namespace particlelife {

namespace {

const char* VERTEX_SHADER = R"GLSL(
#version 430 core

layout(location = 0) in vec2 aPosition;
layout(location = 1) in uint aType;
layout(location = 2) in vec2 aPreviousPosition;

uniform float uInterpolation;
uniform float uParticleSize;

flat out uint vType;

void main() {

    // ---------------------------------------------------------
    // PERIODIC INTERPOLATION
    // ---------------------------------------------------------

    vec2 displacement =
        aPosition - aPreviousPosition;

    // Select the shortest path across periodic boundaries.
    //
    // Example:
    // previous = 0.99
    // current  = 0.01
    //
    // Direct interpolation would move through the center.
    // Minimum-image interpolation moves across the boundary.

    displacement -= round(displacement);

    float alpha = clamp(
        uInterpolation,
        0.0,
        1.0
    );

    vec2 interpolatedPosition =
        aPreviousPosition + displacement * alpha;

    // Keep the position inside [0, 1).
    interpolatedPosition = fract(interpolatedPosition);


    // ---------------------------------------------------------
    // FULL FRAMEBUFFER MAPPING
    // ---------------------------------------------------------
    //
    // There is deliberately no aspect-ratio correction here.
    //
    // The simulation domain fills the entire window.
    // The aspect ratio is already handled by the physics
    // simulation when evaluating particle distances.
    //
    // ---------------------------------------------------------

    vec2 clipPosition =
        interpolatedPosition * 2.0 - 1.0;

    gl_Position = vec4(
        clipPosition,
        0.0,
        1.0
    );


    // ---------------------------------------------------------
    // PARTICLE SIZE
    // ---------------------------------------------------------

    gl_PointSize = uParticleSize;

    vType = aType;
}
)GLSL";


const char* FRAGMENT_SHADER = R"GLSL(
#version 430 core

flat in uint vType;

uniform vec4 uColors[8];

out vec4 FragColor;

void main() {

    // ---------------------------------------------------------
    // CIRCULAR PARTICLE SHAPE
    // ---------------------------------------------------------

    vec2 point =
        gl_PointCoord * 2.0 - 1.0;

    float radius = length(point);

    if (radius > 1.0) {
        discard;
    }


    // ---------------------------------------------------------
    // SOFT EDGE
    // ---------------------------------------------------------

    float alpha = 1.0 - smoothstep(
        0.68,
        1.0,
        radius
    );


    // ---------------------------------------------------------
    // SPECIES COLOR
    // ---------------------------------------------------------

    uint type = min(vType, 7u);

    vec4 color = uColors[type];


    // ---------------------------------------------------------
    // FINAL COLOR
    // ---------------------------------------------------------

    FragColor = vec4(
        color.rgb,
        color.a * alpha
    );
}
)GLSL";


GLuint compileShader(
    GLenum type,
    const char* source
) {
    if (!source) {
        std::cerr
            << "Renderer: shader source is null.\n";

        return 0;
    }

    GLuint shader = glCreateShader(type);

    if (shader == 0) {
        std::cerr
            << "Renderer: glCreateShader failed.\n";

        return 0;
    }

    glShaderSource(
        shader,
        1,
        &source,
        nullptr
    );

    glCompileShader(shader);

    GLint success = GL_FALSE;

    glGetShaderiv(
        shader,
        GL_COMPILE_STATUS,
        &success
    );

    if (success != GL_TRUE) {

        GLint logLength = 0;

        glGetShaderiv(
            shader,
            GL_INFO_LOG_LENGTH,
            &logLength
        );

        std::string log(
            static_cast<size_t>(
                logLength > 0 ? logLength : 1
            ),
            '\0'
        );

        glGetShaderInfoLog(
            shader,
            logLength,
            nullptr,
            log.data()
        );

        const char* shaderType =
            type == GL_VERTEX_SHADER
                ? "VERTEX"
                : type == GL_FRAGMENT_SHADER
                    ? "FRAGMENT"
                    : "UNKNOWN";

        std::cerr
            << "\n========================================\n"
            << "RENDERER SHADER COMPILATION ERROR\n"
            << "TYPE: "
            << shaderType
            << "\n========================================\n"
            << log
            << "\n========================================\n";

        glDeleteShader(shader);

        return 0;
    }

    return shader;
}


GLuint createProgram() {

    GLuint vertexShader = compileShader(
        GL_VERTEX_SHADER,
        VERTEX_SHADER
    );

    if (vertexShader == 0) {
        return 0;
    }


    GLuint fragmentShader = compileShader(
        GL_FRAGMENT_SHADER,
        FRAGMENT_SHADER
    );

    if (fragmentShader == 0) {
        glDeleteShader(vertexShader);

        return 0;
    }


    GLuint program = glCreateProgram();

    if (program == 0) {
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        return 0;
    }


    glAttachShader(
        program,
        vertexShader
    );

    glAttachShader(
        program,
        fragmentShader
    );

    glLinkProgram(program);

    glDetachShader(
        program,
        vertexShader
    );

    glDetachShader(
        program,
        fragmentShader
    );

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);


    GLint success = GL_FALSE;

    glGetProgramiv(
        program,
        GL_LINK_STATUS,
        &success
    );

    if (success != GL_TRUE) {

        GLint logLength = 0;

        glGetProgramiv(
            program,
            GL_INFO_LOG_LENGTH,
            &logLength
        );

        std::string log(
            static_cast<size_t>(
                logLength > 0 ? logLength : 1
            ),
            '\0'
        );

        glGetProgramInfoLog(
            program,
            logLength,
            nullptr,
            log.data()
        );

        std::cerr
            << "\n========================================\n"
            << "RENDERER PROGRAM LINK ERROR\n"
            << "========================================\n"
            << log
            << "\n========================================\n";

        glDeleteProgram(program);

        return 0;
    }

    return program;
}


void setUniform1f(
    GLuint program,
    const char* name,
    float value
) {
    const GLint location =
        glGetUniformLocation(program, name);

    if (location >= 0) {
        glUniform1f(
            location,
            value
        );
    }
}

}

Renderer::~Renderer() {
    shutdown();
}


bool Renderer::initialize() {

    shutdown();

    program_ = createProgram();

    if (program_ == 0) {
        std::cerr
            << "Renderer: failed to create shader program.\n";

        return false;
    }

    glGenVertexArrays(
        1,
        &vertexArray_
    );

    if (vertexArray_ == 0) {
        std::cerr
            << "Renderer: failed to create vertex array.\n";

        shutdown();

        return false;
    }

    glEnable(GL_PROGRAM_POINT_SIZE);

    glDisable(GL_DEPTH_TEST);

    // Additive blending produces the luminous appearance
    // of particles without introducing additional physics.

    glEnable(GL_BLEND);

    glBlendEquation(GL_FUNC_ADD);

    glBlendFunc(
        GL_SRC_ALPHA,
        GL_ONE
    );

    return true;
}


void Renderer::draw(
    const Simulation& simulation,
    int framebufferWidth,
    int framebufferHeight
) {
    if (
        program_ == 0
        || vertexArray_ == 0
        || framebufferWidth <= 0
        || framebufferHeight <= 0
    ) {
        return;
    }

    glDisable(GL_SCISSOR_TEST);

    glViewport(
        0,
        0,
        framebufferWidth,
        framebufferHeight
    );


    glClearColor(
        0.012f,
        0.014f,
        0.022f,
        1.0f
    );

    glClear(GL_COLOR_BUFFER_BIT);

    if (simulation.particleCount() == 0) {
        return;
    }

    glUseProgram(program_);


    const float interpolation = std::clamp(
        simulation.interpolationAlpha(),
        0.0f,
        1.0f
    );

    setUniform1f(
        program_,
        "uInterpolation",
        interpolation
    );


    constexpr float PARTICLE_SIZE = 4.0f;

    setUniform1f(
        program_,
        "uParticleSize",
        PARTICLE_SIZE
    );

    float colorData[MAX_SPECIES * 4];

    const auto& colors =
        simulation.colors();

    for (uint32_t i = 0; i < MAX_SPECIES; ++i) {

        colorData[i * 4 + 0] = colors[i].r;
        colorData[i * 4 + 1] = colors[i].g;
        colorData[i * 4 + 2] = colors[i].b;
        colorData[i * 4 + 3] = colors[i].a;
    }


    const GLint colorsLocation =
        glGetUniformLocation(
            program_,
            "uColors[0]"
        );

    if (colorsLocation >= 0) {
        glUniform4fv(
            colorsLocation,
            MAX_SPECIES,
            colorData
        );
    }


    glBindVertexArray(vertexArray_);


    constexpr GLsizei stride =
        static_cast<GLsizei>(sizeof(GpuParticle));

    const GLuint currentBuffer =
        simulation.particleBuffer();

    glBindBuffer(
        GL_ARRAY_BUFFER,
        currentBuffer
    );


    // Position: vec2
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        stride,
        reinterpret_cast<void*>(
            offsetof(GpuParticle, x)
        )
    );


    // Species: uint
    //
    // Use glVertexAttribIPointer because the shader input
    // is an unsigned integer, not a floating-point value.

    glEnableVertexAttribArray(1);

    glVertexAttribIPointer(
        1,
        1,
        GL_UNSIGNED_INT,
        stride,
        reinterpret_cast<void*>(
            offsetof(GpuParticle, type)
        )
    );


    const GLuint previousBuffer =
        simulation.previousParticleBuffer();

    glBindBuffer(
        GL_ARRAY_BUFFER,
        previousBuffer
    );


    glEnableVertexAttribArray(2);

    glVertexAttribPointer(
        2,
        2,
        GL_FLOAT,
        GL_FALSE,
        stride,
        reinterpret_cast<void*>(
            offsetof(GpuParticle, x)
        )
    );


    // ---------------------------------------------------------
    // PARTICLE DRAW
    // ---------------------------------------------------------

    glEnable(GL_BLEND);

    glBlendEquation(GL_FUNC_ADD);

    glBlendFunc(
        GL_SRC_ALPHA,
        GL_ONE
    );


    glDrawArrays(
        GL_POINTS,
        0,
        static_cast<GLsizei>(
            simulation.particleCount()
        )
    );


    // ---------------------------------------------------------
    // CLEANUP GPU STATE
    // ---------------------------------------------------------

    glBindVertexArray(0);

    glBindBuffer(
        GL_ARRAY_BUFFER,
        0
    );

    glDisable(GL_BLEND);
}


void Renderer::shutdown() {

    if (vertexArray_ != 0) {
        glDeleteVertexArrays(
            1,
            &vertexArray_
        );

        vertexArray_ = 0;
    }


    if (program_ != 0) {
        glDeleteProgram(program_);

        program_ = 0;
    }
}

} // namespace particlelife
