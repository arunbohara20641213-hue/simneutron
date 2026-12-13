#pragma once

#include "Simulation/ParticleSystem.hpp"

#include <string>

namespace nsim::simulation {

struct SimulationParams;

/**
 * Persists SimulationParams to disk and reloads them on startup.
 * Uses a simple human-editable key=value format (no external JSON dependency).
 */
class Config {
public:
    /** Path to the configuration file (relative to working directory). */
    explicit Config(std::string path = "neutronstar_config.txt");

    /** Load parameters from disk into @p params. Returns true if the file existed and was parsed. */
    bool load(SimulationParams& params) const;

    /** Save @p params to disk. */
    void save(const SimulationParams& params) const;

private:
    std::string path_;

    static std::string methodName(IntegrationMethod method);
    static IntegrationMethod methodFromName(const std::string& name);
};

} // namespace nsim::simulation