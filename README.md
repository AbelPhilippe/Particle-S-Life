<div align="center">

# Particle-S-Life

### GPU-Accelerated Artificial Life & Emergent Particle Dynamics

**A real-time computational ecosystem for exploring collective behavior,  
self-organization, metabolism, and artificial life.**

<br>

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![OpenGL](https://img.shields.io/badge/OpenGL-4.3-5586A4?style=for-the-badge&logo=opengl&logoColor=white)
![GLSL](https://img.shields.io/badge/GLSL-4.30-6A5ACD?style=for-the-badge&logo=opengl&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.24%2B-064F8C?style=for-the-badge&logo=cmake&logoColor=white)

![GLFW](https://img.shields.io/badge/GLFW-3.4-2C7A7B?style=for-the-badge)
![Dear ImGui](https://img.shields.io/badge/Dear_ImGui-Interface-4B5563?style=for-the-badge)
![GPU Compute](https://img.shields.io/badge/GPU-Compute_Shaders-76B900?style=for-the-badge&logo=opengl&logoColor=white)
![License](https://img.shields.io/badge/License-MIT-16A34A?style=for-the-badge)

<br>

![Domain](https://img.shields.io/badge/Domain-Artificial_Life-7C3AED?style=flat-square)
![Simulation](https://img.shields.io/badge/Simulation-Real_Time-2563EB?style=flat-square)
![Architecture](https://img.shields.io/badge/Architecture-GPU_Driven-EA580C?style=flat-square)
![Model](https://img.shields.io/badge/Model-Particle_Based-0891B2?style=flat-square)

</div>

---

## Overview

**Particle-S-Life** is a GPU-accelerated artificial life simulator developed in C++20 and OpenGL 4.3.

The project investigates how complex, life-like structures can emerge from simple local interaction rules. Rather than explicitly constructing cells or organisms, the simulation represents every entity as a particle governed by configurable physical and metabolic parameters.

The simulation combines:

- Collective particle dynamics
- Directional attraction and repulsion
- Spatially localized interactions
- Resource consumption and assimilation
- Waste production and recycling
- Threshold-based self-replication
- GPU-driven simulation and rendering

The result is an interactive environment for experimenting with emergent behavior in real time.

> **Research perspective:** Complex organization does not necessarily require complex individual entities. Local interactions can produce collective patterns, competition, and self-organized structures.

---

## Simulation Preview

The simulation is designed around a real-time particle visualization controlled through Dear ImGui.

| Simulation subsystem | Description |
|---|---|
| **Particle dynamics** | Attraction, repulsion, velocity, and local interactions |
| **Population dynamics** | Reproduction, survival, and population changes |
| **GPU computation** | Parallel particle updates using Compute Shaders |
| **Visualization** | GPU-driven point rendering and live controls |

All visible entities are particles. No separate cellular meshes or manually constructed biological structures are required.

---

## Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Technology Stack](#technology-stack)
- [System Architecture](#system-architecture)
- [Mathematical Model](#mathematical-model)
- [GPU Compute Pipeline](#gpu-compute-pipeline)
- [Project Structure](#project-structure)
- [Installation](#installation)
- [Build and Run](#build-and-run)
- [GPU Configuration](#gpu-configuration)
- [Performance](#performance)
- [Scientific Scope](#scientific-scope)
- [Research References](#research-references)
- [Roadmap](#roadmap)
- [License](#license)

---

## Features

### Particle Dynamics

- Five configurable particle species.
- Directional interaction matrix.
- Independent attraction and repulsion coefficients.
- Configurable interaction radius.
- Species-specific colors and sizes.
- Velocity damping and speed limits.
- Periodic boundary conditions.
- Real-time parameter editing.

### GPU Acceleration

- OpenGL 4.3 Compute Shaders.
- Shader Storage Buffer Objects (SSBOs).
- GPU-side particle interactions.
- Spatial hashing for neighborhood searches.
- Atomic resource consumption.
- GPU-side particle allocation.
- GPU-side reproduction.
- Periodic particle compaction.
- Indirect point rendering.
- No per-frame CPU readback of individual particle states.

### Interactive Research Interface

The Dear ImGui interface provides real-time access to:

- Species configuration.
- Particle colors and sizes.
- Attraction and repulsion matrices.
- Physics parameters.
- Metabolic parameters.
- Reproduction thresholds.
- Environmental settings.
- Performance monitoring.
- Population history.

---

## Technology Stack

| Technology | Version / Type | Responsibility |
|---|---|---|
| ![C++](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white) | C++20 | Core simulation engine |
| ![OpenGL](https://img.shields.io/badge/OpenGL-4.3-5586A4?style=flat-square&logo=opengl&logoColor=white) | Core Profile | GPU computation and rendering |
| ![GLSL](https://img.shields.io/badge/GLSL-4.30-6A5ACD?style=flat-square) | GLSL 4.30 | Compute and rendering shaders |
| ![GLFW](https://img.shields.io/badge/GLFW-3.4-2C7A7B?style=flat-square) | GLFW 3.4 | Window and input management |
| ![ImGui](https://img.shields.io/badge/Dear_ImGui-GUI-4B5563?style=flat-square) | Dear ImGui | Interactive controls |
| ![GLAD](https://img.shields.io/badge/GLAD-1-475569?style=flat-square) | GLAD 1 | OpenGL function loading |
| ![SSBO](https://img.shields.io/badge/SSBO-GPU_Memory-7C3AED?style=flat-square) | GPU buffers | Particle state storage |
| ![CMake](https://img.shields.io/badge/CMake-3.24%2B-064F8C?style=flat-square&logo=cmake&logoColor=white) | CMake | Build configuration |

---

## System Architecture

The application follows a GPU-driven architecture that separates simulation computation, rendering, and application management.

```mermaid
flowchart TD
    A["Application / Main"] --> B["Dear ImGui Interface"]
    A --> C["Simulation Engine"]
    A --> D["Renderer"]

    B -->|"Parameters"| C
    C --> E["GPU Compute Pipeline"]
    E --> F["Particle SSBOs"]
    E --> G["Spatial Grid"]
    E --> H["GPU Counters"]

    F --> D
    H -->|"Aggregate statistics"| B
    D --> I["OpenGL Framebuffer"]

    classDef app fill:#172554,stroke:#60a5fa,color:#ffffff
    classDef gpu fill:#3b0764,stroke:#c084fc,color:#ffffff
    classDef data fill:#134e4a,stroke:#2dd4bf,color:#ffffff

    class A,B,C,D app
    class E,I gpu
    class F,G,H data
```

### Core Components

| Component | Responsibility |
|---|---|
| `Simulation` | GPU compute dispatches, particle interactions, metabolism, and reproduction |
| `Renderer` | GPU-driven particle visualization |
| `Main` | Application lifecycle, GLFW, Dear ImGui, and execution loop |

### CPU–GPU Responsibility

**CPU**

- Application initialization.
- Simulation parameter configuration.
- User input processing.
- Interface management.
- Periodic collection of aggregate statistics.

**GPU**

- Particle state storage.
- Spatial grid construction.
- Neighbor interaction evaluation.
- Resource consumption.
- Particle integration.
- Reproduction and allocation.
- Particle rendering.

Particle data remains in GPU memory during normal simulation updates.

---

## Mathematical Model

The simulation uses simplified mathematical models to describe particle interactions, resource consumption, and metabolic behavior.

### 1. Directional Interaction Matrix

Species interactions are controlled by a directional matrix:

\[
M_{ij}\in[-1,1]
\]

Where:

- \(i\) represents the interacting species.
- \(j\) represents the neighboring species.
- \(M_{ij}\) determines the interaction coefficient.

| Coefficient | Behavior |
|---|---|
| \(M_{ij}>0\) | Attraction |
| \(M_{ij}<0\) | Repulsion |
| \(M_{ij}=0\) | No matrix-driven interaction |

The matrix is directional:

\[
M_{ij}\neq M_{ji}
\]

is permitted.

This allows asymmetric relationships between particle species.

Short-range repulsion helps prevent excessive overlap, while medium-range interactions are governed by the species matrix.

### 2. Spatial Hashing

The simulation environment is divided into uniform spatial cells.

Each particle is assigned to a cell according to its position.

Instead of evaluating all possible particle pairs:

\[
O(N^2)
\]

the simulation restricts candidate interactions to nearby spatial cells.

This reduces unnecessary distance checks when particles are reasonably distributed.

Actual performance depends on local density and the number of neighboring particles.

### 3. Resource Uptake

Resource consumption follows a saturating uptake relation:

\[
\boxed{
U(S)=U_{\max}\frac{S}{K_S+S}
}
\]

| Parameter | Meaning |
|---|---|
| \(U(S)\) | Resource uptake rate |
| \(U_{\max}\) | Maximum uptake rate |
| \(S\) | Locally available substrate |
| \(K_S\) | Half-saturation parameter |

At low substrate availability, uptake increases with available resources.

At high substrate availability, uptake approaches its maximum value.

This creates a simplified environmental material cycle.
---

### Shader Storage Buffer Objects

Particle state is stored in GPU-accessible SSBOs.

The simulation uses two particle buffers:

| Buffer | Function |
|---|---|
| Source buffer | Stores the state read during an update |
| Destination buffer | Receives the updated particle state |

This separation avoids reading and writing the same particle state during integration.

Atomic operations are used for shared resource mass and dynamic particle allocation.

### Atomic Resource Consumption

Resource mass is represented using integer fixed-point units.

Atomic compare-and-swap operations prevent multiple agents from consuming the same available material mass twice.

### Indirect Rendering

The GPU updates the indirect drawing command.

Particles are rendered using:

```cpp
glDrawArraysIndirect(
    GL_POINTS,
    nullptr
);
```

The particle SSBO is used directly as a vertex buffer, avoiding CPU transfers of particle positions for rendering.

### Memory Management

The simulation uses:

- Fixed-capacity GPU buffers.
- Atomic particle allocation.
- Periodic GPU compaction.
- Delayed statistics readback.
- Fixed timestep updates.

**Default particle capacity:** `65,536`

---

## Project Structure

```text
Particle-S-Life/
│
├── CMakeLists.txt
├── LICENSE
├── README.md
│
├── glad/
│   ├── glad.c
│   ├── glad.h
│   └── khrplatform.h
│
├── include/
│   ├── Simulation.hpp
│   └── Renderer.hpp
│
└── src/
    ├── Simulation.cpp
    ├── Renderer.cpp
    └── main.cpp
```

Compute and rendering shaders are embedded in the C++ source files.

No separate shader directory is required.

---

## Installation

### System Requirements

| Requirement | Minimum |
|---|---|
| C++ compiler | C++20 compatible |
| CMake | 3.24+ |
| OpenGL | 4.3 Core |
| GLSL | 4.30 |
| GPU | OpenGL 4.3-compatible |
| GLAD | Version 1 |
| Window library | GLFW 3.4 |
| Version control | Git |

OpenGL 4.3 is required because Compute Shaders and Shader Storage Buffer Objects are core features of this version.

### Linux Dependencies

For Ubuntu and Debian-based distributions:

```bash
sudo apt update

sudo apt install \
    build-essential \
    cmake \
    git \
    pkg-config \
    libgl1-mesa-dev \
    libx11-dev \
    libxrandr-dev \
    libxinerama-dev \
    libxcursor-dev \
    libxi-dev \
    libwayland-dev \
    libxkbcommon-dev \
    wayland-protocols \
    libegl1-mesa-dev \
    mesa-utils
```

### GLAD Configuration

Generate GLAD 1 with the following settings:

| Setting | Value |
|---|---|
| Language | C/C++ |
| API | OpenGL |
| Version | 4.3 |
| Profile | Core |

Place the generated files in the directory structure expected by the project:

```text
glad/
├── glad.c
├── glad.h
└── khrplatform.h
```

---

## Build and Run

### 1. Configure

From the project root:

```bash
cmake -S . -B build \
    -DCMAKE_BUILD_TYPE=Release
```

### 2. Compile

```bash
cmake --build build -j$(nproc)
```

### 3. Execute

```bash
./build/particle-life
```

### Clean Build

To rebuild from a clean configuration:

```bash
rm -rf build

cmake -S . -B build \
    -DCMAKE_BUILD_TYPE=Release

cmake --build build -j$(nproc)
```

---

## GPU Configuration

### Verify OpenGL Support

Check the active OpenGL renderer:

```bash
glxinfo -B
```

Inspect:

- OpenGL vendor.
- OpenGL renderer.
- OpenGL core profile version.

The reported core profile version must be **4.3 or higher**.

The application also prints the selected GPU during initialization.

### NVIDIA PRIME Render Offload

For supported NVIDIA hybrid graphics systems:

```bash
__NV_PRIME_RENDER_OFFLOAD=1 \
__GLX_VENDOR_LIBRARY_NAME=nvidia \
./build/particle-life
```

### Mesa Hybrid Graphics

For supported Mesa systems:

```bash
DRI_PRIME=1 ./build/particle-life
```

GPU selection depends on the installed graphics driver and hardware configuration.

---

## Performance

The simulation is designed to exploit GPU parallelism through compute shaders, spatial hashing, and GPU-resident particle buffers.

Performance depends on:

- GPU architecture.
- Graphics driver.
- Particle count.
- Particle density.
- Interaction radius.
- Average neighbor count.
- GPU memory bandwidth.
- Display resolution.

### Computational Considerations

| Operation | Implementation |
|---|---|
| Particle updates | Parallel GPU execution |
| Neighbor search | Spatial hashing |
| Resource consumption | Atomic GPU operations |
| Particle allocation | GPU-side allocation |
| Rendering | Indirect point drawing |
| Statistics | Periodic aggregate readback |

Spatial hashing reduces unnecessary candidate interactions in distributed populations.

However, dense clusters can still produce high computational costs because many particles occupy the same or adjacent spatial cells.

No fixed frame rate is guaranteed across different hardware configurations.

---

## Scientific Scope

Particle-S-Life is a **conceptual artificial-life simulator**, not a biologically validated cellular model.

Its purpose is to explore emergent behavior through simplified computational rules.

The model uses abstract simulation units for metabolic parameters.

The simulation should therefore be interpreted as an experimental computational model rather than a molecular or physiological representation of living cells.

---

## Research References

The following publications and technical resources provide background for artificial life, collective particle dynamics, chemotaxis, and GPU computation.

### Artificial Life

**Schmickl, T., Stefanec, M., & Crailsheim, K. (2016).**

*How a life-like system emerges from a simplistic particle motion law.*

Scientific Reports, 6, 37969.

[DOI: 10.1038/srep37969](https://doi.org/10.1038/srep37969)

### Collective Particle Dynamics

**D'Orsogna, M. R., Chuang, Y. L., Bertozzi, A. L., & Chayes, L. S. (2006).**

*Self-Propelled Particles with Soft-Core Interactions: Patterns, Stability, and Collapse.*

Physical Review Letters, 96, 104302.

[DOI: 10.1103/PhysRevLett.96.104302](https://doi.org/10.1103/PhysRevLett.96.104302)

### Chemotaxis

**Keller, E. F., & Segel, L. A. (1971).**

*Model for Chemotaxis.*

Journal of Theoretical Biology, 30(2), 225–234.

[DOI: 10.1016/0022-5193(71)90050-6](https://doi.org/10.1016/0022-5193(71)90050-6)

### Microbial Population Dynamics

**Lauffenburger, D., Aris, R., & Keller, K. (1982).**

*Effects of cell motility and chemotaxis on microbial population growth.*

Biophysical Journal, 40(3), 209–219.

[DOI: 10.1016/S0006-3495(82)84476-7](https://doi.org/10.1016/S0006-3495(82)84476-7)

### GPU Computing

**Khronos Group — OpenGL Wiki**

- [Compute Shaders](https://wikis.khronos.org/opengl/Compute_Shader)
- [Shader Storage Buffer Objects](https://wikis.khronos.org/opengl/Shader_Storage_Buffer_Object)

---

## Roadmap

### Simulation Engine

- [ ] GPU-based reaction-diffusion fields
- [ ] Chemical concentration maps
- [ ] Advanced particle interaction networks
- [ ] Multiple reproducing particle species
- [ ] Mutation and selection mechanisms
- [ ] Diffusive environmental recycling

### Research Tools

- [ ] GPU-based parameter experiments
- [ ] Population analysis
- [ ] Simulation data export

---

## License

This project is distributed under the **MIT License**.

See the [LICENSE](LICENSE) file for details.

Third-party dependencies retain their respective licenses.

---

<div align="center">

### Particle-S-Life

**Artificial Life · GPU Computing · Emergent Dynamics**

![C++20](https://img.shields.io/badge/C%2B%2B20-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![OpenGL 4.3](https://img.shields.io/badge/OpenGL_4.3-5586A4?style=flat-square&logo=opengl&logoColor=white)
![GPU Simulation](https://img.shields.io/badge/GPU-Simulation-7C3AED?style=flat-square)
![MIT](https://img.shields.io/badge/MIT-License-16A34A?style=flat-square)

</div>