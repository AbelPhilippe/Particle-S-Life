
#include "Simulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace particlelife {

namespace {

constexpr float MIN_INTERACTION_RADIUS = 0.01f;
constexpr float MAX_INTERACTION_RADIUS = 0.32f;

constexpr float MIN_TIME_STEP = 0.002f;
constexpr float MAX_TIME_STEP = 0.02f;

constexpr float MIN_BETA = 0.05f;
constexpr float MAX_BETA = 0.80f;

constexpr float MIN_FORCE = 0.0f;
constexpr float MAX_FORCE = 40.0f;

constexpr float MIN_HALF_LIFE = 0.005f;
constexpr float MAX_HALF_LIFE = 0.25f;

constexpr float MIN_ASPECT_RATIO = 0.35f;
constexpr float MAX_ASPECT_RATIO = 3.5f;

constexpr uint32_t EMPTY_CELL = 0xFFFFFFFFu;


const char* CLEAR_GRID_SHADER = R"GLSL(
#version 430 core

layout(local_size_x = 256) in;

layout(std430, binding = 2) buffer CellHeads {
    uint heads[];
};

uniform uint uCellCount;

void main() {
    uint index = gl_GlobalInvocationID.x;

    if (index >= uCellCount) {
        return;
    }

    heads[index] = 0xFFFFFFFFu;
}
)GLSL";


// Each particle is inserted into one cell.
//
// Cell lists are implemented as linked lists:
//   heads[cell] -> particle index
//   nextIndex[particle] -> previous head
//
// Atomic exchange allows parallel insertion.

const char* BUILD_GRID_SHADER = R"GLSL(
#version 430 core

layout(local_size_x = 256) in;

struct Particle {
    vec4 positionVelocity;
    uvec4 metadata;
};

layout(std430, binding = 0) readonly buffer ParticleInput {
    Particle particles[];
};

layout(std430, binding = 2) buffer CellHeads {
    uint heads[];
};

layout(std430, binding = 3) buffer NextIndices {
    uint nextIndex[];
};

uniform uint uParticleCount;

uniform uint uGridSizeX;
uniform uint uGridSizeY;

void main() {
    uint index = gl_GlobalInvocationID.x;

    if (index >= uParticleCount) {
        return;
    }

    vec2 position =
        particles[index].positionVelocity.xy;

    ivec2 cell = ivec2(
        floor(
            position * vec2(
                float(uGridSizeX),
                float(uGridSizeY)
            )
        )
    );

    cell.x = clamp(
        cell.x,
        0,
        int(uGridSizeX) - 1
    );

    cell.y = clamp(
        cell.y,
        0,
        int(uGridSizeY) - 1
    );

    uint cellIndex =
        uint(cell.x)
        + uint(cell.y) * uGridSizeX;

    uint previousHead = atomicExchange(
        heads[cellIndex],
        index
    );

    nextIndex[index] = previousHead;
}
)GLSL";

// Model:
//
//   - Every particle has a species.
//   - Every species pair has a directional interaction rule.
//   - Positive rule values produce attraction.
//   - Negative rule values produce repulsion.
//   - A universal short-range repulsion prevents overlap.
//   - Friction exponentially reduces velocity.
//   - The domain uses periodic boundaries.
//
// All particle calculations are performed on the GPU.

const char* UPDATE_SHADER = R"GLSL(
#version 430 core

layout(local_size_x = 256) in;


// -------------------------------------------------------------
// PARTICLE STRUCTURE
// -------------------------------------------------------------

struct Particle {
    vec4 positionVelocity;
    uvec4 metadata;
};


// -------------------------------------------------------------
// GPU BUFFERS
// -------------------------------------------------------------

layout(std430, binding = 0) readonly buffer ParticleInput {
    Particle inputParticles[];
};

layout(std430, binding = 1) writeonly buffer ParticleOutput {
    Particle outputParticles[];
};

layout(std430, binding = 2) readonly buffer CellHeads {
    uint heads[];
};

layout(std430, binding = 3) readonly buffer NextIndices {
    uint nextIndex[];
};

layout(std430, binding = 4) readonly buffer InteractionRules {
    float interactionRules[];
};


// -------------------------------------------------------------
// UNIFORMS
// -------------------------------------------------------------

uniform uint uParticleCount;

uniform uint uGridSizeX;
uniform uint uGridSizeY;

uniform float uAspect;

uniform float uInteractionRadius;
uniform float uRepulsionRatio;
uniform float uForceStrength;

