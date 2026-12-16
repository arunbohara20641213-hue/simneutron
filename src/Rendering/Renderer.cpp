#include "Rendering/Renderer.hpp"
#include "Rendering/Shader.hpp"
#include "Rendering/Camera.hpp"
#include "Rendering/Mesh.hpp"
#include "Rendering/Framebuffer.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <filesystem>
#include <stdexcept>
#include <vector>

namespace nsim::rendering {

using nsim::simulation::Simulation;

namespace {
// Simulation scale: 1 world unit = 1 km (see Physics/Constants.hpp).
constexpr float M_TO_WORLD = 0.001f;
}

Renderer::Renderer() = default;

Renderer::~Renderer() {
    if (framebuffer_) {
        framebuffer_->destroy();
    }
    if (particleVAO_ != 0) {
        glDeleteVertexArrays(1, &particleVAO_);
    }
    if (particleVBO_ != 0) {
        glDeleteBuffers(1, &particleVBO_);
    }
    if (photonVAO_ != 0) {
        glDeleteVertexArrays(1, &photonVAO_);
    }
    if (photonVBO_ != 0) {
        glDeleteBuffers(1, &photonVBO_);
    }
    if (quadVAO_ != 0) {
        glDeleteVertexArrays(1, &quadVAO_);
    }
    if (quadVBO_ != 0) {
        glDeleteBuffers(1, &quadVBO_);
    }
}

void Renderer::init(int width, int height) {
    // Initialize framebuffer for HDR
    framebuffer_ = std::make_unique<Framebuffer>();
    framebuffer_->create(width, height);

    // Look for shaders relative to the working directory (assets are copied
    // to the build directory by CMake), then relative to the executable's own
    // directory so the app works regardless of where it is launched from.
    std::vector<std::filesystem::path> assetCandidates;
    assetCandidates.emplace_back("assets/shaders");
    assetCandidates.emplace_back("../assets/shaders");
    assetCandidates.emplace_back("../../assets/shaders");

    const std::filesystem::path exeDir =
        std::filesystem::current_path();
    assetCandidates.emplace_back(exeDir / "assets" / "shaders");
    assetCandidates.emplace_back(exeDir / ".." / "assets" / "shaders");

    std::filesystem::path assetDir;
    for (const auto& candidate : assetCandidates) {
        if (std::filesystem::exists(candidate / "star.vert")) {
            assetDir = candidate;
            break;
        }
    }
    if (assetDir.empty()) {
        throw std::runtime_error("Could not locate shader assets directory");
    }

    // Star shader
    defaultShader_ = std::make_unique<Shader>();
    defaultShader_->loadFromFile(
        (assetDir / "star.vert").string(),
        (assetDir / "star.frag").string());

    // Disk shader
    diskShader_ = std::make_unique<Shader>();
    diskShader_->loadFromFile(
        (assetDir / "disk.vert").string(),
        (assetDir / "disk.frag").string());

    // Particle shader (point rendering)
    particleShader_ = std::make_unique<Shader>();
    particleShader_->loadFromFile(
        (assetDir / "particle.vert").string(),
        (assetDir / "particle.frag").string());

    // Photon ray shader (gravitational lensing visualization)
    photonShader_ = std::make_unique<Shader>();
    photonShader_->loadFromFile(
        (assetDir / "photon.vert").string(),
        (assetDir / "photon.frag").string());

    // Bloom shader (extract + blur + composite + tonemap)
    bloomShader_ = std::make_unique<Shader>();
    bloomShader_->loadFromFile(
        (assetDir / "bloom.vert").string(),
        (assetDir / "bloom.frag").string());

    // Initialize bloom post-processing
    initBloom();

    // Star mesh: unit sphere, scaled by the model matrix to the star radius.
    starMesh_ = std::make_unique<Mesh>();
    starMesh_->createSphere(1.0f, 48, 24);
    starMesh_->upload();

    // Disk mesh: annular ring in the XZ plane.
    diskMesh_ = std::make_unique<Mesh>();
    diskMesh_->createDisk(2.0f, 100.0f, 96);
    diskMesh_->upload();

    // Initialize dynamic particle VBO
    initParticles();

    // Initialize photon ray paths
    initPhotonRays();

    spdlog::info("Renderer initialized ({0}x{1})", width, height);
}

void Renderer::render(const Simulation& sim, const Camera& camera) {
    if (!framebuffer_) return;

    // Sync bloom parameters from simulation
    bloomEnabled_ = sim.params().bloomEnabled;
    bloomThreshold_ = sim.params().bloomThreshold;
    bloomIntensity_ = sim.params().bloomIntensity;
    blurPasses_ = sim.params().blurPasses;

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    const float aspect = static_cast<float>(framebuffer_->width())
                       / static_cast<float>(framebuffer_->height());
    const glm::mat4 projection = camera.projectionMatrix(aspect);
    const glm::mat4 view = camera.viewMatrix();

    // Render to offscreen framebuffer
    framebuffer_->bind();
    glViewport(0, 0, framebuffer_->width(), framebuffer_->height());

    glClearColor(0.0f, 0.0f, 0.02f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const glm::vec3 lightPos = camera.position();

    // Render star
    if (starMesh_ && defaultShader_) {
        const float starRadiusWorld =
            static_cast<float>(sim.star().radius()) * M_TO_WORLD;
        const glm::mat4 model = glm::scale(
            glm::mat4(1.0f), glm::vec3(starRadiusWorld));

        defaultShader_->use();
        defaultShader_->setMat4("model", model);
        defaultShader_->setMat4("view", view);
        defaultShader_->setMat4("projection", projection);
        defaultShader_->setVec3("lightPos", lightPos);
        defaultShader_->setVec3("starColor", glm::vec3(0.85f, 0.7f, 0.45f));
        defaultShader_->setFloat("starRadius", starRadiusWorld);
        defaultShader_->setFloat("camRadius", camera.radius());
        starMesh_->draw();
    }

    // Render accretion disk
    if (diskMesh_ && diskShader_ && sim.disk().enabled()) {
        const float innerWorld =
            static_cast<float>(sim.params().diskInnerRadius) * M_TO_WORLD;
        const float outerWorld =
            static_cast<float>(sim.params().diskOuterRadius) * M_TO_WORLD;

        diskShader_->use();
        diskShader_->setMat4("model", glm::mat4(1.0f));
        diskShader_->setMat4("view", view);
        diskShader_->setMat4("projection", projection);
        diskShader_->setVec3("lightPos", lightPos);
        diskShader_->setFloat("diskInnerRadius", innerWorld);
        diskShader_->setFloat("diskOuterRadius", outerWorld);
        diskShader_->setVec3("diskColor", glm::vec3(1.0f, 0.55f, 0.3f));
        diskMesh_->draw();
    }

    // Render CPU-simulated particles as points
    renderParticles(sim, camera);

    // Render photon rays (gravitational lensing)
    if (sim.params().photonRays) {
        renderPhotonRays(sim, camera);
    }

    // Present the HDR framebuffer to the default framebuffer.
    if (bloomEnabled_ && bloomShader_) {
        renderBloom(camera);
    }
    else {
        framebuffer_->unbind();

        const int fbW = framebuffer_->width();
        const int fbH = framebuffer_->height();

        int windowW = 0, windowH = 0;
        glfwGetFramebufferSize(glfwGetCurrentContext(), &windowW, &windowH);
        if (windowW <= 0 || windowH <= 0) {
            windowW = fbW;
            windowH = fbH;
        }

        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer_->id());
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, fbW, fbH, 0, 0, windowW, windowH,
                          GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    }
}

void Renderer::resize(int width, int height) {
    if (framebuffer_) {
        framebuffer_->resize(width, height);
    }
}

void Renderer::initParticles() {
    // Create VAO + dynamic VBO for particle positions (GL_POINTS, 3 floats per vertex)
    glGenVertexArrays(1, &particleVAO_);
    glGenBuffers(1, &particleVBO_);

    glBindVertexArray(particleVAO_);

    glBindBuffer(GL_ARRAY_BUFFER, particleVBO_);
    // Buffer will be uploaded each frame with glBufferSubData; start with a
    // reasonable capacity for up to 20,000 particles.
    constexpr std::size_t maxParticles = 20000;
    glBufferData(GL_ARRAY_BUFFER, maxParticles * 3 * sizeof(float), nullptr,
                 GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
    particleCapacity_ = maxParticles;

    spdlog::info("Particle VBO initialized (capacity: {0} particles)", maxParticles);
}

void Renderer::renderParticles(const Simulation& sim, const Camera& camera) {
    const auto& particles = sim.particles().particles();
    const std::size_t activeCount = sim.particles().activeCount();
    if (activeCount == 0 || !particleShader_) return;

    // Gather active particle positions into a contiguous array
    std::vector<float> positions;
    positions.reserve(activeCount * 3);
    for (const auto& p : particles) {
        if (!p.active) continue;
        // Convert from meters to world units (1 world unit = 1 km)
        const float invKm = 0.001f;
        positions.push_back(static_cast<float>(p.position.x) * invKm);
        positions.push_back(static_cast<float>(p.position.y) * invKm);
        positions.push_back(static_cast<float>(p.position.z) * invKm);
    }

    // Update dynamic VBO
    glBindBuffer(GL_ARRAY_BUFFER, particleVBO_);
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    positions.size() * sizeof(float), positions.data());

    // Draw
    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE); // particles don't write depth

