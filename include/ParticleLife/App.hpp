#pragma once

#include "ParticleLife/Camera.hpp"
#include "ParticleLife/Config.hpp"
#include "ParticleLife/Simulation.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct GLFWwindow;

namespace pl
{

    class App
    {
    public:
        App(std::filesystem::path rootDir);
        ~App();

        App(const App &) = delete;
        App &operator=(const App &) = delete;

        void run();
        void onScroll(double yOffset);

    private:
        void initWindow();
        void initImGui();
        void drawUi(float frameMs);
        void resetSimulation();
        void refreshPresets();
        void refreshSessions();

        std::filesystem::path root_dir;
        Config konfig;
        GLFWwindow *okno = nullptr;
        std::unique_ptr<Camera> kamera;
        std::unique_ptr<Simulation> sim;

        std::vector<std::string> presets;
        std::vector<std::string> sessions;
        std::string novyPresetName;
        std::string novySessionName;

        bool paused = false;
        bool requestReset = false;
        bool konfig_dirty = false;
        bool spaceWasDown = false;
        bool rWasDown = false;
        bool homeWasDown = false;

        float simTimeAcc = 0.0f; // accumulator pro fixed timestep
        float interactionTimeMs = 0.0f;

        // vybrany slot v interaction matici, -1 = nic neni vybrano
        int selectedRow = -1;
        int selectedCol = -1;
    };

}