uniform float uDt;
uniform float uFrictionFactor;


// -------------------------------------------------------------
// PARTICLE LIFE INTERACTION FUNCTION
// -------------------------------------------------------------
//
// normalizedDistance is distance / interactionRadius.
//
// The short-range region is universally repulsive.
//
// Beyond that region, the species interaction coefficient
// determines attraction or repulsion.
//
// =============================================================

float calculateForce(
    float normalizedDistance,
    float attraction
) {
    if (normalizedDistance < uRepulsionRatio) {
        return (
            normalizedDistance / uRepulsionRatio
        ) - 1.0;
    }

    float edgeDistance = abs(
        2.0 * normalizedDistance
        - 1.0
        - uRepulsionRatio
    );

    return attraction * (
        1.0
        - edgeDistance / (1.0 - uRepulsionRatio)
    );
}


// =============================================================
// MAIN COMPUTE KERNEL
// =============================================================

void main() {
    uint index = gl_GlobalInvocationID.x;

    if (index >= uParticleCount) {
        return;
    }


    // ---------------------------------------------------------
    // CURRENT PARTICLE
    // ---------------------------------------------------------

    Particle particle = inputParticles[index];

    vec2 position =
        particle.positionVelocity.xy;

    vec2 velocity =
        particle.positionVelocity.zw;

    uint ownType =
        particle.metadata.x;


    // ---------------------------------------------------------
    // FIND CURRENT GRID CELL
    // ---------------------------------------------------------

    ivec2 centerCell = ivec2(
        floor(
            position * vec2(
                float(uGridSizeX),
                float(uGridSizeY)
            )
        )
    );

    centerCell.x = clamp(
        centerCell.x,
        0,
        int(uGridSizeX) - 1
    );

    centerCell.y = clamp(
        centerCell.y,
        0,
        int(uGridSizeY) - 1
    );


    // Accumulated interaction acceleration.
    //
    // X is expressed in physical domain units.
    // Y is expressed in physical domain units.

    vec2 totalAcceleration = vec2(0.0);


    // ---------------------------------------------------------
    // SEARCH NEIGHBORING CELLS
    // ---------------------------------------------------------
    //
    // The spatial grid is configured so that a 3x3
    // neighborhood covers the interaction radius.
    //
    // When a dimension has exactly three cells, these
    // offsets visit all its cells without duplication.
    //
    // ---------------------------------------------------------

    for (int offsetY = -1; offsetY <= 1; ++offsetY) {
        for (int offsetX = -1; offsetX <= 1; ++offsetX) {

            ivec2 neighborCell =
                centerCell + ivec2(
                    offsetX,
                    offsetY
                );


            // -------------------------------------------------
            // PERIODIC GRID BOUNDARIES
            // -------------------------------------------------

            neighborCell.x = (
                neighborCell.x + int(uGridSizeX)
            ) % int(uGridSizeX);

            neighborCell.y = (
                neighborCell.y + int(uGridSizeY)
            ) % int(uGridSizeY);


            uint cellIndex =
                uint(neighborCell.x)
                + uint(neighborCell.y) * uGridSizeX;


            // -------------------------------------------------
            // TRAVERSE CELL LINKED LIST
            // -------------------------------------------------

            uint otherIndex = heads[cellIndex];

            while (otherIndex != 0xFFFFFFFFu) {

                if (
                    otherIndex != index
                    && otherIndex < uParticleCount
                ) {

                    Particle other =
                        inputParticles[otherIndex];

                    uint otherType =
                        other.metadata.x;


                    // -----------------------------------------
                    // MINIMUM-IMAGE DISPLACEMENT
                    // -----------------------------------------

                    vec2 displacement =
                        other.positionVelocity.xy - position;

                    // Periodic domain: [0,1) x [0,1).
                    displacement -= round(displacement);


                    // -----------------------------------------
                    // RECTANGULAR DOMAIN METRIC
                    // -----------------------------------------
                    //
                    // The X coordinate is scaled by the
                    // framebuffer aspect ratio.
                    //
                    // This keeps the interaction radius
                    // physically consistent on screen.
                    //
                    // -----------------------------------------

                    displacement.x *= uAspect;

                    float distance = length(displacement);


                    // -----------------------------------------
                    // INTERACTION RANGE
                    // -----------------------------------------

                    if (
                        distance > 1.0e-7
                        && distance < uInteractionRadius
                    ) {

                        float normalizedDistance =
                            distance / uInteractionRadius;


                        // -------------------------------------
                        // DIRECTIONAL SPECIES RULE
                        // -------------------------------------
                        //
                        // Rule A(i,j):
                        // interaction felt by species i
                        // because of species j.
                        //
                        // This matrix is not necessarily
                        // symmetric.
                        //
                        // -------------------------------------

                        uint ruleIndex =
                            ownType * 8u + otherType;

                        float attraction =
                            interactionRules[ruleIndex];


                        // -------------------------------------
                        // RADIAL FORCE
                        // -------------------------------------

                        float force = calculateForce(
                            normalizedDistance,
                            attraction
                        );

                        vec2 direction =
                            displacement / distance;

                        totalAcceleration +=
                            direction * force;
                    }
                }

                otherIndex = nextIndex[otherIndex];
            }
        }
    }


    // ---------------------------------------------------------
    // FRICTION
    // ---------------------------------------------------------
    //
    // Exponential friction:
    //
    //   v(t + dt) = v(t) * 2^(-dt / halfLife)
    //
    // This makes friction independent of frame rate.
    //
    // ---------------------------------------------------------

    velocity *= uFrictionFactor;


    // ---------------------------------------------------------
    // FORCE INTEGRATION
    // ---------------------------------------------------------

    velocity += totalAcceleration
        * (
            uInteractionRadius
            * uForceStrength
            * uDt
        );


    // ---------------------------------------------------------
    // POSITION INTEGRATION
    // ---------------------------------------------------------
    //
    // Velocity is represented in physical domain units.
    // X must therefore be divided by the aspect ratio
    // when converted back to normalized coordinates.
    //
    // ---------------------------------------------------------

    position.x +=
        velocity.x * uDt / uAspect;

    position.y +=
        velocity.y * uDt;


    // ---------------------------------------------------------
    // PERIODIC POSITION
    // ---------------------------------------------------------

    position = fract(position);


    // ---------------------------------------------------------
    // WRITE OUTPUT PARTICLE
    // ---------------------------------------------------------

    Particle result;

    result.positionVelocity = vec4(
        position,
        velocity
    );

    result.metadata = particle.metadata;

    outputParticles[index] = result;
}
)GLSL";


}

