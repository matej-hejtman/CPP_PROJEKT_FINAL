#include "ParticleLife/App.hpp"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace pl
{

    namespace
    {

        void glfwErrorCallback(int code, const char *description)
        {
            fprintf(stderr, "GLFW error %d: %s\n", code, description);
        }

        void scrollCallback(GLFWwindow *window, double, double yOffset)
        {
            App *app = (App *)glfwGetWindowUserPointer(window);
            if (app == nullptr)
                return;
            app->onScroll(yOffset);
        }

        // slider ktery ma vedle sebe i input box, imgui samo o sobe tohle neumi
        // AI pomohla s timhle - problem byl ze slider a input box sdileji hodnotu a navzajem se prepinaji
        bool sliderInputInt(const char *label, int &value, int minValue, int maxValue,
                            ImGuiSliderFlags flags = 0)
        {
            bool changed = false;
            ImGui::PushID(label);
            ImGui::TextUnformatted(label);
            ImGui::SameLine(135.0f);
            ImGui::SetNextItemWidth(220.0f);
            changed |= ImGui::SliderInt("##slider", &value, minValue, maxValue, "%d", flags);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(95.0f);
            changed |= ImGui::InputInt("##input", &value);
            value = std::clamp(value, minValue, maxValue);
            ImGui::PopID();
            return changed;
        }

        bool sliderInputFloat(const char *label, float &value, float minValue, float maxValue)
        {
            bool changed = false;
            ImGui::PushID(label);
            ImGui::TextUnformatted(label);
            ImGui::SameLine(135.0f);
            ImGui::SetNextItemWidth(220.0f);
            changed |= ImGui::SliderFloat("##slider", &value, minValue, maxValue, "%.3f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(95.0f);
            changed |= ImGui::InputFloat("##input", &value, 0.0f, 0.0f, "%.3f");
            value = std::clamp(value, minValue, maxValue);
            ImGui::PopID();
            return changed;
        }

        // kolik bunek gridu se vejde do sveta - pomaha vybrat rozumnou hodnotu
        uint32_t recommendedGridResolution(float worldRadius, float maxRadius)
        {
            float diameter = worldRadius * 2.0f;
            float safeRadius = std::max(maxRadius, 0.000001f);
            uint32_t recommended = (uint32_t)(std::lround(diameter / safeRadius));
            return std::clamp(recommended, 8u, 128u);
        }

        // scita castice vsech aktivnich druhu dohromady
        uint32_t spocitej_castice(const Config &config)
        {
            uint64_t total = 0;
            for (int i = 0; i < (int)config.speciesCount; i++)
            {
                total += config.speciesParticleCounts[i];
            }
            if (total > 1000000)
                total = 1000000;
            return (uint32_t)total;
        }

    } // namespace

    App::App(std::filesystem::path rootDir)
        : root_dir(std::move(rootDir)),
          konfig(loadConfig(root_dir / "config/default.json"))
    {
        initWindow();
        initImGui();
        refreshPresets();
        refreshSessions();
        kamera = std::make_unique<Camera>(konfig.worldRadius);
        sim = std::make_unique<Simulation>(konfig, root_dir / "shaders");
    }

    App::~App()
    {
        sim.reset();
        kamera.reset();
        if (okno != nullptr)
        {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
            glfwDestroyWindow(okno);
        }
        glfwTerminate();
    }

    void App::initWindow()
    {
        glfwSetErrorCallback(glfwErrorCallback);
        if (glfwInit() != GLFW_TRUE)
        {
            throw std::runtime_error("nepodarilo se inicializovat GLFW");
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);

        okno = glfwCreateWindow(konfig.windowWidth, konfig.windowHeight,
                                "Particle Life 3D", nullptr, nullptr);
        if (okno == nullptr)
        {
            throw std::runtime_error("nepodarilo se vytvorit okno, potrebuju OpenGL 4.3");
        }

        glfwMakeContextCurrent(okno);
        glfwSwapInterval(1);
        glfwSetWindowUserPointer(okno, this);
        glfwSetScrollCallback(okno, scrollCallback);

        if (gladLoadGLLoader((GLADloadproc)glfwGetProcAddress) == 0)
        {
            throw std::runtime_error("glad se nepodaril nacist");
        }

        // kontrola verze - compute shadery potrebuji 4.3
        if (GLVersion.major < 4 || (GLVersion.major == 4 && GLVersion.minor < 3))
        {
            throw std::runtime_error("potrebuju OpenGL 4.3 nebo novejsi kvuli compute shaderum");
        }
    }

    void App::initImGui()
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForOpenGL(okno, true);
        ImGui_ImplOpenGL3_Init("#version 430");
    }

    void App::resetSimulation()
    {
        sim->reset(konfig);
        kamera = std::make_unique<Camera>(konfig.worldRadius);
        interactionTimeMs = 0.0f;
    }

    void App::onScroll(double yOffset)
    {
        if (kamera != nullptr && !ImGui::GetIO().WantCaptureMouse)
        {
            kamera->onScroll(yOffset);
        }
    }

    void App::refreshPresets()
    {
        presets = listPresets(root_dir / "config");
    }

    void App::refreshSessions()
    {
        std::filesystem::create_directories(root_dir / "sessions");
        sessions = listSessions(root_dir / "sessions");
    }

    void App::drawUi(float frameMs)
    {
        ImGui::Begin("Particle Life 3D");

        bool configChanged = false;

        ImGui::Text("Frame %.2f ms (%.1f FPS)", frameMs, 1000.0f / std::max(frameMs, 0.001f));
        ImGui::Text("GPU update %.2f ms", sim->lastGpuMilliseconds());

        if (ImGui::Button(paused ? "Resume" : "Pause"))
            paused = !paused;
        ImGui::SameLine();
        if (ImGui::Button("Reset"))
            requestReset = true;
        ImGui::SameLine();
        if (ImGui::Button("Random matrix"))
        {
            sim->randomize(konfig);
            configChanged = true;
        }

        if (ImGui::CollapsingHeader("Presets"))
        {
            static int selectedPreset = 0;
            std::vector<const char *> names;
            names.reserve(presets.size());
            for (int i = 0; i < (int)presets.size(); i++)
            {
                names.push_back(presets[i].c_str());
            }

            if (!names.empty())
            {
                selectedPreset = std::clamp(selectedPreset, 0, (int)names.size() - 1);
                ImGui::SetNextItemWidth(200.0f);
                ImGui::Combo("##preset", &selectedPreset, names.data(), (int)names.size());
                ImGui::SameLine();
                if (ImGui::Button("Load"))
                {
                    konfig = loadConfig(root_dir / "config" / (presets[selectedPreset] + ".json"));
                    sim->markInteractionsDirty();
                    sim->markSpeciesStyleDirty();
                    requestReset = true;
                    interactionTimeMs = 0.0f;
                }
            }

            char buf[64]{};
            std::strncpy(buf, novyPresetName.c_str(), sizeof(buf) - 1);
            ImGui::SetNextItemWidth(200.0f);
            if (ImGui::InputText("Name##preset", buf, sizeof(buf)))
            {
                novyPresetName = buf;
            }
            ImGui::SameLine();
            if (ImGui::Button("Save") && !novyPresetName.empty())
            {
                saveConfig(konfig, root_dir / "config" / (novyPresetName + ".json"));
                refreshPresets();
            }
        }

        if (ImGui::CollapsingHeader("Sessions"))
        {
            static int selectedSession = 0;
            std::vector<const char *> names;
            names.reserve(sessions.size());
            for (int i = 0; i < (int)sessions.size(); i++)
            {
                names.push_back(sessions[i].c_str());
            }

            if (!names.empty())
            {
                selectedSession = std::clamp(selectedSession, 0, (int)names.size() - 1);
                ImGui::SetNextItemWidth(200.0f);
                ImGui::Combo("##session", &selectedSession, names.data(), (int)names.size());
                ImGui::SameLine();
                if (ImGui::Button("Load##session"))
                {
                    SessionState sess = loadSession(root_dir / "sessions" / (sessions[selectedSession] + ".plsession"));
                    konfig = sess.config;
                    sim->restoreParticleData(konfig, sess.particleData);
                    kamera = std::make_unique<Camera>(konfig.worldRadius);
                    simTimeAcc = 0.0f;
                    interactionTimeMs = 0.0f;
                }
            }

            char buf[64]{};
            std::strncpy(buf, novySessionName.c_str(), sizeof(buf) - 1);
            ImGui::SetNextItemWidth(200.0f);
            if (ImGui::InputText("Name##session", buf, sizeof(buf)))
            {
                novySessionName = buf;
            }
            ImGui::SameLine();
            if (ImGui::Button("Save##session") && !novySessionName.empty())
            {
                saveSession(konfig, sim->particleData(),
                            root_dir / "sessions" / (novySessionName + ".plsession"));
                refreshSessions();
            }
        }

        // --- zakladni parametry simulace ---

        int particles = (int)konfig.particleCount;
        if (sliderInputInt("Particles", particles, 1024, 1000000, ImGuiSliderFlags_Logarithmic))
        {
            konfig.particleCount = (uint32_t)particles;
            distributeSpeciesParticles(konfig);
            requestReset = true;
            configChanged = true;
        }

        int species = (int)konfig.speciesCount;
        if (sliderInputInt("Species", species, 1, 16))
        {
            konfig.speciesCount = (uint32_t)species;
            distributeSpeciesParticles(konfig);
            requestReset = true;
            configChanged = true;
        }

        int grid = (int)konfig.gridResolution;
        if (sliderInputInt("Grid resolution", grid, 8, 128))
        {
            konfig.gridResolution = (uint32_t)grid;
            requestReset = true;
            configChanged = true;
        }

        uint32_t doporucenyGrid = recommendedGridResolution(konfig.worldRadius, konfig.maxRadius);
        ImGui::Text("Recommended grid %u", doporucenyGrid);
        ImGui::SameLine();
        if (ImGui::Button("Use recommended grid") && konfig.gridResolution != doporucenyGrid)
        {
            konfig.gridResolution = doporucenyGrid;
            requestReset = true;
            configChanged = true;
        }

        if (ImGui::CollapsingHeader("Simulation timing", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (sliderInputFloat("Time multiplier", konfig.timeScale, 0.1f, 10.0f))
                configChanged = true;
            if (sliderInputFloat("Fixed dt", konfig.fixedTimeStep, 1.0f / 240.0f, 1.0f / 15.0f))
                configChanged = true;
            if (sliderInputFloat("Max frame time", konfig.maxFrameTime, 1.0f / 240.0f, 1.0f))
                configChanged = true;
            if (sliderInputInt("Max steps/frame", konfig.maxSimulationStepsPerFrame, 1, 240))
                configChanged = true;
        }

        if (ImGui::CollapsingHeader("Physics", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (sliderInputFloat("World radius", konfig.worldRadius, 10.0f, 500.0f))
                configChanged = true;
            if (sliderInputFloat("Min radius", konfig.minRadius, 0.01f, 10.0f))
                configChanged = true;
            if (sliderInputFloat("Max radius", konfig.maxRadius, 0.05f, 20.0f))
            {
                if (!konfig.usePerSpeciesRadius)
                {
                    konfig.interactionRadii.fill(konfig.maxRadius);
                    sim->markInteractionsDirty();
                }
                configChanged = true;
            }
            if (sliderInputFloat("Repulsion", konfig.repulsionStrength, 0.0f, 50.0f))
                configChanged = true;
            if (sliderInputFloat("Force scale", konfig.forceScale, 0.0f, 200.0f))
                configChanged = true;
            if (sliderInputFloat("Damping", konfig.damping, 0.80f, 1.0f))
                configChanged = true;
            if (sliderInputFloat("Initial speed", konfig.initialSpeed, 0.0f, 20.0f))
                configChanged = true;
            if (sliderInputFloat("Spawn radius", konfig.spawnRadiusScale, 0.01f, 1.0f))
                configChanged = true;
            if (ImGui::Checkbox("Velocity clamp", &konfig.enableVelocityClamp))
                configChanged = true;
            if (sliderInputFloat("Max velocity", konfig.maxVelocity, 0.1f, 1000.0f))
                configChanged = true;
            if (sliderInputFloat("Boundary bounce", konfig.boundaryBounce, 0.0f, 1.0f))
                configChanged = true;
            if (ImGui::Checkbox("Wrap world", &konfig.wrapWorld))
                configChanged = true;
            if (ImGui::Checkbox("Leapfrog", &konfig.enableLeapfrog))
                configChanged = true;
            if (ImGui::Checkbox("Per species radius", &konfig.usePerSpeciesRadius))
            {
                if (konfig.usePerSpeciesRadius)
                    konfig.interactionRadii.fill(konfig.maxRadius);
                sim->markInteractionsDirty();
                configChanged = true;
            }
            if (sliderInputFloat("Pressure", konfig.pressureStrength, 0.0f, 50.0f))
                configChanged = true;
        }

        if (ImGui::CollapsingHeader("Performance", ImGuiTreeNodeFlags_DefaultOpen))
        {
            int renderStride = konfig.renderParticleStride;
            if (sliderInputInt("Render stride", renderStride, 1, 64))
            {
                konfig.renderParticleStride = renderStride;
                configChanged = true;
            }

            int reachLimit = konfig.neighborReachLimit;
            if (sliderInputInt("Reach cap", reachLimit, 0, 16))
            {
                konfig.neighborReachLimit = reachLimit;
                configChanged = true;
            }

            if (ImGui::Checkbox("GPU timing", &konfig.enableGpuTiming))
                configChanged = true;

            // kolik bunek dosahne cast maxRadius - jen info, nemeni nic
            float cellSize = (konfig.worldRadius * 2.0f) / (float)std::max(konfig.gridResolution, 1u);
            int reach = std::min(
                (int)std::ceil(konfig.maxRadius / std::max(cellSize, 0.000001f)),
                (int)konfig.gridResolution - 1);
            if (konfig.neighborReachLimit > 0)
                reach = std::min(reach, konfig.neighborReachLimit);

            uint32_t rendered = (konfig.particleCount + (uint32_t)konfig.renderParticleStride - 1u) / (uint32_t)konfig.renderParticleStride;
            ImGui::Text("Neighbor reach %d cells", reach);
            ImGui::Text("Rendered particles %u / %u", rendered, konfig.particleCount);
        }

        if (ImGui::CollapsingHeader("Rendering", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (sliderInputFloat("Particle size", konfig.particleSize, 1.0f, 12.0f))
            {
                sim->markSpeciesStyleDirty();
                configChanged = true;
            }
            if (sliderInputFloat("Particle alpha", konfig.particleAlpha, 0.0f, 1.0f))
            {
                sim->markSpeciesStyleDirty();
                configChanged = true;
            }
            if (sliderInputFloat("Trail decay", konfig.trailDecay, 0.0f, 0.98f))
                configChanged = true;
            if (sliderInputFloat("Bloom strength", konfig.bloomStrength, 0.0f, 3.0f))
                configChanged = true;
            if (sliderInputFloat("Bloom threshold", konfig.bloomThreshold, 0.0f, 1.0f))
                configChanged = true;
            if (sliderInputFloat("Chromatic aberration", konfig.chromaticAberration, 0.0f, 4.0f))
                configChanged = true;
            if (sliderInputFloat("Vignette strength", konfig.vignetteStrength, 0.0f, 1.0f))
                configChanged = true;
            if (sliderInputFloat("Vignette radius", konfig.vignetteRadius, 0.1f, 1.5f))
                configChanged = true;
        }

        if (ImGui::CollapsingHeader("Random/style controls"))
        {
            int seed = (int)konfig.seed;
            if (sliderInputInt("Seed", seed, 0, 1000000000))
            {
                konfig.seed = (uint32_t)seed;
                configChanged = true;
            }

            if (sliderInputFloat("Random min", konfig.interactionRandomMin, -1.0f, 1.0f))
                configChanged = true;
            if (sliderInputFloat("Random max", konfig.interactionRandomMax, -1.0f, 1.0f))
                configChanged = true;

            // prohodime kdyby uzivatel nastavil min > max
            if (konfig.interactionRandomMin > konfig.interactionRandomMax)
            {
                std::swap(konfig.interactionRandomMin, konfig.interactionRandomMax);
                configChanged = true;
            }

            if (ImGui::Button("Randomize interactions"))
            {
                randomizeInteractions(konfig);
                sim->markInteractionsDirty();
                configChanged = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Reset colors"))
            {
                resetSpeciesStyle(konfig);
                sim->markSpeciesStyleDirty();
                configChanged = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Distribute counts"))
            {
                distributeSpeciesParticles(konfig);
                requestReset = true;
                configChanged = true;
            }
        }

        if (ImGui::CollapsingHeader("Interaction matrix"))
        {
            // tabulka druhu x druhy, kazda bunka je sila interakce
            // pouzil jsem normalni matici, protoze asymetrie je tady soucast efektu
            if (ImGui::BeginTable("species-matrix", (int)konfig.speciesCount + 4,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                      ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("RGB", ImGuiTableColumnFlags_WidthFixed, 145.0f);
                ImGui::TableSetupColumn("Count", ImGuiTableColumnFlags_WidthFixed, 96.0f);
                ImGui::TableSetupColumn("From", ImGuiTableColumnFlags_WidthFixed, 42.0f);
                for (uint32_t col = 0; col < konfig.speciesCount; ++col)
                {
                    std::string header = std::to_string(col);
                    ImGui::TableSetupColumn(header.c_str(), ImGuiTableColumnFlags_WidthFixed, 72.0f);
                }
                ImGui::TableSetupColumn("Visible", ImGuiTableColumnFlags_WidthFixed, 65.0f);
                ImGui::TableHeadersRow();

                for (uint32_t row = 0; row < konfig.speciesCount; ++row)
                {
                    ImGui::TableNextRow();
                    ImGui::PushID((int)row);

                    ImGui::TableSetColumnIndex(0);
                    ImGui::SetNextItemWidth(130.0f);
                    if (ImGui::ColorEdit3("##rgb", &konfig.speciesColors[row * 4], ImGuiColorEditFlags_Float))
                    {
                        sim->markSpeciesStyleDirty();
                        configChanged = true;
                    }

                    ImGui::TableSetColumnIndex(1);
                    int pocetCastic = (int)konfig.speciesParticleCounts[row];
                    ImGui::SetNextItemWidth(86.0f);
                    if (ImGui::InputInt("##count", &pocetCastic, 100, 1000))
                    {
                        konfig.speciesParticleCounts[row] = (uint32_t)std::clamp(pocetCastic, 0, 1000000);
                        konfig.particleCount = spocitej_castice(konfig);
                        requestReset = true;
                        configChanged = true;
                    }

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%u", row);

                    for (uint32_t col = 0; col < konfig.speciesCount; ++col)
                    {
                        ImGui::TableSetColumnIndex((int)(col + 3));
                        ImGui::PushID((int)col);
                        ImGui::SetNextItemWidth(66.0f);

                        std::size_t idx = row * maxSpecies + col;
                        float val = evaluateInteractionCurve(konfig, idx, interactionTimeMs);
                        char label[32];
                        std::snprintf(label, sizeof(label), "%.2f###interaction", val);

                        bool selected = (int)row == selectedRow && (int)col == selectedCol;
                        if (selected)
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.45f, 0.8f, 1.0f));

                        if (ImGui::Button(label, ImVec2(66.0f, 0.0f)))
                        {
                            selectedRow = (int)row;
                            selectedCol = (int)col;
                        }

                        if (selected)
                            ImGui::PopStyleColor();
                        ImGui::PopID();
                    }

                    ImGui::TableSetColumnIndex((int)(konfig.speciesCount + 3));
                    bool visible = konfig.speciesVisible[row] != 0;
                    if (ImGui::Checkbox("##visible", &visible))
                    {
                        konfig.speciesVisible[row] = visible ? 1 : 0;
                        sim->markSpeciesStyleDirty();
                        configChanged = true;
                    }

                    ImGui::PopID();
                }
                ImGui::EndTable();
            }

            // reset vyberu kdyz ubydou druhy
            if (selectedRow >= (int)konfig.speciesCount || selectedCol >= (int)konfig.speciesCount)
            {
                selectedRow = -1;
                selectedCol = -1;
            }

            if (selectedRow >= 0 && selectedCol >= 0)
            {
                std::size_t idx = (std::size_t)selectedRow * maxSpecies + (std::size_t)selectedCol;

                ImGui::Separator();
                ImGui::Text("Interaction curve %d -> %d", selectedRow, selectedCol);

                float &duration = konfig.interactionCurveDurationsMs[idx];
                if (ImGui::DragFloat("Duration ms", &duration, 10.0f, 10.0f, 120000.0f, "%.0f"))
                {
                    normalizeInteractionCurve(konfig, idx);
                    sim->markInteractionsDirty();
                    configChanged = true;
                }

                float &pairRadius = konfig.interactionRadii[idx];
                if (ImGui::DragFloat("Radius", &pairRadius, 0.05f, konfig.minRadius, konfig.maxRadius, "%.2f"))
                {
                    pairRadius = std::clamp(pairRadius, konfig.minRadius, konfig.maxRadius);
                    sim->markInteractionsDirty();
                    configChanged = true;
                }

                // TODO: tohle by slo dat do enum ale funguje to tak
                const char *easeOptions[] = {"Sharp", "Linear", "Ease In", "Ease Out", "Ease In Out"};
                int easeIndex = (int)konfig.interactionCurveEase[idx];
                if (ImGui::Combo("Interpolation", &easeIndex, easeOptions, IM_ARRAYSIZE(easeOptions)))
                {
                    konfig.interactionCurveEase[idx] = (uint8_t)easeIndex;
                    sim->markInteractionsDirty();
                    configChanged = true;
                }

                // nakreslime graf krivky interakce
                float clampedDuration = std::max(duration, 10.0f);
                std::array<float, 128> samples{};
                for (int i = 0; i < 128; i++)
                {
                    float t = clampedDuration * (float)i / 127.0f;
                    samples[i] = evaluateInteractionCurve(konfig, idx, t);
                }
                ImGui::PlotLines("##interaction-curve", samples.data(), 128, 0,
                                 nullptr, -1.0f, 1.0f, ImVec2(0.0f, 90.0f));

                // editace bodu krivky v tabulce
                if (ImGui::BeginTable("curve-points", 3,
                                      ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_SizingFixedFit))
                {
                    ImGui::TableSetupColumn("Point", ImGuiTableColumnFlags_WidthFixed, 52.0f);
                    ImGui::TableSetupColumn("Time ms", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                    ImGui::TableHeadersRow();

                    std::size_t base = idx * interactionCurvePointCapacity;
                    std::size_t count = std::clamp<std::size_t>(konfig.interactionCurvePointCounts[idx],
                                                                1, interactionCurvePointCapacity);
                    for (std::size_t i = 0; i < count; ++i)
                    {
                        ImGui::TableNextRow();
                        ImGui::PushID((int)i);

                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%zu", i);

                        ImGui::TableSetColumnIndex(1);
                        float &t = konfig.interactionCurveTimesMs[base + i];
                        if (ImGui::DragFloat("##time", &t, 5.0f, 0.0f, duration, "%.0f"))
                        {
                            normalizeInteractionCurve(konfig, idx);
                            sim->markInteractionsDirty();
                            configChanged = true;
                        }

                        ImGui::TableSetColumnIndex(2);
                        float &v = konfig.interactionCurveValues[base + i];
                        if (ImGui::DragFloat("##value", &v, 0.01f, -1.0f, 1.0f, "%.2f"))
                        {
                            v = std::clamp(v, -1.0f, 1.0f);
                            sim->markInteractionsDirty();
                            configChanged = true;
                        }

                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }

                std::size_t pointCount = std::clamp<std::size_t>(
                    konfig.interactionCurvePointCounts[idx], 1, interactionCurvePointCapacity);

                if (ImGui::Button("Add point") && pointCount < interactionCurvePointCapacity)
                {
                    std::size_t base = idx * interactionCurvePointCapacity;
                    konfig.interactionCurvePointCounts[idx] = (uint8_t)(pointCount + 1);
                    konfig.interactionCurveTimesMs[base + pointCount] = duration;
                    // novy bod kopiruje hodnotu posledniho - rozumny default
                    konfig.interactionCurveValues[base + pointCount] =
                        konfig.interactionCurveValues[base + pointCount - 1];
                    normalizeInteractionCurve(konfig, idx);
                    sim->markInteractionsDirty();
                    configChanged = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Remove point") && pointCount > 1)
                {
                    konfig.interactionCurvePointCounts[idx] = (uint8_t)(pointCount - 1);
                    normalizeInteractionCurve(konfig, idx);
                    sim->markInteractionsDirty();
                    configChanged = true;
                }
            }
        }

        ImGui::End();

        if (configChanged)
            konfig_dirty = true;
    }

    void App::run()
    {
        using clock_t = std::chrono::steady_clock;
        auto previous = clock_t::now();

        while (glfwWindowShouldClose(okno) == GLFW_FALSE)
        {
            glfwPollEvents();

            if (glfwGetKey(okno, GLFW_KEY_ESCAPE) == GLFW_PRESS)
                glfwSetWindowShouldClose(okno, GLFW_TRUE);

            // space = pause/resume
            bool spaceDown = glfwGetKey(okno, GLFW_KEY_SPACE) == GLFW_PRESS;
            if (spaceDown && !spaceWasDown)
                paused = !paused;
            spaceWasDown = spaceDown;

            bool rDown = glfwGetKey(okno, GLFW_KEY_R) == GLFW_PRESS;
            if (rDown && !rWasDown)
                requestReset = true;
            rWasDown = rDown;

            // home = reset kamery na vychozi pozici
            bool homeDown = glfwGetKey(okno, GLFW_KEY_HOME) == GLFW_PRESS;
            if (homeDown && !homeWasDown)
                kamera = std::make_unique<Camera>(konfig.worldRadius);
            homeWasDown = homeDown;

            auto now = clock_t::now();
            float dt = std::chrono::duration<float>(now - previous).count();
            previous = now;

            int width = 0, height = 0;
            glfwGetFramebufferSize(okno, &width, &height);

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            const ImGuiIO &io = ImGui::GetIO();
            kamera->handleInput(okno, dt, io.WantCaptureMouse, io.WantCaptureKeyboard);

            if (konfig_dirty)
            {
                validate(konfig);
                konfig_dirty = false;
            }

            if (requestReset)
            {
                resetSimulation();
                simTimeAcc = 0.0f;
                requestReset = false;
            }

            if (!paused)
            {
                float fixedStep = konfig.fixedTimeStep;
                float frameDt = std::min(dt, konfig.maxFrameTime);

                // fixed timestep accumulator - simuluje fixne kroky nezavisle na fps
                float maxAcc = fixedStep * (float)konfig.maxSimulationStepsPerFrame;
                simTimeAcc = std::min(simTimeAcc + frameDt * konfig.timeScale, maxAcc);

                int steps = 0;
                while (simTimeAcc >= fixedStep && steps < konfig.maxSimulationStepsPerFrame)
                {
                    sim->update(fixedStep, konfig);
                    simTimeAcc -= fixedStep;
                    interactionTimeMs += fixedStep * 1000.0f;
                    ++steps;
                }
            }
            else
            {
                simTimeAcc = 0.0f;
            }

            auto vp = kamera->viewProjection((float)width / std::max(height, 1));
            sim->render(vp.data(), konfig, width, height);

            drawUi(dt * 1000.0f);
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(okno);
        }
    }

} // namespace pl
