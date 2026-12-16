#include "UI/SimulationUI.hpp"

#include "Simulation/Simulation.hpp"
#include "Physics/TOVSolver.hpp"
#include "Physics/EquationOfState.hpp"
#include "Physics/Constants.hpp"

#include <imgui.h>
#include <implot.h>

#include <cmath>
#include <algorithm>

namespace nsim::ui {

SimulationUI::SimulationUI() = default;

SimulationUI::~SimulationUI() = default;

void SimulationUI::render(nsim::simulation::Simulation& simulation) {
    // First-launch layout: ImGuiCond_FirstUseEver only applies when the window
    // has no saved position/size in imgui.ini, so users can still rearrange
    // freely and their layout persists across runs.
    if (showDisclaimer_) {
        // Fixed size is required: TextWrapped in an auto-sized window has no
        // width constraint on first use and collapses to a 1-character column.
        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(340.0f, 170.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Scientific Disclaimer", &showDisclaimer_);
        ImGui::TextWrapped(
            "This simulation is an educational visualization of neutron-star dynamics and "
            "does not represent a validated physical model for production research."
        );
        ImGui::End();
    }

    if (showSimulationPanel_) {
        ImGui::SetNextWindowPos(ImVec2(20.0f, 210.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(270.0f, 150.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Simulation", &showSimulationPanel_);
        ImGui::Checkbox("Paused", &simulation.params().paused);
        {
            const double min = 0.1; const double max = 10.0;
            ImGui::SliderScalar("Time Scale", ImGuiDataType_Double, &simulation.params().timeScale, &min, &max, "%.2f");
        }
        {
            const double min = 0.001; const double max = 0.05;
            ImGui::SliderScalar("Timestep", ImGuiDataType_Double, &simulation.params().timestep, &min, &max, "%.4f");
        }
        ImGui::SliderInt("Sub-Steps", &simulation.params().subSteps, 1, 20);
        ImGui::End();
    }

    if (showPhysicsPanel_) {
        ImGui::SetNextWindowPos(ImVec2(20.0f, 380.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(270.0f, 130.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Physics", &showPhysicsPanel_);
        ImGui::Checkbox("Newtonian Gravity", &simulation.params().newtonianGravity);
        ImGui::Checkbox("Relativistic Effects", &simulation.params().relativisticEffects);
        ImGui::Checkbox("Photon Rays", &simulation.params().photonRays);
        ImGui::End();
    }

    if (showNeutronStarPanel_) {
        ImGui::SetNextWindowPos(ImVec2(310.0f, 20.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(250.0f, 100.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Neutron Star", &showNeutronStarPanel_);
        ImGui::Text("Mass: %.3e kg", simulation.star().mass());
        ImGui::Text("Radius: %.3e m", simulation.star().radius());
        const double rs = 2.0 * nsim::physics::G * simulation.star().mass()
                        / (nsim::physics::c * nsim::physics::c);
        ImGui::Text("Schwarzschild radius: %.3e m", rs);
        const double compactness =
            2.0 * nsim::physics::G * simulation.star().mass()
            / (simulation.star().radius() * nsim::physics::c * nsim::physics::c);
        ImGui::Text("Compactness: %.4f", compactness);
        ImGui::End();
    }

    if (showTOVPanel_) {
        renderTOVPanel(simulation);
    }

    if (showTOVCurvePanel_) {
        renderTOVCurvePanel(simulation);
    }

    if (showVisualizationPanel_) {
        ImGui::SetNextWindowPos(ImVec2(310.0f, 230.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(290.0f, 160.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Visualization", &showVisualizationPanel_);
        ImGui::Checkbox("Accretion Disk", &simulation.params().accretionDisk);
        ImGui::SliderInt("Disk Particles", &simulation.params().diskParticleCount, 100, 20000);
        {
            const double min = 1.0e3; const double max = 1.0e5;
            ImGui::SliderScalar("Disk Inner Radius", ImGuiDataType_Double, &simulation.params().diskInnerRadius, &min, &max, "%.1e");
        }
        {
            const double min = 1.0e4; const double max = 1.0e6;
            ImGui::SliderScalar("Disk Outer Radius", ImGuiDataType_Double, &simulation.params().diskOuterRadius, &min, &max, "%.1e");
        }
        ImGui::End();
    }

    if (showBloomPanel_) {
        ImGui::SetNextWindowPos(ImVec2(310.0f, 410.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(290.0f, 170.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Bloom", &showBloomPanel_);
        ImGui::Checkbox("Enabled", &simulation.params().bloomEnabled);
        {
            const double min = 0.0; const double max = 5.0;
            ImGui::SliderScalar("Threshold", ImGuiDataType_Double, &simulation.params().bloomThreshold, &min, &max, "%.2f");
        }
        {
            const double min = 0.0; const double max = 2.0;
            ImGui::SliderScalar("Intensity", ImGuiDataType_Double, &simulation.params().bloomIntensity, &min, &max, "%.2f");
        }
        ImGui::SliderInt("Blur Passes", &simulation.params().blurPasses, 1, 5);
        ImGui::End();
    }

    if (showStatisticsPanel_) {
        ImGui::SetNextWindowPos(ImVec2(620.0f, 20.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(250.0f, 90.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Statistics", &showStatisticsPanel_);
        ImGui::Text("Particles: %zu", simulation.particles().particles().size());
        ImGui::Text("Total Energy: %.3e J", simulation.totalEnergy());
        ImGui::End();
    }
}

void SimulationUI::updateParameters(nsim::simulation::Simulation& simulation) {
    (void)simulation;
}

void SimulationUI::renderTOVPanel(nsim::simulation::Simulation& simulation) {
    ImGui::SetNextWindowPos(ImVec2(310.0f, 120.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(250.0f, 110.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("TOV", &showTOVPanel_);
    ImGui::Text("Simulation Time: %.3e s", simulation.simulationTime());
    ImGui::Text("Unstable: %s", simulation.isUnstable() ? "yes" : "no");
    ImGui::Separator();
    if (ImGui::Button("Mass–Radius Curve")) {
        showTOVCurvePanel_ = true;
    }
    ImGui::End();
}

void SimulationUI::generateTOVCurve() {
    nsim::physics::PolytropicEOS eos(eosK_, eosGamma_);
    nsim::physics::TOVSolver solver(eos, 10.0);

    curveMass_.clear();
    curveRadius_.clear();
    maxMass_ = 0.0;
    maxMassRadius_ = 0.0;

    const double logMin = std::log10(rhoMin_);
    const double logMax = std::log10(rhoMax_);

    for (int i = 0; i < curveSamples_; ++i) {
        const double t = static_cast<double>(i)
                       / static_cast<double>(curveSamples_ - 1);
        const double rho = std::pow(10.0, logMin + t * (logMax - logMin));
        const auto result = solver.solve(rho);
        if (result.converged && !result.collapsed && result.radius > 0.0
            && result.mass > 0.0) {
            curveMass_.push_back(result.mass / nsim::physics::M_sun);
            curveRadius_.push_back(result.radius / 1000.0);
            if (result.mass > maxMass_) {
                maxMass_ = result.mass / nsim::physics::M_sun;
                maxMassRadius_ = result.radius / 1000.0;
            }
        }
    }

    curveNeedsRegenerate_ = false;
}

void SimulationUI::renderTOVCurvePanel(nsim::simulation::Simulation& simulation) {
    (void)simulation;

    if (curveNeedsRegenerate_) {
        generateTOVCurve();
    }

    ImGui::SetNextWindowPos(ImVec2(580.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420.0f, 420.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("TOV Mass–Radius Curve", &showTOVCurvePanel_);

    if (ImGui::CollapsingHeader("EOS Settings", &showTOVSettings_)) {
        double kMin = 1.0e-6, kMax = 1.0e-1;
        ImGui::SliderScalar("K (polytropic const)", ImGuiDataType_Double,
                            &eosK_, &kMin, &kMax, "%.2e");
        double gMin = 1.1, gMax = 5.0;
        ImGui::SliderScalar("Gamma (adiabatic index)", ImGuiDataType_Double,
                            &eosGamma_, &gMin, &gMax, "%.2f");
        {
            const double min = 1.0e15; const double max = 1.0e20;
            ImGui::SliderScalar("Rho Min", ImGuiDataType_Double,
                                &rhoMin_, &min, &max, "%.1e");
        }
        {
            const double min = 1.0e15; const double max = 1.0e20;
            ImGui::SliderScalar("Rho Max", ImGuiDataType_Double,
                                &rhoMax_, &min, &max, "%.1e");
        }
        ImGui::SliderInt("Samples", &curveSamples_, 10, 100);
        if (ImGui::Button("Regenerate Curve")) {
            curveNeedsRegenerate_ = true;
        }
        curveNeedsRegenerate_ = true;
    }

    if (!curveMass_.empty()) {
        if (ImPlot::BeginPlot("M-R Curve", "Radius [km]", "Mass [Msun]",
                              ImVec2(-1, 300))) {
            ImPlot::PlotLine("M-R", curveRadius_.data(), curveMass_.data(),
                             static_cast<int>(curveMass_.size()));
            if (maxMass_ > 0.0) {
                ImGui::Text("Max mass: %.3f Msun at %.1f km", maxMass_, maxMassRadius_);
            }
            ImPlot::EndPlot();
        }
    } else {
        ImGui::TextColored(ImVec4(1, 0.5, 0, 1),
                           "No converged solutions in this density range.");
        ImGui::Text("Try adjusting EOS settings or density range.");
    }

    ImGui::End();
}

} // namespace nsim::ui
