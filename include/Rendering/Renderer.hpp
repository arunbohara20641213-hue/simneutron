#pragma once

#include <memory>
#include <vector>

#include "Rendering/Camera.hpp"
#include "Rendering/Framebuffer.hpp"
#include "Rendering/Mesh.hpp"
#include "Rendering/Shader.hpp"

#include "Simulation/Simulation.hpp"

namespace nsim::rendering {

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void init(int width, int height);
    void render(const nsim::simulation::Simulation& sim, const Camera& camera);
    void resize(int width, int height);

    void setStarMesh(std::unique_ptr<Mesh> mesh) { starMesh_ = std::move(mesh); }
    void setDiskMesh(std::unique_ptr<Mesh> mesh) { diskMesh_ = std::move(mesh); }
    void setParticleMesh(std::unique_ptr<Mesh> mesh) { particleMesh_ = std::move(mesh); }
    void setDefaultShader(std::unique_ptr<Shader> shader) { defaultShader_ = std::move(shader); }

private:
    void initParticles();
    void renderParticles(const nsim::simulation::Simulation& sim, const Camera& camera);
    void initPhotonRays();
    void renderPhotonRays(const nsim::simulation::Simulation& sim, const Camera& camera);
    void initBloom();
    void renderBloom(const Camera& camera);

    std::unique_ptr<Framebuffer> framebuffer_;
    std::unique_ptr<Shader> defaultShader_;
    std::unique_ptr<Shader> diskShader_;
    std::unique_ptr<Shader> particleShader_;
    std::unique_ptr<Shader> photonShader_;
    std::unique_ptr<Shader> bloomShader_;
    std::unique_ptr<Mesh> starMesh_;
    std::unique_ptr<Mesh> diskMesh_;
    std::unique_ptr<Mesh> particleMesh_;

    // Dynamic VBO for CPU-simulated particle positions (GL_POINTS)
    unsigned int particleVAO_ = 0;
    unsigned int particleVBO_ = 0;
    std::size_t particleCapacity_ = 0;

    // Photon ray VBO (GL_LINE_STRIP, static after init)
    unsigned int photonVAO_ = 0;
    unsigned int photonVBO_ = 0;
    std::size_t photonVertexCount_ = 0;
    int photonSamplesPerRay_ = 0;
    std::vector<int> photonRayOffsets_;

    // Bloom framebuffers (ping-pong for blur passes)
    std::unique_ptr<Framebuffer> brightBuffer_;
    std::unique_ptr<Framebuffer> pingPongBuffer1_;
    std::unique_ptr<Framebuffer> pingPongBuffer2_;

    // Full-screen quad for bloom post-processing
    unsigned int quadVAO_ = 0;
    unsigned int quadVBO_ = 0;

    // Bloom parameters
    bool bloomEnabled_ = true;
    float bloomThreshold_ = 1.0f;
    float bloomIntensity_ = 0.6f;
    int blurPasses_ = 2;
};

} // namespace nsim::rendering
