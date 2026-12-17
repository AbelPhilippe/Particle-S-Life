
#include <glad.h>
#include <GLFW/glfw3.h>

#include "Simulation.hpp"
#include "Renderer.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>

using namespace particlelife;

namespace {

bool showInterface = true;

bool showControls = true;
bool showMatrix = true;
bool showTelemetry = true;

int desiredParticleCount = 9000;

bool previousSpace = false;
bool previousRandom = false;
bool previousF1 = false;

void setupStyle() {
    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding = 6.0f;
    style.ChildRounding = 5.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 4.0f;

    style.WindowPadding = ImVec2(15.0f, 14.0f);
    style.FramePadding = ImVec2(9.0f, 7.0f);
    style.ItemSpacing = ImVec2(9.0f, 9.0f);
    style.ItemInnerSpacing = ImVec2(7.0f, 6.0f);

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;

    style.GrabMinSize = 13.0f;
    style.ScrollbarSize = 13.0f;

    style.WindowTitleAlign = ImVec2(0.02f, 0.5f);

    ImVec4* c = style.Colors;

    c[ImGuiCol_WindowBg] =
        ImVec4(0.035f, 0.043f, 0.065f, 0.94f);

    c[ImGuiCol_ChildBg] =
        ImVec4(0.045f, 0.055f, 0.080f, 0.75f);

    c[ImGuiCol_PopupBg] =
        ImVec4(0.045f, 0.055f, 0.080f, 0.98f);

    c[ImGuiCol_Border] =
        ImVec4(0.16f, 0.22f, 0.32f, 0.85f);

    c[ImGuiCol_TitleBg] =
        ImVec4(0.035f, 0.050f, 0.080f, 1.0f);

    c[ImGuiCol_TitleBgActive] =
        ImVec4(0.065f, 0.100f, 0.155f, 1.0f);

    c[ImGuiCol_TitleBgCollapsed] =
        ImVec4(0.035f, 0.050f, 0.080f, 0.9f);

    c[ImGuiCol_FrameBg] =
        ImVec4(0.075f, 0.095f, 0.140f, 1.0f);

    c[ImGuiCol_FrameBgHovered] =
        ImVec4(0.12f, 0.17f, 0.25f, 1.0f);

    c[ImGuiCol_FrameBgActive] =
        ImVec4(0.15f, 0.22f, 0.33f, 1.0f);

    c[ImGuiCol_Button] =
        ImVec4(0.10f, 0.17f, 0.28f, 1.0f);

    c[ImGuiCol_ButtonHovered] =
        ImVec4(0.16f, 0.27f, 0.43f, 1.0f);

    c[ImGuiCol_ButtonActive] =
        ImVec4(0.20f, 0.34f, 0.52f, 1.0f);

    c[ImGuiCol_Header] =
        ImVec4(0.10f, 0.18f, 0.29f, 0.85f);

    c[ImGuiCol_HeaderHovered] =
        ImVec4(0.15f, 0.25f, 0.40f, 1.0f);

    c[ImGuiCol_HeaderActive] =
        ImVec4(0.19f, 0.31f, 0.49f, 1.0f);

    c[ImGuiCol_CheckMark] =
        ImVec4(0.35f, 0.74f, 1.0f, 1.0f);

    c[ImGuiCol_SliderGrab] =
        ImVec4(0.24f, 0.57f, 0.90f, 1.0f);

    c[ImGuiCol_SliderGrabActive] =
        ImVec4(0.37f, 0.72f, 1.0f, 1.0f);

    c[ImGuiCol_ResizeGrip] =
        ImVec4(0.24f, 0.52f, 0.83f, 0.40f);

    c[ImGuiCol_ResizeGripHovered] =
        ImVec4(0.30f, 0.66f, 1.0f, 0.80f);

    c[ImGuiCol_ResizeGripActive] =
        ImVec4(0.39f, 0.77f, 1.0f, 1.0f);

    c[ImGuiCol_Separator] =
        ImVec4(0.16f, 0.22f, 0.32f, 0.85f);

    c[ImGuiCol_TableHeaderBg] =
        ImVec4(0.065f, 0.090f, 0.135f, 1.0f);
}


void drawSlider(
    const char* label,
    const char* id,
    float& value,
    float minimum,
    float maximum,
    const char* format
) {
    ImGui::TextWrapped("%s", label);

    // Always use the full available content width.
    ImGui::SetNextItemWidth(-FLT_MIN);

    ImGui::SliderFloat(
        id,
        &value,
        minimum,
        maximum,
        format
    );

    ImGui::Spacing();
}


void drawSectionTitle(const char* title) {
    ImGui::Spacing();

    ImGui::TextColored(
        ImVec4(0.38f, 0.75f, 1.0f, 1.0f),
        "%s",
        title
    );

    ImGui::Separator();

    ImGui::Spacing();
}


void drawControls(Simulation& simulation) {
    if (!showControls) {
        return;
    }

    const ImGuiViewport* viewport =
        ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(
        ImVec2(
            viewport->WorkPos.x + 16.0f,
            viewport->WorkPos.y + 12.0f
        ),
        ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowSize(
        ImVec2(380.0f, 690.0f),
        ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowSizeConstraints(
        ImVec2(320.0f, 280.0f),
        ImVec2(650.0f, FLT_MAX)
    );

    if (!ImGui::Begin(
        "PARTICLE LIFE // SYSTEM CONTROL",
        &showControls
    )) {
        ImGui::End();
        return;
    }

    // All content can scroll independently of the window.
    if (ImGui::BeginChild(
        "SystemControlContent",
        ImVec2(0.0f, 0.0f),
        false,
        ImGuiWindowFlags_AlwaysVerticalScrollbar
    )) {

        ImGui::TextColored(
            ImVec4(0.38f, 0.75f, 1.0f, 1.0f),
            "PARTICLE INTERACTION SYSTEM"
        );

        ImGui::TextDisabled(
            "GPU COMPUTE // OPENGL 4.3"
        );

        drawSectionTitle("SIMULATION");

        if (simulation.paused()) {
            if (ImGui::Button(
                "RESUME SIMULATION",
                ImVec2(-1.0f, 34.0f)
            )) {
                simulation.setPaused(false);
            }
        } else {
            if (ImGui::Button(
                "PAUSE SIMULATION",
                ImVec2(-1.0f, 34.0f)
            )) {
                simulation.setPaused(true);
            }
        }

        if (ImGui::Button(
            "SINGLE STEP",
            ImVec2(-1.0f, 32.0f)
        )) {
            simulation.singleStep();
        }

        if (ImGui::Button(
            "RANDOMIZE UNIVERSE",
            ImVec2(-1.0f, 32.0f)
        )) {
            simulation.randomizeUniverse();
        }


        if (ImGui::CollapsingHeader(
            "PARTICLE POPULATION",
            ImGuiTreeNodeFlags_DefaultOpen
        )) {
            ImGui::Spacing();

            ImGui::TextWrapped("Number of particles");

            ImGui::SetNextItemWidth(-FLT_MIN);

            ImGui::InputInt(
                "##ParticleCount",
                &desiredParticleCount,
                1000,
                5000
            );

            desiredParticleCount = std::clamp(
                desiredParticleCount,
                1,
                static_cast<int>(simulation.capacity())
            );

            if (ImGui::Button(
                "APPLY PARTICLE COUNT",
                ImVec2(-1.0f, 30.0f)
            )) {
                simulation.setParticleCount(
                    static_cast<uint32_t>(
                        desiredParticleCount
                    )
                );
            }

            ImGui::Spacing();

            ImGui::TextWrapped("Number of species");

            int species = static_cast<int>(
                simulation.speciesCount()
            );

            ImGui::SetNextItemWidth(-FLT_MIN);

            if (ImGui::SliderInt(
                "##SpeciesCount",
                &species,
                2,
                static_cast<int>(MAX_SPECIES),
                "%d species"
            )) {
                simulation.setSpeciesCount(
                    static_cast<uint32_t>(species)
                );

                desiredParticleCount = static_cast<int>(
                    simulation.particleCount()
                );
            }

            ImGui::Spacing();
        }


        if (ImGui::CollapsingHeader(
            "TEMPORAL CONTROL",
            ImGuiTreeNodeFlags_DefaultOpen
        )) {
            SimulationParameters& p =
                simulation.parameters();

            drawSlider(
                "Simulation speed",
                "##SimulationSpeed",
                p.simulationSpeed,
                0.05f,
                1.50f,
                "%.2fx"
            );

            ImGui::Text(
                "Fixed time step: %.3f ms",
                p.timeStep * 1000.0f
            );

            ImGui::Spacing();
        }


        if (ImGui::CollapsingHeader(
            "INTERACTION PHYSICS",
            ImGuiTreeNodeFlags_DefaultOpen
        )) {
            SimulationParameters& p =
                simulation.parameters();

            drawSlider(
                "Maximum interaction radius",
                "##InteractionRadius",
                p.interactionRadius,
                0.02f,
                0.18f,
                "%.3f"
            );

            drawSlider(
                "Repulsion region (beta)",
                "##RepulsionRatio",
                p.repulsionRatio,
                0.05f,
                0.80f,
                "%.2f"
            );

            drawSlider(
                "Interaction force factor",
                "##ForceStrength",
                p.forceStrength,
                0.0f,
                40.0f,
                "%.2f"
            );

            drawSlider(
                "Friction half-life",
                "##FrictionHalfLife",
                p.frictionHalfLife,
                0.005f,
                0.25f,
                "%.3f s"
            );

            ImGui::Spacing();
        }



        if (ImGui::CollapsingHeader(
            "INTERACTION RULES",
            ImGuiTreeNodeFlags_DefaultOpen
        )) {
            ImGui::TextWrapped(
                "Positive values represent attraction. "
                "Negative values represent repulsion."
            );

            ImGui::Spacing();

            if (ImGui::Button(
                "RANDOMIZE MATRIX",
                ImVec2(-1.0f, 30.0f)
            )) {
                simulation.randomizeRules();
            }

            if (ImGui::Button(
                "MAKE MATRIX SYMMETRIC",
                ImVec2(-1.0f, 30.0f)
            )) {
                simulation.symmetrizeRules();
            }

            ImGui::TextColored(
                ImVec4(0.35f, 0.90f, 0.58f, 1.0f),
                "Positive = attraction"
            );

            ImGui::TextColored(
                ImVec4(1.0f, 0.40f, 0.42f, 1.0f),
                "Negative = repulsion"
            );
        }

    }

    ImGui::EndChild();

    ImGui::End();
}



void drawInteractionMatrix(Simulation& simulation) {
    if (!showMatrix) {
        return;
    }

    const ImGuiViewport* viewport =
        ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(
        ImVec2(
            viewport->WorkPos.x + 410.0f,
            viewport->WorkPos.y + 12.0f
        ),
        ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowSize(
        ImVec2(650.0f, 510.0f),
        ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowSizeConstraints(
        ImVec2(500.0f, 300.0f),
        ImVec2(1100.0f, FLT_MAX)
    );

    if (!ImGui::Begin(
        "PARTICLE LIFE // INTERACTION MATRIX",
        &showMatrix
    )) {
        ImGui::End();
        return;
    }

    if (ImGui::BeginChild(
        "InteractionMatrixContent",
        ImVec2(0.0f, 0.0f),
        false,
        ImGuiWindowFlags_AlwaysVerticalScrollbar
    )) {

        ImGui::TextColored(
            ImVec4(0.38f, 0.75f, 1.0f, 1.0f),
            "DIRECTIONAL INTERACTION RULES"
        );

        ImGui::TextWrapped(
            "Each row describes the response of one species "
            "to another species. Rows and columns can differ."
        );

        ImGui::Spacing();

        ImGui::TextColored(
            ImVec4(0.35f, 0.90f, 0.58f, 1.0f),
            "ATTRACTION"
        );

        ImGui::SameLine();

        ImGui::TextColored(
            ImVec4(1.0f, 0.40f, 0.42f, 1.0f),
            "REPULSION"
        );

        ImGui::Separator();

        static const char* names[MAX_SPECIES] = {
            "RED", "BLUE", "GREEN", "YELLOW",
            "PURPLE", "CYAN", "PINK", "WHITE"
        };

        const auto& colors = simulation.colors();

        const uint32_t count =
            simulation.speciesCount();

        if (ImGui::BeginTable(
            "InteractionRules",
            static_cast<int>(count) + 1,

            ImGuiTableFlags_Borders
            | ImGuiTableFlags_RowBg
            | ImGuiTableFlags_Resizable
            | ImGuiTableFlags_ScrollX
            | ImGuiTableFlags_ScrollY
            | ImGuiTableFlags_SizingFixedFit,

            ImVec2(0.0f, 380.0f)
        )) {

            ImGui::TableSetupColumn(
                "SOURCE",
                ImGuiTableColumnFlags_WidthFixed,
                80.0f
            );

            for (uint32_t col = 0; col < count; ++col) {
                ImGui::TableSetupColumn(
                    names[col],
                    ImGuiTableColumnFlags_WidthFixed,
                    90.0f
                );
            }

            ImGui::TableSetupScrollFreeze(1, 1);

            ImGui::TableHeadersRow();


            for (uint32_t row = 0; row < count; ++row) {
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);

                ImGui::TextColored(
                    ImVec4(
                        colors[row].r,
                        colors[row].g,
                        colors[row].b,
                        1.0f
                    ),
                    "S%u",
                    row
                );


                for (uint32_t col = 0; col < count; ++col) {
                    ImGui::TableSetColumnIndex(
                        static_cast<int>(col) + 1
                    );

                    float value = simulation.rule(
                        row,
                        col
                    );

                    const ImVec4 valueColor =
                        value >= 0.0f
                        ? ImVec4(0.35f, 0.90f, 0.58f, 1.0f)
                        : ImVec4(1.0f, 0.42f, 0.42f, 1.0f);


                    ImGui::PushID(
                        static_cast<int>(row)
                    );

                    ImGui::PushID(
                        static_cast<int>(col)
                    );

                    ImGui::PushStyleColor(
                        ImGuiCol_Text,
                        valueColor
                    );

                    ImGui::SetNextItemWidth(76.0f);

                    if (ImGui::DragFloat(
                        "##InteractionRule",
                        &value,
                        0.01f,
                        -1.0f,
                        1.0f,
                        "%.2f"
                    )) {
                        simulation.setRule(
                            row,
                            col,
                            value
                        );
                    }

                    ImGui::PopStyleColor();

                    ImGui::PopID();
                    ImGui::PopID();
                }
            }

            ImGui::EndTable();
        }

        ImGui::Spacing();

        if (ImGui::Button(
            "RANDOMIZE MATRIX",
            ImVec2(-1.0f, 30.0f)
        )) {
            simulation.randomizeRules();
        }

        if (ImGui::Button(
            "SYMMETRIZE MATRIX",
            ImVec2(-1.0f, 30.0f)
        )) {
            simulation.symmetrizeRules();
        }
    }

    ImGui::EndChild();

    ImGui::End();
}


void drawTelemetry(
    const Simulation& simulation,
    float fps
) {
    if (!showTelemetry) {
        return;
    }

    const ImGuiViewport* viewport =
        ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(
        ImVec2(
            viewport->WorkPos.x + 1080.0f,
            viewport->WorkPos.y + 12.0f
        ),
        ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowSize(
        ImVec2(360.0f, 300.0f),
        ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowSizeConstraints(
        ImVec2(300.0f, 210.0f),
        ImVec2(650.0f, FLT_MAX)
    );

    if (!ImGui::Begin(
        "PARTICLE LIFE // LIVE TELEMETRY",
        &showTelemetry
    )) {
        ImGui::End();
        return;
    }

    if (ImGui::BeginChild(
        "TelemetryContent",
        ImVec2(0.0f, 0.0f),
        false,
        ImGuiWindowFlags_AlwaysVerticalScrollbar
    )) {

        const float frameTime =
            fps > 0.0f ? 1000.0f / fps : 0.0f;

        drawSectionTitle("RUNTIME PERFORMANCE");

        ImGui::Text(
            "Frame rate: %.1f FPS",
            fps
        );

        ImGui::Text(
            "Frame time: %.2f ms",
            frameTime
        );

        ImGui::Text(
            "Simulation steps: %llu",
            static_cast<unsigned long long>(
                simulation.stepCount()
            )
        );


        drawSectionTitle("PARTICLE SYSTEM");

        ImGui::Text(
            "Particles: %u",
            simulation.particleCount()
        );

        ImGui::Text(
            "Species: %u",
            simulation.speciesCount()
        );

        ImGui::Text(
            "GPU capacity: %u",
            simulation.capacity()
        );


        drawSectionTitle("CURRENT PARAMETERS");

        const SimulationParameters& p =
            simulation.parameters();

        ImGui::Text(
            "Simulation speed: %.2fx",
            p.simulationSpeed
        );

        ImGui::Text(
            "Interaction radius: %.3f",
            p.interactionRadius
        );

        ImGui::Text(
            "Repulsion ratio: %.2f",
            p.repulsionRatio
        );

        ImGui::Text(
            "Force factor: %.2f",
            p.forceStrength
        );

        ImGui::Text(
            "Friction half-life: %.3f s",
            p.frictionHalfLife
        );


        drawSectionTitle("SYSTEM STATUS");

        ImGui::TextColored(
            simulation.paused()
                ? ImVec4(1.0f, 0.75f, 0.30f, 1.0f)
                : ImVec4(0.35f, 0.90f, 0.58f, 1.0f),
            "%s",
            simulation.paused()
                ? "SIMULATION PAUSED"
                : "SIMULATION RUNNING"
        );
    }

    ImGui::EndChild();

    ImGui::End();
}


void drawWindowMenu() {
    if (!showInterface) {
        return;
    }

    if (ImGui::BeginMainMenuBar()) {
        ImGui::TextColored(
            ImVec4(0.38f, 0.75f, 1.0f, 1.0f),
            "PARTICLE LIFE"
        );

        if (ImGui::BeginMenu("WINDOWS")) {
            ImGui::MenuItem(
                "System Control",
                nullptr,
                &showControls
            );

            ImGui::MenuItem(
                "Interaction Matrix",
                nullptr,
                &showMatrix
            );

            ImGui::MenuItem(
                "Live Telemetry",
                nullptr,
                &showTelemetry
            );

            ImGui::Separator();

            if (ImGui::MenuItem("Show all windows")) {
                showControls = true;
                showMatrix = true;
                showTelemetry = true;
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("VIEW")) {
            if (ImGui::MenuItem("Hide interface (F1)")) {
                showInterface = false;
            }

            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}


void drawInterface(
    Simulation& simulation,
    float fps
) {
    if (!showInterface) {
        return;
    }

    drawWindowMenu();

    drawControls(simulation);
    drawInteractionMatrix(simulation);
    drawTelemetry(simulation, fps);
}


void processKeyboard(
    GLFWwindow* window,
    Simulation& simulation
) {
    const ImGuiIO& io = ImGui::GetIO();

    const bool spaceDown =
        glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;

    const bool randomDown =
        glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS;

    const bool f1Down =
        glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS;


    // F1 always toggles the interface.
    if (f1Down && !previousF1) {
        showInterface = !showInterface;
    }


    if (!io.WantCaptureKeyboard) {
        if (spaceDown && !previousSpace) {
            simulation.togglePause();
        }

        if (randomDown && !previousRandom) {
            simulation.randomizeUniverse();
        }

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, true);
        }
    }

    previousSpace = spaceDown;
    previousRandom = randomDown;
    previousF1 = f1Down;
}

}

int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW.\n";
        return EXIT_FAILURE;
    }

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MAJOR,
        4
    );

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MINOR,
        3
    );

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    glfwWindowHint(
        GLFW_SAMPLES,
        4
    );


    GLFWwindow* window = glfwCreateWindow(
        1600,
        900,
        "Particle Life",
        nullptr,
        nullptr
    );

    if (!window) {
        std::cerr << "Failed to create GLFW window.\n";

        glfwTerminate();

        return EXIT_FAILURE;
    }


    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);


    if (!gladLoadGLLoader(
        reinterpret_cast<GLADloadproc>(
            glfwGetProcAddress
        )
    )) {
        std::cerr << "Failed to initialize GLAD.\n";

        glfwDestroyWindow(window);
        glfwTerminate();

        return EXIT_FAILURE;
    }


    const char* version =
        reinterpret_cast<const char*>(
            glGetString(GL_VERSION)
        );

    std::cout
        << "OpenGL: "
        << (version ? version : "unknown")
        << '\n';


    glEnable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_DEPTH_TEST);