Simulation::Simulation()
    : randomEngine_(std::random_device{}()) {

    colors_ = {{
        {0.95f, 0.22f, 0.30f, 1.0f},
        {0.20f, 0.55f, 1.00f, 1.0f},
        {0.20f, 0.88f, 0.55f, 1.0f},
        {1.00f, 0.72f, 0.18f, 1.0f},
        {0.72f, 0.38f, 1.00f, 1.0f},
        {0.10f, 0.85f, 0.90f, 1.0f},
        {1.00f, 0.42f, 0.72f, 1.0f},
        {0.80f, 0.88f, 0.95f, 1.0f}
    }};

    // The constructor may run before OpenGL initialization.
    // uploadRules() checks whether the GPU buffer exists.

    randomizeRules();
}


Simulation::~Simulation() {
    shutdown();
}


uint32_t Simulation::clampParticleCount(uint32_t count) {
    return std::clamp(
        count,
        1u,
        1000000u
    );
}


uint32_t Simulation::clampSpeciesCount(uint32_t count) {
    return std::clamp(
        count,
        2u,
        MAX_SPECIES
    );
}


GLuint Simulation::compileComputeShader(
    const char* source
) {
    if (!source) {
        throw std::runtime_error(
            "Compute shader source is null."
        );
    }

    GLuint shader = glCreateShader(
        GL_COMPUTE_SHADER
    );

    if (!shader) {
        throw std::runtime_error(
            "glCreateShader failed."
        );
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
                std::max(logLength, 1)
            ),
            '\0'
        );

        glGetShaderInfoLog(
            shader,
            logLength,
            nullptr,
            log.data()
        );

        std::cerr
            << "\n========================================\n"
            << "COMPUTE SHADER COMPILATION ERROR\n"
            << "========================================\n"
            << log
            << "\n========================================\n";

        glDeleteShader(shader);

        throw std::runtime_error(
            "Failed to compile compute shader."
        );
    }

    return shader;
}


