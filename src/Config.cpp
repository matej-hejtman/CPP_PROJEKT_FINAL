#include "ParticleLife/Config.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace pl
{

    namespace
    {

        constexpr float defaultCurveDurationMs = 5000.0f;
        constexpr float minCurveDurationMs = 10.0f;
        constexpr float maxCurveDurationMs = 120000.0f;

        const char *easeToString(InteractionCurveEase ease)
        {
            switch (ease)
            {
            case InteractionCurveEase::Sharp:
                return "sharp";
            case InteractionCurveEase::Linear:
                return "linear";
            case InteractionCurveEase::EaseIn:
                return "ease-in";
            case InteractionCurveEase::EaseOut:
                return "ease-out";
            case InteractionCurveEase::EaseInOut:
                return "ease-in-out";
            }
            return "linear";
        }

        InteractionCurveEase easeFromString(const std::string &val)
        {
            if (val == "sharp")
                return InteractionCurveEase::Sharp;
            if (val == "ease-in")
                return InteractionCurveEase::EaseIn;
            if (val == "ease-out")
                return InteractionCurveEase::EaseOut;
            if (val == "ease-in-out")
                return InteractionCurveEase::EaseInOut;
            return InteractionCurveEase::Linear;
        }

        float easeAmount(float u, InteractionCurveEase easing)
        {
            switch (easing)
            {
            case InteractionCurveEase::Sharp:
                return 0.0f;
            case InteractionCurveEase::Linear:
                return u;
            case InteractionCurveEase::EaseIn:
                return u * u;
            case InteractionCurveEase::EaseOut:
            {
                float inv = 1.0f - u;
                return 1.0f - inv * inv;
            }
            case InteractionCurveEase::EaseInOut:
                return u * u * (3.0f - 2.0f * u);
            }
            return u;
        }

        std::size_t curveOffset(std::size_t index)
        {
            return index * interactionCurvePointCapacity;
        }

        // nastavi krivku na jeden bod s danou hodnotou - default stav
        void initCurveDefaults(Config &config, std::size_t index, float value)
        {
            config.interactionCurvePointCounts[index] = 1;
            config.interactionCurveDurationsMs[index] = defaultCurveDurationMs;
            config.interactionCurveEase[index] = (uint8_t)InteractionCurveEase::Linear;
            std::size_t base = curveOffset(index);
            config.interactionCurveTimesMs[base] = 0.0f;
            config.interactionCurveValues[base] = value;
        }

        void initCurvesFromInteractions(Config &config)
        {
            for (std::size_t i = 0; i < interactionMatrixSize; ++i)
            {
                initCurveDefaults(config, i, config.interactions[i]);
            }
        }

        void clampCurveValues(Config &config, std::size_t index)
        {
            float &duration = config.interactionCurveDurationsMs[index];
            duration = std::clamp(duration, minCurveDurationMs, maxCurveDurationMs);

            uint8_t &count = config.interactionCurvePointCounts[index];
            int cnt = std::clamp((int)count, 1, (int)interactionCurvePointCapacity);
            count = (uint8_t)cnt;

            std::size_t base = curveOffset(index);
            for (int i = 0; i < cnt; i++)
            {
                float &t = config.interactionCurveTimesMs[base + i];
                float &v = config.interactionCurveValues[base + i];
                t = std::clamp(t, 0.0f, duration);
                v = std::clamp(v, -1.0f, 1.0f);
            }
        }

        // pomocna funkce pro cteni json - kdyz klic neni pritomen, necha hodnotu jak je
        template <typename T>
        void readIfPresent(const nlohmann::json &json, const char *key, T &value)
        {
            if (json.contains(key))
            {
                value = json.at(key).get<T>();
            }
        }

        // serializace konfigurace do jsonu
        // AI pomohla s timhle - mel jsem problem ze se interakce neukladaly spravne kdyz byla krivka animovana
        // problem byl ze jsem ukladal config.interactions primo misto evaluateInteractionCurve v case 0
        nlohmann::json configToJson(const Config &config)
        {
            nlohmann::json json;

            // zakladni parametry
            json["windowWidth"] = config.windowWidth;
            json["windowHeight"] = config.windowHeight;
            json["particleCount"] = config.particleCount;
            json["speciesCount"] = config.speciesCount;
            json["worldRadius"] = config.worldRadius;
            json["minRadius"] = config.minRadius;
            json["maxRadius"] = config.maxRadius;
            json["repulsionStrength"] = config.repulsionStrength;
            json["forceScale"] = config.forceScale;
            json["damping"] = config.damping;
            json["timeScale"] = config.timeScale;
            json["fixedTimeStep"] = config.fixedTimeStep;
            json["maxFrameTime"] = config.maxFrameTime;
            json["maxSimulationStepsPerFrame"] = config.maxSimulationStepsPerFrame;
            json["particleSize"] = config.particleSize;
            json["renderParticleStride"] = config.renderParticleStride;
            json["particleAlpha"] = config.particleAlpha;
            json["initialSpeed"] = config.initialSpeed;
            json["spawnRadiusScale"] = config.spawnRadiusScale;
            json["maxVelocity"] = config.maxVelocity;
            json["enableVelocityClamp"] = config.enableVelocityClamp;
            json["boundaryBounce"] = config.boundaryBounce;
            json["enableLeapfrog"] = config.enableLeapfrog;
            json["usePerSpeciesRadius"] = config.usePerSpeciesRadius;
            json["pressureStrength"] = config.pressureStrength;
            json["wrapWorld"] = config.wrapWorld;
            json["enableGpuTiming"] = config.enableGpuTiming;
            json["trailDecay"] = config.trailDecay;
            json["bloomStrength"] = config.bloomStrength;
            json["bloomThreshold"] = config.bloomThreshold;
            json["chromaticAberration"] = config.chromaticAberration;
            json["vignetteStrength"] = config.vignetteStrength;
            json["vignetteRadius"] = config.vignetteRadius;
            json["gridResolution"] = config.gridResolution;
            json["neighborReachLimit"] = config.neighborReachLimit;
            json["seed"] = config.seed;
            json["interactionRandomMin"] = config.interactionRandomMin;
            json["interactionRandomMax"] = config.interactionRandomMax;

            // interakce - ukladame hodnoty v case 0
            json["interactions"] = nlohmann::json::array();
            for (std::size_t i = 0; i < interactionMatrixSize; ++i)
            {
                json["interactions"].push_back(evaluateInteractionCurve(config, i, 0.0f));
            }

            json["interactionRadii"] = nlohmann::json::array();
            for (std::size_t i = 0; i < interactionMatrixSize; ++i)
            {
                json["interactionRadii"].push_back(config.interactionRadii[i]);
            }

            // animovane krivky interakci
            json["interactionCurves"] = nlohmann::json::array();
            for (std::size_t i = 0; i < interactionMatrixSize; ++i)
            {
                nlohmann::json curve;
                curve["durationMs"] = config.interactionCurveDurationsMs[i];
                curve["ease"] = easeToString((InteractionCurveEase)config.interactionCurveEase[i]);
                curve["points"] = nlohmann::json::array();

                std::size_t base = curveOffset(i);
                std::size_t count = std::min<std::size_t>(config.interactionCurvePointCounts[i],
                                                          interactionCurvePointCapacity);
                for (std::size_t p = 0; p < count; ++p)
                {
                    curve["points"].push_back({
                        config.interactionCurveTimesMs[base + p],
                        config.interactionCurveValues[base + p],
                    });
                }
                json["interactionCurves"].push_back(std::move(curve));
            }

            // barvy a viditelnost druhu
            json["speciesColors"] = nlohmann::json::array();
            for (std::size_t i = 0; i < 16; ++i)
            {
                json["speciesColors"].push_back({
                    config.speciesColors[i * 4 + 0],
                    config.speciesColors[i * 4 + 1],
                    config.speciesColors[i * 4 + 2],
                });
            }

            json["speciesVisible"] = nlohmann::json::array();
            for (int visible : config.speciesVisible)
            {
                json["speciesVisible"].push_back(visible != 0);
            }

            json["speciesParticleCounts"] = config.speciesParticleCounts;
            return json;
        }

        Config configFromJson(const nlohmann::json &json)
        {
            Config config{};
            // inicializujeme rozumne defaulty nez zacneme cist json
            randomizeInteractions(config);
            resetSpeciesStyle(config);
            distributeSpeciesParticles(config);

            readIfPresent(json, "windowWidth", config.windowWidth);
            readIfPresent(json, "windowHeight", config.windowHeight);
            readIfPresent(json, "particleCount", config.particleCount);
            readIfPresent(json, "speciesCount", config.speciesCount);
            readIfPresent(json, "worldRadius", config.worldRadius);
            readIfPresent(json, "minRadius", config.minRadius);
            readIfPresent(json, "maxRadius", config.maxRadius);
            readIfPresent(json, "repulsionStrength", config.repulsionStrength);
            readIfPresent(json, "forceScale", config.forceScale);
            readIfPresent(json, "damping", config.damping);
            readIfPresent(json, "timeScale", config.timeScale);
            readIfPresent(json, "fixedTimeStep", config.fixedTimeStep);
            readIfPresent(json, "maxFrameTime", config.maxFrameTime);
            readIfPresent(json, "maxSimulationStepsPerFrame", config.maxSimulationStepsPerFrame);
            readIfPresent(json, "particleSize", config.particleSize);
            readIfPresent(json, "renderParticleStride", config.renderParticleStride);
            readIfPresent(json, "particleAlpha", config.particleAlpha);
            readIfPresent(json, "initialSpeed", config.initialSpeed);
            readIfPresent(json, "spawnRadiusScale", config.spawnRadiusScale);
            readIfPresent(json, "maxVelocity", config.maxVelocity);
            readIfPresent(json, "enableVelocityClamp", config.enableVelocityClamp);
            readIfPresent(json, "boundaryBounce", config.boundaryBounce);
            readIfPresent(json, "enableLeapfrog", config.enableLeapfrog);
            readIfPresent(json, "usePerSpeciesRadius", config.usePerSpeciesRadius);
            readIfPresent(json, "pressureStrength", config.pressureStrength);
            readIfPresent(json, "wrapWorld", config.wrapWorld);
            readIfPresent(json, "enableGpuTiming", config.enableGpuTiming);
            readIfPresent(json, "trailDecay", config.trailDecay);
            readIfPresent(json, "bloomStrength", config.bloomStrength);
            readIfPresent(json, "bloomThreshold", config.bloomThreshold);
            readIfPresent(json, "chromaticAberration", config.chromaticAberration);
            readIfPresent(json, "vignetteStrength", config.vignetteStrength);
            readIfPresent(json, "vignetteRadius", config.vignetteRadius);
            readIfPresent(json, "gridResolution", config.gridResolution);
            readIfPresent(json, "neighborReachLimit", config.neighborReachLimit);
            readIfPresent(json, "seed", config.seed);
            readIfPresent(json, "interactionRandomMin", config.interactionRandomMin);
            readIfPresent(json, "interactionRandomMax", config.interactionRandomMax);

            if (json.contains("interactions"))
            {
                auto &values = json.at("interactions");
                for (std::size_t i = 0; i < config.interactions.size() && i < values.size(); ++i)
                {
                    config.interactions[i] = values.at(i).get<float>();
                }
            }

            if (json.contains("interactionRadii"))
            {
                auto &values = json.at("interactionRadii");
                for (std::size_t i = 0; i < config.interactionRadii.size() && i < values.size(); ++i)
                {
                    config.interactionRadii[i] = values.at(i).get<float>();
                }
            }
            else
            {
                // stare soubory nemaji interactionRadii, pouzijeme maxRadius
                config.interactionRadii.fill(config.maxRadius);
            }

            if (json.contains("interactionCurves"))
            {
                auto &curves = json.at("interactionCurves");
                for (std::size_t i = 0; i < interactionMatrixSize && i < curves.size(); ++i)
                {
                    auto &curve = curves.at(i);
                    readIfPresent(curve, "durationMs", config.interactionCurveDurationsMs[i]);

                    if (curve.contains("ease"))
                    {
                        config.interactionCurveEase[i] =
                            (uint8_t)easeFromString(curve.at("ease").get<std::string>());
                    }

                    if (curve.contains("points"))
                    {
                        auto &points = curve.at("points");
                        std::size_t base = curveOffset(i);
                        std::size_t count = std::min<std::size_t>(points.size(), interactionCurvePointCapacity);
                        config.interactionCurvePointCounts[i] = (uint8_t)count;

                        for (std::size_t p = 0; p < count; ++p)
                        {
                            auto &pt = points.at(p);
                            if (pt.is_array() && pt.size() >= 2)
                            {
                                config.interactionCurveTimesMs[base + p] = pt.at(0).get<float>();
                                config.interactionCurveValues[base + p] = pt.at(1).get<float>();
                            }
                        }
                    }
                }
            }
            else
            {
                // stary format bez krivek - inicializujeme z hodnot interakci
                initCurvesFromInteractions(config);
            }

            if (json.contains("speciesColors"))
            {
                auto &values = json.at("speciesColors");
                for (std::size_t i = 0; i < 16 && i < values.size(); ++i)
                {
                    auto &color = values.at(i);
                    for (std::size_t c = 0; c < 3 && c < color.size(); ++c)
                    {
                        config.speciesColors[i * 4 + c] = color.at(c).get<float>();
                    }
                    config.speciesColors[i * 4 + 3] = 1.0f; // alpha vzdy 1
                }
            }

            if (json.contains("speciesVisible"))
            {
                auto &values = json.at("speciesVisible");
                for (std::size_t i = 0; i < config.speciesVisible.size() && i < values.size(); ++i)
                {
                    config.speciesVisible[i] = values.at(i).get<bool>() ? 1 : 0;
                }
            }

            if (json.contains("speciesParticleCounts"))
            {
                auto &values = json.at("speciesParticleCounts");
                for (std::size_t i = 0; i < config.speciesParticleCounts.size() && i < values.size(); ++i)
                {
                    config.speciesParticleCounts[i] = values.at(i).get<uint32_t>();
                }
            }
            else
            {
                // preset vetsinou uklada jen particleCount/speciesCount
                // bez tohohle by zustaly pocty druhu z default configu, ach jo
                distributeSpeciesParticles(config);
            }

            validate(config);
            return config;
        }

        // magic string na zacatku session souboru - abychom poznali ze je to nase
        // bez toho by se dalo omylem nacist cokoliv a pak by to padalo na divnych datech
        constexpr char sessionMagic[] = "PL3DSESSION1";
        constexpr uint32_t particleStrideFloats = 8; // px py pz type vx vy vz pad

    } // namespace

    Config loadConfig(const std::filesystem::path &path)
    {
        std::ifstream input(path);
        if (!input)
        {
            // soubor neexistuje, vratime defaultni config
            Config config{};
            randomizeInteractions(config);
            resetSpeciesStyle(config);
            distributeSpeciesParticles(config);
            validate(config);
            return config;
        }

        nlohmann::json json;
        input >> json;
        return configFromJson(json);
    }

    void saveConfig(const Config &config, const std::filesystem::path &path)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path);
        if (!output)
        {
            throw std::runtime_error("nemuzu ulozit config: " + path.string());
        }
        output << configToJson(config).dump(2) << '\n';
    }

    std::vector<std::string> listPresets(const std::filesystem::path &dir)
    {
        std::vector<std::string> presets;
        if (!std::filesystem::exists(dir))
            return presets;

        for (const auto &entry : std::filesystem::directory_iterator(dir))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".json")
            {
                presets.push_back(entry.path().stem().string());
            }
        }
        std::sort(presets.begin(), presets.end());
        return presets;
    }

    // uklada session jako binarni soubor - json metadata + raw float data castic
    // format: magic(12b) + jsonSize(8b) + floatCount(8b) + json + floaty
    void saveSession(const Config &config, const std::vector<float> &particleData,
                     const std::filesystem::path &path)
    {
        if (particleData.size() != (std::size_t)config.particleCount * particleStrideFloats)
        {
            throw std::runtime_error("saveSession: particleData neodpovida particleCount");
        }

        nlohmann::json metadata;
        metadata["version"] = 1;
        metadata["particleStrideFloats"] = particleStrideFloats;
        metadata["config"] = configToJson(config);

        std::string jsonText = metadata.dump();
        uint64_t jsonSize = (uint64_t)jsonText.size();
        uint64_t floatCount = (uint64_t)particleData.size();

        std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary);
        if (!output)
        {
            throw std::runtime_error("nemuzu otevrit session pro zapis: " + path.string());
        }

        output.write(sessionMagic, sizeof(sessionMagic));
        output.write((const char *)&jsonSize, sizeof(jsonSize));
        output.write((const char *)&floatCount, sizeof(floatCount));
        output.write(jsonText.data(), (std::streamsize)jsonText.size());
        output.write((const char *)particleData.data(),
                     (std::streamsize)(particleData.size() * sizeof(float)));

        if (!output)
        {
            throw std::runtime_error("zapis session selhal: " + path.string());
        }
    }

    // nacitani session - konecne funguje, nejvic hlidam velikosti nez alokuju vector
    SessionState loadSession(const std::filesystem::path &path)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input)
        {
            throw std::runtime_error("nemuzu otevrit session: " + path.string());
        }

        char magic[sizeof(sessionMagic)]{};
        uint64_t jsonSize = 0;
        uint64_t floatCount = 0;

        input.read(magic, sizeof(magic));
        input.read((char *)&jsonSize, sizeof(jsonSize));
        input.read((char *)&floatCount, sizeof(floatCount));

        if (!input || std::memcmp(magic, sessionMagic, sizeof(sessionMagic)) != 0)
        {
            throw std::runtime_error("neni to platny session soubor: " + path.string());
        }

        // sanity checky - ochrana pred poskozenym souborem
        if (jsonSize == 0 || jsonSize > 16ull * 1024ull * 1024ull)
        {
            throw std::runtime_error("divna velikost metadat v session: " + path.string());
        }
        if (floatCount == 0 || floatCount % particleStrideFloats != 0 ||
            floatCount > 8ull * 1000000ull)
        {
            throw std::runtime_error("divny pocet castic v session: " + path.string());
        }

        std::string jsonText((std::size_t)jsonSize, '\0');
        input.read(jsonText.data(), (std::streamsize)jsonText.size());

        nlohmann::json metadata = nlohmann::json::parse(jsonText);
        if (metadata.value("version", 0) != 1 ||
            metadata.value("particleStrideFloats", 0u) != particleStrideFloats)
        {
            throw std::runtime_error("nepodporovany format session: " + path.string());
        }

        SessionState state;
        state.config = configFromJson(metadata.at("config"));
        state.config.particleCount = (uint32_t)(floatCount / particleStrideFloats);
        state.particleData.resize((std::size_t)floatCount);

        input.read((char *)state.particleData.data(),
                   (std::streamsize)(state.particleData.size() * sizeof(float)));
        if (!input)
        {
            throw std::runtime_error("cteni dat castic selhalo: " + path.string());
        }

        validate(state.config);

        if (state.particleData.size() != (std::size_t)state.config.particleCount * particleStrideFloats)
        {
            throw std::runtime_error("data castic neodpovidaji konfigurace po validaci: " + path.string());
        }

        return state;
    }

    std::vector<std::string> listSessions(const std::filesystem::path &dir)
    {
        std::vector<std::string> sessions;
        if (!std::filesystem::exists(dir))
            return sessions;

        for (const auto &entry : std::filesystem::directory_iterator(dir))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".plsession")
            {
                sessions.push_back(entry.path().stem().string());
            }
        }
        std::sort(sessions.begin(), sessions.end());
        return sessions;
    }

    void randomizeInteractions(Config &config)
    {
        std::mt19937 rng(config.seed);
        std::uniform_real_distribution<float> dist(config.interactionRandomMin,
                                                   config.interactionRandomMax);
        for (std::size_t i = 0; i < config.interactions.size(); ++i)
        {
            config.interactions[i] = dist(rng);
            config.interactionRadii[i] = config.maxRadius;
            initCurveDefaults(config, i, config.interactions[i]);
        }
    }

    // barvy druhu - rovnomerne rozlozene po barevnem kole
    // vzorec vypada slozite ale je to jen HSV -> RGB bez alpha
    void resetSpeciesStyle(Config &config)
    {
        for (int i = 0; i < 16; i++)
        {
            float h = std::fmod((float)i / 16.0f + 0.05f, 1.0f);
            float r = std::clamp(std::abs(std::fmod(h + 0.0f, 1.0f) * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f);
            float g = std::clamp(std::abs(std::fmod(h + 0.66f, 1.0f) * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f);
            float b = std::clamp(std::abs(std::fmod(h + 0.33f, 1.0f) * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f);
            config.speciesColors[i * 4 + 0] = r;
            config.speciesColors[i * 4 + 1] = g;
            config.speciesColors[i * 4 + 2] = b;
            config.speciesColors[i * 4 + 3] = 1.0f;
            config.speciesVisible[i] = 1;
        }
    }

    // rozdeli castice rovnomerne mezi druhy, zbytek da prvnim druhum
    void distributeSpeciesParticles(Config &config)
    {
        config.speciesCount = std::clamp(config.speciesCount, 1u, 16u);
        uint32_t base = config.particleCount / config.speciesCount;
        uint32_t remainder = config.particleCount % config.speciesCount;

        for (int i = 0; i < 16; i++)
        {
            if (i < (int)config.speciesCount)
            {
                config.speciesParticleCounts[i] = base + (remainder > 0 ? 1u : 0u);
                if (remainder > 0)
                    --remainder;
            }
            else
            {
                config.speciesParticleCounts[i] = 0;
            }
        }
    }

    void validate(Config &config)
    {
        config.windowWidth = std::max(config.windowWidth, 640);
        config.windowHeight = std::max(config.windowHeight, 480);
        config.particleCount = std::clamp(config.particleCount, 1024u, 1000000u);
        config.speciesCount = std::clamp(config.speciesCount, 1u, 16u);
        config.worldRadius = std::clamp(config.worldRadius, 10.0f, 500.0f);
        config.minRadius = std::clamp(config.minRadius, 0.01f, config.worldRadius);
        config.maxRadius = std::clamp(config.maxRadius, config.minRadius + 0.01f, config.worldRadius);
        config.repulsionStrength = std::clamp(config.repulsionStrength, 0.0f, 50.0f);
        config.forceScale = std::clamp(config.forceScale, 0.0f, 200.0f);
        config.damping = std::clamp(config.damping, 0.80f, 1.0f);
        config.timeScale = std::clamp(config.timeScale, 0.1f, 10.0f);
        config.fixedTimeStep = std::clamp(config.fixedTimeStep, 1.0f / 240.0f, 1.0f / 15.0f);
        config.maxFrameTime = std::clamp(config.maxFrameTime, config.fixedTimeStep, 1.0f);
        config.maxSimulationStepsPerFrame = std::clamp(config.maxSimulationStepsPerFrame, 1, 240);
        config.particleSize = std::clamp(config.particleSize, 1.0f, 12.0f);
        config.renderParticleStride = std::clamp(config.renderParticleStride, 1, 64);
        config.particleAlpha = std::clamp(config.particleAlpha, 0.0f, 1.0f);
        config.initialSpeed = std::clamp(config.initialSpeed, 0.0f, 20.0f);
        config.spawnRadiusScale = std::clamp(config.spawnRadiusScale, 0.01f, 1.0f);
        config.maxVelocity = std::clamp(config.maxVelocity, 0.1f, 1000.0f);
        config.boundaryBounce = std::clamp(config.boundaryBounce, 0.0f, 1.0f);
        config.trailDecay = std::clamp(config.trailDecay, 0.0f, 0.98f);
        config.bloomStrength = std::clamp(config.bloomStrength, 0.0f, 3.0f);
        config.bloomThreshold = std::clamp(config.bloomThreshold, 0.0f, 1.0f);
        config.chromaticAberration = std::clamp(config.chromaticAberration, 0.0f, 4.0f);
        config.vignetteStrength = std::clamp(config.vignetteStrength, 0.0f, 1.0f);
        config.vignetteRadius = std::clamp(config.vignetteRadius, 0.1f, 1.5f);
        config.gridResolution = std::clamp(config.gridResolution, 8u, 128u);
        config.neighborReachLimit = std::clamp(config.neighborReachLimit, 0, 16);
        config.pressureStrength = std::clamp(config.pressureStrength, 0.0f, 50.0f);

        for (float &radius : config.interactionRadii)
        {
            if (!std::isfinite(radius) || radius <= 0.0f)
                radius = config.maxRadius;
            radius = std::clamp(radius, config.minRadius, config.maxRadius);
        }

        for (float &color : config.speciesColors)
            color = std::clamp(color, 0.0f, 1.0f);

        for (int &visible : config.speciesVisible)
            visible = visible != 0 ? 1 : 0;

        // neaktivni druhy maji 0 castic
        for (int i = (int)config.speciesCount; i < 16; i++)
            config.speciesParticleCounts[i] = 0;

        // spocteme celkovy pocet castic a opravime kdyz je moc
        uint64_t total = 0;
        for (int i = 0; i < (int)config.speciesCount; i++)
            total += config.speciesParticleCounts[i];

        if (total == 0)
        {
            distributeSpeciesParticles(config);
        }
        else if (total > 1000000)
        {
            // prilis mnoho castic - zmensi kazdemu proporcionalne
            double scale = 1000000.0 / (double)total;
            total = 0;
            for (int i = 0; i < (int)config.speciesCount; i++)
            {
                config.speciesParticleCounts[i] = (uint32_t)std::max(1.0,
                                                                     std::floor(config.speciesParticleCounts[i] * scale));
                total += config.speciesParticleCounts[i];
            }
            config.particleCount = (uint32_t)std::clamp<uint64_t>(total, 1024, 1000000);
        }
        else
        {
            config.particleCount = (uint32_t)std::clamp<uint64_t>(total, 1024, 1000000);
        }

        // validace krivek interakci
        for (std::size_t i = 0; i < interactionMatrixSize; ++i)
        {
            if (config.interactionCurvePointCounts[i] == 0)
                initCurveDefaults(config, i, config.interactions[i]);

            clampCurveValues(config, i);
            normalizeInteractionCurve(config, i);
            config.interactions[i] = evaluateInteractionCurve(config, i, 0.0f);
        }
    }

    void normalizeInteractionCurve(Config &config, std::size_t index)
    {
        if (index >= interactionMatrixSize)
            return;

        clampCurveValues(config, index);

        std::size_t base = curveOffset(index);
        std::size_t count = std::min<std::size_t>(config.interactionCurvePointCounts[index],
                                                  interactionCurvePointCapacity);
        if (count <= 1)
            return;

        // seradime body podle casu
        std::array<std::pair<float, float>, interactionCurvePointCapacity> points{};
        for (std::size_t i = 0; i < count; ++i)
        {
            points[i] = {config.interactionCurveTimesMs[base + i],
                         config.interactionCurveValues[base + i]};
        }

        std::sort(points.begin(), points.begin() + (std::ptrdiff_t)count,
                  [](const auto &a, const auto &b)
                  { return a.first < b.first; });

        for (std::size_t i = 0; i < count; ++i)
        {
            config.interactionCurveTimesMs[base + i] = points[i].first;
            config.interactionCurveValues[base + i] = points[i].second;
        }
    }

    // interpoluje hodnotu interakce v danem case
    // podporuje ruzne ease funkce a wrap-around na konci periody
    float evaluateInteractionCurve(const Config &config, std::size_t index, float timeMs)
    {
        if (index >= interactionMatrixSize)
            return 0.0f;

        float duration = std::clamp(config.interactionCurveDurationsMs[index],
                                    minCurveDurationMs, maxCurveDurationMs);

        std::size_t base = curveOffset(index);
        std::size_t count = std::clamp<std::size_t>(config.interactionCurvePointCounts[index],
                                                    1, interactionCurvePointCapacity);

        if (count == 1)
        {
            return std::clamp(config.interactionCurveValues[base], -1.0f, 1.0f);
        }

        // cas modulo perioda
        float t = std::fmod(timeMs, duration);
        if (t < 0.0f)
            t += duration;

        float firstTime = config.interactionCurveTimesMs[base];
        if (t < firstTime)
            t += duration;

        auto easing = (InteractionCurveEase)config.interactionCurveEase[index];

        for (std::size_t i = 0; i < count; ++i)
        {
            float t0 = config.interactionCurveTimesMs[base + i];
            float t1 = (i + 1 < count)
                           ? config.interactionCurveTimesMs[base + i + 1]
                           : config.interactionCurveTimesMs[base] + duration; // wrap na prvni bod

            if (t >= t0 && t <= t1)
            {
                float denom = std::max(t1 - t0, 0.0001f);
                float u = std::clamp((t - t0) / denom, 0.0f, 1.0f);

                if (easing == InteractionCurveEase::Sharp)
                {
                    return std::clamp(config.interactionCurveValues[base + i], -1.0f, 1.0f);
                }

                float v0 = config.interactionCurveValues[base + i];
                float v1 = config.interactionCurveValues[base + (i + 1) % count];
                float w = easeAmount(u, easing);
                return std::clamp(v0 + (v1 - v0) * w, -1.0f, 1.0f);
            }
        }

        return std::clamp(config.interactionCurveValues[base], -1.0f, 1.0f);
    }

} // namespace pl