    particleShader_->use();
    particleShader_->setMat4("view", camera.viewMatrix());
    particleShader_->setMat4("projection", camera.projectionMatrix(
        static_cast<float>(framebuffer_->width()) /
        static_cast<float>(framebuffer_->height())));
    particleShader_->setVec3("cameraPos", camera.position());
    particleShader_->setVec3("color", glm::vec3(1.0f, 0.8f, 0.6f));
    particleShader_->setFloat("pointSize", 2.0f);

    glBindVertexArray(particleVAO_);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(activeCount));
    glBindVertexArray(0);

    // Restore state
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

void Renderer::initPhotonRays() {
    // Generate illustrative photon ray paths showing gravitational lensing.
    // Rays originate from a source plane behind the star and are deflected
    // by the Schwarzschild angle alpha = 4GM/(b c^2) at closest approach.
    //
    // This is an educational visualization, not a full geodesic integration.

    using nsim::physics::G;
    using nsim::physics::c;
    using nsim::physics::M_sun;

    const double starMass = 1.4 * M_sun; // default neutron star mass
    const double rs = 2.0 * G * starMass / (c * c); // Schwarzschild radius

    const int numRays = 12;
    const int samplesPerRay = 40;
    const double sourceZ = -300.0; // source plane behind star [km]
    const double viewZ = 300.0;    // view plane [km]

    std::vector<float> vertices;
    vertices.reserve(numRays * samplesPerRay * 3);

    photonRayOffsets_.clear();
    photonRayOffsets_.reserve(numRays);

    for (int i = 0; i < numRays; ++i) {
        photonRayOffsets_.push_back(static_cast<int>(vertices.size() / 3));

        // Impact parameter: from ~1.5 rs to ~10 rs
        const double b = rs * (1.5 + i * 0.75);
        const double bKm = b / 1000.0;

        // Deflection angle (Schwarzschild weak-field approximation)
        const double alpha = 4.0 * G * starMass / (b * c * c);

        for (int s = 0; s < samplesPerRay; ++s) {
            const double t = static_cast<double>(s) /
                             static_cast<double>(samplesPerRay - 1);
            const double z = sourceZ + t * (viewZ - sourceZ); // [km]

            double x;
            if (z < 0.0) {
                // Incoming leg: straight line toward closest approach
                x = bKm * (1.0 - t); // starts at b, ends at ~0 at z=0
            } else {
                // Outgoing leg: deflected by alpha
                const double outgoingZ = z; // [km]
                x = bKm * alpha * (outgoingZ / (viewZ / 2.0));
                // Add some curvature near the star
                x += bKm * std::exp(-std::abs(z) / 20.0) * 0.3;
            }

            vertices.push_back(static_cast<float>(x));
            vertices.push_back(0.0f); // y = 0 (equatorial plane)
            vertices.push_back(static_cast<float>(z));
        }
    }

    glGenVertexArrays(1, &photonVAO_);
    glGenBuffers(1, &photonVBO_);

    glBindVertexArray(photonVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, photonVBO_);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float),
                 vertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
    photonVertexCount_ = vertices.size() / 3;
    photonSamplesPerRay_ = samplesPerRay;

    spdlog::info("Photon rays initialized ({0} rays, {1} vertices)",
                 numRays, photonVertexCount_);
}