GLuint Simulation::createComputeProgram(
    const char* source
) {
    GLuint shader = compileComputeShader(source);

    GLuint program = glCreateProgram();

    if (!program) {
        glDeleteShader(shader);

        throw std::runtime_error(
            "glCreateProgram failed."
        );
    }

    glAttachShader(
        program,
        shader
    );

    glLinkProgram(program);

    glDetachShader(
        program,
        shader
    );

    glDeleteShader(shader);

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
                std::max(logLength, 1)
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
            << "COMPUTE PROGRAM LINK ERROR\n"
            << "========================================\n"
            << log
            << "\n========================================\n";

        glDeleteProgram(program);

        throw std::runtime_error(
            "Failed to link compute program."
        );
    }

    return program;
}


GLint Simulation::uniformLocation(
    GLuint program,
    const char* name
) const {
    return glGetUniformLocation(
        program,
        name
    );
}


void Simulation::setUniform1ui(
    GLuint program,
    const char* name,
    uint32_t value
) const {
    const GLint location =
        uniformLocation(program, name);

    if (location >= 0) {
        glUniform1ui(
            location,
            value
        );
    }
}


void Simulation::setUniform1f(
    GLuint program,
    const char* name,
    float value
) const {
    const GLint location =
        uniformLocation(program, name);

    if (location >= 0) {
        glUniform1f(
            location,
            value
        );
    }
}


void Simulation::createPrograms() {
    clearGridProgram_ = createComputeProgram(
        CLEAR_GRID_SHADER
    );

    buildGridProgram_ = createComputeProgram(
        BUILD_GRID_SHADER
    );

    updateProgram_ = createComputeProgram(
        UPDATE_SHADER
    );
}


void Simulation::createBuffers() {
    if (capacity_ == 0) {
        throw std::runtime_error(
            "Particle capacity must be greater than zero."
        );
    }

    const GLsizeiptr particleBufferSize =
        static_cast<GLsizeiptr>(
            static_cast<size_t>(capacity_)
            * sizeof(GpuParticle)
        );

    const GLsizeiptr indexBufferSize =
        static_cast<GLsizeiptr>(
            static_cast<size_t>(capacity_)
            * sizeof(uint32_t)
        );


    glGenBuffers(
        2,
        particleBuffers_
    );

    for (GLuint buffer : particleBuffers_) {
        glBindBuffer(
            GL_SHADER_STORAGE_BUFFER,
            buffer
        );

        glBufferData(
            GL_SHADER_STORAGE_BUFFER,
            particleBufferSize,
            nullptr,
            GL_DYNAMIC_COPY
        );
    }


    glGenBuffers(
        1,
        &nextParticleBuffer_
    );

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        nextParticleBuffer_
    );

    glBufferData(
        GL_SHADER_STORAGE_BUFFER,
        indexBufferSize,
        nullptr,
        GL_DYNAMIC_COPY
    );


    glGenBuffers(
        1,
        &rulesBuffer_
    );

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        rulesBuffer_
    );

    glBufferData(
        GL_SHADER_STORAGE_BUFFER,
        static_cast<GLsizeiptr>(
            rules_.size() * sizeof(float)
        ),
        rules_.data(),
        GL_DYNAMIC_DRAW
    );


    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        0
    );

    glMemoryBarrier(
        GL_BUFFER_UPDATE_BARRIER_BIT
        | GL_SHADER_STORAGE_BARRIER_BIT
    );

    if (
        particleBuffers_[0] == 0
        || particleBuffers_[1] == 0
        || nextParticleBuffer_ == 0
        || rulesBuffer_ == 0
    ) {
        throw std::runtime_error(
            "Failed to create one or more GPU buffers."
        );
    }
}


bool Simulation::initialize(uint32_t capacity) {
    if (initialized_) {
        return true;
    }

    try {
        capacity_ = clampParticleCount(capacity);

        createPrograms();
        createBuffers();

        // Creates the initial spatial grid.
        resizeGrid();

        initialized_ = true;

        uploadRules();

        return true;
    } catch (const std::exception& error) {
        std::cerr
            << "Simulation initialization failed: "
            << error.what()
            << '\n';

        shutdown();

        return false;
    }
}