    IMGUI_CHECKVERSION();

    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigWindowsResizeFromEdges = true;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    setupStyle();


    ImGui_ImplGlfw_InitForOpenGL(
        window,
        true
    );

    ImGui_ImplOpenGL3_Init(
        "#version 430 core"
    );


    Simulation simulation;

    if (!simulation.initialize(65536)) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();

        ImGui::DestroyContext();

        glfwDestroyWindow(window);
        glfwTerminate();

        return EXIT_FAILURE;
    }


    simulation.reset(
        static_cast<uint32_t>(desiredParticleCount),
        5
    );



    Renderer renderer;

    if (!renderer.initialize()) {
        simulation.shutdown();

        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();

        ImGui::DestroyContext();

        glfwDestroyWindow(window);
        glfwTerminate();

        return EXIT_FAILURE;
    }


    double previousTime = glfwGetTime();


    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();


        const double currentTime = glfwGetTime();

        const float deltaTime = static_cast<float>(
            std::clamp(
                currentTime - previousTime,
                0.0,
                0.1
            )
        );

        previousTime = currentTime;


        int framebufferWidth = 0;
        int framebufferHeight = 0;

        glfwGetFramebufferSize(
            window,
            &framebufferWidth,
            &framebufferHeight
        );

        if (
            framebufferWidth <= 0
            || framebufferHeight <= 0
        ) {
            continue;
        }


        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();

        ImGui::NewFrame();


        processKeyboard(
            window,
            simulation
        );

    

        const float aspectRatio =
            static_cast<float>(framebufferWidth)
            / static_cast<float>(framebufferHeight);

        simulation.setAspectRatio(aspectRatio);


        simulation.update(deltaTime);


        renderer.draw(
            simulation,
            framebufferWidth,
            framebufferHeight
        );
        

        drawInterface(
            simulation,
            io.Framerate
        );


        ImGui::Render();

        ImGui_ImplOpenGL3_RenderDrawData(
            ImGui::GetDrawData()
        );

        glfwSwapBuffers(window);
    }


    renderer.shutdown();
    simulation.shutdown();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();

    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return EXIT_SUCCESS;
}
