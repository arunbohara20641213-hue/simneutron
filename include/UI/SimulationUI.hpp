#pragma once

#include <imgui.h>
#include <implot.h>

#include <string>
#include <vector>

namespace nsim::simulation {
class Simulation;
}

namespace nsim::physics {
class TOVSolver;
class EquationOfState;
}

namespace nsim::ui {

/**
 * Dear ImGui interface for the neutron star simulator.
 */
class SimulationUI {
public:
    SimulationUI();
    ~SimulationUI();

    /**
     * Render the ImGui UI panels.
     * @param simulation Reference to the simulation
     */
    void render(nsim::simulation::Simulation& simulation);

    /**
     * Update simulation parameters from UI.
     * @param simulation Reference to the simulation
     */
    void updateParameters(nsim::simulation::Simulation& simulation);

private:
    // SIMULATION panel
    bool showSimulationPanel_ = true;
    bool showNeutronStarPanel_ = true;
    bool showPhysicsPanel_ = true;
    bool showTOVPanel_ = true;
    bool showTOVCurvePanel_ = true;
    bool showVisualizationPanel_ = true;
    bool showBloomPanel_ = true;
    bool showStatisticsPanel_ = true;

    // Scientific disclaimer
    bool showDisclaimer_ = true;

    // TOV curve panel state
    bool showTOVSettings_ = false;
    double eosK_ = 8.0e-3;
    double eosGamma_ = 2.0;
    double rhoMin_ = 1.0e17;
    double rhoMax_ = 1.0e19;
    int curveSamples_ = 30;
    bool curveNeedsRegenerate_ = true;
    std::vector<double> curveMass_;
    std::vector<double> curveRadius_;
    double maxMass_ = 0.0;
    double maxMassRadius_ = 0.0;

    void renderTOVPanel(nsim::simulation::Simulation& sim);
    void renderTOVCurvePanel(nsim::simulation::Simulation& sim);
    void generateTOVCurve();
};

} // namespace nsim::ui