void Simulation::shutdown() {
    if (
        particleBuffers_[0] != 0
        || particleBuffers_[1] != 0
    ) {
        glDeleteBuffers(
            2,
            particleBuffers_
        );

        particleBuffers_[0] = 0;
        particleBuffers_[1] = 0;
    }

    if (cellHeadsBuffer_ != 0) {
        glDeleteBuffers(
            1,
            &cellHeadsBuffer_
        );

        cellHeadsBuffer_ = 0;
    }

    if (nextParticleBuffer_ != 0) {
        glDeleteBuffers(
            1,
            &nextParticleBuffer_
        );

        nextParticleBuffer_ = 0;
    }

    if (rulesBuffer_ != 0) {
        glDeleteBuffers(
            1,
            &rulesBuffer_
        );

        rulesBuffer_ = 0;
    }

    if (clearGridProgram_ != 0) {
        glDeleteProgram(clearGridProgram_);
        clearGridProgram_ = 0;
    }

    if (buildGridProgram_ != 0) {
        glDeleteProgram(buildGridProgram_);
        buildGridProgram_ = 0;
    }

    if (updateProgram_ != 0) {
        glDeleteProgram(updateProgram_);
        updateProgram_ = 0;
    }

    capacity_ = 0;
    particleCount_ = 0;

    gridSizeX_ = 0;
    gridSizeY_ = 0;
    gridCellCount_ = 0;

    currentBuffer_ = 0;

    stepCount_ = 0;
    accumulator_ = 0.0;

    paused_ = false;
    initialized_ = false;
}

// A cell must be at least as large as the interaction radius.
//
// For very narrow aspect ratios, the minimum of three cells
// means the shader searches all cells in that dimension.

void Simulation::resizeGrid() {
    const float radius = std::clamp(
        parameters_.interactionRadius,
        MIN_INTERACTION_RADIUS,
        MAX_INTERACTION_RADIUS
    );

    const float aspect = std::clamp(
        aspectRatio_,
        MIN_ASPECT_RATIO,
        MAX_ASPECT_RATIO
    );


    const uint32_t newGridSizeX = std::max(
        3u,
        static_cast<uint32_t>(
            std::floor(aspect / radius)
        )
    );

    const uint32_t newGridSizeY = std::max(
        3u,
        static_cast<uint32_t>(
            std::floor(1.0f / radius)
        )
    );


    if (
        newGridSizeX == gridSizeX_
        && newGridSizeY == gridSizeY_
        && cellHeadsBuffer_ != 0
    ) {
        return;
    }


    gridSizeX_ = newGridSizeX;
    gridSizeY_ = newGridSizeY;

    gridCellCount_ =
        gridSizeX_ * gridSizeY_;


    if (cellHeadsBuffer_ != 0) {
        glDeleteBuffers(
            1,
            &cellHeadsBuffer_
        );

        cellHeadsBuffer_ = 0;
    }


    glGenBuffers(
        1,
        &cellHeadsBuffer_
    );

    if (cellHeadsBuffer_ == 0) {
        throw std::runtime_error(
            "Failed to create spatial grid buffer."
        );
    }

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        cellHeadsBuffer_
    );

    glBufferData(
        GL_SHADER_STORAGE_BUFFER,
        static_cast<GLsizeiptr>(
            static_cast<size_t>(gridCellCount_)
            * sizeof(uint32_t)
        ),
        nullptr,
        GL_DYNAMIC_COPY
    );

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        0
    );
}


void Simulation::setAspectRatio(float ratio) {
    if (
        !std::isfinite(ratio)
        || ratio <= 0.0f
    ) {
        return;
    }

    ratio = std::clamp(
        ratio,
        MIN_ASPECT_RATIO,
        MAX_ASPECT_RATIO
    );

    if (
        std::abs(aspectRatio_ - ratio) < 0.0001f
    ) {
        return;
    }

    aspectRatio_ = ratio;

    if (initialized_) {
        resizeGrid();
    }
}


void Simulation::uploadRules() {
    if (rulesBuffer_ == 0) {
        return;
    }

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        rulesBuffer_
    );

    glBufferSubData(
        GL_SHADER_STORAGE_BUFFER,
        0,
        static_cast<GLsizeiptr>(
            rules_.size() * sizeof(float)
        ),
        rules_.data()
    );

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        0
    );

    glMemoryBarrier(
        GL_BUFFER_UPDATE_BARRIER_BIT
        | GL_SHADER_STORAGE_BARRIER_BIT
    );
}


