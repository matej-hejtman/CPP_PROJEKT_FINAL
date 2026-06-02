#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace pl
{

    constexpr std::size_t maxSpecies = 16;
    constexpr std::size_t interactionMatrixSize = maxSpecies * maxSpecies;
    constexpr std::size_t interactionCurvePointCapacity = 16;

    // typy interpolace pro animovane interakce
    enum class InteractionCurveEase : uint8_t
    {
        Sharp = 0,
        Linear = 1,
        EaseIn = 2,
        EaseOut = 3,
        EaseInOut = 4,
    };

    struct Config
    {
        int windowWidth = 1600;
        int windowHeight = 900;

        uint32_t particleCount = 50000;
        uint32_t speciesCount = 8;

        float worldRadius = 60.0f;
        float minRadius = 0.65f;
        float maxRadius = 3.0f;
        float repulsionStrength = 1.8f;
        float forceScale = 15.0f;
        float damping = 0.985f;

        float timeScale = 1.0f;
        float fixedTimeStep = 1.0f / 60.0f;
        float maxFrameTime = 0.05f;
        int maxSimulationStepsPerFrame = 3;

        float particleSize = 2.0f;
        int renderParticleStride = 1;
        float particleAlpha = 0.82f;

        float initialSpeed = 0.03f;
        float spawnRadiusScale = 1.0f;

        float maxVelocity = 80.0f;
        bool enableVelocityClamp = true;
        float boundaryBounce = 0.55f;

        bool enableLeapfrog = false;
        bool usePerSpeciesRadius = false;
        float pressureStrength = 0.0f;
        bool wrapWorld = false;

        bool enableGpuTiming = false;

        // postprocessing
        float trailDecay = 0.0f;
        float bloomStrength = 0.0f;
        float bloomThreshold = 0.6f;
        float chromaticAberration = 0.0f;
        float vignetteStrength = 0.0f;
        float vignetteRadius = 0.75f;

        uint32_t gridResolution = 64;
        int neighborReachLimit = 0;

        uint32_t seed = 1337;
        float interactionRandomMin = -0.7f;
        float interactionRandomMax = 1.0f;

        // interakce mezi druhy - matice maxSpecies x maxSpecies
        std::array<float, interactionMatrixSize> interactions{};
        std::array<float, interactionMatrixSize> interactionRadii{};

        // data pro animovane krivky interakci, je toho dost ale jinak to neslo ulozit
        std::array<uint8_t, interactionMatrixSize> interactionCurvePointCounts{};
        std::array<float, interactionMatrixSize * interactionCurvePointCapacity> interactionCurveTimesMs{};
        std::array<float, interactionMatrixSize * interactionCurvePointCapacity> interactionCurveValues{};
        std::array<float, interactionMatrixSize> interactionCurveDurationsMs{};
        std::array<uint8_t, interactionMatrixSize> interactionCurveEase{};

        std::array<float, 64> speciesColors{};
        std::array<int, maxSpecies> speciesVisible{};
        std::array<uint32_t, maxSpecies> speciesParticleCounts{};
    };

    struct SessionState
    {
        Config config;
        std::vector<float> particleData;
    };

    // je v tom dost bordelu s parsenim, AI pomohla aby to nacitalo bez segfaultu
    // problem byl ze jsem neosetroval chybejici klice v jsonu a padalo to
    Config loadConfig(const std::filesystem::path &path);
    void saveConfig(const Config &config, const std::filesystem::path &path);

    std::vector<std::string> listPresets(const std::filesystem::path &dir);

    void saveSession(const Config &config, const std::vector<float> &particleData,
                     const std::filesystem::path &path);
    SessionState loadSession(const std::filesystem::path &path);
    std::vector<std::string> listSessions(const std::filesystem::path &dir);

    void randomizeInteractions(Config &config);
    void resetSpeciesStyle(Config &config);
    void distributeSpeciesParticles(Config &config);
    void validate(Config &config);

    float evaluateInteractionCurve(const Config &config, std::size_t index, float timeMs);
    void normalizeInteractionCurve(Config &config, std::size_t index);

}
