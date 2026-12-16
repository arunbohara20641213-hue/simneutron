#include "Simulation/Config.hpp"
#include "Simulation/Simulation.hpp"
#include "Physics/Constants.hpp"

#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>

namespace nsim::simulation {

Config::Config(std::string path)
    : path_(std::move(path)) {}

bool Config::load(SimulationParams& params) const {
    std::ifstream file(path_);
    if (!file.is_open()) {
        return false; // No config file yet — use defaults
    }

    std::string line;
    while (std::getline(file, line)) {
        // Trim leading whitespace
        const auto start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        if (line[start] == '#') continue; // comment

        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;

        const std::string key = line.substr(start, eq - start);
        const std::string value = line.substr(eq + 1);

        // Trim whitespace from key and value
        auto trim = [](std::string& s) {
            const auto a = s.find_first_not_of(" \t\r\n");
            const auto b = s.find_last_not_of(" \t\r\n");
            if (a == std::string::npos || b == std::string::npos) { s.clear(); return; }
            s = s.substr(a, b - a + 1);
        };
        std::string k = key, v = value;
        trim(k);
        trim(v);
        if (k.empty()) continue;

        try {
            if (k == "paused") params.paused = (v == "1" || v == "true" || v == "True");
            else if (k == "time_scale") params.timeScale = std::stod(v);
            else if (k == "timestep") params.timestep = std::stod(v);
            else if (k == "method") params.method = methodFromName(v);
            else if (k == "sub_steps") params.subSteps = std::stoi(v);
            else if (k == "newtonian_gravity") params.newtonianGravity = (v == "1" || v == "true" || v == "True");
            else if (k == "relativistic_effects") params.relativisticEffects = (v == "1" || v == "true" || v == "True");
            else if (k == "photon_rays") params.photonRays = (v == "1" || v == "true" || v == "True");
            else if (k == "accretion_disk") params.accretionDisk = (v == "1" || v == "true" || v == "True");
            else if (k == "disk_inner_radius") params.diskInnerRadius = std::stod(v);
            else if (k == "disk_outer_radius") params.diskOuterRadius = std::stod(v);
            else if (k == "disk_particle_count") params.diskParticleCount = std::stoi(v);
            else if (k == "disk_temperature") params.diskTemperature = std::stod(v);
            else if (k == "disk_viscosity") params.diskViscosity = std::stod(v);
            else if (k == "max_velocity") params.maxVelocity = std::stod(v);
            else if (k == "bloom_enabled") params.bloomEnabled = (v == "1" || v == "true" || v == "True");
            else if (k == "bloom_threshold") params.bloomThreshold = static_cast<float>(std::stod(v));
            else if (k == "bloom_intensity") params.bloomIntensity = static_cast<float>(std::stod(v));
            else if (k == "blur_passes") params.blurPasses = std::stoi(v);
        } catch (...) {
            // Skip malformed lines, keep defaults for that field
        }
    }
    return true;
}

void Config::save(const SimulationParams& params) const {
    std::ofstream file(path_);
    if (!file.is_open()) {
        return;
    }

    file << "# Neutron Star Simulator configuration\n";
    file << "# Edit by hand or let the simulator regenerate this file.\n";
    file << "\n";
    file << "paused=" << (params.paused ? "true" : "false") << "\n";
    file << "time_scale=" << params.timeScale << "\n";
    file << "timestep=" << params.timestep << "\n";
    file << "method=" << methodName(params.method) << "\n";
    file << "sub_steps=" << params.subSteps << "\n";
    file << "newtonian_gravity=" << (params.newtonianGravity ? "true" : "false") << "\n";
    file << "relativistic_effects=" << (params.relativisticEffects ? "true" : "false") << "\n";
    file << "photon_rays=" << (params.photonRays ? "true" : "false") << "\n";
    file << "accretion_disk=" << (params.accretionDisk ? "true" : "false") << "\n";
    file << "disk_inner_radius=" << params.diskInnerRadius << "\n";
    file << "disk_outer_radius=" << params.diskOuterRadius << "\n";
    file << "disk_particle_count=" << params.diskParticleCount << "\n";
    file << "disk_temperature=" << params.diskTemperature << "\n";
    file << "disk_viscosity=" << params.diskViscosity << "\n";
    file << "max_velocity=" << params.maxVelocity << "\n";
    file << "bloom_enabled=" << (params.bloomEnabled ? "true" : "false") << "\n";
    file << "bloom_threshold=" << params.bloomThreshold << "\n";
    file << "bloom_intensity=" << params.bloomIntensity << "\n";
    file << "blur_passes=" << params.blurPasses << "\n";
}

std::string Config::methodName(IntegrationMethod method) {
    switch (method) {
        case IntegrationMethod::Euler: return "euler";
        case IntegrationMethod::Verlet: return "verlet";
        case IntegrationMethod::RK4: return "rk4";
    }
    return "verlet";
}

IntegrationMethod Config::methodFromName(const std::string& name) {
    if (name == "euler") return IntegrationMethod::Euler;
    if (name == "rk4") return IntegrationMethod::RK4;
    return IntegrationMethod::Verlet;
}

} // namespace nsim::simulation