void Simulation::reset(
    uint32_t particleCount,
    uint32_t speciesCount
) {
    if (!initialized_) {
        return;
    }

    particleCount = clampParticleCount(
        particleCount
    );

    speciesCount = clampSpeciesCount(
        speciesCount
    );

    particleCount = std::min(
        particleCount,
        capacity_
    );

    speciesCount_ = speciesCount;
    particleCount_ = particleCount;


    std::uniform_real_distribution<float> positionDistribution(
        0.0f,
        1.0f
    );

    std::uniform_int_distribution<uint32_t> typeDistribution(
        0u,
        speciesCount_ - 1u
    );


    std::vector<GpuParticle> particles(
        particleCount_
    );

    for (GpuParticle& particle : particles) {
        particle.x = positionDistribution(randomEngine_);
        particle.y = positionDistribution(randomEngine_);

        // Initial velocity is zero.
        // Motion emerges from particle interactions.
        particle.vx = 0.0f;
        particle.vy = 0.0f;

        particle.type = typeDistribution(randomEngine_);

        particle.padding0 = 0;
        particle.padding1 = 0;
        particle.padding2 = 0;
    }


    currentBuffer_ = 0;


    // Both buffers receive identical initial conditions.
    // This prevents interpolation artifacts after reset.

    for (uint32_t i = 0; i < 2; ++i) {
        glBindBuffer(
            GL_SHADER_STORAGE_BUFFER,
            particleBuffers_[i]
        );

        glBufferSubData(
            GL_SHADER_STORAGE_BUFFER,
            0,
            static_cast<GLsizeiptr>(
                static_cast<size_t>(particleCount_)
                * sizeof(GpuParticle)
            ),
            particles.data()
        );
    }

    glBindBuffer(
        GL_SHADER_STORAGE_BUFFER,
        0
    );

    glMemoryBarrier(
        GL_BUFFER_UPDATE_BARRIER_BIT
        | GL_SHADER_STORAGE_BARRIER_BIT
        | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT
    );


    accumulator_ = 0.0;
    stepCount_ = 0;

    paused_ = false;
}


void Simulation::setPaused(bool value) {
    if (paused_ == value) {
        return;
    }

    paused_ = value;

    // Avoid carrying fractional time across pause/resume.
    accumulator_ = 0.0;
}


void Simulation::togglePause() {
    setPaused(!paused_);
}


bool Simulation::paused() const {
    return paused_;
}


void Simulation::randomizeRules() {
    std::uniform_real_distribution<float> distribution(
        -1.0f,
        1.0f
    );

    for (float& value : rules_) {
        value = distribution(randomEngine_);
    }

    uploadRules();
}

void Simulation::randomizeUniverse() {
    randomizeRules();

    if (initialized_) {
        reset(
            particleCount_,
            speciesCount_
        );
    }
}

// A(i,j) = A(j,i)
//
// This is optional. The default model allows asymmetric
// interactions, which can produce directional behavior.

void Simulation::symmetrizeRules() {
    for (uint32_t row = 0; row < speciesCount_; ++row) {
        for (
            uint32_t column = row + 1;
            column < speciesCount_;
            ++column
        ) {
            const size_t indexA =
                static_cast<size_t>(row)
                * MAX_SPECIES
                + column;

            const size_t indexB =
                static_cast<size_t>(column)
                * MAX_SPECIES
                + row;

            const float average = 0.5f * (
                rules_[indexA]
                + rules_[indexB]
            );

            rules_[indexA] = average;
            rules_[indexB] = average;
        }
    }

    uploadRules();
}


void Simulation::setSpeciesCount(uint32_t count) {
    count = clampSpeciesCount(count);

    if (count == speciesCount_) {
        return;
    }

    speciesCount_ = count;

    randomizeRules();

    if (initialized_) {
        reset(
            particleCount_,
            speciesCount_
        );
    }
}


void Simulation::setParticleCount(uint32_t count) {
    count = clampParticleCount(count);

    if (initialized_) {
        count = std::min(
            count,
            capacity_
        );

        reset(
            count,
            speciesCount_
        );
    }
}


void Simulation::setRule(
    uint32_t sourceSpecies,
    uint32_t targetSpecies,
    float value
) {
    if (
        sourceSpecies >= speciesCount_
        || targetSpecies >= speciesCount_
    ) {
        return;
    }

    if (!std::isfinite(value)) {
        return;
    }

    value = std::clamp(
        value,
        -1.0f,
        1.0f
    );

    const size_t index =
        static_cast<size_t>(sourceSpecies)
        * MAX_SPECIES
        + targetSpecies;

    rules_[index] = value;

    uploadRules();
}