void Renderer::renderPhotonRays(const Simulation& sim, const Camera& camera) {
    (void)sim;
    if (photonVertexCount_ == 0 || !photonShader_) return;

    const float aspect = static_cast<float>(framebuffer_->width())
                       / static_cast<float>(framebuffer_->height());
    const glm::mat4 projection = camera.projectionMatrix(aspect);
    const glm::mat4 view = camera.viewMatrix();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glLineWidth(1.5f);

    photonShader_->use();
    photonShader_->setMat4("view", view);
    photonShader_->setMat4("projection", projection);
    photonShader_->setVec3("photonColor", glm::vec3(0.4f, 0.8f, 1.0f));

    glBindVertexArray(photonVAO_);
    // Draw each ray as a separate line strip (no unwanted connections
    // between rays).
    for (int offset : photonRayOffsets_) {
        glDrawArrays(GL_LINE_STRIP, offset, photonSamplesPerRay_);
    }
    glBindVertexArray(0);

    // Restore state
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glLineWidth(1.0f);
}

void Renderer::initBloom() {
    // Create bright-pass framebuffer (same size as main HDR buffer)
    brightBuffer_ = std::make_unique<Framebuffer>();
    brightBuffer_->create(framebuffer_->width(), framebuffer_->height());

    // Create ping-pong framebuffers for blur passes
    pingPongBuffer1_ = std::make_unique<Framebuffer>();
    pingPongBuffer1_->create(framebuffer_->width(), framebuffer_->height());
    pingPongBuffer2_ = std::make_unique<Framebuffer>();
    pingPongBuffer2_->create(framebuffer_->width(), framebuffer_->height());

    // Create full-screen quad (NDC coordinates: -1 to 1)
    float quadVertices[] = {
        // positions
        -1.0f,  1.0f,
        -1.0f, -1.0f,
         1.0f, -1.0f,

        -1.0f,  1.0f,
         1.0f, -1.0f,
         1.0f,  1.0f
    };

    glGenVertexArrays(1, &quadVAO_);
    glGenBuffers(1, &quadVBO_);

    glBindVertexArray(quadVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    spdlog::info("Bloom post-processing initialized");
}

void Renderer::renderBloom(const Camera& camera) {
    (void)camera;
    if (!bloomShader_ || !brightBuffer_ || !pingPongBuffer1_ || !pingPongBuffer2_) return;

    const int fbW = framebuffer_->width();
    const int fbH = framebuffer_->height();
    const float invW = 1.0f / static_cast<float>(fbW);
    const float invH = 1.0f / static_cast<float>(fbH);

    bloomShader_->use();
    bloomShader_->setVec2("pixelSize", glm::vec2(invW, invH));
    bloomShader_->setFloat("threshold", bloomThreshold_);
    bloomShader_->setFloat("intensity", bloomIntensity_);

    // --- Pass 0: Extract bright pixels from HDR scene → brightBuffer_ ---
    brightBuffer_->bind();
    glViewport(0, 0, fbW, fbH);
    glClear(GL_COLOR_BUFFER_BIT);
    bloomShader_->setInt("mode", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, framebuffer_->colorTexture());
    bloomShader_->setInt("sceneTexture", 0);
    bloomShader_->setInt("bloomTexture", 1);
    glBindVertexArray(quadVAO_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    brightBuffer_->unbind();

    // --- Pass 1-2N: Ping-pong Gaussian blur ---
    // Horizontal blur: brightBuffer_ → pingPongBuffer1_
    // Vertical blur: pingPongBuffer1_ → pingPongBuffer2_
    // Repeat blurPasses_ times
    bool firstIteration = true;
    for (int pass = 0; pass < blurPasses_; ++pass) {
        // Horizontal blur
        pingPongBuffer1_->bind();
        glViewport(0, 0, fbW, fbH);
        glClear(GL_COLOR_BUFFER_BIT);
        bloomShader_->setInt("mode", 1);
        glActiveTexture(GL_TEXTURE0);
        if (firstIteration) {
            glBindTexture(GL_TEXTURE_2D, brightBuffer_->colorTexture());
        }
        else {
            glBindTexture(GL_TEXTURE_2D, pingPongBuffer2_->colorTexture());
        }
        bloomShader_->setInt("sceneTexture", 0);
        bloomShader_->setInt("bloomTexture", 1);
        glBindVertexArray(quadVAO_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        pingPongBuffer1_->unbind();
        firstIteration = false;

        // Vertical blur
        pingPongBuffer2_->bind();
        glViewport(0, 0, fbW, fbH);
        glClear(GL_COLOR_BUFFER_BIT);
        bloomShader_->setInt("mode", 2);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pingPongBuffer1_->colorTexture());
        bloomShader_->setInt("sceneTexture", 0);
        bloomShader_->setInt("bloomTexture", 1);
        glBindVertexArray(quadVAO_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        pingPongBuffer2_->unbind();
    }

    // --- Final pass: Composite original + blurred bloom + tonemap → default framebuffer ---
    // Draw to default framebuffer (window)
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    int windowW = 0, windowH = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &windowW, &windowH);
    if (windowW <= 0 || windowH <= 0) {
        windowW = fbW;
        windowH = fbH;
    }
    glViewport(0, 0, windowW, windowH);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    bloomShader_->setInt("mode", 3);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, framebuffer_->colorTexture());
    bloomShader_->setInt("sceneTexture", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, pingPongBuffer2_->colorTexture());
    bloomShader_->setInt("bloomTexture", 1);
    glBindVertexArray(quadVAO_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    // Restore active texture
    glActiveTexture(GL_TEXTURE0);
}

} // namespace nsim::rendering