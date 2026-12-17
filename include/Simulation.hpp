
#pragma once

#include <glad.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>

namespace particlelife {

constexpr uint32_t MAX_SPECIES = 8;

struct alignas(16) GpuParticle {
    float x;
    float y;
    float vx;
    float vy;

    uint32_t type;
    uint32_t padding0;
    uint32_t padding1;
    uint32_t padding2;
};

static_assert(sizeof(GpuParticle) == 32);
static_assert(offsetof(GpuParticle, type) == 16);

struct ParticleColor {
    float r;
    float g;
    float b;
    float a;
};

struct SimulationParameters {
    float interactionRadius = 0.10f;
    float repulsionRatio = 0.30f;
    float forceStrength = 10.0f;

    // Meia-vida da velocidade devido ao atrito.
    float frictionHalfLife = 0.04f;

    // Integração em passo fixo.
    float timeStep = 1.0f / 120.0f;

    // Velocidade do relógio da simulação.
    float simulationSpeed = 0.45f;
};

class Simulation {
public:
    Simulation();
    ~Simulation();

    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    bool initialize(uint32_t capacity = 65536);
    void shutdown();

    void reset(
        uint32_t particleCount = 9000,
        uint32_t speciesCount = 5
    );

    void update(float frameDelta);
    void singleStep();

    void setPaused(bool value);
    void togglePause();
    bool paused() const;

    void setAspectRatio(float ratio);

    void randomizeRules();
    void randomizeUniverse();
    void symmetrizeRules();

    void setSpeciesCount(uint32_t count);
    void setParticleCount(uint32_t count);

    void setRule(
        uint32_t sourceSpecies,
        uint32_t targetSpecies,
        float value
    );

    float rule(
        uint32_t sourceSpecies,
        uint32_t targetSpecies
    ) const;

    SimulationParameters& parameters();
    const SimulationParameters& parameters() const;

    const std::array<ParticleColor, MAX_SPECIES>& colors() const;
    const std::array<float, MAX_SPECIES * MAX_SPECIES>& rules() const;

    uint32_t particleCount() const;
    uint32_t speciesCount() const;
    uint32_t capacity() const;

    uint64_t stepCount() const;

    // Buffer mais recente.
    GLuint particleBuffer() const;

    // Buffer do estado imediatamente anterior.
    GLuint previousParticleBuffer() const;

    // Fator para interpolar os dois estados durante a renderização.
    float interpolationAlpha() const;

private:
    static constexpr uint32_t WORKGROUP_SIZE = 256;

    GLuint particleBuffers_[2] = {0, 0};
    GLuint cellHeadsBuffer_ = 0;
    GLuint nextParticleBuffer_ = 0;
    GLuint rulesBuffer_ = 0;

    GLuint clearGridProgram_ = 0;
    GLuint buildGridProgram_ = 0;
    GLuint updateProgram_ = 0;

    uint32_t capacity_ = 0;
    uint32_t particleCount_ = 0;
    uint32_t speciesCount_ = 5;

    uint32_t currentBuffer_ = 0;

    // Grade espacial retangular.
    uint32_t gridSizeX_ = 0;
    uint32_t gridSizeY_ = 0;
    uint32_t gridCellCount_ = 0;

    float aspectRatio_ = 16.0f / 9.0f;

    bool initialized_ = false;
    bool paused_ = false;

    uint64_t stepCount_ = 0;
    double accumulator_ = 0.0;

    SimulationParameters parameters_;

    std::array<float, MAX_SPECIES * MAX_SPECIES> rules_{};
    std::array<ParticleColor, MAX_SPECIES> colors_{};

    std::mt19937 randomEngine_;

    void createPrograms();
    void createBuffers();
    void resizeGrid();
    void uploadRules();

    void executeStep(float dt);

    void clearGrid();
    void buildGrid();
    void updateParticles(float dt);

    GLuint compileComputeShader(const char* source);
    GLuint createComputeProgram(const char* source);

    GLint uniformLocation(
        GLuint program,
        const char* name
    ) const;

    void setUniform1ui(
        GLuint program,
        const char* name,
        uint32_t value
    ) const;

    void setUniform1f(
        GLuint program,
        const char* name,
        float value
    ) const;

    static uint32_t clampParticleCount(uint32_t count);
    static uint32_t clampSpeciesCount(uint32_t count);
};

}