float Simulation::rule(
    uint32_t sourceSpecies,
    uint32_t targetSpecies
) const {
    if (
        sourceSpecies >= speciesCount_
        || targetSpecies >= speciesCount_
    ) {
        return 0.0f;
    }

    const size_t index =
        static_cast<size_t>(sourceSpecies)
        * MAX_SPECIES
        + targetSpecies;

    return rules_[index];
}


SimulationParameters& Simulation::parameters() {
    return parameters_;
}


const SimulationParameters& Simulation::parameters() const {
    return parameters_;
}


const std::array<ParticleColor, MAX_SPECIES>&
Simulation::colors() const {
    return colors_;
}


const std::array<
    float,
    MAX_SPECIES * MAX_SPECIES
>& Simulation::rules() const {
    return rules_;
}

uint32_t Simulation::particleCount() const {
    return particleCount_;
}

uint32_t Simulation::speciesCount() const {
    return speciesCount_;
}

uint32_t Simulation::capacity() const {
    return capacity_;
}

uint64_t Simulation::stepCount() const {
    return stepCount_;
}

GLuint Simulation::particleBuffer() const {
    return particleBuffers_[currentBuffer_];
}


GLuint Simulation::previousParticleBuffer() const {
    return particleBuffers_[1u - currentBuffer_];
}

// The renderer interpolates between the previous and current
// simulation states.
//
// If paused, display the exact current state.

float Simulation::interpolationAlpha() const {
    if (
        paused_
        || parameters_.simulationSpeed <= 0.0f
    ) {
        return 1.0f;
    }

    const float dt = std::clamp(
        parameters_.timeStep,
        MIN_TIME_STEP,
        MAX_TIME_STEP
    );

    if (dt <= 0.0f) {
        return 1.0f;
    }

    return std::clamp(
        static_cast<float>(
            accumulator_ / static_cast<double>(dt)
        ),
        0.0f,
        1.0f
    );
}


void Simulation::clearGrid() {
    if (
        !clearGridProgram_
        || !cellHeadsBuffer_
        || gridCellCount_ == 0
    ) {
        return;
    }

    glUseProgram(clearGridProgram_);

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        2,
        cellHeadsBuffer_
    );

    setUniform1ui(
        clearGridProgram_,
        "uCellCount",
        gridCellCount_
    );

    const uint32_t groups =
        (gridCellCount_ + WORKGROUP_SIZE - 1)
        / WORKGROUP_SIZE;

    glDispatchCompute(
        groups,
        1,
        1
    );

    glMemoryBarrier(
        GL_SHADER_STORAGE_BARRIER_BIT
    );
}


void Simulation::buildGrid() {
    if (
        !buildGridProgram_
        || particleCount_ == 0
    ) {
        return;
    }

    glUseProgram(buildGridProgram_);

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        0,
        particleBuffers_[currentBuffer_]
    );

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        2,
        cellHeadsBuffer_
    );

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        3,
        nextParticleBuffer_
    );

    setUniform1ui(
        buildGridProgram_,
        "uParticleCount",
        particleCount_
    );

    setUniform1ui(
        buildGridProgram_,
        "uGridSizeX",
        gridSizeX_
    );

    setUniform1ui(
        buildGridProgram_,
        "uGridSizeY",
        gridSizeY_
    );

    const uint32_t groups =
        (particleCount_ + WORKGROUP_SIZE - 1)
        / WORKGROUP_SIZE;

    glDispatchCompute(
        groups,
        1,
        1
    );

    // Ensures atomic cell insertion and linked-list writes
    // are visible to the interaction kernel.
    glMemoryBarrier(
        GL_SHADER_STORAGE_BARRIER_BIT
    );
}


void Simulation::updateParticles(float dt) {
    if (
        !updateProgram_
        || particleCount_ == 0
    ) {
        return;
    }


    const float radius = std::clamp(
        parameters_.interactionRadius,
        MIN_INTERACTION_RADIUS,
        MAX_INTERACTION_RADIUS
    );

    const float beta = std::clamp(
        parameters_.repulsionRatio,
        MIN_BETA,
        MAX_BETA
    );

    const float force = std::clamp(
        parameters_.forceStrength,
        MIN_FORCE,
        MAX_FORCE
    );

    const float halfLife = std::clamp(
        parameters_.frictionHalfLife,
        MIN_HALF_LIFE,
        MAX_HALF_LIFE
    );


    const float frictionFactor = std::exp2(
        -dt / halfLife
    );


    const uint32_t outputBuffer =
        1u - currentBuffer_;


    glUseProgram(updateProgram_);

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        0,
        particleBuffers_[currentBuffer_]
    );

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        1,
        particleBuffers_[outputBuffer]
    );

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        2,
        cellHeadsBuffer_
    );

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        3,
        nextParticleBuffer_
    );

    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        4,
        rulesBuffer_
    );


    setUniform1ui(
        updateProgram_,
        "uParticleCount",
        particleCount_
    );


    setUniform1ui(
        updateProgram_,
        "uGridSizeX",
        gridSizeX_
    );

    setUniform1ui(
        updateProgram_,
        "uGridSizeY",
        gridSizeY_
    );

    setUniform1f(
        updateProgram_,
        "uAspect",
        aspectRatio_
    );

    setUniform1f(
        updateProgram_,
        "uInteractionRadius",
        radius
    );

    setUniform1f(
        updateProgram_,
        "uRepulsionRatio",
        beta
    );

    setUniform1f(
        updateProgram_,
        "uForceStrength",
        force
    );

    setUniform1f(
        updateProgram_,
        "uDt",
        dt
    );

    setUniform1f(
        updateProgram_,
        "uFrictionFactor",
        frictionFactor
    );

    const uint32_t groups =
        (particleCount_ + WORKGROUP_SIZE - 1)
        / WORKGROUP_SIZE;

    glDispatchCompute(
        groups,
        1,
        1
    );


    glMemoryBarrier(
        GL_SHADER_STORAGE_BARRIER_BIT
        | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT
    );


    // The newly written buffer becomes current only after
    // the compute dispatch has been issued.
    currentBuffer_ = outputBuffer;
}

void Simulation::executeStep(float dt) {
    if (
        !initialized_
        || particleCount_ == 0
    ) {
        return;
    }

    resizeGrid();

    // The order is important:
    //
    // 1. Clear cell heads.
    // 2. Insert all particles into the grid.
    // 3. Evaluate interactions and update positions.

    clearGrid();
    buildGrid();
    updateParticles(dt);

    ++stepCount_;
}


void Simulation::singleStep() {
    if (
        !initialized_
        || particleCount_ == 0
    ) {
        return;
    }

    const float dt = std::clamp(
        parameters_.timeStep,
        MIN_TIME_STEP,
        MAX_TIME_STEP
    );

    // Do not carry fractional time into a manual step.
    accumulator_ = 0.0;

    executeStep(dt);
}


// 
// REAL-TIME UPDATE
//
// Fixed-step integration:
//
//   - The frame delta is accumulated.
//   - The simulation advances only in fixed time steps.
//   - Simulation speed scales the simulation clock.
//   - A maximum number of substeps avoids long stalls.

void Simulation::update(float frameDelta) {
    if (
        !initialized_
        || paused_
        || particleCount_ == 0
    ) {
        return;
    }

    if (
        !std::isfinite(frameDelta)
        || frameDelta < 0.0f
    ) {
        return;
    }

    const float dt = std::clamp(
        parameters_.timeStep,
        MIN_TIME_STEP,
        MAX_TIME_STEP
    );

    const float speed = std::clamp(
        parameters_.simulationSpeed,
        0.0f,
        2.0f
    );

    if (speed <= 0.0f) {
        accumulator_ = 0.0;
        return;
    }


    const double safeFrameDelta = std::min(
        static_cast<double>(frameDelta),
        0.1
    );

    accumulator_ +=
        safeFrameDelta * static_cast<double>(speed);


    // ---------------------------------------------------------
    // FIXED-STEP LOOP
    // ---------------------------------------------------------

    constexpr uint32_t MAX_STEPS_PER_FRAME = 8;

    uint32_t steps = 0;

    while (
        accumulator_ >= static_cast<double>(dt)
        && steps < MAX_STEPS_PER_FRAME
    ) {
        executeStep(dt);

        accumulator_ -= static_cast<double>(dt);

        ++steps;
    }


    // ---------------------------------------------------------
    // PREVENT UNBOUNDED BACKLOG
    // ---------------------------------------------------------
    //
    // If the GPU cannot keep up, discard whole unprocessed
    // steps but preserve the fractional interpolation remainder.
    //
    // This prevents the simulation from continuously trying
    // to catch up while the interface becomes unresponsive.
    //
    // ---------------------------------------------------------

    if (steps == MAX_STEPS_PER_FRAME) {
        accumulator_ = std::fmod(
            accumulator_,
            static_cast<double>(dt)
        );
    }
}

}
